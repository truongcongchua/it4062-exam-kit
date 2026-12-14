# Lời giải mẫu đề 2 và 3

Đề 1 (đặt hàng) chính là `templates/server.c` + `templates/client.c`.
Hai lời giải dưới đây viết theo **cùng khung** đó (cùng `process_line`, `handle_client`, `main`) để
thấy cần sửa những gì khi đổi đề.

```bash
cd examples/parking && make -f ../../Makefile && ./server 9000
./client 127.0.0.1 9000          # cửa sổ khác
```

| Thư mục | Đề | Khác so với khung |
|---|---|---|
| `cinema/` | 2 — Đặt vé 20 ghế, `BOOK s1 s2 …` | có mật khẩu + `int *acc`; không lời chào; `strtok_r` cho số tham số thay đổi; "tất cả hoặc không"; liệt kê ghế trùng; ghế giữ nguyên sau QUIT |
| `parking/` | 3 — Bãi xe 20 vị trí | **code của bạn đã sửa lỗi**: `acc`/`slot` theo từng kết nối, `Account.used` cho 1 tài khoản = 1 client, cuối `handle_client` trả tài khoản + vị trí |
| `dang_ky_dang_nhap_toi_da_N_client/` | Đăng ký / đăng nhập, tối đa N client (`./server <port> <N>`) | **code của bạn đã sửa lỗi**: `accounts.txt`, `in_use` cho 1 tài khoản = 1 phiên, lời chào `100 OK WELCOME` / `500 FULL`; client viết theo khung của bạn (đọc lời chào, mã thành công `100`) |

Client của 2 đề cùng kiểu (không lời chào, mọi phản hồi 1 dòng); `parking/client.c` là client của bạn đã sửa.

Đã kiểm thử: hết ví dụ trong đề, mọi mã lỗi, 32 client tranh cùng ghế/vị trí (đúng 1 người thắng),
client thứ 33 bị từ chối, mất kết nối giữa chừng (đề 3: vị trí và tài khoản được trả).

## Quy định tự đặt (đề bỏ ngỏ) — khi thi nhớ ghi các quyết định kiểu này vào README

### Đề 2 — Đặt vé
- Tài khoản `user01`…`user32`, mật khẩu `123456`. Không có lời chào; client nói trước.
- Client thứ 33: `500 SERVER_ERROR SERVER_BUSY` rồi đóng.
- Sai tài khoản/mật khẩu và chưa đăng nhập đều là `401 UNAUTHORIZED`. Một tài khoản dùng trên nhiều client được.
- `LIST` → 1 dòng: `200 OK 1:FREE,2:BOOKED,…,20:FREE`.
- `BOOK` → `200 OK 1 3 5`; trùng → `409 CONFLICT 3 5` (liệt kê ghế bị trùng), không ghế nào được đặt.
- Ghế phải là số 1–20, không lặp trong cùng lệnh, ít nhất 1 ghế; sai → `400`.

### Đề 3 — Bãi xe (code của bạn đã sửa; chỗ sửa đánh dấu `[SỬA]` trong `server.c`, `client.c`)
- Tài khoản `user01`…`user32`, mật khẩu `1`. **Không có lời chào** (đề không nói; client nói trước).
- Client thứ 33: `500 SERVER_ERROR FULL` rồi đóng.
- Lý do lỗi ở phần PAYLOAD: `401 UNAUTHORIZED BAD_CREDENTIALS | ACCOUNT_IN_USE | ALREADY_LOGGED_IN | NOT_LOGGED_IN`,
  `409 CONFLICT ALREADY_PARKED | SLOT_OCCUPIED | SLOT_FREE | NOT_YOUR_SLOT`.
- Thứ tự kiểm tra: 400 (cú pháp, số 1–20) → 401 (chưa login) → 409.
- `MY_SLOT` khi chưa chiếm: `200 OK NONE`. `LIST` 1 dòng `200 OK 1:FREE,...,20:OCCUPIED`.
- QUIT trả `200 OK`; QUIT hoặc mất kết nối: trả tài khoản **và** vị trí.

Lỗi đã sửa so với bản gốc: mã `404 BAD_REQUEST`→`400`, `UNORTHORIZED`; `LOGIN` thất bại vẫn gán `*acc`;
thiếu kiểm tra đăng nhập (LIST/PARK/LEAVE/MY_SLOT); `PARK` conflict gọi `lock` thay `unlock` (deadlock),
kiểm tra `slot_status[*slot]` thay `[target_slot-1]`, `atoi` không kiểm tra miền; `QUIT` không trả lời;
hàm `process_line` thiếu `return`; `recv` thiếu `+ buffered_len`; `'\r'`→`'\0'`; không giải phóng tài khoản/vị trí
khi rớt mạng; `LIST` tách 2 dòng; `handle_client` thiếu `return`; `accept` lỗi thì `exit`; `send` thiếu `MSG_NOSIGNAL`;
client không kiểm tra `fgets == NULL`.
