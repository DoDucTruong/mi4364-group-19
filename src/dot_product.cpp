#include "dot_product.h"

#include <cstddef>
#include <limits>
#include <stdexcept>

namespace {

// Đảm bảo hai vector cùng độ dài và kích thước vừa kiểu chỉ số của vòng lặp.
void validate_vectors(const std::vector<double>& a,
                      const std::vector<double>& b) {
    if (a.size() != b.size()) {
        throw std::invalid_argument("dot product requires vectors of equal length");
    }
    if (a.size() > static_cast<std::size_t>(
                       std::numeric_limits<std::ptrdiff_t>::max())) {
        throw std::length_error("vector is too large for the OpenMP loop index");
    }
}

}  // namespace

// Tính a[0]*b[0] + ... + a[n-1]*b[n-1] bằng một luồng.
double dot_product_sequential(const std::vector<double>& a,
                              const std::vector<double>& b) {
    validate_vectors(a, b);

    double sum = 0.0;
    for (std::size_t i = 0; i < a.size(); ++i) {
        sum += a[i] * b[i];
    }
    return sum;
}

// Chia vòng lặp cho các luồng; reduction gộp tổng cục bộ mà không tạo race.
double dot_product_parallel(const std::vector<double>& a,
                            const std::vector<double>& b,
                            int threads) {
    validate_vectors(a, b);
    if (threads <= 0) {
        throw std::invalid_argument("thread count must be positive");
    }

    double sum = 0.0;
    const auto size = static_cast<std::ptrdiff_t>(a.size());
#pragma omp parallel for reduction(+ : sum) num_threads(threads) schedule(static)
    for (std::ptrdiff_t i = 0; i < size; ++i) {
        sum += a[static_cast<std::size_t>(i)] *
               b[static_cast<std::size_t>(i)];
    }
    return sum;
}
