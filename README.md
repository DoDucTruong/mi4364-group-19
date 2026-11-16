# mi4364-group-19

# Sàng số nguyên tố phân đoạn song song

Bài tập nhóm MI4364 Tính toán song song, học kỳ 2026-1, chủ đề 3. Giảng viên: TS. Vũ Thành Nam.

Thành viên: Đinh Việt Hoàng (Người 1), Đỗ Đức Trường (Người 2), Đỗ Duy Hoàng (Người 3).

# Cấu trúc dự án

| Thư mục | Thông tin | Người thực hiện |
|---|---|---|
| `include/` | file header dùng chung (`sieve.h`) | Người 2 |
| `src/` | code các thuật toán | Người 2 (baseline), Người 3 (phân đoạn, song song), Người 1 (tích vô hướng) |
| `tests/` | bộ kiểm thử | Người 2 |
| `bench/` | khung đo thời gian | Người 1 |
| `scripts/` | script chạy thí nghiệm, vẽ biểu đồ | Người 1, Người 3 |
| `results/` | kết quả đo dạng CSV | Người 1, Người 3 |
| `report/` | báo cáo, slide | cả nhóm, Người 2 gộp |

# Phần tích vô hướng hai vectơ

Người 1 phụ trách cài đặt hai hàm `dot_product_sequential` và `dot_product_parallel` trong `include/dot_product.h` và `src/dot_product.cpp`.

- `dot_product_sequential`: Tính tích vô hướng của hai vectơ bằng cách duyệt tuần tự.
- `dot_product_parallel`: Sử dụng OpenMP để tính song song, dùng `reduction` để cộng kết quả và `schedule(static)` để phân chia công việc giữa các luồng.

Cả hai hàm đều kiểm tra độ dài của hai vectơ. Riêng phiên bản song song yêu cầu số luồng truyền vào phải lớn hơn 0.

## Build và kiểm thử

Dự án sử dụng CMake 3.20 trở lên, C++17 và compiler có hỗ trợ OpenMP.

Các lệnh build và chạy test:

```powershell
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure -R dot_product
```

Lệnh cuối dùng để chạy các test liên quan đến dot product và kiểm tra kết quả của hai phiên bản tuần tự, song song.

## Chạy benchmark tích vô hướng

Để so sánh hiệu năng, benchmark được chạy với ít nhất ba kích thước dữ liệu khác nhau.

Ví dụ lệnh chạy:

```powershell
.\build\bench_dot_product.exe --sizes 100000,1000000,100000000 --threads 1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16 --output results\dot_product_sizes_1e5_1e6_1e8_threads_1-16.csv
```

Máy dùng cho lượt đo này có 8 lõi vật lý và 16 luồng logic; vì vậy benchmark thử từng mức từ 1 đến 16 luồng. Với máy khác, hãy điều chỉnh danh sách luồng theo số luồng logic khả dụng. Bộ kích thước được chọn là `10^5`, `10^6` và `10^8`: lần lượt minh họa overhead ở dữ liệu nhỏ, mức tăng tốc tốt ở cỡ trung bình và xu hướng bão hòa ở cỡ lớn.

Kết quả bộ ba được lưu tại `results\dot_product_sizes_1e5_1e6_1e8_threads_1-16.csv`; biểu đồ ở `results\plots\dot_product_sizes_1e5_1e6_1e8_threads_1-16\` và thông tin môi trường ở `results\environment.json`.

Nếu sử dụng generator multi-config như Visual Studio, file executable thường nằm trong `build\Release`. Với generator thông thường, file có thể nằm trực tiếp trong thư mục `build`.

Mặc định, mỗi cấu hình sẽ có một lần warm-up và năm mẫu đo. Chương trình tự điều chỉnh số lần lặp để mỗi mẫu có thời gian chạy tối thiểu 100 ms. Có thể thay đổi số mẫu bằng `--trials` (tối thiểu 5) hoặc điều chỉnh thời gian đo bằng `--target-ms`.

Kết quả được lưu vào CSV, bao gồm thời gian của từng mẫu, số lần lặp, median, min–max, speedup, efficiency và băng thông đọc ước tính dựa trên lượng dữ liệu `16 * n` byte.

Thời gian khởi tạo cũng được ghi riêng để không bị tính chung vào thời gian thực thi thuật toán.

## Khung benchmark dùng chung

Ngoài phần benchmark dot product, nhóm xây dựng thêm framework tại `include/benchmark.h` và `src/benchmark.cpp` để các bài toán khác có thể sử dụng chung. Phần này được thiết kế độc lập với thuật toán, nên Người 3 có thể dùng cho bài toán sàng số nguyên tố mà không cần viết lại các hàm đo thời gian và thống kê.

Hàm chính được sử dụng là:

```cpp
benchmark::run(callable, config)
```

Hàm này thực hiện một lần warm-up, sau đó tự điều chỉnh số lần chạy để mỗi mẫu đo đạt tối thiểu 100 ms và thu thập ít nhất năm mẫu.

Framework sử dụng `std::chrono::steady_clock` để đo thời gian. Trước khi chạy benchmark, chương trình kiểm tra tính monotonic của đồng hồ và độ phân giải quan sát được phải nhỏ hơn 1 ms. Cách này giúp việc đo thời gian không phụ thuộc vào độ phân giải của `omp_get_wtime()` trên MinGW.

Có thể kiểm tra thông tin đồng hồ bằng lệnh:

```powershell
.\build\Release\bench_dot_product.exe --metadata
```

CSV được thiết kế theo cùng một định dạng cho cả hai bài toán, gồm các thông tin:

- `problem`, `algorithm`: Tên bài toán và thuật toán.
- `configuration`: Các tham số riêng của từng cấu hình.
- `size`, `threads`: Kích thước dữ liệu và số luồng.
- Số lần lặp và thời gian của từng mẫu đo.
- Median, min–max, speedup và efficiency.
- Thời gian khởi tạo.

Trường `configuration` dùng để lưu các tham số như `segment_bytes`, `schedule`, `chunk`. Các giá trị được xử lý theo chuẩn CSV, kể cả khi có ký tự đặc biệt cần quote.

**Cách sử dụng cho bài toán Sieve**

Đối với bài toán sàng, Người 3 chỉ cần sử dụng chung framework và cung cấp thông tin tương ứng với thuật toán đang chạy:

- Đặt `problem = "sieve"`.
- Đặt tên thuật toán ổn định, ví dụ `trial_division` hoặc `segmented_sieve`.
- Nếu thay đổi kiểu lập lịch hoặc chunk thì sử dụng định danh cấu hình khác nhau.
- Ghi các tham số như segment size, schedule và chunk vào trường `configuration`.

Mỗi tổ hợp thuật toán và cấu hình sẽ có một hàng kết quả tổng hợp cho mỗi số luồng. Kết quả chạy một luồng được dùng làm baseline để tính speedup và efficiency cho các lần chạy song song.

Hai chỉ số này được tính thông qua hàm dùng chung:

```cpp
benchmark::compare(median_baseline, median_parallel, threads)
```

Ví dụ tích hợp benchmark cho Segmented Sieve:

```cpp
#include "benchmark.h"
#include "sieve.h"
#include <string>

