# MTBE — Multi-group Threshold Broadcast Encryption (lược đồ Le et al.)

Cài đặt lược đồ MTBE của Le et al. (pairing, RELIC BLS12-381), tách ra từ repo
https://github.com/VietCuongTrinh/BE, đã sửa để biên dịch và chạy được, kèm benchmark Bảng 4.

- Mã nguồn + `CMakeLists.txt` trong `src/`; bản `.exe` Windows x64 tĩnh trong `bin/`.
- File chạy trên Windows: `chay_MTBE.bat`.
- `bench_mtbe` đo thời gian Mã hóa / Giải mã từng phần / Khôi phục theo số người dùng và ngưỡng.

## Chạy trên Windows
Nhấp đúp `chay_MTBE.bat` (menu), hoặc:
```
bin\bench_mtbe.exe <so_lan> <file.csv> [N t G] ...
```

## Build lại từ mã nguồn (Linux/MSYS2)
Cần [RELIC](https://github.com/relic-toolkit/relic) build với `FP_PRIME=381, ALLOC=DYNAMIC`:
```
git clone --depth 1 https://github.com/relic-toolkit/relic.git
cmake -S relic -B relic/build -DALLOC=DYNAMIC -DFP_PRIME=381 -DARITH=easy \
      -DCHECK=off -DTESTS=0 -DBENCH=0 -DWSIZE=64 -DSHLIB=OFF \
      -DCMAKE_INSTALL_PREFIX=$HOME/relic-inst
cmake --build relic/build && cmake --install relic/build
cmake -S src -B build -DRELIC_ROOT=$HOME/relic-inst && cmake --build build
./src/bin/bench_mtbe 30 ket_qua.csv
```

## Lưu ý
Bản cài đặt MTBE trong repo gốc là bản rút gọn: giải mã khôi phục **không** trùng khóa phiên
(cột DUNG = 0). Số phép pairing vẫn tương ứng nên vẫn đo được chi phí, nhưng cần ghi chú khi dùng số liệu.
