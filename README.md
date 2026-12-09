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
| `bench/` | khung đo thời gian, chạy benchmark | Người 1, Người 3 |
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

# Phần sàng số nguyên tố

Bài toán sàng khai báo ba hàm trong `include/sieve.h`, gồm `count_primes_basic` là bản Eratosthenes cơ bản của Người 2 làm mốc đối chiếu, Người 3 cài đặt bản phân đoạn tuần tự `count_primes_segmented` tái sử dụng vùng nhớ `segment_bytes` và bản song song `count_primes_parallel` dùng OpenMP với vùng nhớ riêng cho từng luồng qua ba kiểu lập lịch `StaticBlock`, `StaticCyclic`, `Dynamic`.

Bộ kiểm thử của phần sàng được chạy qua CTest, hoặc khi gọi trực tiếp `test_sieve` có thể thêm `--heavy` để kiểm tra thêm ở hai mốc `10^9` và `10^10`:

```powershell
ctest --test-dir build -C Release --output-on-failure -R sieve
```

## Chạy benchmark sàng số nguyên tố

Target `bench_sieve` dùng chung khung đo trên để so sánh ba hàm sàng và kiểm tra kết quả đếm tại mỗi `N` trước khi ghi CSV, trong đó bản cơ bản mặc định chỉ chạy tới `10^8` qua `--basic-max-n` để tránh tốn nhiều RAM còn các mốc lớn hơn lấy lần chạy phân đoạn đầu tiên làm chuẩn đối chiếu.

Ví dụ khảo sát `N` từ `10^8` đến `10^10` với các kích thước đoạn quanh mức bộ nhớ đệm:

```powershell
.\build\Release\bench_sieve.exe --sizes 100000000,1000000000,10000000000 --basic-max-n 100000000 --segment-bytes 32768,262144,2097152,8388608 --threads 1,2,4,8 --schedules static_block,static_cyclic,dynamic --chunks 1,4,16 --output results\sieve.csv
```

Hoặc có thể gộp cả bước biên dịch, chạy khảo sát mặc định từ `10^8` đến `10^10`, ghi cấu hình máy vào `results\environment_sieve.json` và xuất biểu đồ sang `results\plots\sieve` bằng một lệnh (hỗ trợ thêm `-SkipBuild`, `-SkipEnvironment`, và `-SkipSegmented` / `--skip-segmented` khi đo mở rộng riêng `10^11` cho bản song song):

```powershell
.\scripts\run_sieve_benchmark.ps1
```

Khi ghi CSV, các lịch tĩnh đặt `chunk=0` do `--chunks` chỉ dùng cho `dynamic`, còn speedup và efficiency của bản song song được tính theo bản phân đoạn tuần tự ở cùng `segment_bytes`, với `setup_seconds = 0` vì phần tạo số nguyên tố cơ sở và vùng nhớ đoạn nằm ngay trong hàm sàng.

## Ghi thông tin môi trường và vẽ biểu đồ

Sau khi chạy benchmark, sử dụng script để lưu thông tin môi trường và tạo biểu đồ từ dữ liệu CSV.

```powershell
.\scripts\capture_environment.ps1 -BuildDirectory build -BuildConfig Release -BenchmarkExecutable .\build\Release\bench_dot_product.exe

python -m pip install -r scripts\requirements.txt

python .\scripts\plot_dot_product.py --input results\dot_product.csv --output-dir results\plots\dot_product

python .\scripts\plot_sieve.py --input results\sieve.csv --output-dir results\plots\sieve
```

Hai script `plot_dot_product.py` và `plot_sieve.py` dùng chung định dạng CSV cho phần biểu đồ tổng quan; riêng `plot_sieve.py` tách thêm biểu đồ cột đối chiếu ba bản `Basic`, `Segmented`, `Parallel` ở cấu hình tốt nhất, biểu đồ cột nhóm theo `segment_bytes` ở từng mức luồng và bộ biểu đồ đường so sánh các kiểu lập lịch, `chunk` theo từng kích thước đoạn.

Các biểu đồ tổng quan gồm:

1. **Execution Time:** Thời gian thực thi theo số luồng.
2. **Speedup:** Mức tăng tốc khi chạy song song. Trục Y tự co theo số đo của từng kích thước dữ liệu; đường Ideal nét đứt chỉ hiển thị trong phạm vi trục để không kéo biểu đồ lên theo số luồng tối đa.
3. **Efficiency:** Hiệu suất sử dụng các luồng theo số luồng.

Script ghi nhận môi trường thực nghiệm gồm CPU, cache, số lõi, RAM, hệ điều hành, compiler, cờ tối ưu, phiên bản thư viện chuẩn C++ và thông tin OpenMP. Phiên bản runtime OpenMP cũng được tự động dò khi có thể.

Khi thực hiện benchmark để đưa vào báo cáo, cần sử dụng cùng một máy, compiler và cờ tối ưu cho các lần đo để đảm bảo kết quả có thể so sánh được. Các số liệu chỉ nên đưa vào báo cáo sau khi đã kiểm tra và xác nhận lại kết quả thực nghiệm.