const benchmark::Config config{5, 0.1};
const std::string variant =
    "segment_bytes=32768;schedule=dynamic;chunk=1";

const auto serial = benchmark::run(
    [&] {
        return static_cast<double>(
            count_primes_segmented(n, segment_bytes));
    },
    config);

benchmark::write_csv_row(
    csv, {"sieve", "segmented_sieve", variant, n, 1, serial,
          1.0, 1.0, setup_seconds, 0});

for (int threads : {2, 4, 8}) {
    const auto parallel = benchmark::run(
        [&] {
            return static_cast<double>(count_primes_parallel(
                n, segment_bytes, threads, Schedule::Dynamic, 1));
        },
        config);

    const auto metrics = benchmark::compare(
        serial.median_seconds(), parallel.median_seconds(), threads);

    benchmark::write_csv_row(
        csv, {"sieve", "segmented_sieve", variant, n, threads, parallel,
              metrics.speedup, metrics.efficiency, setup_seconds, 0});
}
```

Đây là ví dụ cách gọi API để tích hợp vào bài toán Sieve, không phải kết quả benchmark thực tế.

Trong CMake, target benchmark của Sieve cần liên kết với cả thư viện `sieve` và `benchmark_support`:

```cmake
target_link_libraries(bench_sieve PRIVATE sieve benchmark_support)
```

Khi thử nghiệm nhiều kiểu schedule hoặc chunk, cần chạy baseline tương ứng cho từng cấu hình để việc so sánh được thống nhất.

## Ghi thông tin môi trường và vẽ biểu đồ

Sau khi chạy benchmark, sử dụng script để lưu thông tin môi trường và tạo biểu đồ từ dữ liệu CSV.

```powershell
.\scripts\capture_environment.ps1 -BuildDirectory build -BuildConfig Release -BenchmarkExecutable .\build\Release\bench_dot_product.exe

python -m pip install -r scripts\requirements.txt

python .\scripts\plot_dot_product.py --input results\dot_product.csv --output-dir results\plots\dot_product

python .\scripts\plot_sieve.py --input results\sieve.csv --output-dir results\plots\sieve
```

Hai script `plot_dot_product.py` và `plot_sieve.py` được tách riêng để xử lý dữ liệu của từng bài toán, nhưng sử dụng chung định dạng CSV và cách trình bày biểu đồ.

Mỗi bài toán có ba biểu đồ:

1. **Execution Time:** Thời gian thực thi theo số luồng.
2. **Speedup:** Mức tăng tốc khi chạy song song. Trục Y tự co theo số đo của từng kích thước dữ liệu; đường Ideal nét đứt chỉ hiển thị trong phạm vi trục để không kéo biểu đồ lên theo số luồng tối đa.
3. **Efficiency:** Hiệu suất sử dụng các luồng theo số luồng.

Script ghi nhận môi trường thực nghiệm gồm CPU, cache, số lõi, RAM, hệ điều hành, compiler, cờ tối ưu, phiên bản thư viện chuẩn C++ và thông tin OpenMP. Phiên bản runtime OpenMP cũng được tự động dò khi có thể.

Khi thực hiện benchmark để đưa vào báo cáo, cần sử dụng cùng một máy, compiler và cờ tối ưu cho các lần đo để đảm bảo kết quả có thể so sánh được. Các số liệu chỉ nên đưa vào báo cáo sau khi đã kiểm tra và xác nhận lại kết quả thực nghiệm.