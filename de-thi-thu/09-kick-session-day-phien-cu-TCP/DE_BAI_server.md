<!-- Bài SurfNeP: mock-kick-session · server · 60 phút -->
<!-- Lời giải: server.c cùng thư mục — AC toàn bộ test trên judge cục bộ -->

# Thi thử 11: Đăng nhập nơi mới thì đẩy phiên cũ ra, nhắn tin cho mọi người (server)

> **Thời gian: 60 phút.** Chỉ các test mẫu hiển thị chi tiết; các test còn lại chỉ báo đúng/sai.

Xây dựng chương trình Server bằng C sử dụng TCP Socket cho **phòng nhắn tin có tài khoản**, chạy bằng `./server <cổng>`. Điểm đặc biệt: mỗi tài khoản chỉ có **một phiên**.
Khi ai đó đăng nhập vào tài khoản đang có người dùng ở nơi khác, server **không từ chối** mà **đẩy phiên cũ ra** (báo cho nó biết rồi đóng kết nối) và nhường tài khoản cho
kết nối mới — đúng cách ứng dụng đặt vé máy bay xử lý một người đăng nhập trên hai máy (`PUSH|SESSION|KICKED`).

Danh sách username/password khai báo sẵn: **`user01` … `user32`**, mật khẩu của tất cả là **`123456`**. Server phải hỗ trợ **tối đa 32 client đồng thời** bằng pthread,
`select()`, `poll()` hoặc tương đương (dùng pthread thì nhớ mutex). Không đọc/ghi tệp.

## Giao thức

Client gửi `COMMAND [PARAMETER...]`, server trả về `<CODE> <STATUS> [PAYLOAD]`. Mỗi yêu cầu và mỗi phản hồi là **một dòng** kết thúc bằng `\n`. **Server không gửi lời chào**: client
gửi lệnh trước, server chỉ trả lời — **trừ** các dòng server chủ động gửi (xem bên dưới). Client chờ nhận phản hồi rồi mới gửi lệnh tiếp (nhưng bộ chấm vẫn có thể gửi dồn nhiều lệnh một lúc).

| Lệnh | Chức năng |
|---|---|
| `LOGIN <user> <pass>` | Đăng nhập; nếu tài khoản đang có người ở kết nối khác thì đẩy người đó ra |
| `WHOAMI` | Cho biết tên tài khoản của kết nối này |
| `SAY <nội dung>` | Gửi một tin cho mọi người khác đang đăng nhập |
| `QUIT` | Thoát |

| Code | Status | Ý nghĩa |
|---|---|---|
| 200 | OK | Thành công |
| 400 | BAD_REQUEST | Lệnh/tham số không hợp lệ |
| 401 | UNAUTHORIZED | Chưa đăng nhập hoặc sai thông tin đăng nhập |
| 409 | CONFLICT | Không thể thực hiện do trạng thái hiện tại |
| 500 | SERVER_ERROR | Lỗi Server |

Ví dụ trong đề (`A`, `B`, `C` là ba kết nối):

```
A: LOGIN user01 123456
S→A: 200 OK
C: LOGIN user02 123456
S→C: 200 OK
B: LOGIN user01 123456          ← cùng tài khoản với A
S→B: 200 OK
S→A: 409 CONFLICT KICKED         ← server chủ động gửi cho A, rồi ĐÓNG kết nối của A
B: SAY hello everyone
S→B: 200 OK 1                    ← có 1 người nhận (C)
S→C: 200 OK MSG user01 hello everyone
```

## Quy định chi tiết của bài này (đề gốc để ngỏ, bộ chấm kiểm tra đúng các điều này)

### Phản hồi thành công

| Lệnh | Phản hồi |
|---|---|
| `LOGIN <user> <pass>` | `200 OK` |
| `WHOAMI` | `200 OK <user>` (ví dụ `200 OK user05`) |
| `SAY <nội dung>` | `200 OK <n>` với `n` là số **kết nối khác** đang đăng nhập (kể cả `0`) |
| `QUIT` | `200 OK`, rồi đóng kết nối (dùng được cả khi chưa đăng nhập) |

**Dòng server chủ động gửi** (không phải phản hồi của lệnh nào; chỉ gửi cho kết nối đang đăng nhập hoặc vừa bị đẩy ra):
- Khi `SAY` của người khác: `200 OK MSG <user gửi> <nội dung>`.
- Khi bị đẩy ra: `409 CONFLICT KICKED`, ngay sau đó server **đóng** kết nối này.

### `SAY`

- Chỉ dòng có dạng `SAY` + **đúng một dấu cách** + nội dung mới là lệnh `SAY`. **Nội dung là phần còn lại của dòng đúng nguyên văn** (sau khi bỏ `\r` cuối dòng nếu có): kể cả dấu cách ở đầu, ở cuối hay
  nhiều dấu cách liền nhau, ký tự `|`, `%`, dấu nháy, tiếng Việt UTF-8…. Ví dụ `SAY   hi ` có nội dung `"  hi "` (hai dấu cách đầu, một dấu cách cuối).
