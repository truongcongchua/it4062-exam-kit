# IT4062 — Bộ tài liệu thi giữa kỳ (TCP client–server bằng C, pthread)

Dạng đề: *"Xây dựng server/client TCP phục vụ tối đa 32 client cho bài toán X"* —
đăng nhập, xem danh sách, đặt/mua/chiếm tài nguyên dùng chung, mã lỗi kiểu `200 OK` / `400 BAD_REQUEST`.

## Bắt đầu trong phòng thi

```bash
git clone https://github.com/<tài-khoản>/it4062-exam-kit.git && cd it4062-exam-kit
mkdir bailam && cp templates/server.c templates/client.c Makefile bailam/ && cd bailam && make
```

Rồi làm theo **[docs/01-quy-trinh-thi.md](docs/01-quy-trinh-thi.md)**.

## Nội dung

```
templates/                 KHUNG CODE = bài đặt hàng (đề 1) tự làm trên SurfNeP
  server.c                 pthread + mutex, ghép/cắt dòng TCP, giới hạn 32 client
  client.c                 fgets -> gửi -> đọc phản hồi, LIST đọc tới END
de-thi-thu/                9 BÀI CÙNG DẠNG 3 đề thầy (order, bank, library, parking, payment, booking, flight, seat-hold,
                           kick-session): đề + server/client + đã chấm AC. Bài 01 (đề bạn đã nộp) và 04 = code CỦA BẠN
                           đã sửa lỗi; 02,03,05–09 do Claude viết theo khung của bạn — xem de-thi-thu/README.md
examples/                  LỜI GIẢI ĐỀ 2, 3 viết theo cùng khung (đã kiểm thử) — xem examples/README.md
  cinema/   parking/
docs/
  01-quy-trinh-thi.md      120 phút làm gì, checklist, thang điểm ↔ khung
  02-chuoi-trong-c.md      strcmp, sscanf, strtok_r, strtol, snprintf, strchr, memmove... + bẫy
  03-socket-pthread.md     tra nhanh API socket, pthread, mutex, SIGPIPE
  04-mau-xu-ly-lenh.md     mẫu nghiệp vụ: mật khẩu, 1 tài khoản 1 client, tất cả-hoặc-không,
                           sở hữu, giải phóng khi rớt mạng, nhiều dòng, broadcast, lịch sử...
  05-loi-hay-gap.md        lỗi đã gặp khi luyện + lỗi kinh điển
  06-kiem-thu.md           nc, /dev/tcp, gdb, danh sách ca thử
tools/                     bash thuần (không cần nc)
  flood.sh                 mở 33 kết nối — thử giới hạn 32 client
  race.sh                  N client bắn cùng 1 lệnh — thử tranh chấp
  split.sh                 cắt / gộp lệnh — thử phân mảnh TCP
Makefile                   make / make debug (ASan) / make clean
```

## Cấu trúc `templates/server.c`

| Hàm | Việc |
|---|---|
| `create_accounts`, `create_stocks` | khởi tạo dữ liệu (user01..user32, P01–P03) |
| `authenticate`, `is_valid_user`, `is_valid_id`, `is_valid_quant` | kiểm tra tham số |
| `send_str` | gửi chuỗi (`MSG_NOSIGNAL`: client tắt ngang không làm chết server) |
| `process_line` | xử lý 1 dòng lệnh; `return false` = đóng kết nối |
| `handle_client` | luồng cho mỗi client: gửi lời chào, ghép bộ đệm, cắt từng dòng, bỏ `\r` |
| `main` | socket/bind/listen/accept, từ chối client thứ 33, tạo luồng |

## Biên dịch & chạy

```bash
make                         # hoặc: gcc -Wall -o server server.c -pthread && gcc -Wall -o client client.c
./server 9000
./client 127.0.0.1 9000
```
