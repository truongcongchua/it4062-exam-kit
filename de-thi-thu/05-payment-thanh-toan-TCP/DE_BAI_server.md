<!-- Bài SurfNeP: mock-payment-tcp · server · 120 phút -->
<!-- Lời giải: server.c cùng thư mục — AC toàn bộ test trên judge cục bộ -->

# Thi thử 9: Cổng thanh toán đơn hàng qua TCP Socket (server)

> **Thời gian: 120 phút cho cả server (bài này) và client (bài *mock-payment-client*).** Chỉ các test mẫu hiển thị chi tiết; các test còn lại chỉ báo đúng/sai.

Xây dựng chương trình Client–Server bằng C sử dụng TCP Socket cho **cửa hàng trực tuyến có cổng thanh toán**. Khách hàng tạo **đơn hàng**; sau đó
**cổng thanh toán** (ngân hàng) báo cho server biết khách đã trả tiền hay chưa. Server chạy bằng `./server <cổng>`.

Tài khoản khai báo sẵn trên server: **khách hàng** `user01` … `user32`, mật khẩu của tất cả là **`123456`**; và **cổng thanh toán** `bank`, mật khẩu **`bank123`**.
Server phải hỗ trợ **tối đa 32 client đồng thời** bằng pthread, `select()`, `poll()` hoặc tương đương (dùng pthread thì nhớ mutex). Không đọc/ghi tệp; mọi dữ liệu
trở về ban đầu mỗi khi khởi động lại server.

Đề bài này mô phỏng đúng tình huống của hệ thống đặt vé máy bay: ngân hàng có thể báo kết quả thanh toán **nhiều lần** (mạng chập chờn nên gửi lại), và hệ thống
chỉ được ghi nhận **một lần**; còn đơn của khách vẫn tồn tại khi khách đã rời đi.

## Giao thức

Client gửi `COMMAND [PARAMETER...]`, server trả về `<CODE> <STATUS> [PAYLOAD]`. Mỗi yêu cầu và mỗi phản hồi là **một dòng** kết thúc bằng `\n`.
**Server không gửi lời chào**: client gửi lệnh trước, server chỉ trả lời. Client chờ nhận phản hồi rồi mới gửi lệnh tiếp (nhưng bộ chấm vẫn có thể gửi dồn
nhiều lệnh một lúc, hãy xử lý đúng).

| Lệnh | Ai được dùng | Chức năng |
|---|---|---|
| `LOGIN <user> <pass>` | mọi người | Đăng nhập |
| `ORDER <số tiền>` | khách | Tạo đơn mới |
| `STATUS <mã đơn>` | chủ đơn hoặc `bank` | Xem trạng thái một đơn |
| `LIST` | khách | Xem các đơn của mình |
| `CANCEL <mã đơn>` | chủ đơn | Hủy đơn chưa thanh toán |
| `CONFIRM <mã đơn> <số tiền> <SUCCESS\|FAIL>` | chỉ `bank` | Báo kết quả thanh toán của một đơn |
| `QUIT` | mọi người | Thoát |

| Code | Status | Ý nghĩa |
|---|---|---|
| 200 | OK | Thành công |
| 400 | BAD_REQUEST | Lệnh/tham số không hợp lệ |
| 401 | UNAUTHORIZED | Chưa đăng nhập, sai thông tin đăng nhập, hoặc không đủ quyền |
| 409 | CONFLICT | Không thể thực hiện do trạng thái hiện tại |
| 500 | SERVER_ERROR | Lỗi Server |

Ví dụ trong đề:

```
C1: LOGIN user01 123456
S : 200 OK
C1: ORDER 150000
S : 200 OK ORD0001
C1: STATUS ORD0001
S : 200 OK ORD0001 PENDING 150000
C2: LOGIN bank bank123
S : 200 OK
C2: CONFIRM ORD0001 150000 SUCCESS
S : 200 OK ORD0001 PAID
C2: CONFIRM ORD0001 150000 SUCCESS
S : 200 OK ORD0001 PAID ALREADY
C1: LIST
S : 200 OK ORD0001:PAID
```

## Yêu cầu của đề gốc

