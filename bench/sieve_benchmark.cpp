#include "benchmark.h"
#include "sieve.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

using std::size_t;
using std::string;
using std::uint64_t;
using std::vector;

struct Options {
    string output_path = "results/sieve.csv";
    vector<uint64_t> sizes = {100000000ULL, 1000000000ULL, 10000000000ULL};
    vector<size_t> segment_bytes = {32 * 1024, 256 * 1024, 2 * 1024 * 1024, 8 * 1024 * 1024};
    vector<int> threads = {1, 2, 4, 8};
    vector<Schedule> schedules = {Schedule::StaticBlock, Schedule::StaticCyclic, Schedule::Dynamic};
    vector<int> chunks = {1, 4, 16};
    uint64_t basic_max_n = 100000000ULL;
    bool skip_seg = false;
    size_t trials = 5;
    double target_seconds = 0.1;
};

uint64_t parse_u64(const string& s, bool allow_zero = false) {
    if (s.empty() || s[0] == '-') throw std::invalid_argument("invalid integer: " + s);
    size_t pos = 0;
    uint64_t val = std::stoull(s, &pos);
    if (pos != s.size() || (!allow_zero && val == 0)) throw std::invalid_argument("invalid integer: " + s);
    return val;
}

vector<string> split_csv(const string& s) {
    vector<string> out;
    std::stringstream ss(s);
    string item;
    while (std::getline(ss, item, ',')) {
        if (item.empty()) throw std::invalid_argument("empty list item: " + s);
        out.push_back(item);
    }
    if (out.empty() || s.back() == ',') throw std::invalid_argument("invalid list: " + s);
    return out;
}

template <typename T>
vector<T> parse_num_list(const string& s) {
    vector<T> out;
    for (const auto& item : split_csv(s)) {
        uint64_t v = parse_u64(item);
        if (v > static_cast<uint64_t>(std::numeric_limits<T>::max()))
            throw std::invalid_argument("value out of range: " + item);
        out.push_back(static_cast<T>(v));
    }
    if (std::set<T>(out.begin(), out.end()).size() != out.size())
        throw std::invalid_argument("duplicate values in list: " + s);
    return out;
}

Schedule parse_schedule(const string& s) {
    if (s == "static_block") return Schedule::StaticBlock;
    if (s == "static_cyclic") return Schedule::StaticCyclic;
    if (s == "dynamic") return Schedule::Dynamic;
    throw std::invalid_argument("unknown schedule: " + s);
}

const char* schedule_str(Schedule s) {
    if (s == Schedule::StaticBlock) return "static_block";
    if (s == Schedule::StaticCyclic) return "static_cyclic";
    return "dynamic";
}

void print_metadata() {
    string compiler = "unknown", stdlib = "unknown";
#if defined(_MSC_VER)
    compiler = "MSVC " + std::to_string(_MSC_FULL_VER);
#elif defined(__clang__)
    compiler = string("Clang ") + __clang_version__;
#elif defined(__GNUC__)
    compiler = string("GCC ") + __VERSION__;
#endif
#if defined(__GLIBCXX__)
    stdlib = "libstdc++ " + std::to_string(__GLIBCXX__);
#elif defined(_LIBCPP_VERSION)
    stdlib = "libc++ " + std::to_string(_LIBCPP_VERSION);
#elif defined(_MSVC_STL_VERSION)
    stdlib = "MSVC STL " + std::to_string(_MSVC_STL_VERSION);
#endif
    auto clk = benchmark::inspect_clock();
    std::cout << "{\"compiler\":\"" << compiler << "\",\"cplusplus\":" << __cplusplus
              << ",\"standard_library\":\"" << stdlib << "\",\"openmp_spec\":";
#ifdef _OPENMP
    std::cout << _OPENMP;
#else
    std::cout << "null";
#endif
    std::cout << ",\"timer_steady\":" << (clk.is_steady ? "true" : "false")
              << ",\"timer_nominal_resolution_seconds\":" << clk.nominal_resolution_seconds
              << ",\"timer_observed_resolution_seconds\":" << clk.observed_resolution_seconds
              << ",\"timer_high_resolution\":" << (clk.high_resolution ? "true" : "false") << "}\n";
}

Options parse_options(int argc, char** argv) {
    Options opt;
    for (int i = 1; i < argc; ++i) {
        string arg = argv[i];
        if (arg == "--skip-segmented") { opt.skip_seg = true; continue; }
        if (i + 1 >= argc) throw std::invalid_argument("missing value for " + arg);
        string val = argv[++i];
        if (arg == "--sizes") opt.sizes = parse_num_list<uint64_t>(val);
        else if (arg == "--basic-max-n") opt.basic_max_n = parse_u64(val, true);
        else if (arg == "--segment-bytes") opt.segment_bytes = parse_num_list<size_t>(val);
        else if (arg == "--threads") opt.threads = parse_num_list<int>(val);
        else if (arg == "--chunks") opt.chunks = parse_num_list<int>(val);
        else if (arg == "--schedules") {
            opt.schedules.clear();
            for (const auto& x : split_csv(val)) opt.schedules.push_back(parse_schedule(x));
            if (std::set<Schedule>(opt.schedules.begin(), opt.schedules.end()).size() != opt.schedules.size())
                throw std::invalid_argument("duplicate schedules: " + val);
        } else if (arg == "--output") opt.output_path = val;
        else if (arg == "--trials") {
            opt.trials = static_cast<size_t>(parse_u64(val));
            if (opt.trials < 5) throw std::invalid_argument("--trials must be >= 5");
        } else if (arg == "--target-ms") {
            size_t pos = 0;
            opt.target_seconds = std::stod(val, &pos) / 1000.0;
            if (pos != val.size() || !std::isfinite(opt.target_seconds) || opt.target_seconds < 0.1) {
                throw std::invalid_argument("--target-ms must be >= 100");
            }
        } else throw std::invalid_argument("unknown option: " + arg);
    }
    if (opt.skip_seg) {
        auto it = std::find(opt.threads.begin(), opt.threads.end(), 1);
        if (it == opt.threads.end()) throw std::invalid_argument("--skip-segmented requires 1 in --threads");
        if (it != opt.threads.begin()) std::rotate(opt.threads.begin(), it, it + 1);
    }
    return opt;
}

