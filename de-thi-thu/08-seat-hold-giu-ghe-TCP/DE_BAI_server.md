<!-- Bài SurfNeP: mock-seat-hold-tcp · server · 120 phút -->
<!-- Lời giải: server.c cùng thư mục — AC toàn bộ test trên judge cục bộ -->

# Thi thử 10: Giữ ghế máy bay có thời hạn qua TCP Socket (server)

> **Thời gian: 120 phút.** Chỉ các test mẫu hiển thị chi tiết; các test còn lại chỉ báo đúng/sai.

Xây dựng chương trình Server bằng C sử dụng TCP Socket cho **hệ thống giữ ghế máy bay**. Khách chọn ghế, server **giữ ghế trong T giây** để khách thanh toán;
không thanh toán kịp thì ghế **tự trả lại** cho người khác. Server chạy bằng:

```
./server <cổng> <T>
```

`T` (1 ≤ T ≤ 3600) là **số giây giữ ghế**. Bộ chấm chạy với `T = 2`, `T = 3` và `T = 3600`.

Danh sách username/password khai báo sẵn: **`user01` … `user32`**, mật khẩu của tất cả là **`123456`**. Server phải hỗ trợ **tối đa 32 client đồng thời** bằng pthread,
`select()`, `poll()` hoặc tương đương (dùng pthread thì nhớ mutex). Không đọc/ghi tệp; mọi dữ liệu trở về ban đầu mỗi khi khởi động lại server.

## Chuyến bay (khai báo thẳng trong chương trình)

| Chuyến | Ghế (theo đúng thứ tự này) |
|---|---|
| `VN101` | `1A 1B 1C 2A 2B 2C 3A 3B 3C` |
| `VJ202` | `1A 1B 2A 2B` |

**Tên ghế** hợp lệ về cú pháp là một chữ số `1`–`9` rồi một chữ cái in hoa `A`–`Z` (`1A`, `9Z`; còn `0A`, `1a`, `A1`, `11`, `1AB` là sai cú pháp). Ghế đúng cú pháp nhưng
không có trên chuyến đó (ví dụ `3A` trên `VJ202`, `9Z`) thì **không tồn tại**. Cùng một tên ghế trên hai chuyến là hai ghế khác nhau.

## Giao thức

Client gửi `COMMAND [PARAMETER...]`, server trả về `<CODE> <STATUS> [PAYLOAD]`. Mỗi yêu cầu và mỗi phản hồi là **một dòng** kết thúc bằng `\n`. **Server không gửi lời chào**:
client gửi lệnh trước, server chỉ trả lời. Client chờ nhận phản hồi rồi mới gửi lệnh tiếp (nhưng bộ chấm vẫn có thể gửi dồn nhiều lệnh một lúc, hãy xử lý đúng).

| Lệnh | Chức năng |
|---|---|
| `LOGIN <user> <pass>` | Đăng nhập |
| `SEATS <chuyến>` | Xem các ghế còn sẵn của một chuyến |
| `HOLD <chuyến> <ghế>[,<ghế>…]` | Giữ 1–4 ghế (một lượt giữ) |
| `PAY <mã lượt giữ>` | Thanh toán một lượt giữ |
| `RELEASE <mã lượt giữ>` | Nhả một lượt giữ chưa thanh toán |
| `MYHOLDS` | Xem các lượt giữ của mình |
| `QUIT` | Thoát |

| Code | Status | Ý nghĩa |
|---|---|---|
| 200 | OK | Thành công |
| 400 | BAD_REQUEST | Lệnh/tham số không hợp lệ |
| 401 | UNAUTHORIZED | Chưa đăng nhập hoặc sai thông tin đăng nhập |
| 409 | CONFLICT | Không thể thực hiện do trạng thái hiện tại |
| 500 | SERVER_ERROR | Lỗi Server |

Ví dụ trong đề (`user01` và `user02` ở hai client khác nhau, đã đăng nhập):

```
C1: HOLD VJ202 1A,1B
S : 200 OK H1
C2: HOLD VJ202 1B
S : 409 CONFLICT SEAT_UNAVAILABLE
C2: HOLD VJ202 2A
S : 200 OK H2
C1: SEATS VJ202
S : 200 OK 2B
C1: PAY H1
S : 200 OK H1 PAID
C2: MYHOLDS
S : 200 OK H2:HELD
   ... (T giây trôi qua mà C2 không thanh toán) ...
C1: SEATS VJ202
S : 200 OK 2A,2B
C2: PAY H2
S : 409 CONFLICT HOLD_EXPIRED
```

## Yêu cầu của đề gốc

