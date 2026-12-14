<!-- Bài SurfNeP: mock-order-tcp · server · 120 phút -->
<!-- Lời giải: server.c cùng thư mục — AC toàn bộ test trên judge cục bộ -->

# Thi thử 4: Đặt hàng qua TCP Socket (server)

> **Thời gian: 120 phút cho cả server (bài này) và client (bài *mock-order-client*).** Chỉ các test mẫu hiển thị chi tiết; các test còn lại chỉ báo đúng/sai.

Viết server **đặt hàng** chạy bằng `./server <cổng>`, phục vụ **đồng thời tối đa 32 client**. Khách hàng đăng nhập,
xem danh sách sản phẩm và đặt mua. Dữ liệu khai báo thẳng trong chương trình, không đọc/ghi tệp, và trở về ban đầu mỗi
khi khởi động lại server.

| Mã | Tên | Đơn giá (VNĐ) | Tồn kho ban đầu |
|---|---|---|---|
| `P01` | `Mouse` | 100000 | 10 |
| `P02` | `Keyboard` | 200000 | 20 |
| `P03` | `Monitor` | 2000000 | 5 |

Tài khoản hợp lệ: `user01`, `user02`, …, `user32` (không có mật khẩu).

Được dùng bất kỳ kỹ thuật nào trong code mẫu: `select`, đa luồng (nhớ mutex), v.v.

## Kết nối
- Còn chỗ (đang có ít hơn 32 client): gửi `200 OK`. Ngược lại gửi `503 SERVER_BUSY` rồi đóng kết nối đó.
- Client rời đi (bằng `QUIT` hoặc đóng đột ngột) thì giải phóng chỗ. Kho **không** được hoàn lại.
- Kết nối mới luôn ở trạng thái **chưa đăng nhập**, kể cả khi dùng lại chỗ của client cũ. Trạng thái đăng nhập là
  riêng của **từng kết nối**; nhiều kết nối được dùng chung một tài khoản.

## Giao thức
Mỗi yêu cầu và mỗi dòng phản hồi kết thúc bằng `\n`. Client chờ nhận hết phản hồi trước khi gửi lệnh tiếp theo
(nhưng bộ chấm vẫn có thể gửi dồn nhiều lệnh một lúc, hãy xử lý đúng).

| Lệnh | Phản hồi thành công |
|---|---|
| `LOGIN <tên>` | `200 OK` |
| `LIST` | `200 OK`, rồi mỗi sản phẩm một dòng `mã\|tên\|đơn giá\|tồn kho`, rồi dòng `END` |
| `ORDER <mã> <số lượng>` | `200 OK <tổng tiền>`, tồn kho giảm đi đúng số lượng |
| `QUIT` | `200 OK`, rồi đóng kết nối |

`LIST` và `ORDER` chỉ dùng được sau khi đăng nhập. `LIST` luôn liệt kê đủ ba sản phẩm theo thứ tự `P01`, `P02`,
`P03` với tồn kho **hiện tại** (kể cả khi bằng 0). Tổng tiền = đơn giá × số lượng.

## Mã lỗi

| Phản hồi | Trường hợp |
|---|---|
| `400 BAD_REQUEST` | Lệnh không tồn tại, dòng trống, sai số thành phần, số lượng không hợp lệ |
| `401 NOT_LOGGED_IN` | `LIST` / `ORDER` khi chưa đăng nhập |
| `403 INVALID_ACCOUNT` | `LOGIN` với tên không phải `user01`…`user32` |
| `404 PRODUCT_NOT_FOUND` | `ORDER` với mã sản phẩm không tồn tại |
| `409 INSUFFICIENT_STOCK` | `ORDER` với số lượng lớn hơn tồn kho hiện tại (kể cả khi hết hàng) |
| `503 SERVER_BUSY` | Đã đủ 32 kết nối; đóng kết nối mới |

Thứ tự kiểm tra của `ORDER`: `400` → `401` → `404` → `409`. Lỗi thì **không** thay đổi dữ liệu.

## Ví dụ

```
S: 200 OK
C: LOGIN user01
S: 200 OK
C: LIST
S: 200 OK
   P01|Mouse|100000|10
   P02|Keyboard|200000|20
   P03|Monitor|2000000|5
   END
C: ORDER P01 2
S: 200 OK 200000
C: ORDER P01 20
S: 409 INSUFFICIENT_STOCK
C: QUIT
S: 200 OK
```

## Ràng buộc (test ẩn kiểm tra đúng các điều này)
- Các thành phần của lệnh cách nhau bằng dấu cách (test không dùng nhiều dấu cách liền nhau hay tab). Tên lệnh và mã
  sản phẩm phân biệt hoa thường. Mỗi dòng tối đa 1000 byte, có thể kết thúc bằng `\r\n` (bỏ `\r` cuối dòng).
- Tên hợp lệ: đúng `user` + hai chữ số từ `01` đến `32`.
- Số lượng hợp lệ: 1–9 chữ số thập phân (không dấu, không chữ khác), **giá trị ≥ 1**, cho phép số 0 đứng đầu.
  `0`, `-1`, `1x`, chuỗi rỗng, chuỗi ≥ 10 chữ số đều là `400`. Số lượng hợp lệ nhưng lớn hơn tồn kho là `409`.
- `LOGIN` sai (`403`) không đổi trạng thái đăng nhập hiện có; `LOGIN` đúng khi đã đăng nhập chỉ đổi tài khoản.
- `QUIT` dùng được khi chưa đăng nhập. `QUIT x`, `LIST x`... (thừa thành phần) là `400`.
- Lệnh có thể bị cắt vụn từng byte, hoặc hàng chục lệnh dính nhau trong một lần gửi.
- Nhiều client có thể **cùng lúc** mua cùng một mặt hàng: tồn kho không bao giờ âm và không mất cập nhật
  (tồn kho cuối = tồn kho đầu − tổng số lượng đã bán thành công).
- Client có thể mất kết nối đột ngột (RST) sau khi đã đọc hết phản hồi; chương trình chạy với giới hạn 256 file
  descriptor, bộ chấm cho 300 lượt kết nối-ngắt liên tiếp.
- Client im lặng hoặc gửi dở lệnh không được làm treo client khác.

## Bài khởi động
- *order-engine* (xử lý lệnh, chưa có mạng): phần logic `400/401/403/404/409` và tổng tiền.
- *kv-max-n*: server TCP tối đa N client dùng chung dữ liệu.
