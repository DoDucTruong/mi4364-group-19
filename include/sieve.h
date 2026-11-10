#pragma once

#include <cstddef>
#include <cstdint>

enum class Schedule { StaticBlock, StaticCyclic, Dynamic };

std::uint64_t count_primes_basic(std::uint64_t n);

std::uint64_t count_primes_segmented(std::uint64_t n, std::size_t segment_bytes);

std::uint64_t count_primes_parallel(std::uint64_t n, std::size_t segment_bytes, int threads, Schedule schedule, int chunk);