- Phải `LOGIN` trước khi dùng các lệnh khác. Một tài khoản chỉ đăng nhập trên **một client**.
- Hai khách **không bao giờ** giữ cùng một ghế: nhiều client cùng `HOLD` một ghế thì **chỉ một** client thành công. `HOLD` nhiều ghế thì **hoặc giữ đủ tất cả hoặc không giữ ghế nào**.
- Mỗi khách chỉ có tối đa **2 lượt giữ chưa thanh toán** cùng lúc.
- Lượt giữ chưa thanh toán **tự hết hạn sau T giây**; lượt đã thanh toán thì ghế thuộc về khách mãi mãi.
- Khi client rời đi (`QUIT` hoặc mất kết nối), các lượt giữ **chưa thanh toán** của họ được trả lại ngay.
- Server xử lý tối đa 32 client đồng thời.

## Quy định chi tiết của bài này (đề gốc để ngỏ, bộ chấm kiểm tra đúng các điều này)

### Lượt giữ ghế

Mỗi lệnh `HOLD` thành công tạo một **lượt giữ** mang mã `H1`, `H2`, … (đếm chung cho mọi khách, chỉ tăng khi tạo thành công; tối đa 20 000 lượt trong một lần chạy server). Mã lượt giữ hợp lệ về cú
pháp là `H` + 1–5 chữ số, **không** bắt đầu bằng `0` (`H1`, `H12345` đúng; `H0`, `H01`, `H123456`, `h1`, `H` sai). Lượt giữ có trạng thái:

```
HELD ──PAY──► PAID
  │
  ├─RELEASE─► (biến mất)
  ├─ hết hạn ─► EXPIRED
  └─ chủ rời đi ─► (biến mất)
```

- `HELD`: ghế đang bị giữ, **hết hạn sau T giây tính từ lúc server xử lý lệnh `HOLD`**.
- `PAID`: đã trả tiền, ghế thuộc về khách mãi mãi (không hết hạn, và **vẫn còn** sau khi khách rời đi).
- `EXPIRED`: quá hạn T giây mà chưa `PAY`. Ghế đã được nhả, nhưng lượt giữ vẫn còn trong `MYHOLDS` để khách biết (và **vẫn còn** sau khi khách rời đi).
- Hết hạn tính theo **thời gian thực**, không phụ thuộc có ai gửi lệnh hay không: lượt giữ quá hạn là `EXPIRED` ngay cả khi suốt T giây chẳng có lệnh nào tới. (Server chỉ cần đúng ở lúc
  xử lý lệnh kế tiếp; kể cả khi khách rời đi ngay sau đó, lượt đã quá hạn là `EXPIRED`, không phải `HELD`.) Đồng hồ phải có độ phân giải dưới 1 giây (`clock_gettime`, `gettimeofday`),
  **không dùng `time()`**.
- Ghế **không có sẵn** nếu nằm trong một lượt giữ `HELD` hoặc `PAID` (của bất kỳ khách nào).
- Bộ chấm chỉ kiểm tra ở các thời điểm cách mốc hết hạn ít nhất 0,4 giây (ví dụ với `T = 2`: lượt giữ còn ở 1,2 giây và đã hết ở 2,4 giây).

### Phản hồi thành công

| Lệnh | Phản hồi |
|---|---|
| `LOGIN <user> <pass>` | `200 OK` |
| `SEATS <chuyến>` | `200 OK 1A,1B,…` — các ghế **còn sẵn**, theo thứ tự ở bảng trên, **một dòng**, không có dấu cách trong payload; không còn ghế nào thì `200 OK NONE` |
| `HOLD <chuyến> <ghế>[,<ghế>…]` | `200 OK H<k>`: giữ **tất cả** các ghế trong danh sách (1–4 ghế, không trùng nhau, không phần tử rỗng, đều tồn tại trên chuyến) |
| `PAY <mã>` | `200 OK H<k> PAID` |
| `RELEASE <mã>` | `200 OK H<k>`: lượt giữ `HELD` biến mất hẳn, ghế được nhả |
| `MYHOLDS` | `200 OK H1:HELD,H3:PAID,…` — các lượt giữ **của người gửi** theo thứ tự mã, gồm `HELD`, `PAID`, `EXPIRED`; chưa có lượt nào thì `200 OK NONE` |
| `QUIT` | `200 OK`, rồi đóng kết nối (dùng được cả khi chưa đăng nhập) |

### Phản hồi lỗi

