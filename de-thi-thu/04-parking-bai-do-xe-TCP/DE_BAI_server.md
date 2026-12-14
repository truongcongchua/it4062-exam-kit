<!-- Bài SurfNeP: mock-parking-tcp · server · 120 phút -->
<!-- Lời giải: server.c cùng thư mục — AC toàn bộ test trên judge cục bộ -->

# Thi thử 8: Bãi đỗ xe qua TCP Socket (server)

> **Thời gian: 120 phút cho cả server (bài này) và client (bài *mock-parking-client*).** Chỉ các test mẫu hiển thị chi tiết; các test còn lại chỉ báo đúng/sai.

Xây dựng chương trình Client–Server bằng C sử dụng TCP Socket quản lý **bãi đỗ xe gồm 20 vị trí (1–20)**. Mỗi vị trí có
trạng thái `FREE` hoặc `OCCUPIED`. Server chạy bằng `./server <cổng>`.

Danh sách username/password được khởi tạo sẵn trên server: **`user01` … `user32`**, mật khẩu của tất cả là **`123456`**.
Server phải hỗ trợ **tối đa 32 client đồng thời** bằng pthread, `select()`, `poll()` hoặc tương đương (dùng pthread thì
nhớ mutex). Không đọc/ghi tệp; mọi dữ liệu trở về ban đầu mỗi khi khởi động lại server.

## Giao thức

Client gửi `COMMAND [PARAMETER...]`, server trả về `<CODE> <STATUS> [PAYLOAD]`. Mỗi yêu cầu và mỗi phản hồi là **một
dòng** kết thúc bằng `\n`. **Server không gửi lời chào**: client gửi lệnh trước, server chỉ trả lời. Client chờ nhận
phản hồi rồi mới gửi lệnh tiếp theo (nhưng bộ chấm vẫn có thể gửi dồn nhiều lệnh một lúc, hãy xử lý đúng).

| Lệnh | Chức năng |
|---|---|
| `LOGIN <user> <pass>` | Đăng nhập |
| `LIST` | Xem danh sách vị trí |
| `PARK <slot>` | Chiếm vị trí |
| `LEAVE <slot>` | Trả vị trí |
| `MY_SLOT` | Xem vị trí đang chiếm |
| `QUIT` | Thoát |

| Code | Status | Ý nghĩa |
|---|---|---|
| 200 | OK | Thành công |
| 400 | BAD_REQUEST | Lệnh/tham số không hợp lệ |
| 401 | UNAUTHORIZED | Lỗi đăng nhập/chưa đăng nhập |
| 409 | CONFLICT | Không thể thực hiện do trạng thái hiện tại |
| 500 | SERVER_ERROR | Lỗi Server |

Ví dụ trong đề:

```
C: LOGIN user01 123456
S: 200 OK
C: PARK 5
S: 200 OK 5
C: LIST
S: 200 OK 1:FREE,2:FREE,3:FREE,4:FREE,5:OCCUPIED,6:FREE,...,20:FREE
C: MY_SLOT
S: 200 OK 5
C: LEAVE 5
S: 200 OK 5
```

Nếu một client **khác** (đã đăng nhập) gửi `PARK 5` khi `user01` đang giữ vị trí 5 thì nhận
`409 CONFLICT SLOT_OCCUPIED`; chính `user01` gửi lại `PARK 5` (hay `PARK` vị trí khác) thì nhận
`409 CONFLICT ALREADY_PARKED` vì mỗi tài khoản chỉ được chiếm một vị trí.

## Yêu cầu của đề gốc

- Phải `LOGIN` trước khi thao tác với bãi xe.
- Một tài khoản chỉ đăng nhập trên **một client** và chỉ được chiếm **một vị trí**.
- Client chỉ được `LEAVE` vị trí **của mình**.
- Khi `QUIT` hoặc **mất kết nối**, server phải giải phóng tài khoản và vị trí.
- Server xử lý tối đa 32 client đồng thời.
- Khi nhiều client cùng `PARK` một vị trí, **chỉ một** client được thành công.

## Quy định chi tiết của bài này (đề gốc để ngỏ, bộ chấm kiểm tra đúng các điều này)

### Phản hồi cụ thể

| Lệnh | Phản hồi thành công |
|---|---|
| `LOGIN <user> <pass>` | `200 OK` |
| `LIST` | `200 OK 1:FREE,2:OCCUPIED,...,20:FREE` — **một dòng**, đủ 20 phần tử theo thứ tự 1→20, ngăn cách bằng dấu phẩy, **không có dấu cách** trong payload |
| `PARK <slot>` | `200 OK <slot>` (số vị trí viết dạng thập phân chuẩn, `PARK 05` trả `200 OK 5`) |
| `LEAVE <slot>` | `200 OK <slot>` |
| `MY_SLOT` | `200 OK <slot>`; chưa chiếm vị trí nào thì `200 OK NONE` |
| `QUIT` | `200 OK`, rồi đóng kết nối (dùng được cả khi chưa đăng nhập) |

