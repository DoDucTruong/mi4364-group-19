// Benchmark riêng cho tích vô hướng tuần tự và song song bằng OpenMP.
// Chương trình kiểm tra kết quả, đo thời gian và ghi số liệu vào CSV.
#include "benchmark.h"
#include "dot_product.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

struct Options {
    std::string output_path = "results/dot_product.csv";
    std::vector<std::uint64_t> sizes;
    std::vector<int> threads;
    std::size_t trials = 5;
    double target_seconds = 0.1;
};

// Tách danh sách tham số dạng "a,b,c"; từ chối phần tử rỗng.
std::vector<std::string> split(const std::string& value, char delimiter) {
    std::vector<std::string> parts;
    std::size_t start = 0;
    for (;;) {
        const std::size_t end = value.find(delimiter, start);
        const std::string part = value.substr(start, end - start);
        if (part.empty()) {
            throw std::invalid_argument("list arguments must not contain empty items");
        }
        parts.push_back(part);
        if (end == std::string::npos) {
            return parts;
        }
        start = end + 1;
    }
}

// Đọc kích thước dương và báo lỗi nếu chuỗi không phải số nguyên hợp lệ.
std::uint64_t parse_size(const std::string& value) {
    if (value.empty() || value[0] == '-') {
        throw std::invalid_argument("vector sizes must be positive integers");
    }
    std::size_t consumed = 0;
    const unsigned long long parsed = std::stoull(value, &consumed);
    if (consumed != value.size() || parsed == 0) {
        throw std::invalid_argument("invalid vector size: " + value);
    }
    return static_cast<std::uint64_t>(parsed);
}

// Đọc số luồng dương trong miền biểu diễn của int.
int parse_threads(const std::string& value) {
    std::size_t consumed = 0;
    const long parsed = std::stol(value, &consumed);
    if (consumed != value.size() || parsed <= 0 ||
        parsed > std::numeric_limits<int>::max()) {
        throw std::invalid_argument("invalid thread count: " + value);
    }
    return static_cast<int>(parsed);
}

// In cú pháp và các mặc định của chương trình benchmark.
void print_usage(std::ostream& output) {
    output << "Usage: bench_dot_product --sizes N1,N2,N3 --threads T1,T2 "
              "[options]\n"
              "Options:\n"
              "  --output PATH       CSV output path "
              "(default: results/dot_product.csv)\n"
              "  --trials COUNT      Measurement runs, at least 5 (default: 5)\n"
              "  --target-ms MS      Minimum duration per measured sample "
              "(at least 100; default: 100)\n"
              "  --metadata          Print compiler/OpenMP metadata as JSON\n";
}

// Đọc CLI, kiểm tra cấu hình và yêu cầu ít nhất ba kích thước dữ liệu.
Options parse_options(int argc, char** argv) {
    Options options;
    for (int i = 1; i < argc; ++i) {
        const std::string argument = argv[i];
        if (argument == "--help") {
            print_usage(std::cout);
            std::exit(0);
        }
        if (argument == "--metadata") {
            continue;
        }
        if (i + 1 >= argc) {
            throw std::invalid_argument("missing value for " + argument);
        }
        const std::string value = argv[++i];
        if (argument == "--sizes") {
            for (const auto& item : split(value, ',')) {
                options.sizes.push_back(parse_size(item));
            }
        } else if (argument == "--threads") {
            for (const auto& item : split(value, ',')) {
                options.threads.push_back(parse_threads(item));
            }
        } else if (argument == "--output") {
            options.output_path = value;
        } else if (argument == "--trials") {
            const auto parsed = parse_size(value);
            if (parsed < 5 ||
                parsed > std::numeric_limits<std::size_t>::max()) {
                throw std::invalid_argument("--trials must be at least 5");
            }
            options.trials = static_cast<std::size_t>(parsed);
        } else if (argument == "--target-ms") {
            std::size_t consumed = 0;
            options.target_seconds = std::stod(value, &consumed) / 1000.0;
            if (consumed != value.size() ||
                !std::isfinite(options.target_seconds) ||
                options.target_seconds < 0.1) {
                throw std::invalid_argument(
                    "--target-ms must be finite and at least 100");
            }
        } else {
            throw std::invalid_argument("unknown option: " + argument);
        }
    }

    std::set<std::uint64_t> unique_sizes(options.sizes.begin(),
                                         options.sizes.end());
    std::set<int> unique_threads(options.threads.begin(),
                                 options.threads.end());
    if (options.sizes.size() < 3 || unique_sizes.size() != options.sizes.size()) {
        throw std::invalid_argument(
            "provide at least three distinct vector sizes with --sizes");
    }
    if (options.threads.empty() ||
        unique_threads.size() != options.threads.size()) {
        throw std::invalid_argument(
            "provide one or more distinct thread counts with --threads");
    }
    return options;
}