- Phải `LOGIN` trước khi dùng các lệnh khác. Một tài khoản chỉ đăng nhập trên **một client**.
- Đơn hàng thuộc về khách tạo ra nó. Khách chỉ xem và hủy được đơn **của mình**; `bank` xem được mọi đơn nhưng không tạo hay hủy đơn.
- Server xử lý tối đa 32 client đồng thời. Mã đơn do server cấp, **không bao giờ trùng nhau** dù nhiều khách tạo đơn cùng lúc.
- Đơn **không bị xóa** khi khách `QUIT` hay mất kết nối: đăng nhập lại là thấy đơn của mình (`bank` xác nhận được cả khi khách đã rời đi).

## Quy định chi tiết của bài này (đề gốc để ngỏ, bộ chấm kiểm tra đúng các điều này)

### Đơn hàng

Đơn mang mã `ORD0001`, `ORD0002`, … theo thứ tự tạo, **đánh số chung cho mọi khách** (đơn đầu tiên của cả hệ thống là `ORD0001`); mã gồm `ORD` và **đúng 4 chữ số**;
tối đa 9999 đơn. Mỗi đơn có chủ, số tiền và trạng thái:

```
PENDING ──CONFIRM SUCCESS──► PAID
   │  ├────CONFIRM FAIL────► FAILED
   └────────CANCEL─────────► CANCELLED
```

**Số tiền** là 1–9 chữ số thập phân, giá trị ≥ 1, cho phép số 0 đứng đầu (`01000` là 1000); khi in, viết dạng thập phân chuẩn. **Mã đơn trong lệnh** phải là `ORD` + đúng 4
chữ số (`ORD1`, `ord0001`, `ORD00001` sai cú pháp); `ORD0000` đúng cú pháp nhưng không có đơn nào mang mã đó.

### Phản hồi thành công

| Lệnh | Phản hồi |
|---|---|
| `LOGIN <user> <pass>` | `200 OK` |
| `ORDER <số tiền>` | `200 OK <mã đơn>`: đơn mới, trạng thái `PENDING`, chủ là người gửi |
| `STATUS <mã>` | `200 OK <mã> <trạng thái> <số tiền>` |
| `LIST` | `200 OK <mã>:<trạng thái>,<mã>:<trạng thái>,…` — **một dòng**, các đơn **của người gửi** theo thứ tự tạo, không có dấu cách trong payload; chưa có đơn nào thì `200 OK NONE` |
| `CANCEL <mã>` | `200 OK <mã> CANCELLED` (chỉ khi đơn đang `PENDING`) |
| `CONFIRM <mã> <số tiền> <SUCCESS\|FAIL>` | xem bên dưới |
| `QUIT` | `200 OK`, rồi đóng kết nối (dùng được cả khi chưa đăng nhập) |

`CONFIRM` là cổng thanh toán báo kết quả: `SUCCESS` (khách đã trả đủ) hoặc `FAIL` (thanh toán thất bại), kèm **số tiền** nó đã thu:

- Đơn đang `PENDING`, số tiền khớp: `SUCCESS` → đơn thành `PAID`, trả `200 OK <mã> PAID`; `FAIL` → đơn thành `FAILED`, trả `200 OK <mã> FAILED`.
- Đơn **đã** `PAID` mà `bank` báo lại `SUCCESS` (hoặc đã `FAILED` mà báo lại `FAIL`), số tiền khớp: **không đổi gì**, trả `200 OK <mã> PAID ALREADY` (hoặc `200 OK <mã> FAILED ALREADY`).
  Đây là **xác nhận lặp**.
- Mọi trường hợp còn lại đơn không đổi, xem bảng lỗi.

### Phản hồi lỗi

