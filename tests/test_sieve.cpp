#include "sieve.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <iostream>
#include <random>
#include <string>
#include <vector>

namespace {

  using Counter = std::function<std::uint64_t(std::uint64_t)>;
  using SegmentCounter = std::function<std::uint64_t(std::uint64_t, std::size_t)>;

  constexpr int kMaxPrintedFailures = 20;
  constexpr std::uint64_t kLargestKnown = 100000000;
  constexpr std::uint64_t kSmallSegmentLimit = 10000000;

  const std::size_t kSegmentSizes[] = {64, 100, 4096, 32768};
  constexpr std::uint64_t kOracleLimit = 2 * 5 * 32768 + 2;

  const int kThreadCounts[] = {1, 2, 3, 5, 12};
  const Schedule kSchedules[] = {Schedule::StaticBlock, Schedule::StaticCyclic, Schedule::Dynamic};
  const int kChunks[] = {1, 7};
  const std::size_t kParallelSegmentSizes[] = {64, 4096};

  int failures = 0;
  int checks = 0;

  void expect_equal(std::uint64_t expected, std::uint64_t actual, const std::string &where) {
    ++checks;
    if (expected == actual)
      return;
    ++failures;
    if (failures <= kMaxPrintedFailures) {
      std::cerr << "FAIL " << where << ": expected " << expected << ", got " << actual << '\n';
    }
  }

  struct Known {
    std::uint64_t n;
    std::uint64_t pi;
  };

  const Known kKnown[] = {
      {0, 0},
      {1, 0},
      {2, 1},
      {3, 2},
      {4, 2},
      {9, 4},
      {10, 4},
      {25, 9},
      {30, 10},
      {49, 15},
      {100, 25},
      {121, 30},
      {1000, 168},
      {10000, 1229},
      {100000, 9592},
      {1000000, 78498},
      {10000000, 664579},
      {100000000, 5761455},
  };

  bool is_prime_slow(std::uint64_t number) {
    if (number < 2) {
      return false;
    }

    for (std::uint64_t divisor = 2; divisor * divisor <= number; ++divisor) {
      if (number % divisor == 0) {
        return false;
      }
    }

    return true;
  }

  std::vector<std::uint64_t> pi_table(std::uint64_t max_n) {
    std::vector<std::uint64_t> pi(max_n + 1, 0);
    for (std::uint64_t n = 1; n <= max_n; ++n) {
      if (is_prime_slow(n)) {
        pi[n] = pi[n - 1] + 1;
      }
      else {
        pi[n] = pi[n - 1];
      }
    }
    return pi;
  }

  std::vector<std::uint64_t> primes_between(std::uint64_t from, std::uint64_t to) {
    std::vector<std::uint64_t> primes;
    for (std::uint64_t x = from; x <= to; ++x) {
      if (is_prime_slow(x)) {
        primes.push_back(x);
      }
    }
    return primes;
  }

  std::string schedule_name(Schedule schedule) {
    switch (schedule) {
      case Schedule::StaticBlock:
        return "static-block";
      case Schedule::StaticCyclic:
        return "static-cyclic";
      case Schedule::Dynamic:
        return "dynamic";
    }
    return "unknown";
  }

  void test_oracle(const std::vector<std::uint64_t> &pi) {
    expect_equal(25, pi[100], "g0 oracle n=100");
    expect_equal(168, pi[1000], "g0 oracle n=1000");
    expect_equal(9592, pi[100000], "g0 oracle n=100000");
  }

  void test_known_values(const Counter &count, std::uint64_t max_n, const std::string &name) {
    for (const Known &k : kKnown)
      if (k.n <= max_n) {
        expect_equal(k.pi, count(k.n), "g1 " + name + " n=" + std::to_string(k.n));
      }
  }

  void test_every_small_n(const Counter &count, const std::vector<std::uint64_t> &pi, std::uint64_t max_n, const std::string &name) {
    for (std::uint64_t n = 0; n <= max_n; ++n) {
      expect_equal(pi[n], count(n), "g2 " + name + " n=" + std::to_string(n));
    }
  }

  void test_segment_boundaries(const SegmentCounter &count, const std::vector<std::uint64_t> &pi, const std::string &name) {
    for (std::size_t s : kSegmentSizes) {
      const std::uint64_t bytes = s;
      for (std::uint64_t k = 1; k <= 5; ++k) {
        const std::uint64_t marks[] = {k * bytes, 2 * k * bytes};
        for (std::uint64_t mark : marks) {
          for (std::uint64_t n = mark - 2; n <= mark + 2; ++n) {
            expect_equal(pi[n], count(n, s), "g3 " + name + " S=" + std::to_string(s) + " n=" + std::to_string(n));
          }
        }
      }
    }
  }

