#include "sieve.h"

#include <vector>

std::uint64_t count_primes_basic(std::uint64_t n) {
    if (n<2) return 0;

    std::vector<unsigned char> is_prime(n+1, 1);
    is_prime[0] = is_prime[1] = 0;

    for (std::uint64_t prime = 2; prime*prime <= n; prime += 1) {
        if (is_prime[prime] == 1) {
            for (std::uint64_t multiple = prime*prime; multiple <= n; multiple += prime) {
                is_prime[multiple] = 0;
            }
        }
    }

    std::uint64_t count = 0;
    for (std::uint64_t i = 2; i <= n; i += 1) {
        if (is_prime[i] == 1) {
            count += 1;
        }
    }
    return count;
}