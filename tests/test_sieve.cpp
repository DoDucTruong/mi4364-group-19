#include "sieve.h"

#include <cstdint>
#include <functional>
#include <iostream>
#include <string>

namespace {

using Counter = std::function<std::uint64_t(std::uint64_t)>;

int failures = 0;
int checks = 0;

void expect_equal(std::uint64_t expected, std::uint64_t actual, const std::string& where) {
  ++checks;
  if (expected == actual) return;
  ++failures;
  std::cerr << "FAIL " << where << ": expected " << expected << ", got " << actual << '\n';
}

struct Known {
  std::uint64_t n;
  std::uint64_t pi;
};

const Known kKnown[] = {
    {0, 0},       {1, 0},        {2, 1},          {3, 2},           {4, 2},
    {9, 4},       {10, 4},       {25, 9},         {30, 10},         {49, 15},
    {100, 25},    {121, 30},     {1000, 168},     {10000, 1229},    {100000, 9592},
    {1000000, 78498}, {10000000, 664579}, {100000000, 5761455},
};

void test_known_values(const Counter& count, const std::string& name) {
  for (const Known& k : kKnown)
    expect_equal(k.pi, count(k.n), name + " n=" + std::to_string(k.n));
}

void test_parallel_configurations() {
  struct ScheduleCase {
    Schedule schedule;
    const char* name;
  };

  const ScheduleCase schedules[] = {
      {Schedule::StaticBlock, "static block"},
      {Schedule::StaticCyclic, "static cyclic"},
      {Schedule::Dynamic, "dynamic"},
  };
  const int thread_counts[] = {1, 2, 4};
  const int chunks[] = {0, 1, 3};
  const Known known[] = {{2, 1}, {49, 15}, {10000, 1229}, {1000000, 78498}};

  for (const ScheduleCase& mode : schedules) {
    for (int threads : thread_counts) {
      for (int chunk : chunks) {
        const std::string name = "parallel " + std::string(mode.name) +
                                 " T=" + std::to_string(threads) +
                                 " chunk=" + std::to_string(chunk);
        for (const Known& value : known) {
          expect_equal(value.pi,
                       count_primes_parallel(value.n, 4096, threads,
                                             mode.schedule, chunk),
                       name + " n=" + std::to_string(value.n));
        }
      }
    }
  }
}

}  // namespace

int main(int argc, char** argv) {
  std::string target = argc > 1 ? argv[1] : "basic";

  if (target == "basic") {
    test_known_values(count_primes_basic, "basic");
  } else if (target == "segmented") {
    test_known_values([](std::uint64_t n) { return count_primes_segmented(n, 4096); }, "segmented S=4096");
  } else if (target == "parallel") {
    test_known_values(
        [](std::uint64_t n) { return count_primes_parallel(n, 4096, 4, Schedule::Dynamic, 1); },
        "parallel T=4 dynamic");
    test_parallel_configurations();
  } else {
    std::cerr << "unknown target: " << target << '\n';
    return 2;
  }

  std::cout << target << ": " << (checks - failures) << "/" << checks << " checks passed\n";
  return failures == 0 ? 0 : 1;
}