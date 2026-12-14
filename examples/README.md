# Lời giải mẫu 3 đề thi thử

Mỗi thư mục có `server.c` + `client.c`, dựng từ khung trong `templates/` — so sánh với khung để thấy
**chỉ PHẦN 1, PHẦN 2 và 2 hằng số** thay đổi.

```bash
cd examples/order && make -f ../../Makefile && ./server 9000
./client 127.0.0.1 9000          # cửa sổ khác
```

| Thư mục | Đề | Kỹ thuật | Điểm đáng học |
|---|---|---|---|
| `order/` | 1 — Đặt hàng (P01–P03, LIST…END) | pthread | thứ tự 400→401→404→409, khối nhiều dòng kết thúc END, tồn kho không âm khi tranh chấp |
| `cinema/` | 2 — Đặt vé 20 ghế, `BOOK s1 s2 …` | select | "tất cả hoặc không", liệt kê ghế bị trùng, ghế giữ nguyên sau QUIT |
| `parking/` | 3 — Bãi xe 20 vị trí | pthread | 1 tài khoản = 1 client, quyền sở hữu khi LEAVE, giải phóng tài khoản + vị trí khi mất kết nối |

Đã kiểm thử: chạy hết ví dụ trong đề, mọi mã lỗi, 32 client tranh chấp cùng lúc (đề 1: đúng 5 đơn
thành công với P03; đề 2, 3: đúng 1 người thắng), client thứ 33 bị từ chối, lệnh bị cắt/gộp.

## Quy định tự đặt (đề 2, 3 bỏ ngỏ) — khi thi nhớ ghi các quyết định kiểu này vào README

### Đề 2 — Đặt vé
- Tài khoản `user01`…`user32`, mật khẩu `123456`. Không có lời chào; client nói trước.
- Client thứ 33: `500 SERVER_ERROR SERVER_BUSY` rồi đóng.
- Sai tài khoản/mật khẩu và chưa đăng nhập đều là `401 UNAUTHORIZED`. Một tài khoản dùng trên nhiều client được.
- `LIST` → 1 dòng: `200 OK 1:FREE,2:BOOKED,…,20:FREE`.
- `BOOK` → `200 OK 1 3 5`; trùng → `409 CONFLICT 3 5` (liệt kê ghế bị trùng, theo thứ tự trong lệnh), không ghế nào được đặt.
- Ghế phải là số 1–20, không lặp trong cùng lệnh, ít nhất 1 ghế; sai → `400`.

### Đề 3 — Bãi xe
- Tài khoản `user01`…`user32` / `123456`. Không lời chào. Client thứ 33: `500 SERVER_ERROR SERVER_BUSY`.
- Lý do lỗi đặt ở phần PAYLOAD: `401 UNAUTHORIZED BAD_CREDENTIALS | NOT_LOGGED_IN`,
  `409 CONFLICT ALREADY_LOGGED_IN | ACCOUNT_IN_USE | ALREADY_PARKED | SLOT_OCCUPIED | SLOT_FREE | NOT_YOUR_SLOT`.
- Thứ tự kiểm tra: LOGIN 400→401→ALREADY_LOGGED_IN→ACCOUNT_IN_USE; PARK 400→401→ALREADY_PARKED→SLOT_OCCUPIED; LEAVE 400→401→SLOT_FREE→NOT_YOUR_SLOT.
- `MY_SLOT` khi chưa chiếm: `200 OK NONE`. `LIST` 1 dòng như đề 2 (`FREE`/`OCCUPIED`).
- QUIT hoặc mất kết nối: trả tài khoản **và** vị trí.
