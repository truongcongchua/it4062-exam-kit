<!-- Bài SurfNeP: mock-library-tcp · server · 120 phút -->
<!-- Lời giải: server.c cùng thư mục — AC toàn bộ test trên judge cục bộ -->

# Thi thử 6: Mượn trả sách qua TCP Socket (server)

> **Thời gian: 120 phút cho cả server (bài này) và client (bài *mock-library-client*).** Chỉ các test mẫu hiển thị chi tiết; các test còn lại chỉ báo đúng/sai.

Viết server **thư viện** chạy bằng `./server <cổng>`, phục vụ **đồng thời tối đa 32 client**. Bạn đọc tìm sách,
đăng nhập, mượn, trả và xem các sách mình đang mượn. Dữ liệu khai báo thẳng trong chương trình, không đọc/ghi tệp, và
trở về ban đầu mỗi khi khởi động lại server.

| Mã sách | Tên sách | Số bản |
|---|---|---|
| `B01` | `Lap_trinh_mang` | 2 |
| `B02` | `Mang_may_tinh` | 1 |
| `B03` | `He_dieu_hanh` | 3 |
| `B04` | `Co_so_du_lieu` | 1 |
| `B05` | `Lap_trinh_C` | 2 |
| `B06` | `Cau_truc_du_lieu` | 1 |

Bạn đọc hợp lệ: `sv01`, `sv02`, …, `sv32` (không có mật khẩu). Mỗi bạn đọc mượn **tối đa 3 cuốn** cùng lúc, mỗi
mã sách tối đa 1 bản.

Được dùng `select()`, `poll()` hoặc pthread (nhớ mutex).

## Kết nối
- Còn chỗ (đang có ít hơn 32 client): gửi `200 OK`. Ngược lại gửi `503 SERVER_BUSY` rồi đóng kết nối đó.
- Client rời đi (bằng `QUIT` hoặc đóng đột ngột) thì giải phóng chỗ. Sách đang mượn **vẫn** là của bạn đọc đó.
- Đăng nhập là của **từng kết nối** (kết nối mới luôn chưa đăng nhập). Danh sách sách đang mượn là của **bạn đọc**:
  nhiều kết nối cùng một bạn đọc dùng chung danh sách đó và chung giới hạn 3 cuốn.

## Giao thức
Mỗi yêu cầu và mỗi dòng phản hồi kết thúc bằng `\n`. Client chờ nhận hết phản hồi trước khi gửi lệnh tiếp theo
(nhưng bộ chấm vẫn có thể gửi dồn nhiều lệnh một lúc, hãy xử lý đúng).

| Lệnh | Phản hồi thành công |
|---|---|
| `LOGIN <bạn đọc>` | `200 OK` |
| `SEARCH <từ khoá>` | `200 OK`, rồi mỗi sách khớp một dòng `mã\|tên\|số bản còn lại` (theo thứ tự mã sách), rồi dòng `END` |
| `BORROW <mã sách>` | `200 OK`, số bản còn lại giảm 1 |
| `RETURN <mã sách>` | `200 OK`, số bản còn lại tăng 1 |
| `MYBOOKS` | `200 OK`, rồi mỗi sách đang mượn một dòng `mã\|tên` (theo **thứ tự mượn**, cũ nhất trước), rồi `END` |
| `QUIT` | `200 OK`, rồi đóng kết nối |

- `SEARCH` **không** cần đăng nhập. Sách khớp khi tên sách **chứa** từ khoá, **không phân biệt hoa thường**
  (`lap`, `LAP`, `Lap_trinh` đều khớp `B01` và `B05`). Không sách nào khớp thì trả `404 NOT_FOUND` (một dòng).
- `BORROW`, `RETURN`, `MYBOOKS` cần đăng nhập. `MYBOOKS` khi chưa mượn gì là hai dòng `200 OK` và `END`.
- Trả một cuốn ở giữa danh sách thì các cuốn còn lại giữ nguyên thứ tự.

## Mã lỗi

