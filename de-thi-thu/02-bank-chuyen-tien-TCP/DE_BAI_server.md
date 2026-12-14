<!-- Bài SurfNeP: mock-bank-tcp · server · 120 phút -->
<!-- Lời giải: server.c cùng thư mục — AC toàn bộ test trên judge cục bộ -->

# Thi thử 5: Chuyển tiền qua TCP Socket (server)

> **Thời gian: 120 phút cho cả server (bài này) và client (bài *mock-bank-client*).** Chỉ các test mẫu hiển thị chi tiết; các test còn lại chỉ báo đúng/sai.

Viết server **ngân hàng** chạy bằng `./server <cổng>`, phục vụ **đồng thời tối đa 32 client**. Khách hàng đăng nhập
bằng số tài khoản và mã PIN, xem số dư, chuyển tiền cho tài khoản khác và xem lịch sử giao dịch. Dữ liệu khai báo thẳng
trong chương trình, không đọc/ghi tệp, và trở về ban đầu mỗi khi khởi động lại server.

| Số tài khoản | PIN | Số dư ban đầu (VNĐ) |
|---|---|---|
| `1001` | `1111` | 5000000 |
| `1002` | `2222` | 3000000 |
| `1003` | `3333` | 1000000 |
| `1004` | `4444` | 0 |
| `1005` | `5555` | 200000 |

Được dùng `select()`, `poll()` hoặc pthread (nhớ mutex).

## Kết nối
- Còn chỗ (đang có ít hơn 32 client): gửi `200 OK`. Ngược lại gửi `503 SERVER_BUSY` rồi đóng kết nối đó.
- Client rời đi (bằng `QUIT` hoặc đóng đột ngột) thì giải phóng chỗ. Tiền và lịch sử **không** bị hoàn lại.
- Đăng nhập là của **từng kết nối** (kết nối mới luôn chưa đăng nhập). Số dư và lịch sử là của **tài khoản**: nhiều
  kết nối có thể cùng đăng nhập một tài khoản và thấy cùng dữ liệu.

## Giao thức
Mỗi yêu cầu và mỗi dòng phản hồi kết thúc bằng `\n`. Client chờ nhận hết phản hồi trước khi gửi lệnh tiếp theo
(nhưng bộ chấm vẫn có thể gửi dồn nhiều lệnh một lúc, hãy xử lý đúng).

| Lệnh | Phản hồi thành công |
|---|---|
| `LOGIN <số tài khoản> <PIN>` | `200 OK` |
| `BALANCE` | `200 OK <số dư>` |
| `TRANSFER <tài khoản nhận> <số tiền>` | `200 OK <số dư mới của người gửi>`; người nhận được cộng đúng số tiền đó |
| `HISTORY` | `200 OK <k>`, rồi **đúng k dòng** giao dịch, **mới nhất trước** (không có dòng `END`) |
| `QUIT` | `200 OK`, rồi đóng kết nối |

`BALANCE`, `TRANSFER`, `HISTORY` chỉ dùng được sau khi đăng nhập.

Mỗi dòng của `HISTORY` có dạng `OUT|<tài khoản nhận>|<số tiền>` (tiền đi) hoặc `IN|<tài khoản gửi>|<số tiền>` (tiền
đến). Chỉ ghi các lần chuyển **thành công**. Mỗi tài khoản chỉ giữ **10 giao dịch gần nhất** (tính chung tiền đi và
tiền đến), nên `0 ≤ k ≤ 10`. Chưa có giao dịch nào thì phản hồi là đúng một dòng `200 OK 0`.

## Mã lỗi

| Phản hồi | Trường hợp |
|---|---|
| `400 BAD_REQUEST` | Lệnh không tồn tại, dòng trống, sai số thành phần, số tiền không hợp lệ |
| `401 NOT_LOGGED_IN` | `BALANCE` / `TRANSFER` / `HISTORY` khi chưa đăng nhập |
| `403 INVALID_ACCOUNT` | `LOGIN` sai số tài khoản hoặc sai PIN |
| `404 ACCOUNT_NOT_FOUND` | `TRANSFER` tới tài khoản không tồn tại |
| `409 SAME_ACCOUNT` | `TRANSFER` cho chính tài khoản đang đăng nhập |
| `409 INSUFFICIENT_FUNDS` | Số tiền lớn hơn số dư hiện tại |
| `503 SERVER_BUSY` | Đã đủ 32 kết nối; đóng kết nối mới |

Thứ tự kiểm tra của `TRANSFER`: `400` → `401` → `404` → `409 SAME_ACCOUNT` → `409 INSUFFICIENT_FUNDS`. Lỗi thì
**không** thay đổi dữ liệu.

## Ví dụ

```
S: 200 OK
C: LOGIN 1001 1111
S: 200 OK
C: BALANCE
S: 200 OK 5000000
C: TRANSFER 1002 1500000
S: 200 OK 3500000
C: TRANSFER 1003 9000000
S: 409 INSUFFICIENT_FUNDS
C: HISTORY
S: 200 OK 1
   OUT|1002|1500000
C: QUIT
S: 200 OK
```

## Ràng buộc (test ẩn kiểm tra đúng các điều này)
- Các thành phần cách nhau bằng dấu cách (test không dùng nhiều dấu cách liền nhau hay tab). Tên lệnh, số tài khoản,
  PIN phân biệt hoa thường và phải khớp **cả chuỗi**. Mỗi dòng tối đa 1000 byte, có thể kết thúc bằng `\r\n`.
- Số tiền hợp lệ: 1–9 chữ số thập phân, **giá trị ≥ 1**, cho phép số 0 đứng đầu. Chuyển đúng bằng số dư là hợp lệ.
- `LOGIN` sai không đổi trạng thái đăng nhập hiện có; `LOGIN` đúng khi đã đăng nhập thì đổi tài khoản.
- `QUIT` dùng được khi chưa đăng nhập; `QUIT x`, `BALANCE x`... (thừa thành phần) là `400`.
- Lệnh có thể bị cắt vụn từng byte, hoặc nhiều lệnh dính nhau trong một lần gửi.
- Nhiều client có thể **cùng lúc** chuyển tiền, kể cả từ cùng một tài khoản và **ngược chiều nhau** (A→B và B→A):
  tổng tiền trong hệ thống không đổi, không tài khoản nào âm, mỗi số dư trả về đúng với thứ tự thực hiện, server
  không bị treo (deadlock).
- Client có thể mất kết nối đột ngột; chương trình chạy với giới hạn 256 file descriptor, bộ chấm cho 300 lượt
  kết nối-ngắt liên tiếp. Client im lặng hoặc gửi dở lệnh không được làm treo client khác.

## Chỗ khác so với Thi thử 4
- Một lệnh đổi **hai** bản ghi cùng lúc (người gửi và người nhận).
- Phản hồi nhiều dòng **đếm trước số dòng** (`200 OK <k>`) thay vì kết thúc bằng `END`.
- Lịch sử là bộ đệm vòng 10 phần tử, in theo thứ tự ngược.
