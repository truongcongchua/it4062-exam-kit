# Quy trình làm bài 120 phút

## 0. Ngay khi vào phòng (3 phút)

```bash
git clone https://github.com/<tài-khoản>/it4062-exam-kit.git
cd it4062-exam-kit
mkdir bailam && cp templates/server_thread.c bailam/server.c && cp templates/client.c bailam/client.c
cp Makefile bailam/ && cd bailam
```

## 1. Đọc đề → điền bảng (10 phút)

Viết ra giấy (hoặc comment đầu `server.c`) — **trước khi code**:

| Câu hỏi | Trả lời từ đề |
|---|---|
| Có lời chào khi kết nối không? Nội dung? | → `GREETING` (hoặc `NULL`) |
| Client thứ N+1 nhận gì? | → `BUSY_MSG` |
| Danh sách tài khoản / mật khẩu? | → `init_data()` |
| Dữ liệu chung (kho, ghế, vị trí, số dư...) | → PHẦN 1 |
| Mỗi lệnh: tên, số tham số, kiểu tham số, cần login? | → mỗi lệnh 1 khối `if` |
| Mỗi mã lỗi xảy ra khi nào? Thứ tự ưu tiên? | → thứ tự `if` trong lệnh |
| Phản hồi nhiều dòng? Kết thúc bằng gì? | → server + `is_block_reply()` client |
| QUIT / mất kết nối: giải phóng gì, giữ gì? | → `on_disconnect()` |
| 1 tài khoản dùng nhiều client được không? | → `acc_online[]` (mẫu M2) |
| Chi tiết đề bỏ ngỏ | → **tự quyết, ghi vào README nộp bài** |

## 2. Server (50 phút)

1. Sửa `GREETING`, `BUSY_MSG`. Biên dịch ngay: `make` — phải sạch cảnh báo.
2. PHẦN 1: struct + mảng dữ liệu, `init_data()`.
3. PHẦN 2: làm lần lượt `LOGIN` → `QUIT` → `LIST` → các lệnh còn lại. **Mỗi lệnh xong là biên dịch + thử bằng nc** (mục 4).
4. `on_disconnect()`.

Các mẫu có sẵn: [04-mau-xu-ly-lenh.md](04-mau-xu-ly-lenh.md).

## 3. Client (15 phút)

`templates/client.c` gần như dùng được ngay. Chỉ sửa:
- `HAS_GREETING` (0/1)
- `is_block_reply()` — lệnh nào trả nhiều dòng, kết thúc bằng gì.

Server có thể gửi bất chợt (chat, thông báo) → dùng `templates/client_select.c` thay thế.

## 4. Kiểm thử (20 phút) — xem [06-kiem-thu.md](06-kiem-thu.md)

Tối thiểu phải chạy:
- [ ] Đi hết ví dụ trong đề bằng chính client của mình, so từng dòng.
- [ ] Mỗi mã lỗi ít nhất 1 lần (thiếu/thừa tham số, sai kiểu số, chưa login, không tồn tại, xung đột).
- [ ] `bash ../tools/flood.sh <port>` → kết nối 33 nhận mã lỗi và bị đóng; đóng 1 cái thì vào lại được.
- [ ] `bash ../tools/race.sh ...` → tranh chấp chỉ đúng số lượng thành công.
- [ ] Tắt ngang client (Ctrl+C) → server vẫn sống, tài nguyên được trả (nếu đề yêu cầu).
- [ ] `bash ../tools/split.sh ...` → lệnh bị cắt / gộp vẫn đúng.

## 5. Nộp bài (10 phút còn lại)

- `server.c`, `client.c` (+ `Makefile` nếu được) — biên dịch lại lần cuối từ thư mục sạch.
- README ngắn: cách biên dịch/chạy, kỹ thuật (pthread + mutex / select), **các quy định tự đặt**.
- Xoá `printf` debug in ra stdout của client (log của server in thoải mái).

## Thang điểm mẫu (đề 1) → việc phải làm

| Nội dung | Điểm | Nằm ở đâu trong khung |
|---|---|---|
| Kết nối TCP và chương trình Client | 2.0 | `client.c` — gần như xong sẵn |
| Server phục vụ đồng thời 32 client | 2.0 | PHẦN 3 — xong sẵn |
| LOGIN và quản lý trạng thái | 1.0 | PHẦN 2 |
| LIST | 1.0 | PHẦN 2 |
| ORDER + tồn kho nhất quán | 2.0 | PHẦN 2 + mutex đã có |
| Mã lỗi, QUIT, mất kết nối | 1.5 | PHẦN 2 + `on_disconnect` |
| Phân mảnh / gộp TCP | 0.5 | PHẦN 3 — xong sẵn |

→ Khung đã lo khoảng **4.5 điểm** hạ tầng; thời gian dồn vào logic PHẦN 2.