| Phản hồi | Trường hợp |
|---|---|
| `400 BAD_REQUEST` | Lệnh không tồn tại (phân biệt hoa thường), dòng trống, sai số thành phần (kể cả thừa), danh sách ghế sai cú pháp (quá 4 ghế, trùng, phần tử rỗng, sai tên), mã lượt giữ sai cú pháp |
| `401 UNAUTHORIZED BAD_CREDENTIALS` | `LOGIN` sai tên đăng nhập hoặc sai mật khẩu |
| `401 UNAUTHORIZED NOT_LOGGED_IN` | `SEATS` / `HOLD` / `PAY` / `RELEASE` / `MYHOLDS` khi chưa đăng nhập |
| `409 CONFLICT ALREADY_LOGGED_IN` | `LOGIN` đúng nhưng **kết nối này** đã đăng nhập rồi |
| `409 CONFLICT ACCOUNT_IN_USE` | `LOGIN` đúng nhưng tài khoản đang đăng nhập ở **kết nối khác** |
| `409 CONFLICT FLIGHT_NOT_FOUND` | `SEATS`, `HOLD` với chuyến không phải `VN101` / `VJ202` (phân biệt hoa thường) |
| `409 CONFLICT SEAT_NOT_FOUND` | `HOLD` có ít nhất một ghế không tồn tại trên chuyến |
| `409 CONFLICT TOO_MANY_HOLDS` | `HOLD` khi người gửi đã có **2 lượt `HELD`** (lượt `PAID`, `EXPIRED` không tính) |
| `409 CONFLICT SEAT_UNAVAILABLE` | `HOLD` có ít nhất một ghế đã bị giữ hoặc đã bán (không giữ ghế nào) |
| `409 CONFLICT HOLD_NOT_FOUND` | `PAY`, `RELEASE` với mã chưa tồn tại, đã `RELEASE`, đã biến mất khi chủ rời đi, hoặc là lượt giữ của khách khác |
| `409 CONFLICT ALREADY_PAID` | `PAY` hoặc `RELEASE` lượt giữ đã `PAID` |
| `409 CONFLICT HOLD_EXPIRED` | `PAY` hoặc `RELEASE` lượt giữ đã `EXPIRED` |
| `500 SERVER_ERROR SERVER_BUSY` | Đã có đủ 32 kết nối: server gửi dòng này **ngay khi kết nối tới** rồi đóng kết nối đó |

Lỗi thì **không** thay đổi dữ liệu.

### Thứ tự kiểm tra

- `LOGIN`: `400` → `401 BAD_CREDENTIALS` → `409 ALREADY_LOGGED_IN` → `409 ACCOUNT_IN_USE`.
- `HOLD`: `400` → `401` → `FLIGHT_NOT_FOUND` → `SEAT_NOT_FOUND` → `TOO_MANY_HOLDS` → `SEAT_UNAVAILABLE`.
- `PAY`, `RELEASE`: `400` → `401` → `HOLD_NOT_FOUND` → `ALREADY_PAID` → `HOLD_EXPIRED`.
- `SEATS`: `400` → `401` → `FLIGHT_NOT_FOUND`. `MYHOLDS`: `400` → `401`.

### Ràng buộc khác

- Tên đăng nhập hợp lệ là `user01`…`user32` **viết đúng cả chuỗi** (`user1`, `user001`, `User01`, `user00`, `user33` là sai). Mật khẩu phải khớp cả chuỗi.
- Các thành phần cách nhau bằng dấu cách; bộ chấm có thể chèn dấu cách thừa ở đầu, cuối hoặc giữa các thành phần (hãy bỏ qua); **tab không phải dấu cách**. Mỗi dòng tối đa 1000 byte,
  có thể kết thúc bằng `\r\n`.
- Đăng nhập là của **từng kết nối**; trạng thái ghế và các lượt giữ là **chung**.
- Client rời đi (`QUIT`, đóng đột ngột, hoặc bị reset) thì giải phóng **cả chỗ trong 32 client, tài khoản và các lượt `HELD`** ngay; kết nối mới có thể đăng nhập lại đúng tài khoản đó.
- Lệnh có thể bị cắt vụn từng byte, hoặc nhiều lệnh dính nhau trong một lần gửi. Client im lặng hoặc gửi dở lệnh không được làm treo client khác. Server không được gửi gì trước khi client gửi lệnh.
- Nhiều client **cùng lúc** `HOLD` một ghế: đúng một client nhận `200 OK H<k>`, các client còn lại nhận `409 CONFLICT SEAT_UNAVAILABLE`. Nhiều kết nối cùng `LOGIN` một tài khoản: đúng một kết nối thành công.
- Chương trình chạy với giới hạn 256 file descriptor, bộ chấm cho 300 lượt kết nối-ngắt liên tiếp.

## Chỗ khác so với Thi thử 8–9
- Có **thời gian**: một tài nguyên bị giữ phải **tự được trả lại** sau T giây dù chủ của nó vẫn đang kết nối và im lặng. Cần đồng hồ có độ phân giải dưới 1 giây.
- Một lệnh có thể chiếm **nhiều** tài nguyên một lúc (`HOLD 1A,1B,1C`) và phải **nguyên tử**: không bao giờ để lại tình trạng giữ dở.
- Ngắt kết nối trả lại các lượt **chưa thanh toán** nhưng **không** thu hồi lượt đã thanh toán.
