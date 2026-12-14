<!-- Bài SurfNeP: mock-flight-tcp · server · 90 phút -->
<!-- Lời giải: server.c cùng thư mục — AC toàn bộ test trên judge cục bộ -->

# Thi thử 3: Đặt vé máy bay qua TCP

> **Thời gian: 90 phút.** Chỉ các test mẫu hiển thị chi tiết; các test còn lại chỉ báo đúng/sai.

Viết server bán vé máy bay hạng phổ thông: `./server <cổng> <N>`.
- `N` (1 ≤ N ≤ 50): số client **kết nối đồng thời** tối đa.
- Khi khởi động đọc ba tệp trong thư mục hiện hành: `flights.txt` (mỗi dòng
  `<mã> <hãng> <đi> <đến> <ngày> <giờ đi> <giờ đến> <giá ECO> <ghế ECO> <giá BUS> <ghế BUS>`, **chỉ dùng hạng ECO**),
  `accounts.txt` (`<user> <pass>` mỗi dòng) và `wallets.txt` (`<user> <số dư>` mỗi dòng).
  Mọi thay đổi chỉ cần giữ trong bộ nhớ.

Được dùng bất kỳ kỹ thuật nào trong code mẫu: `select`, đa luồng (nhớ mutex), v.v.

## Kết nối
- Đang có ít hơn `N` client: gửi `WELCOME`. Ngược lại gửi `FULL` và đóng kết nối đó.
- Client rời đi (bằng `QUIT` hoặc đóng đột ngột) thì giải phóng chỗ. **Vé đã mua vẫn giữ**, gắn với tài khoản.

## Lệnh (mỗi lệnh một dòng, bỏ `\r` cuối dòng; các thành phần cách nhau đúng một dấu cách)

| Lệnh | Điều kiện | Phản hồi |
|---|---|---|
| `LOGIN <user> <pass>` | đúng tên và mật khẩu | `OK <user>`; sai thì `FAIL` và **trạng thái đăng nhập cũ giữ nguyên**. Được đăng nhập lại để đổi tài khoản, và một tài khoản dùng được ở nhiều kết nối |
| `SEARCH <đi> <đến> <ngày>` | | `FLIGHTS <k>` rồi `k` dòng `<mã> <giờ đi> <giờ đến> <giá ECO>` cho các chuyến khớp đi/đến/ngày còn **ít nhất 1 ghế ECO**, theo thứ tự trong tệp |
| `BOOK <mã> <ngày>` | đã LOGIN | mua 1 vé ECO: `TICKET <id vé>` (id của **vé** vừa mua, vd `TICKET T0001`, không phải mã chuyến) · `NOT_FOUND` nếu `flights.txt` không có dòng nào khớp **cả** `<mã>` **và** `<ngày>` (một mã có thể bay nhiều ngày, mỗi (mã, ngày) là một chuyến riêng với số ghế riêng) · `NO_SEATS` nếu hết ghế ECO · `NO_MONEY` nếu số dư ví nhỏ hơn giá |
| `MYTICKETS` | đã LOGIN | `TICKETS <k>` rồi `k` dòng `<id> <mã> <ngày>` của **tài khoản** này, `id` tăng dần |
| `CANCEL <id>` | đã LOGIN | `REFUNDED <số tiền>` (hoàn đủ giá vé vào ví, trả ghế, vé biến mất) · `NOT_FOUND` nếu không có vé đó · `NOT_YOURS` nếu vé của tài khoản khác |
| `BALANCE` | đã LOGIN | `BALANCE <số dư>` |
| `QUIT` | | `BYE` rồi đóng |
| `BOOK`, `MYTICKETS`, `CANCEL`, `BALANCE` khi chưa LOGIN | | `LOGIN_FIRST` (kiểm tra **trước** cú pháp) |
| mọi thứ khác (sai tên lệnh, thiếu/thừa thành phần, dòng trống) | | `ERROR` |

`id` vé có dạng `T` + 4 chữ số, đánh số **toàn server** từ `T0001` theo thứ tự mua thành công, và **không bao giờ dùng lại**
(kể cả sau `CANCEL`). Số dư và giá là số nguyên.

## Phản hồi chi tiết theo từng trường hợp

Mọi phản hồi là **một dòng kết thúc bằng `\n`** (không gửi `\r`); `FLIGHTS` và `TICKETS` gửi thêm đúng `k` dòng, mỗi dòng
cũng kết thúc bằng `\n`. Mỗi lệnh nhận **đúng một** phản hồi, theo thứ tự lệnh gửi đến.

Server xét một dòng lệnh theo thứ tự sau, gặp điều kiện nào đầu tiên thì trả phản hồi đó:

