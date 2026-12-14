# IT4062 — Bộ tài liệu thi giữa kỳ (TCP/UDP client–server bằng C)

Dạng đề: *"Xây dựng server/client TCP (hoặc UDP) phục vụ tối đa N client cho bài toán X"* —
đăng nhập, xem danh sách, đặt/mua/chiếm tài nguyên dùng chung, mã lỗi kiểu `200 OK` / `400 BAD_REQUEST`.

## Bắt đầu trong phòng thi

```bash
git clone https://github.com/<tài-khoản>/it4062-exam-kit.git && cd it4062-exam-kit
mkdir bailam
cp templates/server_thread.c bailam/server.c
cp templates/client.c        bailam/client.c
cp Makefile bailam/ && cd bailam && make
```

Rồi làm theo **[docs/01-quy-trinh-thi.md](docs/01-quy-trinh-thi.md)**.

## Nội dung

```
templates/                 KHUNG CODE — chỉ sửa chỗ đánh dấu [SỬA]
  server_thread.c          TCP, pthread + 1 mutex toàn cục        (khuyên dùng)
  server_select.c          TCP, select() 1 luồng                  (PHẦN 1/2 giống hệt bản thread)
  client.c                 TCP hỏi/đáp: đọc theo dòng, khối nhiều dòng tới END
  client_select.c          TCP, nghe bàn phím + socket cùng lúc (server gửi bất chợt)
  udp_server.c             UDP, phiên theo địa chỉ người gửi
  udp_client.c             UDP, timeout 1s + gửi lại 3 lần
examples/                  LỜI GIẢI 3 ĐỀ THI THỬ (đã kiểm thử) — xem examples/README.md
  order/   cinema/   parking/
docs/
  01-quy-trinh-thi.md      120 phút làm gì, checklist, thang điểm ↔ khung
  02-chuoi-trong-c.md      strcmp, sscanf, strtok, strtol, snprintf, strchr, memmove... + bẫy
  03-socket-pthread-select.md   tra nhanh API mạng, mutex, select, SIGPIPE
  04-mau-xu-ly-lenh.md     12 mẫu nghiệp vụ: login 1 client, tất cả-hoặc-không, sở hữu,
                           giải phóng khi rớt mạng, khối END / đếm dòng, broadcast, lịch sử...
  05-loi-hay-gap.md        lỗi thật từ bài luyện + lỗi kinh điển
  06-kiem-thu.md           nc, /dev/tcp, gdb, danh sách ca thử
tools/                     bash thuần (không cần nc)
  flood.sh                 mở 33 kết nối — thử giới hạn 32 client
  race.sh                  N client bắn cùng 1 lệnh — thử tranh chấp
  split.sh                 cắt / gộp lệnh — thử phân mảnh TCP
Makefile                   make / make debug (ASan) / make clean
```

## Cấu trúc khung server (giống nhau ở cả 2 bản)

| Phần | Nội dung | Sửa? |
|---|---|---|
| hằng số | `MAX_CLIENTS`, `GREETING` (lời chào hoặc `NULL`), `BUSY_MSG` (client thứ 33) | **có** |
| `Session` | trạng thái riêng mỗi kết nối: `fd`, `logged_in`, `acc`, bộ đệm dòng | thêm trường nếu cần |
| PHẦN 0 | `send_str`, `sendf` (kiểu printf), `split` (tách từ), `parse_int` (số chặt chẽ) | không |
| PHẦN 1 | dữ liệu dùng chung + `init_data()` | **có** |
| PHẦN 2 | `handle_command()` xử lý 1 dòng; `on_disconnect()` dọn dẹp | **có** |
| PHẦN 3 | socket/bind/listen/accept, giới hạn 32, ghép/cắt dòng TCP, bỏ `\r`, SIGPIPE | không |

Bản thread khoá mutex **bao quanh mỗi lần gọi `handle_command`** → mọi lệnh nguyên tử, không thể
bán âm kho hay 2 người cùng đặt 1 ghế, và `return` giữa chừng không bao giờ quên `unlock`.

## Biên dịch & chạy

```bash
make                         # hoặc: gcc -Wall -o server server.c -pthread && gcc -Wall -o client client.c
./server 9000
./client 127.0.0.1 9000
```
