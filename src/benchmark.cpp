#include "benchmark.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <iomanip>
#include <limits>
#include <ostream>
#include <sstream>
#include <stdexcept>

namespace benchmark {
namespace {

using Clock = std::chrono::steady_clock;
std::atomic<double> result_sink{0.0};

struct Batch {
    double seconds;
    double last_result;
};

// Chạy workload lặp lại và trả thời gian tổng để hiệu chỉnh/thống kê.
Batch run_batch(const std::function<double()>& workload,
                std::size_t repetitions) {
    double last_result = 0.0;
    const auto start = Clock::now();
    for (std::size_t i = 0; i < repetitions; ++i) {
        last_result = workload();
    }
    const auto finish = Clock::now();
    // Giữ kết quả quan sát được để compiler không loại bỏ workload.
    result_sink.store(last_result, std::memory_order_relaxed);
    return {std::chrono::duration<double>(finish - start).count(),
            last_result};
}

// Quote chuỗi chứa dấu phẩy, ngoặc kép hoặc xuống dòng theo quy tắc CSV.
std::string escape_csv(const std::string& value) {
    if (value.find_first_of(",\"\r\n") == std::string::npos) {
        return value;
    }

    std::string escaped = "\"";
    for (char character : value) {
        if (character == '"') {
            escaped += '"';
        }
        escaped += character;
    }
    escaped += '"';
    return escaped;
}

}  // namespace

// Đo tick nhỏ nhất quan sát được thay vì chỉ dựa vào độ phân giải khai báo.
ClockInfo inspect_clock() {
    static const ClockInfo info = [] {
        const auto start = Clock::now();
        auto previous = start;
        auto smallest_tick = Clock::duration::max();

        for (std::size_t i = 0; i < 1000000; ++i) {
            const auto current = Clock::now();
            const auto tick = current - previous;
            if (tick > Clock::duration::zero() && tick < smallest_tick) {
                smallest_tick = tick;
            }
            previous = current;
            if (current - start >= std::chrono::milliseconds(20)) {
                break;
            }
        }

        const double nominal =
            static_cast<double>(Clock::period::num) /
            static_cast<double>(Clock::period::den);
        const double observed =
            smallest_tick == Clock::duration::max()
                ? 0.0
                : std::chrono::duration<double>(smallest_tick).count();
        const bool high_resolution =
            Clock::is_steady && observed > 0.0 && observed < 0.001;
        return ClockInfo{Clock::is_steady, nominal, observed,
                         high_resolution};
    }();
    return info;
}

// So sánh median tuần tự với median song song để tạo hai chỉ số chuẩn.
ParallelMetrics compare(double baseline_seconds, double parallel_seconds,
                        int threads) {
    if (!std::isfinite(baseline_seconds) || baseline_seconds <= 0.0 ||
        !std::isfinite(parallel_seconds) || parallel_seconds <= 0.0) {
        throw std::invalid_argument(
            "baseline and parallel times must be finite and positive");
    }
    if (threads <= 0) {
        throw std::invalid_argument("thread count must be positive");
    }
    const double speedup = baseline_seconds / parallel_seconds;
    if (!std::isfinite(speedup)) {
        throw std::overflow_error("speedup is outside the representable range");
    }
    return {speedup, speedup / static_cast<double>(threads)};
}

// Trả median của thời gian mỗi workload; với số mẫu chẵn lấy trung bình hai giữa.
double Measurement::median_seconds() const {
    if (sample_seconds.empty()) {
        throw std::logic_error("measurement has no samples");
    }
    auto sorted = sample_seconds;
    std::sort(sorted.begin(), sorted.end());
    const std::size_t middle = sorted.size() / 2;
    if (sorted.size() % 2 == 0) {
        return (sorted[middle - 1] + sorted[middle]) / 2.0;
    }
    return sorted[middle];
}

// Trả thời gian nhỏ nhất trong các mẫu đã chuẩn hóa trên một workload.
double Measurement::min_seconds() const {
    if (sample_seconds.empty()) {
        throw std::logic_error("measurement has no samples");
    }
    return *std::min_element(sample_seconds.begin(), sample_seconds.end());
}

// Trả thời gian lớn nhất trong các mẫu đã chuẩn hóa trên một workload.
double Measurement::max_seconds() const {
    if (sample_seconds.empty()) {
        throw std::logic_error("measurement has no samples");
    }
    return *std::max_element(sample_seconds.begin(), sample_seconds.end());
}

// Chạy một warm-up, hiệu chỉnh số lặp rồi giữ mỗi mẫu đo ít nhất target_seconds.
Measurement run(const std::function<double()>& workload, const Config& config) {
    if (!workload) {
        throw std::invalid_argument("benchmark workload must not be empty");
    }
    const ClockInfo timer = inspect_clock();
    if (!timer.high_resolution) {
        throw std::runtime_error(
            "steady_clock resolution check failed; observed resolution must be "
            "below 1 ms");
    }
    if (config.measurement_runs < 5) {
        throw std::invalid_argument("at least five measurement runs are required");
    }
    if (!std::isfinite(config.target_seconds) || config.target_seconds < 0.1) {
        throw std::invalid_argument(
            "target duration must be finite and at least 100 ms");
    }

    workload();

    // Tìm kích thước batch đủ dài để bộ đếm thời gian phân giải đáng tin cậy.
    std::size_t repetitions = 1;
    Batch calibration{};
    for (;;) {
        calibration = run_batch(workload, repetitions);
        if (calibration.seconds >= config.target_seconds) {
            break;
        }
        if (repetitions == std::numeric_limits<std::size_t>::max()) {
            throw std::overflow_error("benchmark repetition count overflow");
        }

        double scale = 2.0;
        if (calibration.seconds > 0.0) {
            // Chừa biên nhỏ để batch hiệu chỉnh vượt ngưỡng dù thời gian dao động.
            scale = std::max(
                2.0, config.target_seconds / calibration.seconds * 1.1);
        }
        const long double proposed =
            std::ceil(static_cast<long double>(repetitions) * scale);
        if (proposed >
            static_cast<long double>(std::numeric_limits<std::size_t>::max())) {
            throw std::overflow_error("benchmark repetition count overflow");
        }
        repetitions = static_cast<std::size_t>(proposed);
    }

    Measurement measurement;
    measurement.repetitions = repetitions;
    measurement.sample_seconds.reserve(config.measurement_runs);
    measurement.sample_repetitions.reserve(config.measurement_runs);
    for (std::size_t run_index = 0; run_index < config.measurement_runs;
         ++run_index) {
        const auto start = Clock::now();
        std::size_t sample_repetitions = 0;
        double last_result = 0.0;
        // Nếu một batch chưa đủ dài, chạy thêm batch trong cùng mẫu đo.
        do {
            if (repetitions >
                std::numeric_limits<std::size_t>::max() - sample_repetitions) {
                throw std::overflow_error(
                    "benchmark sample repetition count overflow");
            }
            for (std::size_t i = 0; i < repetitions; ++i) {
                last_result = workload();
            }
            sample_repetitions += repetitions;
        } while (std::chrono::duration<double>(Clock::now() - start).count() <
                 config.target_seconds);
        const auto finish = Clock::now();
        result_sink.store(last_result, std::memory_order_relaxed);
        measurement.sample_seconds.push_back(
            std::chrono::duration<double>(finish - start).count() /
            static_cast<double>(sample_repetitions));
        measurement.sample_repetitions.push_back(sample_repetitions);
    }
    return measurement;
}

void write_csv_header(std::ostream& output) {
    output << "problem,algorithm,configuration,size,threads,repetitions,trials,"
              "repetitions_per_sample,samples_seconds,median_seconds,"
              "min_seconds,max_seconds,"
              "speedup,efficiency,setup_seconds,bytes_read_per_iteration,"
              "effective_read_bandwidth_GBps\n";
}

// Ghi mẫu thô, thống kê, chỉ số song song và metadata theo một hàng CSV.
void write_csv_row(std::ostream& output, const CsvRow& row) {
    if (row.measurement.sample_seconds.empty() ||
        row.measurement.sample_seconds.size() !=
            row.measurement.sample_repetitions.size()) {
        throw std::invalid_argument("cannot write a measurement without samples");
    }

    std::ostringstream samples;
    std::ostringstream repetitions;
    samples << std::setprecision(17);
    for (std::size_t i = 0; i < row.measurement.sample_seconds.size(); ++i) {
        if (i != 0) {
            samples << ';';
            repetitions << ';';
        }
        samples << row.measurement.sample_seconds[i];
        repetitions << row.measurement.sample_repetitions[i];
    }

    const double median = row.measurement.median_seconds();
    const double bandwidth =
        median > 0.0
            ? static_cast<double>(row.bytes_read_per_iteration) / median /
                  1.0e9
            : 0.0;

    output << std::setprecision(17) << escape_csv(row.problem) << ','
           << escape_csv(row.algorithm) << ','
           << escape_csv(row.configuration) << ',' << row.size << ','
           << row.threads << ',' << row.measurement.repetitions << ','
           << row.measurement.sample_seconds.size() << ',' << repetitions.str()
           << ',' << samples.str() << ',' << median << ','
           << row.measurement.min_seconds() << ','
           << row.measurement.max_seconds() << ',' << row.speedup << ','
           << row.efficiency << ',' << row.setup_seconds << ','
           << row.bytes_read_per_iteration << ',' << bandwidth << '\n';
}

}  // namespace benchmark