1. Tên lệnh là `BOOK`/`MYTICKETS`/`CANCEL`/`BALANCE` mà kết nối **chưa LOGIN** → `LOGIN_FIRST` (dù số thành phần sai).
2. Tên lệnh không có trong bảng (phân biệt hoa thường: `login`, `Search`, `BOOKING` đều sai), **hoặc** số thành phần sai
   (`LOGIN` cần 3, `SEARCH` 4, `BOOK` 3, `CANCEL` 2, `MYTICKETS`/`BALANCE`/`QUIT` 1), dòng trống → `ERROR`.
   Trạng thái không đổi. Thành phần được tách theo **từng** dấu cách, nên hai dấu cách liền nhau hay dấu cách đầu/cuối
   dòng sinh ra thành phần rỗng và được đếm (vd `BALANCE ` có 2 thành phần → `ERROR`; `CANCEL ` có 2 thành phần,
   id rỗng → `NOT_FOUND`).
3. Lệnh hợp lệ thì xử lý như dưới.

| Lệnh | Trường hợp (xét lần lượt từ trên xuống) | Phản hồi |
|---|---|---|
| `LOGIN u p` | có tài khoản `u` với mật khẩu `p` (so khớp chính xác, phân biệt hoa thường) | `OK u` |
| | ngược lại (sai tên hoặc sai mật khẩu) | `FAIL` — vẫn giữ tài khoản đang đăng nhập (nếu có) |
| `SEARCH a b d` | không cần LOGIN; không có chuyến khớp | `FLIGHTS 0` |
| | có `k` chuyến khớp **chính xác** `a`, `b`, `d` (phân biệt hoa thường) và còn ≥ 1 ghế ECO | `FLIGHTS k` + `k` dòng |
| `BOOK m d` | không có chuyến nào đúng cả mã `m` **và** ngày `d` | `NOT_FOUND` |
| | chuyến đó hết ghế ECO | `NO_SEATS` |
| | số dư < giá ECO (số dư **bằng** giá thì vẫn mua được, về 0) | `NO_MONEY` |
| | còn lại | `TICKET Txxxx` — trừ giá khỏi ví, bớt 1 ghế |
| `MYTICKETS` | tài khoản chưa có vé (hoặc đã hủy hết) | `TICKETS 0` |
| | | `TICKETS k` + `k` dòng `<id> <mã> <ngày>`, id tăng dần, gồm cả vé mua từ kết nối khác cùng tài khoản |
| `CANCEL x` | `x` không đúng dạng `T` + đúng 4 chữ số (`t0001`, `T1`, `T00001`, `TXXXX`…), hoặc chưa từng cấp, hoặc đã bị hủy | `NOT_FOUND` (**không** phải `ERROR`) |
| | vé tồn tại nhưng thuộc tài khoản khác | `NOT_YOURS` — không đổi gì |
| | còn lại | `REFUNDED <giá vé>` — cộng lại vào ví, trả 1 ghế, vé biến mất khỏi `MYTICKETS` |
| `BALANCE` | | `BALANCE <số dư hiện tại>` |
| `QUIT` | | `BYE` rồi đóng; các lệnh đã gửi sau `QUIT` trong cùng lần gửi bị bỏ qua |

Kết nối: khi có ít hơn `N` client đang kết nối → gửi `WELCOME` ngay khi chấp nhận; đủ `N` → gửi `FULL` rồi đóng
(client bị `FULL` không được tính vào `N`).

## Ví dụ (N = 2)

```
A: (kết nối)            ← WELCOME
A: BOOK VN001 2026-12-20  ← LOGIN_FIRST
A: LOGIN an 1234        ← OK an
A: SEARCH HAN SGN 2026-12-20 ← FLIGHTS 3 … (3 dòng)
A: BOOK VN001 2026-12-20 ← TICKET T0001
B: (kết nối)            ← WELCOME
B: LOGIN an 1234        ← OK an
B: MYTICKETS            ← TICKETS 1
B:                      ← T0001 VN001 2026-12-20
C: (kết nối)            ← FULL
A: CANCEL T0001         ← REFUNDED 1000000
B: MYTICKETS            ← TICKETS 0
```

## Ràng buộc (test ẩn kiểm tra đúng các điều này)
- Các thành phần cách nhau một dấu cách; dòng có thể kết thúc bằng `\r\n`; mỗi dòng tối đa 1000 byte.
- Lệnh có thể bị cắt vụn từng byte, hoặc hàng trăm lệnh dính nhau trong một lần gửi.
- Nhiều client **cùng lúc** tranh một ghế: mỗi ghế chỉ bán một lần và mỗi `id` chỉ cấp một lần.
- Kết nối mới luôn ở trạng thái **chưa LOGIN**, kể cả khi dùng lại chỗ của client cũ.
- Client có thể mất kết nối đột ngột (RST); chương trình chạy với giới hạn 256 file descriptor, bộ chấm cho 300 kết nối
  vào-ra và 300 kết nối bị `FULL`.