| Phản hồi | Trường hợp |
|---|---|
| `400 BAD_REQUEST` | Lệnh không tồn tại, dòng trống, sai số thành phần |
| `401 NOT_LOGGED_IN` | `BORROW` / `RETURN` / `MYBOOKS` khi chưa đăng nhập |
| `403 INVALID_ACCOUNT` | `LOGIN` với tên không phải `sv01`…`sv32` |
| `403 LIMIT_EXCEEDED` | `BORROW` khi bạn đọc đang mượn đủ 3 cuốn |
| `404 BOOK_NOT_FOUND` | `BORROW` / `RETURN` mã sách không tồn tại |
| `404 NOT_FOUND` | `SEARCH` không sách nào khớp |
| `409 ALREADY_BORROWED` | `BORROW` cuốn bạn đọc đang mượn |
| `409 NOT_AVAILABLE` | `BORROW` khi sách không còn bản nào |
| `409 NOT_BORROWED` | `RETURN` cuốn bạn đọc không mượn |
| `503 SERVER_BUSY` | Đã đủ 32 kết nối; đóng kết nối mới |

Thứ tự kiểm tra của `BORROW`: `400` → `401` → `404` → `409 ALREADY_BORROWED` → `403 LIMIT_EXCEEDED` →
`409 NOT_AVAILABLE`. Của `RETURN`: `400` → `401` → `404` → `409 NOT_BORROWED`. Lỗi thì **không** thay đổi dữ liệu.

## Ví dụ

```
S: 200 OK
C: SEARCH lap
S: 200 OK
   B01|Lap_trinh_mang|2
   B05|Lap_trinh_C|2
   END
C: LOGIN sv01
S: 200 OK
C: BORROW B02
S: 200 OK
C: BORROW B02
S: 409 ALREADY_BORROWED
C: BORROW B05
S: 200 OK
C: MYBOOKS
S: 200 OK
   B02|Mang_may_tinh
   B05|Lap_trinh_C
   END
C: RETURN B03
S: 409 NOT_BORROWED
C: QUIT
S: 200 OK
```

## Ràng buộc (test ẩn kiểm tra đúng các điều này)
- Các thành phần cách nhau bằng dấu cách (test không dùng nhiều dấu cách liền nhau hay tab). Tên lệnh, mã sách, tên
  bạn đọc phân biệt hoa thường và phải khớp **cả chuỗi**. Mỗi dòng tối đa 1000 byte, có thể kết thúc bằng `\r\n`.
- Từ khoá là một thành phần (không có dấu cách), dài 1–1000 byte, có thể chứa chữ số, `_`, ký tự lạ.
- `LOGIN` sai không đổi trạng thái đăng nhập hiện có; `LOGIN` đúng khi đã đăng nhập thì đổi bạn đọc.
- `QUIT` dùng được khi chưa đăng nhập; `QUIT x`, `MYBOOKS x`... (thừa thành phần) là `400`.
- Lệnh có thể bị cắt vụn từng byte, hoặc nhiều lệnh dính nhau trong một lần gửi.
- Nhiều client có thể **cùng lúc** mượn cùng một cuốn, và nhiều kết nối **cùng một bạn đọc** có thể mượn cùng lúc:
  số bản không bao giờ âm, không bạn đọc nào quá 3 cuốn.
- Client có thể mất kết nối đột ngột; chương trình chạy với giới hạn 256 file descriptor, bộ chấm cho 300 lượt
  kết nối-ngắt liên tiếp. Client im lặng hoặc gửi dở lệnh không được làm treo client khác.

## Chỗ khác so với Thi thử 4
- Trạng thái gắn với **bạn đọc**, tồn tại qua nhiều kết nối; giới hạn theo người (3 cuốn) bên cạnh giới hạn theo sách.
- Tìm kiếm chuỗi con không phân biệt hoa thường (`tolower` trong `<ctype.h>`); một lệnh không cần đăng nhập.
- Thứ tự kiểm tra dài hơn, có hai mã `403` và ba mã `409` khác nhau.
