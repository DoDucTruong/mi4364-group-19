#include "sieve.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace {

using std::uint64_t;

std::vector<uint64_t> base_primes(uint64_t l) {
    if (l < 2) {
        return {};
    }

    std::vector<char> is_prime(l - 1, 1);
    std::vector<uint64_t> primes;

    for (uint64_t p = 2; p <= l; ++p) {
        if (!is_prime[p - 2]) {
            continue;
        }

        primes.push_back(p);
        for (uint64_t multiple = p * p; multiple <= l; multiple += p) {
            is_prime[multiple - 2] = 0;
        }
    }

    return primes;
}

void multiples(std::vector<char>& is_prime,
                    uint64_t L, uint64_t R, uint64_t p) {
    const uint64_t r = L % p;
    const uint64_t offset = r == 0 ? 0 : p - r;

    if (offset > R - L) {
        return;
    }

    uint64_t multiple = std::max(L + offset, p * p);
    while (multiple <= R) {
        is_prime[multiple - L] = 0;

        if (R - multiple < p) {
            break;
        }
        multiple += p;
    }
}

uint64_t count_primes_segment(uint64_t L, uint64_t R,
                              const std::vector<uint64_t>& primes,
                              std::vector<char>& is_prime) {
    const std::size_t len = static_cast<std::size_t>(R - L + 1);
    std::fill_n(is_prime.begin(), len, 1);
    for (uint64_t p : primes) {
        if (p * p > R) {
            break;
        }
        multiples(is_prime, L, R, p);
    }
    return static_cast<std::uint64_t>(
        std::count(is_prime.begin(), is_prime.begin() + len, 1));
}

}

std::uint64_t count_primes_segmented(std::uint64_t n,
                                     std::size_t segment_bytes) {
    if (n < 2) {
        return 0;
    }

    const std::uint64_t segment_size = segment_bytes == 0 ? 1 : segment_bytes;
    std::uint64_t sq = static_cast<std::uint64_t>(std::sqrt(static_cast<double>(n)));
    while ((sq + 1) <= n / (sq + 1)) ++sq;
    while (sq > 0 && sq > n / sq) --sq;
    const std::vector<std::uint64_t> primes = base_primes(sq);
    std::uint64_t count = 0;
    std::vector<char> is_prime(std::min<std::uint64_t>(segment_size, n - 1));
    for (std::uint64_t L = 2; ; ) {
        const std::uint64_t R = L + std::min(segment_size - 1, n - L);
        count += count_primes_segment(L, R, primes, is_prime);

        if (R == n) {
            break;
        }
        L = R + 1;
    }

    return count;
}