// In compiler, thư viện chuẩn, đặc tả OpenMP và kết quả kiểm tra đồng hồ.
void print_metadata() {
    std::cout << "{\"compiler\":\"";
#if defined(_MSC_VER)
    std::cout << "MSVC " << _MSC_FULL_VER;
#elif defined(__clang__)
    std::cout << "Clang " << __clang_version__;
#elif defined(__GNUC__)
    std::cout << "GCC " << __VERSION__;
#else
    std::cout << "unknown";
#endif
    std::cout << "\",\"cplusplus\":" << __cplusplus
              << ",\"standard_library\":\"";
#if defined(__GLIBCXX__)
    std::cout << "libstdc++ " << __GLIBCXX__;
#elif defined(_LIBCPP_VERSION)
    std::cout << "libc++ " << _LIBCPP_VERSION;
#elif defined(_MSVC_STL_VERSION)
    std::cout << "MSVC STL " << _MSVC_STL_VERSION;
#else
    std::cout << "unknown";
#endif
    const benchmark::ClockInfo clock = benchmark::inspect_clock();
    std::cout << "\",\"openmp_spec\":";
#ifdef _OPENMP
    std::cout << _OPENMP;
#else
    std::cout << "null";
#endif
    std::cout << ",\"timer_steady\":"
              << (clock.is_steady ? "true" : "false")
              << ",\"timer_nominal_resolution_seconds\":"
              << clock.nominal_resolution_seconds
              << ",\"timer_observed_resolution_seconds\":"
              << clock.observed_resolution_seconds
              << ",\"timer_high_resolution\":"
              << (clock.high_resolution ? "true" : "false") << "}\n";
}

// Cho phép sai số tương đối nhỏ vì reduction có thể cộng theo thứ tự khác.
bool results_match(double expected, double actual) {
    if (!std::isfinite(expected) || !std::isfinite(actual)) {
        return expected == actual;
    }
    return std::abs(expected - actual) <=
           1.0e-10 * std::max(1.0, std::abs(expected));
}

// Tạo dữ liệu xác định để các cấu hình được so sánh trên cùng đầu vào.
void initialize_vectors(std::vector<double>& a, std::vector<double>& b) {
    for (std::size_t i = 0; i < a.size(); ++i) {
        a[i] = static_cast<double>((i % 17) + 1) / 17.0;
        b[i] = static_cast<double>((i % 13) + 1) / 13.0;
    }
}

}  // namespace

// Kiểm tra đầu vào, đo tuần tự/song song rồi ghi kết quả theo CSV chung.
int main(int argc, char** argv) {
    try {
        for (int i = 1; i < argc; ++i) {
            if (std::string(argv[i]) == "--metadata") {
                print_metadata();
                return 0;
            }
        }

        const Options options = parse_options(argc, argv);
        std::ofstream output(options.output_path, std::ios::trunc);
        if (!output) {
            throw std::runtime_error("cannot open CSV output: " +
                                     options.output_path);
        }
        benchmark::write_csv_header(output);
        const benchmark::Config config{options.trials, options.target_seconds};

        for (const std::uint64_t requested_size : options.sizes) {
            if (requested_size >
                static_cast<std::uint64_t>(std::vector<double>().max_size())) {
                throw std::length_error("vector size exceeds the allocator limit");
            }
            if (requested_size >
                std::numeric_limits<std::uint64_t>::max() /
                    (2 * sizeof(double))) {
                throw std::overflow_error("vector byte count overflows uint64_t");
            }

            const auto setup_start = std::chrono::steady_clock::now();
            const std::size_t size = static_cast<std::size_t>(requested_size);
            std::vector<double> a(size);
            std::vector<double> b(size);
            initialize_vectors(a, b);
            const auto setup_finish = std::chrono::steady_clock::now();
            const double setup_seconds =
                std::chrono::duration<double>(setup_finish - setup_start)
                    .count();

            const double expected = dot_product_sequential(a, b);
            // Dùng kết quả tuần tự làm baseline speedup cho mọi số luồng.
            const auto sequential = benchmark::run(
                [&] { return dot_product_sequential(a, b); }, config);
            const auto bytes_read =
                requested_size * 2 * static_cast<std::uint64_t>(sizeof(double));
            benchmark::write_csv_row(
                output, {"dot_product",
                         "sequential",
                         "",
                         requested_size,
                         1,
                         sequential,
                         1.0,
                         1.0,
                         setup_seconds,
                         bytes_read});

            for (const int threads : options.threads) {
                const double actual =
                    dot_product_parallel(a, b, threads);
                if (!results_match(expected, actual)) {
                    throw std::runtime_error(
                        "parallel result differs from sequential result for "
                        "size " +
                        std::to_string(requested_size) + " and " +
                        std::to_string(threads) + " threads");
                }

                // Benchmark riêng từng số luồng và so với cùng baseline.
                const auto parallel = benchmark::run(
                    [&] { return dot_product_parallel(a, b, threads); },
                    config);
                const benchmark::ParallelMetrics metrics = benchmark::compare(
                    sequential.median_seconds(), parallel.median_seconds(),
                    threads);
                benchmark::write_csv_row(
                    output, {"dot_product",
                             "openmp",
                             "",
                             requested_size,
                             threads,
                             parallel,
                             metrics.speedup,
                             metrics.efficiency,
                             setup_seconds,
                             bytes_read});
            }
            output.flush();
            if (!output) {
                throw std::runtime_error("failed while writing benchmark CSV");
            }
            std::cout << "completed size=" << requested_size
                      << " setup_seconds=" << std::setprecision(6)
                      << setup_seconds << '\n';
        }
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "benchmark error: " << error.what() << '\n';
        return 1;
    }
}
