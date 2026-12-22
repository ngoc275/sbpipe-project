# SBPIPE - Linux Device Driver Final Project

## Overview

A concurrent FIFO character device driver for Linux ARM64.

## Development Environment

- Host: Windows with WSL2
- WSL: Ubuntu 26.04 LTS (x86_64)
- Emulator: QEMU 10.2.1
- Guest: Ubuntu 24.04.5 LTS (ARM64)
- Kernel: 6.8.0-155-generic
- Compiler: GCC 13.3.0
- Virtual CPUs: 4
- Guest RAM: 3072 MB

## Project Structure

- driver/: Kernel module source code
- tests/: User-space test programs
- scripts/: Build and test scripts
- results/: Experimental results and logs
- docs/: Project documentation
- experiments/: Experimental driver variants

## Chạy trên QEMU ARM64

Dùng guest thử nghiệm ldd-arm64 với ít nhất 2 vCPU, tài khoản có sudo và module sbpipe chưa nạp. Chạy từ thư mục gốc dự án. Cần build-essential, linux-headers khớp uname -r, kmod, udev, patch và pahole. Makefile ưu tiên GCC 13 trong ~/toolchains/gcc13-24.04.1/root/usr/bin nếu có. Script từ chối cảnh báo build và trường hợp thiếu vmlinux làm bỏ qua BTF.

    make -C driver
    sudo insmod driver/sbpipe.ko
    ls -l /dev/sbpipe{0,1}
    sudo rmmod sbpipe

Để build lại và chạy toàn bộ kiểm thử trên driver chuẩn, dùng một lệnh sau.

    bash scripts/run_tests.sh normal

Mã 0 khi đạt. L01 và L06 cố tình tạo hai lần từ chối, xem PASS ngay sau mỗi thông báo. ST01 chạy ít nhất 60 giây. Giữ nguyên results/normal-* gồm log build, test, before.log, after.log, new.log, taint và status.log. Các thư mục kết quả cục bộ được Git bỏ qua.

Để đối chứng bằng bản sao bị lỗi, chạy riêng trên guest thử nghiệm.

    bash scripts/run_tests.sh fault

Dự kiến B01 thất bại với worker_errno=110 và mã thoát 1. Xem results/fault-*/blocking.log và new.log. Xem docs/suite.md và experiments/README.md để biết tiêu chí. Không dùng module trong thư mục experiment làm driver chính.