### Phản hồi lỗi

| Phản hồi | Trường hợp |
|---|---|
| `400 BAD_REQUEST` | Lệnh không tồn tại (phân biệt hoa thường), dòng trống, sai số thành phần (kể cả thừa), `<slot>` không hợp lệ |
| `401 UNAUTHORIZED BAD_CREDENTIALS` | `LOGIN` sai tên đăng nhập hoặc sai mật khẩu |
| `401 UNAUTHORIZED NOT_LOGGED_IN` | `LIST` / `PARK` / `LEAVE` / `MY_SLOT` khi chưa đăng nhập |
| `409 CONFLICT ALREADY_LOGGED_IN` | `LOGIN` đúng nhưng **kết nối này** đã đăng nhập rồi (không đổi tài khoản giữa chừng) |
| `409 CONFLICT ACCOUNT_IN_USE` | `LOGIN` đúng nhưng tài khoản đang đăng nhập ở **kết nối khác** |
| `409 CONFLICT ALREADY_PARKED` | `PARK` khi tài khoản đã chiếm một vị trí (kể cả chính vị trí đó) |
| `409 CONFLICT SLOT_OCCUPIED` | `PARK` vị trí đang có người chiếm |
| `409 CONFLICT SLOT_FREE` | `LEAVE` vị trí đang trống |
| `409 CONFLICT NOT_YOUR_SLOT` | `LEAVE` vị trí đang do **tài khoản khác** chiếm |
| `500 SERVER_ERROR SERVER_BUSY` | Đã có đủ 32 kết nối: server gửi dòng này **ngay khi kết nối tới** rồi đóng kết nối đó |

Lỗi thì **không** thay đổi dữ liệu.

### Thứ tự kiểm tra

- `LOGIN`: `400` → `401 BAD_CREDENTIALS` → `409 ALREADY_LOGGED_IN` → `409 ACCOUNT_IN_USE`.
- `PARK`: `400` → `401` → `409 ALREADY_PARKED` → `409 SLOT_OCCUPIED`.
- `LEAVE`: `400` → `401` → `409 SLOT_FREE` → `409 NOT_YOUR_SLOT`.
- `LIST`, `MY_SLOT`: `400` (thừa tham số) → `401`.

### Ràng buộc khác

- Tên đăng nhập hợp lệ là `user01`…`user32` **viết đúng cả chuỗi** (`user1`, `user001`, `User01`, `user00`, `user33` là sai).
  Mật khẩu phải khớp cả chuỗi.
- `<slot>` hợp lệ là chuỗi **1–3 chữ số thập phân** có giá trị **từ 1 đến 20**, cho phép số 0 đứng đầu (`5`, `05`,
  `005`, `20`). Còn lại (`0`, `21`, `0000`, `-1`, `+5`, `5x`, `1.0`) là `400`.
- Các thành phần cách nhau bằng dấu cách (test không dùng nhiều dấu cách liền nhau hay tab). Mỗi dòng tối đa 1000 byte,
  có thể kết thúc bằng `\r\n`.
- Đăng nhập và vị trí là của **từng kết nối**; trạng thái các vị trí là **chung** (client nào cũng thấy qua `LIST`).
- Client rời đi (`QUIT`, đóng đột ngột, hoặc bị reset) thì giải phóng **cả chỗ trong 32 client, tài khoản và vị trí
  đang chiếm** ngay; kết nối mới có thể đăng nhập lại đúng tài khoản đó và chiếm lại đúng vị trí đó.
- Lệnh có thể bị cắt vụn từng byte, hoặc nhiều lệnh dính nhau trong một lần gửi. Client im lặng hoặc gửi dở lệnh
  không được làm treo client khác. Server không được gửi gì trước khi client gửi lệnh.
- Nhiều client **cùng lúc** `PARK` một vị trí: đúng một client nhận `200 OK`, các client còn lại nhận
  `409 CONFLICT SLOT_OCCUPIED`. Nhiều kết nối cùng `LOGIN` một tài khoản: đúng một kết nối thành công.
- Chương trình chạy với giới hạn 256 file descriptor, bộ chấm cho 300 lượt kết nối-ngắt liên tiếp.

## Chỗ khác so với Thi thử 4–7
- **Không có lời chào**: client nói trước; kết nối thứ 33 nhận `500 SERVER_ERROR SERVER_BUSY` chứ không phải `503`.
- Một **tài nguyên dùng chung có tính loại trừ** (vị trí, và tài khoản đăng nhập) phải được trả lại khi client rời đi,
  kể cả khi mất kết nối đột ngột.
