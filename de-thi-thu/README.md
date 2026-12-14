# Đề thi thử cùng dạng 3 đề thầy (đặt hàng / đặt vé xem phim / bãi đỗ xe)

Dạng đề: **server TCP tối đa N client (pthread + mutex), `LOGIN`, tài nguyên dùng chung, mã lỗi `200/400/401/403/404/409/503`**.
Mỗi thư mục = một bài trên SurfNeP (`mock-*`). Trong thư mục: `DE_BAI_server.md` / `DE_BAI_client.md` (đề chép từ SurfNeP),
`server.c` / `client.c` (code), `files/` (dữ liệu kèm đề, nếu có). Dòng đầu mỗi `.c` ghi tên bài + id SurfNeP + lệnh chạy.

**Mọi `server.c` / `client.c` ở đây đã chấm lại bằng judge của SurfNeP (chạy cục bộ trong WSL, 15/12/2026): tất cả AC, 0 cảnh báo `-Wall -Wextra`.**

## Ai viết file nào — nói thẳng

| Thư mục | Bài SurfNeP | Bạn đã nộp? | `server.c` / `client.c` là | Kết quả chấm |
|---|---|---|---|---|
| **01-order-dat-hang-TCP** | `mock-order-tcp` | **Đã nộp 5 lần, tốt nhất WA 64/68** | **server: CODE CỦA BẠN (bản nộp #44), đã sửa lỗi**, comment `[SỬA n]` | AC 68/68 |
| | `mock-order-client` | Chưa nộp | **client: CODE CỦA BẠN (`templates/client.c`), đã sửa lỗi**, comment `[SỬA n]`, giữ nguyên khung `can_send` | AC 26/26 |
| **04-parking-bai-do-xe-TCP** | `mock-parking-tcp` / `-client` | Chưa nộp lên SurfNeP | **CODE CỦA BẠN (đề 3, trong `examples/parking`)**, chỉnh theo đề SurfNeP, comment `[SỬA-SN n]` | AC 91/91, 21/21 |
| 02-bank-chuyen-tien-TCP | `mock-bank-tcp` / `-client` | Chưa nộp | **Mình (Claude) viết**, theo khung server/client bãi đỗ xe của bạn | AC 49/49, 27/27 |
| 03-library-muon-tra-sach-TCP | `mock-library-tcp` / `-client` | Chưa nộp | **Mình viết**, cùng khung | AC 57/57, 27/27 |
| 05-payment-thanh-toan-TCP | `mock-payment-tcp` / `-client` | Chưa nộp | **Mình viết**, cùng khung | AC 138/138, 74/74 |
| 06-booking-dat-cho-TCP | `mock-booking-tcp` | Chưa nộp | **Mình viết**, cùng khung | AC 32/32 |
| 07-flight-dat-ve-may-bay-TCP | `mock-flight-tcp` | Chưa nộp | **Mình viết**, cùng khung | AC 82/82 |
| 08-seat-hold-giu-ghe-TCP | `mock-seat-hold-tcp` | Chưa nộp | **Mình viết**, cùng khung | AC 158/158 |
| 09-kick-session-day-phien-cu-TCP | `mock-kick-session` | Chưa nộp | **Mình viết**, cùng khung | AC 79/79 |

Không có lời giải mẫu của SurfNeP trong thư mục này. Chưa đưa vào: các bài UDP (`mock-clinic-*`, `mock-quiz-udp`) vì 3 đề thầy đều TCP.

"Cùng khung" nghĩa là: `process_line(fd, line, trạng_thái_kết_nối)` + `handle_client` (recv → ghép bộ đệm → cắt từng dòng theo `\n`,
bỏ `\r`, `skipping` cho dòng quá dài) + `main` (socket/bind/listen/accept, đếm client dưới mutex, từ chối khi đủ) — như
code bãi đỗ xe của bạn. Phần chung (`handle_client`, `main`) giống hệt nhau giữa các bài; chỉ phần dữ liệu và `process_line` đổi.
Khác khung của bạn ở một chỗ có chủ ý: **tách lệnh bằng hàm `split_spaces` tự viết thay cho `sscanf("%s ...")`** (xem bên dưới).

## Bài 01 — lỗi bạn đã nộp

| Tệp | Nội dung |
|---|---|
| `server.c` | code của bạn **đã sửa**, mỗi chỗ sửa có `[SỬA n]` + lý do |
| `server_ban_da_nop_WA_64-68.c` | đúng code bạn nộp lần cuối (#44), để so sánh |
| `client.c` | client của bạn **đã sửa** (`[SỬA 1..11]`) |
| `client_ban_viet_goc_WA.c` | client gốc của bạn (= `templates/client.c`), qua 5/26 test |

**Lỗi làm server WA (cả 4 test cùng một nguyên nhân) — `[SỬA 2]`:** `sscanf("%s %s …")` bỏ qua mọi khoảng trắng đầu, kể cả **tab**,
nên `LIST\t`, `\tLIST`, `ORDER P01 1\t` bị coi là lệnh hợp lệ; đề yêu cầu `400`. Bộ chấm cố tình chèn tab dù đề viết "không dùng tab" —
đề thi thật có thể làm vậy. Luôn tách lệnh theo đúng ký tự `' '` bằng tay (hàm `split_spaces`), không dùng `sscanf("%s")`.
Lần chấm đầu mình tách sai: `LOGIN ` (dấu cách cuối) phải là `400`, nên thành phần rỗng phải bỏ qua chứ không đếm.

Các lỗi tiềm ẩn khác cũng đã sửa: `send(..., 0)` không `MSG_NOSIGNAL` ở `LIST`/`ORDER` (client RST làm chết cả server, `[SỬA 4,5]`),
đọc `number_of_client` không khóa (`[SỬA 9]`), dòng quá dài trả `404` thay vì `400` (`[SỬA 6]`), tràn 1 byte do `%2048s` vào `char[2048]` (`[SỬA 3]`),
rò rỉ `malloc` khi `accept` lỗi (`[SỬA 8]`), thiếu `SO_REUSEADDR` (`[SỬA 7]`).

**Lỗi client:** `strcmp(in_buffer, "LIST")` không bao giờ đúng vì `in_buffer` còn `'\n'` (→ không đọc tới `END`, không thoát sau `QUIT`);
`recv` luôn ghi vào đầu bộ đệm; `fgets` không kiểm tra `NULL` (stdin hết → lặp vô hạn); in cứng `"200 OK"`; lời chào `503` thoát mã 1 thay vì 0;
dòng cuối thiếu `\n`; không `MSG_NOSIGNAL`.

## Bài 04 — đề thầy để ngỏ, SurfNeP quy định cụ thể
Code của bạn gốc dùng mật khẩu `1`, `401` cho "đã đăng nhập" / "tài khoản đang dùng", `500 FULL`. Đề SurfNeP: mật khẩu `123456`,
`409 ALREADY_LOGGED_IN` / `409 ACCOUNT_IN_USE`, `500 SERVER_ERROR SERVER_BUSY`, thứ tự kiểm tra `400 → 401 BAD_CREDENTIALS → 409…` (`[SỬA-SN 1..4]`).
Khi thi thật: **đọc kỹ đề, các quy định bỏ ngỏ này thường là chỗ mất điểm**.

## Chạy thử
```bash
cd 01-order-dat-hang-TCP
gcc -Wall -Wextra -o server server.c -pthread && gcc -Wall -Wextra -o client client.c
./server 9000                     # cửa sổ 1
./client 127.0.0.1 9000           # cửa sổ 2: LOGIN user01 / LIST / ORDER P01 2 / QUIT
```
Bài 06 chạy `./server 9000 <N> <S>`, bài 07 `./server 9000 <N>` (đứng cùng thư mục với `files/*.txt`), bài 08 `./server 9000 <T>`.
