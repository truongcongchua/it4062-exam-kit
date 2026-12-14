# Lỗi hay gặp — dò lại trước khi nộp

Phần A: các điểm còn trong code bài đặt hàng (`templates/`, giữ nguyên như đã làm trên SurfNeP) — biết để tự sửa khi cần. `examples/` đã sửa 1–3.

## A. Lỗi trong code bài luyện (templates/)

| # | Code cũ | Hậu quả | Sửa |
|---|---|---|---|
| 1 | `fgets(in, ...); ... strcmp(in, "LIST") == 0` | `fgets` giữ lại `'\n'` → `"LIST\n" != "LIST"` → client **không bao giờ** nhận ra LIST, gửi lệnh tiếp khi chưa đọc hết khối | `in[strcspn(in, "\r\n")] = '\0';` ngay sau `fgets` |
| 2 | `recv(sock, sock_buffer, sizeof(sock_buffer) - buffered_len - 1, 0)` | ghi đè lên phần dòng dở còn trong bộ đệm | `recv(sock, sock_buffer + buffered_len, ...)` |
| 3 | `fgets(...)` không kiểm tra `NULL` | hết stdin (Ctrl+D / file) → lặp vô hạn gửi lại dòng cũ | `while (fgets(...) != NULL)` |
| 4 | đọc lời chào bằng 1 `recv` | nếu server gửi lời chào + dòng khác cùng lúc → mất dòng sau | đọc lời chào bằng cùng bộ đệm `sock_buffer` + `buffered_len` như vòng chính |
| 5 | `send_str(fd, "404 BAD_REQUEST\n")` | gõ nhầm mã | copy mã lỗi từ đề vào `#define` / hằng chuỗi một chỗ |
| 6 | `malloc` trước khi kiểm tra `accept() == -1`, rồi `close(-1)` | rò rỉ bộ nhớ | kiểm tra `fd < 0` trước |
| 7 | đọc `number_of_client` ngoài lock | đếm sai khi nhiều client vào/ra cùng lúc | kiểm tra và `++` trong cùng 1 lần lock (như `examples/`) |
| 8 | `strcmp(in_buffer, "QUIT") == 0` (cùng lý do #1) | gõ QUIT → nhận `200 OK` nhưng client **không thoát**, chờ gõ tiếp; gõ thêm thì `send` vào socket đã đóng → client chết vì SIGPIPE (đã thử: mã thoát 141, mất luôn phần in chưa flush) | so với `"QUIT\n"`, hoặc xoá `'\n'` như #1 |

## B. Mạng

- **Quên `htons`** cho cổng → server nghe sai cổng, client không kết nối được.
- `send(fd, msg, sizeof(msg), 0)` với `char *msg` → gửi 8 byte. Dùng `strlen`.
- **Quên `'\n'`** cuối phản hồi → client đọc theo dòng chờ mãi.
- `recv` không tự thêm `'\0'` → `buf[n] = '\0'` trước khi dùng hàm chuỗi; nhận tối đa `sizeof(buf) - 1`.
- Giả định 1 `recv` = 1 lệnh → hỏng khi bị cắt/gộp (mất điểm nâng cao, đôi khi mất cả điểm cơ bản).
- `n == 0` (client đóng) không xử lý → vòng lặp vô hạn 100% CPU.
- Không `close(fd)` khi client thoát → rò fd, tới client thứ ~1000 thì `accept` lỗi.
- Server chết khi client tắt ngang → **SIGPIPE**: `signal(SIGPIPE, SIG_IGN);`.
- Client thứ 33: phải **gửi mã lỗi rồi đóng**, không phải bỏ mặc trong hàng đợi `listen`.

## C. Đa luồng

- `pthread_create(..., &fd)` với `fd` là biến vòng lặp → 2 luồng chung 1 fd.
- **Kiểm tra và cập nhật tách rời** (lock để đọc, unlock, rồi lock lại để trừ) → bán âm kho. Phải nằm trong **cùng một** lần giữ lock.
- `return` giữa vùng lock mà không `unlock` → lần sau mọi luồng treo.
- `strtok` trong nhiều luồng cùng lúc không có lock → hỏng dữ liệu → dùng `strtok_r`.
- Quên `-pthread` khi biên dịch → lỗi link `undefined reference to pthread_create`.

## D. Chuỗi / logic

- `if (cmd == "LIST")` → so sánh con trỏ. Dùng `strcmp(...) == 0`.
- `atoi("1x") == 1`, `atoi("abc") == 0` → kiểm tra từng ký tự là chữ số trước.
- Không bắt **thừa tham số**: `"LIST abc"`, `"ORDER P01 2 9"` → phải 400. Đếm `argc` chính xác.
- Dòng trống / chỉ có dấu cách → 400 (không được crash vì `argv[0]` không tồn tại).
- `\r\n` từ telnet/nc Windows → `"LIST\r"` ≠ `"LIST"`. Khung đã bỏ `\r`.
- Tràn số: giá 2.000.000 × số lượng → `long long` + `%lld`.
- Lệnh nhiều phần tử: sửa dữ liệu ngay trong vòng kiểm tra → lỗi ở phần tử sau thì phần tử trước đã bị đổi.
- Chỉ số mảng 1..20 nhưng khai báo `int seat[20]` → `seat[20]` tràn. Khai báo `[21]` hoặc trừ 1.

## E. Đầu ra

- `printf` không có `'\n'` + chương trình bị kill → không in ra. Luôn kết thúc bằng `'\n'` (hoặc `fflush(stdout)`).
- In thêm chữ trang trí (`"> "`, `"Server: "`) mà đề bắt "hiển thị phản hồi" → máy chấm so dòng có thể sai. Đề không yêu cầu thì **in đúng nguyên dòng server gửi**, lời nhắc (nếu muốn) in ra `stderr`.