  void test_prime_squares(const Counter &count, const std::string &name) {
    std::vector<std::uint64_t> primes = primes_between(2, 200);

    for (std::uint64_t p : primes_between(990, 1010)) {
      primes.push_back(p);
    }

    for (std::uint64_t p : primes_between(2990, 3010)) {
      primes.push_back(p);
    }

    for (std::uint64_t p : primes) {
      for (std::uint64_t n = p * p - 1; n <= p * p + 1; ++n) {
        expect_equal(count_primes_basic(n), count(n), "g4 " + name + " n=" + std::to_string(n));
      }
    }
  }

  void test_parallel_configurations(const std::vector<std::uint64_t> &pi) {
    for (int threads : kThreadCounts) {
      for (Schedule schedule : kSchedules) {
        for (int chunk : kChunks) {
          const std::string config = "parallel T=" + std::to_string(threads) + " " + schedule_name(schedule) + " chunk=" + std::to_string(chunk);
          const SegmentCounter by_segment = [=](std::uint64_t n, std::size_t s) {
            return count_primes_parallel(n, s, threads, schedule, chunk);
          };

          test_segment_boundaries(by_segment, pi, config);
          for (std::size_t s : kParallelSegmentSizes) {
            const Counter count = [&by_segment, s](std::uint64_t n) {
              return by_segment(n, s);
            };
            const std::string name = config + " S=" + std::to_string(s);
            test_known_values(count, 100000, name);
            test_every_small_n(count, pi, 1000, name);
          }
        }
      }
    }
  }

  void test_random_n(const Counter &count, int samples, const std::string &name) {
    std::mt19937_64 rng(123456789);
    std::uniform_int_distribution<std::uint64_t> pick(0, 10000000);
    for (int i = 0; i < samples; ++i) {
      const std::uint64_t n = pick(rng);
      expect_equal(count_primes_basic(n), count(n), "g6 " + name + " n=" + std::to_string(n));
    }
  }

  void test_heavy(const Counter &count, bool include_1e10, const std::string &name) {
    expect_equal(50847534, count(1000000000), "heavy " + name + " n=1e9");
    if (include_1e10) {
      expect_equal(455052511, count(10000000000ULL), "heavy " + name + " n=1e10");
    }
  }

  void run_basic(const std::vector<std::uint64_t> &pi, bool heavy) {
    test_known_values(count_primes_basic, kLargestKnown, "basic");
    test_every_small_n(count_primes_basic, pi, 20000, "basic");
    if (heavy) {
      test_heavy(count_primes_basic, false, "basic");
    }
  }

  void run_segmented(const std::vector<std::uint64_t> &pi, bool heavy) {
    for (std::size_t s : kSegmentSizes) {
      const Counter count = [=](std::uint64_t n) {
        return count_primes_segmented(n, s);
      };
      const std::string name = "segmented S=" + std::to_string(s);
      test_known_values(count, s >= 4096 ? kLargestKnown : kSmallSegmentLimit, name);
      test_every_small_n(count, pi, 20000, name);
    }
    test_segment_boundaries(count_primes_segmented, pi, "segmented");

    const Counter tiny = [](std::uint64_t n) {
       return count_primes_segmented(n, 64);
    };
    const Counter typical = [](std::uint64_t n) {
       return count_primes_segmented(n, 32768);
    };
    test_prime_squares(tiny, "segmented S=64");
    test_prime_squares(typical, "segmented S=32768");
    test_random_n(typical, 200, "segmented S=32768");
    if (heavy) {
      test_heavy(typical, true, "segmented S=32768");
    }
  }

  void run_parallel(const std::vector<std::uint64_t> &pi, bool heavy) {
    test_parallel_configurations(pi);

    const Counter typical = [](std::uint64_t n) {
      return count_primes_parallel(n, 32768, 12, Schedule::Dynamic, 1);
    };
    const std::string name = "parallel T=12 dynamic chunk=1 S=32768";
    test_known_values(typical, kLargestKnown, name);
    test_prime_squares(typical, name);
    test_random_n(typical, 50, name);
    if (heavy) {
      test_heavy(typical, true, name);
    }
  } 
} // namespace

int main(int argc, char **argv) {
  const std::string target = argc > 1 ? argv[1] : "basic";
  const bool heavy = argc > 2 && std::string(argv[2]) == "--heavy";

  const std::vector<std::uint64_t> pi = pi_table(kOracleLimit);
  test_oracle(pi);

  if (target == "basic") {
    run_basic(pi, heavy);
  }
  else if (target == "segmented") {
    run_segmented(pi, heavy);
  }
  else if (target == "parallel") {
    run_parallel(pi, heavy);
  }
  else {
    std::cerr << "unknown target: " << target << '\n';
    return 2;
  }

  std::cout << target << (heavy ? " --heavy" : "") << ": " << (checks - failures) << "/" << checks << " checks passed\n";
  return failures == 0 ? 0 : 1;
}