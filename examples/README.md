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
| `parking/` | 3 — Bãi xe 20 vị trí | 1 tài khoản = 1 client (`acc_online`); sở hữu khi LEAVE; cuối `handle_client` trả tài khoản + vị trí |

Client của 2 đề giống nhau (không lời chào, mọi phản hồi 1 dòng).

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

### Đề 3 — Bãi xe
- Tài khoản `user01`…`user32` / `123456`. Không lời chào. Client thứ 33: `500 SERVER_ERROR SERVER_BUSY`.
- Lý do lỗi ở phần PAYLOAD: `401 UNAUTHORIZED BAD_CREDENTIALS | NOT_LOGGED_IN`,
  `409 CONFLICT ALREADY_LOGGED_IN | ACCOUNT_IN_USE | ALREADY_PARKED | SLOT_OCCUPIED | SLOT_FREE | NOT_YOUR_SLOT`.
- Thứ tự kiểm tra: LOGIN 400→401→ALREADY_LOGGED_IN→ACCOUNT_IN_USE; PARK 400→401→ALREADY_PARKED→SLOT_OCCUPIED; LEAVE 400→401→SLOT_FREE→NOT_YOUR_SLOT.
- `MY_SLOT` khi chưa chiếm: `200 OK NONE`. `LIST` 1 dòng (`FREE`/`OCCUPIED`).
- QUIT hoặc mất kết nối: trả tài khoản **và** vị trí.
