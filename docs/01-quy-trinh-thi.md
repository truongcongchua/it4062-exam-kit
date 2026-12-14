# Quy trình làm bài 120 phút

## 0. Ngay khi vào phòng (3 phút)

```bash
git clone https://github.com/<tài-khoản>/it4062-exam-kit.git
cd it4062-exam-kit
mkdir bailam && cp templates/server.c templates/client.c Makefile bailam/ && cd bailam && make
```

`templates/server.c` + `templates/client.c` chính là lời giải đề 1 (đặt hàng). Đề mới → sửa trên đó.

## 1. Đọc đề → điền bảng (10 phút)

Viết ra giấy (hoặc comment đầu `server.c`) — **trước khi code**:

| Câu hỏi | Sửa ở đâu trong khung |
|---|---|
| Có lời chào khi kết nối không? | dòng `send_str(client_socket, "200 OK\n");` đầu `handle_client` (xoá nếu không có) · client: đoạn "đọc dòng chào" |
| Client thứ 33 nhận gì? | `"503 SERVER_BUSY\n"` trong `main` |
| Tài khoản / mật khẩu? | `create_accounts`, `authenticate` (mẫu M0) |
| Dữ liệu chung (kho, ghế, vị trí, số dư...) | struct + mảng toàn cục, hàm `create_...` |
| Mỗi lệnh: tên, số tham số, kiểu, cần login? | 1 nhánh `else if` trong `process_line` (so `n`) |
| Mã lỗi nào, thứ tự ưu tiên? | thứ tự các `if` trong nhánh |
| Phản hồi nhiều dòng? Kết thúc bằng gì? | server: như LIST; client: điều kiện `can_send` |
| Cần biết ai đang login? | thêm `int *acc` (mẫu M0) |
| QUIT / mất kết nối: giải phóng gì? | cuối `handle_client` (mẫu M6) |
| Chi tiết đề bỏ ngỏ | **tự quyết, ghi vào README nộp bài** |

## 2. Server (50 phút)

1. Dữ liệu + hàm khởi tạo. `make` ngay — phải biên dịch được.
2. `process_line`: làm lần lượt `LOGIN` → `QUIT` → `LIST` → các lệnh còn lại.
   **Mỗi lệnh xong là biên dịch + thử bằng nc.**
3. Dọn dẹp cuối `handle_client`.

Các mẫu có sẵn: [04-mau-xu-ly-lenh.md](04-mau-xu-ly-lenh.md). Lời giải đề 2, 3 cùng phong cách: `examples/`.

## 3. Client (15 phút)

Sửa từ `templates/client.c`:
- có/không đọc dòng chào;
- lệnh nào trả nhiều dòng (điều kiện đặt `can_send = true`);
- đề chỉ có phản hồi 1 dòng → xem `examples/cinema/client.c`.

## 4. Kiểm thử (20 phút) — xem [06-kiem-thu.md](06-kiem-thu.md)

- [ ] Đi hết ví dụ trong đề bằng chính client của mình, so từng dòng.
- [ ] Mỗi mã lỗi ít nhất 1 lần (thiếu/thừa tham số, sai kiểu số, chưa login, không tồn tại, xung đột).
- [ ] `bash ../tools/flood.sh <port>` → kết nối 33 nhận mã lỗi và bị đóng; đóng 1 cái thì vào lại được.
- [ ] `bash ../tools/race.sh ...` → tranh chấp chỉ đúng số lượng thành công.
- [ ] Tắt ngang client (Ctrl+C) → server vẫn sống, tài nguyên được trả (nếu đề yêu cầu).
- [ ] Gõ `QUIT` ở client → client tự thoát.
- [ ] `bash ../tools/split.sh ...` → lệnh bị cắt / gộp vẫn đúng.

## 5. Nộp bài (10 phút còn lại)

- `server.c`, `client.c` (+ `Makefile`) — biên dịch lại lần cuối từ thư mục sạch.
- README ngắn: cách biên dịch/chạy, kỹ thuật (pthread + mutex), **các quy định tự đặt**.

## Thang điểm mẫu (đề 1) → chỗ trong khung

| Nội dung | Điểm | Ở đâu |
|---|---|---|
| Kết nối TCP và chương trình Client | 2.0 | `client.c` |
| Server phục vụ đồng thời 32 client | 2.0 | `main` + `handle_client` |
| LOGIN và quản lý trạng thái | 1.0 | `process_line` |
| LIST | 1.0 | `process_line` |
| ORDER + tồn kho nhất quán | 2.0 | `process_line` + `lock` |
| Mã lỗi, QUIT, mất kết nối | 1.5 | `process_line` + cuối `handle_client` |
| Phân mảnh / gộp TCP | 0.5 | vòng ghép bộ đệm trong `handle_client` |
