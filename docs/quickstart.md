# Chạy thử sbpipe 0.1

Trong WSL, từ thư mục gốc repo, khi Guest đã chạy

```bash
ssh -i ~/.ssh/ldd_arm64 -p 2226 student@127.0.0.1 "mkdir -p ~/sbpipe-v01"
scp -i ~/.ssh/ldd_arm64 -P 2226 -r driver tests scripts student@127.0.0.1:~/sbpipe-v01/
```

Trong Guest

```bash
cd ~/sbpipe-v01
bash scripts/smoke.sh
```

Script biên dịch lại, nạp module với capacity=128, kiểm tra hai thiết bị và gỡ module khi thoát. Xem log trong results/smoke-*. Kiểm tra phần chênh lệch giữa before.log và after.log. PASS chỉ áp dụng cho các phép thử trong smoke.c.

Mặc định mỗi FIFO có 4096 byte. Bản này chọn từ chối capacity dưới 64 để không có yêu cầu ghi nguyên tử nào phải chờ vô hạn do thiếu dung lượng. poll báo HUP khi không còn writer. Mỗi thiết bị có mutex và hai hàng đợi. Biến used đếm byte hợp lệ, head là vị trí ghi, tail là vị trí đọc. Chỉ cập nhật sau khi sao chép thành công.

Bản này viết mới theo mô hình simplebuf của LDD04 và LDD05, chưa đối chiếu với simplebuf.c cá nhân. Chưa có bộ kiểm thử đầy đủ, stress test hoặc thực nghiệm driver lỗi.