void check_pi(uint64_t expected, uint64_t actual, uint64_t n, const string& tag) {
    if (expected != actual) {
        throw std::runtime_error("pi(" + std::to_string(n) + ") mismatch in " + tag);
    }
}

}  // namespace

int main(int argc, char** argv) {
    try {
        for (int i = 1; i < argc; ++i) {
            string arg = argv[i];
            if (arg == "--metadata") { print_metadata(); return 0; }
            if (arg == "--help") {
                std::cout << "Usage: bench_sieve [--sizes N1,N2] [--basic-max-n N] "
                             "[--segment-bytes B1,B2] [--threads T1,T2] [--schedules S1,S2] "
                             "[--chunks C1,C2] [--skip-segmented] [--trials K] "
                             "[--target-ms MS] [--output PATH]\n";
                return 0;
            }
        }

        const Options opt = parse_options(argc, argv);
        const benchmark::Config cfg{opt.trials, opt.target_seconds};
        std::filesystem::path out_path(opt.output_path);
        if (!out_path.parent_path().empty()) std::filesystem::create_directories(out_path.parent_path());
        std::ofstream out(out_path, std::ios::trunc);
        if (!out) throw std::runtime_error("cannot open CSV output: " + opt.output_path);
        benchmark::write_csv_header(out);

        auto write_row = [&](const benchmark::CsvRow& row) {
            benchmark::write_csv_row(out, row);
            out.flush();
            if (!out) throw std::runtime_error("failed while writing CSV");
        };

        for (uint64_t n : opt.sizes) {
            size_t rows = 0;
            uint64_t ref_pi = 0;
            bool has_ref = false;
            const bool run_basic = opt.basic_max_n > 0 && n <= opt.basic_max_n;

            if (run_basic) {
                uint64_t pi = 0;
                auto m = benchmark::run([n, &pi] { return static_cast<double>(pi = count_primes_basic(n)); }, cfg);
                ref_pi = pi;
                has_ref = true;
                write_row({"sieve", "basic_sieve", "", n, 1, m, 1.0, 1.0, 0.0, 0});
                ++rows;
            }

            vector<double> seg_base(opt.segment_bytes.size(), 0.0);
            if (!opt.skip_seg) {
                for (size_t i = 0; i < opt.segment_bytes.size(); ++i) {
                    size_t seg = opt.segment_bytes[i];
                    uint64_t pi = 0;
                    auto m = benchmark::run([n, seg, &pi] { return static_cast<double>(pi = count_primes_segmented(n, seg)); }, cfg);
                    if (!has_ref) { ref_pi = pi; has_ref = true; }
                    else check_pi(ref_pi, pi, n, "segmented");
                    seg_base[i] = m.median_seconds();
                    write_row({"sieve", "segmented_sieve", "segment_bytes=" + std::to_string(seg),
                               n, 1, m, 1.0, 1.0, 0.0, 0});
                    ++rows;
                }
            }

            for (size_t i = 0; i < opt.segment_bytes.size(); ++i) {
                size_t seg = opt.segment_bytes[i];
                for (Schedule sched : opt.schedules) {
                    vector<int> chunks = (sched == Schedule::Dynamic) ? opt.chunks : vector<int>{0};
                    for (int chunk : chunks) {
                        string label = "segment_bytes=" + std::to_string(seg) +
                                       ";schedule=" + schedule_str(sched) + ";chunk=" + std::to_string(chunk);
                        double t1_base = 0.0;
                        for (int t : opt.threads) {
                            uint64_t pi = 0;
                            auto m = benchmark::run([n, seg, t, sched, chunk, &pi] {
                                return static_cast<double>(pi = count_primes_parallel(n, seg, t, sched, chunk));
                            }, cfg);
                            if (!has_ref) { ref_pi = pi; has_ref = true; }
                            else check_pi(ref_pi, pi, n, label);

                            if (seg_base[i] <= 0.0 && t == 1) t1_base = m.median_seconds();
                            double base = seg_base[i] > 0.0 ? seg_base[i] : t1_base;
                            auto pm = benchmark::compare(base, m.median_seconds(), t);
                            write_row({"sieve", "parallel_sieve", label, n, t, m, pm.speedup, pm.efficiency, 0.0, 0});
                            ++rows;
                        }
                    }
                }
            }

            std::cout << "completed N=" << n << " pi(N)=" << ref_pi
                      << " basic=" << (run_basic ? "yes" : "skipped") << " rows=" << rows << '\n';
        }
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "benchmark error: " << e.what() << '\n';
        return 1;
    }
}
