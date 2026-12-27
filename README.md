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

Phần sàng khai báo 3 hàm trong `include/sieve.h`:

- `count_primes_basic` (Người 2): sàng Eratosthenes cơ bản, dùng làm mốc đối chiếu.
- `count_primes_segmented` (Người 3): sàng phân đoạn tuần tự, cấp phát và dùng lại một mảng kích thước `segment_bytes`.
- `count_primes_parallel` (Người 3): sàng phân đoạn song song bằng OpenMP, mỗi luồng giữ một mảng riêng, hỗ trợ 3 kiểu lập lịch `StaticBlock`, `StaticCyclic`, `Dynamic`.

Chạy kiểm thử phần sàng bằng CTest. Khi gọi trực tiếp, truyền tên biến thể trước `--heavy`, ví dụ `test_sieve segmented --heavy` để kiểm tra thêm `10^9` và `10^10`:

```powershell
ctest --test-dir build -C Release --output-on-failure -R sieve
```

## Chạy benchmark sàng số nguyên tố

`bench_sieve` dùng chung khung đo trên để chạy benchmark và đối chiếu kết quả đếm tại mỗi `N` trước khi ghi CSV. Mặc định bản cơ bản chỉ chạy tới `10^8` (`--basic-max-n`) để tránh tốn RAM; từ mốc lớn hơn, kết quả của lần chạy phân đoạn đầu tiên được dùng làm mốc đối chiếu.

Ví dụ chạy khảo sát từ `10^8` đến `10^10` với 4 mức `segment_bytes`:

```powershell
.\build\Release\bench_sieve.exe --sizes 100000000,1000000000,10000000000 --basic-max-n 100000000 --segment-bytes 32768,262144,2097152,8388608 --threads 1,2,4,8 --schedules static_block,static_cyclic,dynamic --chunks 1,4,16 --output results\sieve.csv
```

Có thể chạy trọn bộ (build, đo mặc định `10^8`–`10^10`, ghi môi trường vào `results\environment_sieve.json` và vẽ biểu đồ sang `results\plots\sieve`) bằng một lệnh:

```powershell
.\scripts\run_sieve_benchmark.ps1
```

Script hỗ trợ thêm `-SkipBuild`, `-SkipEnvironment` và `-SkipSegmented` (chỉ đo bản song song khi cần thử cỡ rất lớn như `10^11`).

Để đo chi tiết hơn theo nhiều kích thước đoạn `segment_bytes` quanh dung lượng cache L1/L2/L3 (bộ số liệu bổ sung trên i5-12400F):

```powershell
.\build\Release\bench_sieve.exe --sizes 100000000 --basic-max-n 0 --segment-bytes 4096,8192,16384,24576,32768,49152,65536,131072,262144,524288,655360,1048576,1310720,1572864,2097152,4194304,8388608 --threads 1,6,12 --schedules dynamic --chunks 4 --output results\sieve_sweep_cache_1e8.csv

.\build\Release\bench_sieve.exe --sizes 1000000000 --basic-max-n 0 --segment-bytes 8192,16384,24576,32768,49152,65536,131072,262144,524288,655360,1048576,1310720,1572864,2097152,4194304,8388608 --threads 1,6,12 --schedules dynamic --chunks 16 --output results\sieve_sweep_cache_1e9.csv
```

Quy ước ghi CSV cho phần sàng:

- Các lịch tĩnh ghi `chunk=0` vì `--chunks` chỉ áp dụng cho `dynamic`.
- Speedup và efficiency của bản song song được tính theo bản phân đoạn tuần tự ở cùng `segment_bytes`.
- `setup_seconds = 0` do việc sinh số nguyên tố cơ sở và cấp phát mảng đoạn nằm ngay trong hàm sàng.

## Ghi thông tin môi trường và vẽ biểu đồ

Sau khi chạy benchmark, sử dụng script để lưu thông tin môi trường và tạo biểu đồ từ dữ liệu CSV.

```powershell
.\scripts\capture_environment.ps1 -BuildDirectory build -BuildConfig Release -BenchmarkExecutable .\build\Release\bench_dot_product.exe

python -m pip install -r scripts\requirements.txt

python .\scripts\plot_dot_product.py --input results\dot_product.csv --output-dir results\plots\dot_product

python .\scripts\plot_sieve.py --input results\sieve.csv --output-dir results\plots\sieve

python .\scripts\plot_sieve_cache_sweep.py --input results\sieve_sweep_cache_1e8.csv --output results\plots\sieve\sieve_n100000000_cache_ucurve_i5.png

python .\scripts\plot_sieve_cache_sweep.py --input results\sieve_sweep_cache_1e9.csv --output results\plots\sieve\sieve_n1000000000_cache_ucurve_i5.png
```

`plot_dot_product.py` và `plot_sieve.py` dùng chung định dạng CSV cho bộ biểu đồ tổng quan. Riêng `plot_sieve.py` vẽ thêm biểu đồ cột so sánh 3 phiên bản `Basic`/`Segmented`/`Parallel`, biểu đồ cột nhóm theo `segment_bytes` và biểu đồ đường so sánh các kiểu lập lịch; còn `plot_sieve_cache_sweep.py` vẽ thời gian và speedup theo nhiều mức `segment_bytes` kèm các mốc dung lượng cache tham khảo.

Các biểu đồ tổng quan gồm:

1. **Execution Time:** Thời gian thực thi theo số luồng.
2. **Speedup:** Mức tăng tốc khi chạy song song. Trục Y tự co theo số đo của từng kích thước dữ liệu; đường Ideal nét đứt chỉ hiển thị trong phạm vi trục để không kéo biểu đồ lên theo số luồng tối đa.
3. **Efficiency:** Hiệu suất sử dụng các luồng theo số luồng.

Script ghi nhận môi trường thực nghiệm gồm CPU, cache, số lõi, RAM, hệ điều hành, compiler, cờ tối ưu, phiên bản thư viện chuẩn C++ và thông tin OpenMP. Phiên bản runtime OpenMP cũng được tự động dò khi có thể.

Khi thực hiện benchmark để đưa vào báo cáo, cần sử dụng cùng một máy, compiler và cờ tối ưu cho các lần đo để đảm bảo kết quả có thể so sánh được. Các số liệu chỉ nên đưa vào báo cáo sau khi đã kiểm tra và xác nhận lại kết quả thực nghiệm.
