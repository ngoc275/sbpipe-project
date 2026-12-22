# Chạy sbpipe trong QEMU ARM64

## Chép bài từ WSL sang máy ảo

Nếu đã có mã nguồn trong máy ảo thì bỏ qua bước này. Máy ảo của em dùng tài khoản `student`, cổng SSH 2226 và khóa SSH ở `~/.ssh/ldd_arm64`. Khi dùng máy khác, thay các thông tin này cho phù hợp.

Mở WSL ở thư mục gốc của dự án khi QEMU đang chạy.

```bash
ssh -i ~/.ssh/ldd_arm64 -p 2226 student@127.0.0.1 'mkdir -p ~/sbpipe-v04'
scp -i ~/.ssh/ldd_arm64 -P 2226 -r driver tests scripts experiments docs README.md student@127.0.0.1:~/sbpipe-v04/
ssh -i ~/.ssh/ldd_arm64 -p 2226 student@127.0.0.1
```

## Kiểm tra trong máy ảo

```bash
cd ~/sbpipe-v04
uname -m
uname -r
hostname
nproc
ls -l /lib/modules/$(uname -r)/build/Makefile
```

Script kiểm tra kiến trúc `aarch64`, tên máy `ldd-arm64` và ít nhất 2 CPU. Đây là cách em tránh nạp nhầm module trên máy đang làm việc. Nếu dùng máy ảo ARM64 khác, kiểm tra đúng máy thử nghiệm rồi thay tên máy trong điều kiện đầu của script cần chạy.

Trên Ubuntu, nếu thiếu công cụ thì cài trong máy ảo.

```bash
sudo apt update
sudo apt install build-essential linux-headers-$(uname -r) kmod udev patch pahole
```

## Biên dịch và kiểm thử

Để thử đọc và ghi bằng tay, làm theo [README](../README.md). Để chạy bộ test, bắt đầu khi module chưa được nạp.

```bash
bash scripts/run_tests.sh normal
```

Nếu muốn thử lỗi giữ mutex, đợi lần trên kết thúc rồi chạy `bash scripts/run_tests.sh fault`. Lệnh `bash scripts/smoke.sh` chỉ chạy phần kiểm tra cơ bản.

## Nếu script dừng khi biên dịch

Xem `build.log` trong thư mục mà script vừa in ra. Script dừng cả khi có cảnh báo biên dịch hoặc khi bước tạo BTF bị bỏ qua.

- **Khác phiên bản GCC.** So sánh `cat /proc/version` với `gcc --version`. Máy của em dùng GCC 13.3.0, gói Ubuntu `13.3.0-6ubuntu2~24.04.1`. Makefile ưu tiên trình biên dịch trong `~/toolchains/gcc13-24.04.1/root/usr/bin` nếu có, còn lại dùng trình biên dịch mặc định. Có thể chỉ định thư mục khác bằng biến `TOOLCHAIN`.
- **Thiếu BTF.** Kiểm tra `pahole --version` và file `/lib/modules/$(uname -r)/build/vmlinux`. Trên máy ảo của em, kernel có BTF nhưng thư mục build thiếu file này. Em dùng dữ liệu BTF của đúng kernel đang chạy cho bước tạo BTF của module.

Chỉ dùng lệnh sau trong máy ảo nếu gặp đúng trường hợp thiếu file trên. Lệnh không ghi đè file có sẵn.

```bash
dst="/lib/modules/$(uname -r)/build/vmlinux"
if [ -r /sys/kernel/btf/vmlinux ] && [ ! -e "$dst" ]; then
    sudo cp --update=none /sys/kernel/btf/vmlinux "$dst"
fi
```

File sao chép chỉ chứa dữ liệu BTF, không phải ảnh kernel đầy đủ để gỡ lỗi.
