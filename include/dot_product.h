#pragma once

#include <vector>

double dot_product_sequential(const std::vector<double>& a,
                              const std::vector<double>& b);

double dot_product_parallel(const std::vector<double>& a,
                            const std::vector<double>& b,
                            int threads);
