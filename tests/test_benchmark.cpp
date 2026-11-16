#include "benchmark.h"

#include <cstdint>
#include <iostream>
#include <sstream>
#include <stdexcept>

namespace {

int failures = 0;

template <typename Exception, typename Function>
void expect_throws(Function function, const char* name) {
    try {
        function();
        ++failures;
        std::cerr << "FAIL " << name << ": expected an exception\n";
    } catch (const Exception&) {
    } catch (const std::exception& error) {
        ++failures;
        std::cerr << "FAIL " << name << ": " << error.what() << '\n';
    }
}

}  // namespace

int main() {
    const benchmark::ClockInfo clock = benchmark::inspect_clock();
    if (!clock.is_steady || !clock.high_resolution ||
        clock.observed_resolution_seconds >= 0.001) {
        ++failures;
        std::cerr << "FAIL steady clock is not high resolution: observed "
                  << clock.observed_resolution_seconds << " seconds\n";
    }

    std::uint64_t calls = 0;
    const benchmark::Measurement measurement =
        benchmark::run([&] { ++calls; return 3.0; }, {5, 0.1});
    if (measurement.sample_seconds.size() != 5 ||
        measurement.sample_repetitions.size() != 5) {
        ++failures;
        std::cerr << "FAIL benchmark did not record five complete samples\n";
    }
    for (std::size_t i = 0; i < measurement.sample_seconds.size(); ++i) {
        if (measurement.sample_seconds[i] *
                static_cast<double>(measurement.sample_repetitions[i]) <
            0.1 - 1.0e-9) {
            ++failures;
            std::cerr << "FAIL sample duration was below 100 ms\n";
        }
    }
    if (calls < 6) {
        ++failures;
        std::cerr << "FAIL benchmark did not run warm-up and samples\n";
    }
    if (measurement.min_seconds() > measurement.median_seconds() ||
        measurement.median_seconds() > measurement.max_seconds()) {
        ++failures;
        std::cerr << "FAIL invalid benchmark summary statistics\n";
    }

    expect_throws<std::invalid_argument>(
        [] { benchmark::run([] { return 1.0; }, {4, 0.1}); },
        "too few measurement runs");
    expect_throws<std::invalid_argument>(
        [] { benchmark::run([] { return 1.0; }, {5, 0.05}); },
        "target below 100 ms");
    expect_throws<std::invalid_argument>(
        [] { benchmark::compare(1.0, 0.0, 2); },
        "zero parallel duration");
    expect_throws<std::invalid_argument>(
        [] { benchmark::compare(1.0, 0.5, 0); },
        "zero thread count for metrics");

    const benchmark::ParallelMetrics metrics = benchmark::compare(1.0, 0.25, 4);
    if (metrics.speedup != 4.0 || metrics.efficiency != 1.0) {
        ++failures;
        std::cerr << "FAIL parallel speedup/efficiency calculation\n";
    }

    benchmark::Measurement csv_measurement;
    csv_measurement.repetitions = 10;
    csv_measurement.sample_seconds = {0.1, 0.11, 0.12, 0.13, 0.14};
    csv_measurement.sample_repetitions = {10, 10, 10, 10, 10};
    std::ostringstream csv;
    benchmark::write_csv_header(csv);
    benchmark::write_csv_row(
        csv, {"sieve", "segmented_sieve",
              "segment_bytes=4096;schedule=dynamic,chunk=1",
              1000, 4, csv_measurement, 2.0, 0.5, 0.01, 0});
    const std::string csv_text = csv.str();
    if (csv_text.find("problem,algorithm,configuration,size,threads") != 0 ||
        csv_text.find(
            "sieve,segmented_sieve,"
            "\"segment_bytes=4096;schedule=dynamic,chunk=1\",1000,4") ==
            std::string::npos) {
        ++failures;
        std::cerr << "FAIL shared CSV row did not preserve problem parameters\n";
    }

    if (failures != 0) {
        return 1;
    }
    std::cout << "benchmark_support: all checks passed\n";
    return 0;
}
