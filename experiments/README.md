# Kiểm chứng B01 trong QEMU ldd-arm64

Chạy bash scripts/run_tests.sh fault rồi bash scripts/run_tests.sh normal từ gốc project. Cả hai chế độ dùng cùng chương trình kiểm thử và capacity=128. Không nạp module trước. Cần lệnh patch từ gói patch. Nhánh fault chỉ áp dụng bản vá lên bản sao dưới results/fault-*/experiment. Driver chính giữ nguyên.

B01 mở sẵn reader và writer, đợi reader ngủ trên FIFO rỗng rồi ghi A. Trong sb_read của bản thử nghiệm, reader giữ mutex khi đợi. Writer không thể lấy mutex để thêm dữ liệu. Giới hạn 3 * HZ cho phép reader nhả mutex rồi trả -ETIMEDOUT khi điều kiện vẫn sai. Chỉ khi blocking.log ghi RUN B01 và read trả -1 với worker_errno=110 trên Ubuntu ARM64, kèm FAIL thì mới có bằng chứng đúng lỗi dự kiến. Script dừng ở test lỗi. Lỗi build, thiếu file hoặc timeout của shell không thay thế bằng chứng này.

Bản sửa nhả mutex trước wait_event_interruptible, khi thức dậy lấy lại mutex rồi kiểm tra lại điều kiện. Đối chiếu PASS B01 và toàn bộ kết quả của lần chạy normal, kiểm tra cả hai new.log và giữ nguyên before.log, after.log. Không coi đây là phép đo tốc độ hay bằng chứng cho mọi interleaving.