- Nội dung phải có **1 đến 200 byte**. Rỗng (`SAY`, `SAY `) hoặc dài hơn 200 byte: `400 BAD_REQUEST`. `SAYX hi`, `say hi`, `SAY<tab>hi` không phải lệnh `SAY`: `400 BAD_REQUEST`.
- Người nhận là mọi kết nối **khác** đang đăng nhập (không gồm người gửi, không gồm kết nối chưa đăng nhập, không gồm kết nối đã bị đẩy ra / đã thoát). Mỗi người nhận một dòng `200 OK MSG ...`;
  người gửi nhận `200 OK <n>`. Các tin của một người gửi đến người nhận **đúng thứ tự gửi**.

### Phản hồi lỗi

| Phản hồi | Trường hợp |
|---|---|
| `400 BAD_REQUEST` | Lệnh không tồn tại (phân biệt hoa thường), dòng trống, sai số thành phần (kể cả thừa; trừ `SAY` xem trên), nội dung `SAY` rỗng hoặc quá dài |
| `401 UNAUTHORIZED BAD_CREDENTIALS` | `LOGIN` sai tên đăng nhập hoặc sai mật khẩu |
| `401 UNAUTHORIZED NOT_LOGGED_IN` | `WHOAMI`, `SAY` khi chưa đăng nhập |
| `409 CONFLICT ALREADY_LOGGED_IN` | `LOGIN` đúng nhưng **kết nối này** đã đăng nhập rồi (không đổi tài khoản giữa chừng, và **không đẩy ai ra**) |
| `500 SERVER_ERROR SERVER_BUSY` | Đã có đủ 32 kết nối: server gửi dòng này **ngay khi kết nối tới** rồi đóng kết nối đó |

Lỗi thì **không** thay đổi dữ liệu (đặc biệt: `LOGIN` sai mật khẩu hay `ALREADY_LOGGED_IN` **không** đẩy phiên của ai ra).

### Thứ tự kiểm tra

- `LOGIN`: `400` → `401 BAD_CREDENTIALS` → `409 ALREADY_LOGGED_IN` → (thành công; nếu tài khoản đang có chủ ở kết nối khác thì đẩy chủ cũ ra rồi trả `200 OK`).
- `SAY`: `400` (nội dung rỗng / quá dài) → `401 NOT_LOGGED_IN`. `WHOAMI`: `400` → `401 NOT_LOGGED_IN`.

### Phiên và việc đẩy ra

- Mỗi tài khoản có **đúng một phiên**: kết nối cuối cùng đăng nhập thành công. Kết nối bị đẩy ra nhận `409 CONFLICT KICKED` rồi bị **đóng**, trả luôn chỗ trong 32 client; nó không còn nhận tin `MSG`.
- **Đóng kết nối cũ không được làm mất phiên mới**: sau khi bị đẩy ra, tài khoản vẫn thuộc về kết nối mới (`WHOAMI` đúng, nhận tin `MSG`, và bị đẩy ra nếu có kết nối thứ ba đăng nhập).
- Chủ phiên rời đi (`QUIT`, đóng đột ngột, hoặc bị reset): tài khoản được trả, đăng nhập lại không ai bị đẩy.
- Bộ chấm không kiểm tra việc bị đẩy ra của kết nối còn dữ liệu chưa đọc / chưa xử lý (đóng một socket còn dữ liệu chưa đọc có thể gửi RST làm mất dòng cuối).

### Ràng buộc khác

- Tên đăng nhập hợp lệ là `user01`…`user32` **viết đúng cả chuỗi**. Mật khẩu phải khớp cả chuỗi.
- Với các lệnh không phải `SAY`: các thành phần cách nhau bằng dấu cách; bộ chấm có thể chèn dấu cách thừa ở đầu, cuối hoặc giữa các thành phần (hãy bỏ qua); **tab không phải dấu cách**. Mỗi dòng tối đa
  1000 byte, có thể kết thúc bằng `\r\n`.
- Lệnh có thể bị cắt vụn từng byte, hoặc nhiều lệnh dính nhau trong một lần gửi. Client im lặng hoặc gửi dở lệnh không được làm treo client khác. Server không được gửi gì trước khi có lệnh hoặc sự kiện.
- Nhiều kết nối **cùng lúc** `LOGIN` một tài khoản: mọi `LOGIN` đều trả `200 OK`, nhưng cuối cùng đúng một kết nối còn sống, các kết nối còn lại nhận `KICKED` rồi bị đóng.
- Chương trình chạy với giới hạn 256 file descriptor; bộ chấm đẩy qua lại 250 lần liên tiếp.

## Chỗ khác so với Thi thử 8 (bãi đỗ xe)
Thi thử 8 từ chối đăng nhập thứ hai (`ACCOUNT_IN_USE`); ở đây **đăng nhập thứ hai thắng** và người cũ bị đuổi. Khó ở chỗ phải **chủ động gửi** dòng cho một kết nối khác và **đóng một kết nối
khác với kết nối đang xử lý**, rồi dọn dẹp nó mà không phá phiên của kết nối mới.
