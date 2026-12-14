<!-- Bài SurfNeP: mock-bank-client · client · 120 phút -->
<!-- Lời giải: client.c cùng thư mục — AC toàn bộ test trên judge cục bộ -->

# Thi thử 5: Chuyển tiền qua TCP Socket (client)

> **Thời gian: 120 phút cho cả server (bài *mock-bank-tcp*) và client (bài này).** Chỉ các test mẫu hiển thị chi tiết; các test còn lại chỉ báo đúng/sai.

Viết **client** cho hệ thống ngân hàng ở bài *mock-bank-tcp*, chạy bằng:

```
./client <địa chỉ IP server> <cổng>
```

Người dùng **gõ trực tiếp các lệnh giao thức từ bàn phím** (`LOGIN <tài khoản> <PIN>`, `BALANCE`,
`TRANSFER <tài khoản nhận> <số tiền>`, `HISTORY`, `QUIT`); không cần menu hay giao diện đồ họa.

## Chương trình làm gì

1. Kết nối TCP tới server. Không kết nối được: in lỗi ra `stderr`, thoát với mã **khác 0**.
2. Đọc **dòng chào** và in ra `stdout`. Nếu dòng chào **không bắt đầu bằng `200`** (ví dụ `503 SERVER_BUSY`) thì
   `close` rồi thoát mã `0`, không đọc bàn phím.
3. Lặp lại, mỗi vòng một lệnh:
   1. Đọc một dòng từ `stdin`.
   2. Gửi dòng đó **nguyên văn**, kèm `\n` (dòng cuối thiếu `\n` vẫn phải gửi kèm `\n`). Không sửa, không bỏ dòng nào
      (kể cả dòng trống hay lệnh sai).
   3. Đọc **phản hồi đầy đủ** và in ra `stdout`, mỗi dòng phản hồi một dòng:
      - Thông thường phản hồi chỉ có **một dòng**.
      - Riêng khi dòng vừa gửi **đúng bằng `HISTORY`** và dòng đầu **bắt đầu bằng `200`**: dòng đầu có dạng
        `200 OK <k>`, theo sau là **đúng k dòng** dữ liệu (không có dòng kết thúc). In cả k dòng đó.
   4. **Chỉ sau khi nhận hết phản hồi** mới gửi lệnh kế tiếp (dù `stdin` đã có sẵn nhiều dòng).
4. Kết thúc (`close`, thoát mã `0`) khi: vừa nhận xong phản hồi của `QUIT`; `stdin` hết dữ liệu; hoặc server
   đóng/reset kết nối (kể cả giữa chừng một phản hồi nhiều dòng).

Mỗi dòng in ra có đúng một `\n` ở cuối.

## Ví dụ

`stdin`:
```
LOGIN 1001 1111
BALANCE
TRANSFER 1002 1500000
TRANSFER 1003 9000000
HISTORY
QUIT
```
`stdout`:
```
200 OK
200 OK
200 OK 5000000
200 OK 3500000
409 INSUFFICIENT_FUNDS
200 OK 1
OUT|1002|1500000
200 OK
```
(Dòng đầu là lời chào; các dòng sau lần lượt là phản hồi của từng lệnh.)

## Ràng buộc
- Phản hồi có thể đến **cắt vụn** (từng byte) hoặc **dồn** vài dòng trong một lần `recv`. Dòng ≤ 1000 byte.
- `k` có thể là `0` (chỉ có dòng `200 OK 0`) hoặc lớn (bộ chấm thử tới vài nghìn dòng). Dòng dữ liệu có thể trông như
  `END`, `200 OK 5`... : vẫn chỉ là dữ liệu, phải **đếm**, không được đoán.
- `BALANCE` (`200 OK 5000000`), `TRANSFER`, `LOGIN`, `QUIT` và `HISTORY` bị lỗi luôn chỉ có một dòng.
- Sau `QUIT` không chờ thêm lệnh dù `stdin` vẫn mở; server đóng kết nối thì không treo ở `fgets`.
- Không gửi gì cho server trước khi người dùng gõ lệnh đầu tiên.

## Chỗ khác so với Thi thử 4
Phản hồi nhiều dòng **đếm trước số dòng** (như bài *length-prefix* nhưng đếm theo dòng) thay vì kết thúc bằng `END`.
