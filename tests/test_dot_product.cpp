#include "dot_product.h"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

int failures = 0;

void expect_close(double expected, double actual, const std::string& name) {
    const double tolerance = 1.0e-12 * std::max(1.0, std::abs(expected));
    if (std::abs(expected - actual) <= tolerance) {
        return;
    }
    ++failures;
    std::cerr << "FAIL " << name << ": expected " << expected << ", got "
              << actual << '\n';
}

template <typename Exception, typename Function>
void expect_throws(Function function, const std::string& name) {
    try {
        function();
        ++failures;
        std::cerr << "FAIL " << name << ": expected an exception\n";
    } catch (const Exception&) {
    } catch (const std::exception&) {
        ++failures;
        std::cerr << "FAIL " << name << ": threw the wrong exception\n";
    }
}

}  // namespace

int main() {
    const std::vector<double> empty;
    expect_close(0.0, dot_product_sequential(empty, empty), "empty sequential");
    expect_close(0.0, dot_product_parallel(empty, empty, 2), "empty parallel");

    const std::vector<double> a{1.0, -2.0, 3.5, 4.0};
    const std::vector<double> b{2.0, 3.0, -2.0, 0.5};
    expect_close(-9.0, dot_product_sequential(a, b), "known sequential");
    expect_close(-9.0, dot_product_parallel(a, b, 2), "known parallel");

    std::vector<double> large_a(100003);
    std::vector<double> large_b(100003);
    for (std::size_t i = 0; i < large_a.size(); ++i) {
        large_a[i] = static_cast<double>(i % 19) / 7.0;
        large_b[i] = static_cast<double>(i % 23) / 11.0;
    }
    const double expected = dot_product_sequential(large_a, large_b);
    expect_close(expected, dot_product_parallel(large_a, large_b, 4),
                 "parallel reduction");

    expect_throws<std::invalid_argument>(
        [&] { dot_product_sequential({1.0}, {}); }, "unequal vector lengths");
    expect_throws<std::invalid_argument>(
        [&] { dot_product_parallel(a, b, 0); }, "zero thread count");

    if (failures != 0) {
        return 1;
    }
    std::cout << "dot_product: all checks passed\n";
    return 0;
}
