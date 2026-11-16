#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <iosfwd>
#include <string>
#include <vector>

namespace benchmark {

struct Config {
    std::size_t measurement_runs = 5;
    double target_seconds = 0.1;
};

struct ClockInfo {
    bool is_steady = false;
    double nominal_resolution_seconds = 0.0;
    double observed_resolution_seconds = 0.0;
    bool high_resolution = false;
};

struct ParallelMetrics {
    double speedup = 1.0;
    double efficiency = 1.0;
};

struct Measurement {
    std::size_t repetitions = 1;
    std::vector<double> sample_seconds;
    std::vector<std::size_t> sample_repetitions;

    // Thống kê thời gian trung bình trên một lần gọi workload.
    double median_seconds() const;
    double min_seconds() const;
    double max_seconds() const;
};

struct CsvRow {
    std::string problem;
    std::string algorithm;
    std::string configuration;
    std::uint64_t size = 0;
    int threads = 1;
    Measurement measurement;
    double speedup = 1.0;
    double efficiency = 1.0;
    double setup_seconds = 0.0;
    std::uint64_t bytes_read_per_iteration = 0;
};

// Đo đồng hồ thực tế; benchmark chỉ chạy khi steady_clock có độ phân giải < 1 ms.
ClockInfo inspect_clock();
// Tính speedup = baseline / parallel và efficiency = speedup / threads.
ParallelMetrics compare(double baseline_seconds, double parallel_seconds,
                        int threads);
// Warm-up, hiệu chỉnh batch và thu các mẫu đủ thời lượng theo Config.
Measurement run(const std::function<double()>& workload, const Config& config);

// Ghi header và một hàng theo schema CSV dùng chung cho cả hai bài toán.
void write_csv_header(std::ostream& output);
void write_csv_row(std::ostream& output, const CsvRow& row);

}  // namespace benchmark
