# Chạy sbpipe trong QEMU ARM64

## Chuyển mã nguồn từ WSL sang máy ảo QEMU

Có thể bỏ qua bước này nếu mã nguồn đã có trong máy ảo. Các lệnh dưới đây dùng tài khoản `student`, cổng SSH `2226` và khóa `~/.ssh/ldd_arm64`. Nếu cấu hình SSH khác, thay các giá trị tương ứng.

Sau khi QEMU khởi động, mở terminal WSL tại thư mục gốc của dự án. Ba lệnh sau lần lượt tạo thư mục đích, chuyển mã nguồn và đăng nhập vào máy ảo.

```bash
ssh -i ~/.ssh/ldd_arm64 -p 2226 student@127.0.0.1 'mkdir -p ~/sbpipe-v04'
scp -i ~/.ssh/ldd_arm64 -P 2226 -r driver tests scripts experiments docs README.md student@127.0.0.1:~/sbpipe-v04/
ssh -i ~/.ssh/ldd_arm64 -p 2226 student@127.0.0.1
```

## Kiểm tra môi trường trong máy ảo

```bash
cd ~/sbpipe-v04
uname -m
uname -r
hostname
nproc
ls -l /lib/modules/$(uname -r)/build/Makefile
```

Để tránh nạp nhầm module trên máy chủ, `run_tests.sh` kiểm tra kiến trúc `aarch64` và tên máy `ldd-arm64`. Script cũng yêu cầu ít nhất 2 CPU ảo. Nếu máy ảo ARM64 có tên khác, hãy xác nhận phiên SSH đang kết nối đúng máy ảo rồi cập nhật tên máy trong script tương ứng.

Nếu thiếu công cụ biên dịch hoặc kiểm thử, chạy các lệnh sau trong máy ảo Ubuntu.

```bash
sudo apt update
sudo apt install build-essential linux-headers-$(uname -r) kmod udev patch pahole
```

## Biên dịch và kiểm thử

Phần [README](../README.md) hướng dẫn cách đọc và ghi trực tiếp trên thiết bị. Để chạy tất cả các ca kiểm thử thông thường, cần gỡ `sbpipe` nếu module đang được nạp.

```bash
bash scripts/run_tests.sh normal
```

Sau khi chế độ `normal` kết thúc, chạy `bash scripts/run_tests.sh fault` để kiểm tra lỗi giữ mutex trong lúc chờ dữ liệu. Nếu chỉ cần kiểm tra các chức năng cơ bản, chạy `bash scripts/smoke.sh`.

## Xử lý lỗi khi biên dịch

Kiểm tra `build.log` theo đường dẫn ở dòng `Logs`. Ngoài lỗi biên dịch, `run_tests.sh` còn dừng khi nhật ký có dòng `warning:` hoặc `Skipping BTF`.

- **Cảnh báo về phiên bản GCC.** So sánh kết quả của `cat /proc/version` và `gcc --version`. Kernel thử nghiệm được biên dịch bằng GCC 13.3.0, gói Ubuntu `13.3.0-6ubuntu2~24.04.1`. Makefile ưu tiên `aarch64-linux-gnu-gcc-13` trong `~/toolchains/gcc13-24.04.1/root/usr/bin` nếu có. Nếu không tìm thấy, hệ thống dùng trình biên dịch mặc định. Có thể đặt biến `TOOLCHAIN` để chọn thư mục khác.
- **Bỏ qua bước tạo BTF.** Kiểm tra `pahole --version` và tệp `/lib/modules/$(uname -r)/build/vmlinux`. Trên máy ảo thử nghiệm, thư mục biên dịch thiếu tệp này nhưng kernel đang chạy có sẵn dữ liệu BTF tại `/sys/kernel/btf/vmlinux`.

Trong trường hợp trên, chạy đoạn lệnh sau trong máy ảo để sao chép dữ liệu BTF. Lệnh giữ nguyên tệp đích nếu tệp đã tồn tại.

```bash
dst="/lib/modules/$(uname -r)/build/vmlinux"
if [ -r /sys/kernel/btf/vmlinux ] && [ ! -e "$dst" ]; then
    sudo cp --update=none /sys/kernel/btf/vmlinux "$dst"
fi
```

Bản sao chỉ chứa dữ liệu BTF. Để gỡ lỗi bằng ảnh kernel đầy đủ, cần có tệp `vmlinux` tương ứng.