| Phản hồi | Trường hợp |
|---|---|
| `400 BAD_REQUEST` | Lệnh không tồn tại (phân biệt hoa thường), dòng trống, sai số thành phần (kể cả thừa), số tiền / mã đơn sai cú pháp, kết quả không phải đúng `SUCCESS` hay `FAIL` |
| `401 UNAUTHORIZED BAD_CREDENTIALS` | `LOGIN` sai tên đăng nhập hoặc sai mật khẩu (`bank` dùng `bank123`, khách dùng `123456`) |
| `401 UNAUTHORIZED NOT_LOGGED_IN` | `ORDER` / `STATUS` / `LIST` / `CANCEL` / `CONFIRM` khi chưa đăng nhập |
| `401 UNAUTHORIZED FORBIDDEN` | Khách gửi `CONFIRM`; `bank` gửi `ORDER`, `LIST` hoặc `CANCEL` |
| `409 CONFLICT ALREADY_LOGGED_IN` | `LOGIN` đúng nhưng **kết nối này** đã đăng nhập rồi |
| `409 CONFLICT ACCOUNT_IN_USE` | `LOGIN` đúng nhưng tài khoản đang đăng nhập ở **kết nối khác** |
| `409 CONFLICT ORDER_NOT_FOUND` | Mã đúng cú pháp nhưng chưa có đơn đó (`STATUS`, `CANCEL`, `CONFIRM`) |
| `409 CONFLICT NOT_YOUR_ORDER` | Khách `STATUS` hoặc `CANCEL` đơn của **khách khác** |
| `409 CONFLICT AMOUNT_MISMATCH` | `CONFIRM` với số tiền khác số tiền của đơn (đơn giữ nguyên, kể cả khi đơn đã ở trạng thái cuối) |
| `409 CONFLICT ALREADY_FINAL` | `CANCEL` đơn không còn `PENDING`; hoặc `CONFIRM` khi đơn đã ở trạng thái cuối mà **kết quả không trùng** (ví dụ `PAID` rồi nhưng báo `FAIL`; hoặc đơn `CANCELLED` với bất kỳ kết quả nào) |
| `500 SERVER_ERROR SERVER_BUSY` | Đã có đủ 32 kết nối: server gửi dòng này **ngay khi kết nối tới** rồi đóng kết nối đó |

Lỗi thì **không** thay đổi dữ liệu.

### Thứ tự kiểm tra

- `LOGIN`: `400` → `401 BAD_CREDENTIALS` → `409 ALREADY_LOGGED_IN` → `409 ACCOUNT_IN_USE`.
- Các lệnh còn lại: `400` → `401 NOT_LOGGED_IN` → `401 FORBIDDEN` → `409 ORDER_NOT_FOUND` → `409 NOT_YOUR_ORDER` (`STATUS`, `CANCEL`) → `409 AMOUNT_MISMATCH` (`CONFIRM`) → `409 ALREADY_FINAL`.

### Ràng buộc khác

- Tên đăng nhập hợp lệ là `user01`…`user32` **viết đúng cả chuỗi** (`user1`, `user001`, `User01`, `user00`, `user33`, `Bank` là sai). Mật khẩu phải khớp cả chuỗi.
- Các thành phần cách nhau bằng dấu cách; bộ chấm có thể chèn dấu cách thừa ở đầu, cuối hoặc giữa các thành phần (hãy bỏ qua); **tab không phải dấu cách**.
  Mỗi dòng tối đa 1000 byte, có thể kết thúc bằng `\r\n`.
- Đăng nhập là của **từng kết nối**; đơn hàng là **chung** và còn mãi (cho tới khi server tắt).
- Client rời đi (`QUIT`, đóng đột ngột, hoặc bị reset) thì giải phóng **cả chỗ trong 32 client lẫn tài khoản** ngay; kết nối mới đăng nhập lại được đúng tài khoản đó.
- Lệnh có thể bị cắt vụn từng byte, hoặc nhiều lệnh dính nhau trong một lần gửi. Client im lặng hoặc gửi dở lệnh không được làm treo client khác. Server không được gửi gì trước khi client gửi lệnh.
- Nhiều khách **cùng lúc** `ORDER`: mọi đơn nhận mã khác nhau, liên tục từ `ORD0001`. Nhiều kết nối cùng `LOGIN` một tài khoản: đúng một kết nối thành công.
- Chương trình chạy với giới hạn 256 file descriptor, bộ chấm cho 300 lượt kết nối-ngắt liên tiếp.

## Chỗ khác so với Thi thử 8 (bãi đỗ xe)
- Trong thi thử 8, ngắt kết nối **trả lại** tài nguyên (vị trí đỗ). Ở đây ngược lại: **đơn hàng còn mãi** sau khi khách rời đi; chỉ tài khoản đăng nhập được trả.
- Có **hai vai trò** (khách và `bank`) với quyền khác nhau, và một thao tác (`CONFIRM`) phải **xử lý lặp một cách vô hại**.
