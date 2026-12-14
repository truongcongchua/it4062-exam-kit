<!-- Bài SurfNeP: mock-order-client · client · 120 phút -->
<!-- Lời giải: client.c cùng thư mục — AC toàn bộ test trên judge cục bộ -->

# Thi thử 4: Đặt hàng qua TCP Socket (client)

> **Thời gian: 120 phút cho cả server (bài *mock-order-tcp*) và client (bài này).** Chỉ các test mẫu hiển thị chi tiết; các test còn lại chỉ báo đúng/sai.

Viết **client** cho hệ thống đặt hàng, chạy bằng:

```
./client <địa chỉ IP server> <cổng>
```

Server (bộ chấm đóng vai server, tương ứng bài *mock-order-tcp*) nói giao thức text: mỗi yêu cầu và mỗi dòng phản hồi
kết thúc bằng `\n`; phản hồi bắt đầu bằng mã trạng thái (`200 OK`, `400`, `401 NOT_LOGGED_IN`, `503 SERVER_BUSY`...);
chỉ lệnh `LIST` thành công mới trả nhiều dòng (kết thúc bằng dòng `END`). Client **không cần hiểu** nội dung lệnh: chỉ cần
cho người dùng **gõ trực tiếp các lệnh giao thức từ bàn phím** (`LOGIN <tên>`, `LIST`, `ORDER <mã> <số lượng>`, `QUIT`),
chuyển nguyên văn cho server và in phản hồi, không cần menu hay giao diện đồ họa.

## Chương trình làm gì

1. Kết nối TCP tới server (`inet_addr`, `connect`). Không kết nối được: in lỗi ra `stderr`, thoát với mã **khác 0**.
2. Đọc **dòng chào** của server và in ra `stdout`. Nếu dòng chào **không bắt đầu bằng `200`** (ví dụ
   `503 SERVER_BUSY`: server đầy và sắp đóng kết nối) thì `close` rồi thoát mã `0`, không đọc bàn phím.
3. Lặp lại, mỗi vòng xử lý **một lệnh**:
   1. Đọc một dòng từ bàn phím (`stdin`).
   2. Gửi dòng đó cho server **nguyên văn**, kèm `\n` ở cuối (dòng cuối của `stdin` có thể thiếu `\n`: vẫn phải gửi
      kèm `\n`). Không sửa, không bỏ qua dòng nào (kể cả dòng trống hay lệnh sai: server sẽ trả `400`).
   3. Đọc **phản hồi đầy đủ** của server và in ra `stdout`, mỗi dòng phản hồi một dòng:
      - Thông thường phản hồi chỉ có **một dòng**.
      - Riêng khi dòng bạn vừa gửi **đúng bằng `LIST`** và dòng phản hồi đầu **bắt đầu bằng `200`**, phản hồi còn
        các dòng dữ liệu và kết thúc ở dòng `END`: in tất cả, gồm cả `END`.
   4. **Chỉ sau khi nhận hết phản hồi** mới được gửi lệnh kế tiếp (dù `stdin` đã có sẵn nhiều dòng).
4. Kết thúc, `close` socket và thoát mã `0` khi: vừa nhận xong phản hồi của lệnh `QUIT`; `stdin` hết dữ liệu; hoặc
   server đóng/reset kết nối.

Mỗi dòng in ra có đúng một `\n` ở cuối.

## Ví dụ

`stdin` (người dùng gõ):
```
LOGIN user01
LIST
ORDER P01 2
QUIT
```
`stdout` (khi server trả lời như trong ví dụ này):
```
200 OK
200 OK
200 OK
P01|Mouse|100000|10
P02|Keyboard|200000|20
P03|Monitor|2000000|5
END
200 OK 200000
200 OK
```
(Dòng đầu là lời chào của server; các dòng sau lần lượt là phản hồi của `LOGIN`, `LIST`, `ORDER`, `QUIT`.)

## Ràng buộc
- Phản hồi có thể đến **cắt vụn** (từng byte) hoặc **dồn** vài dòng trong một lần `recv`. Dòng ≤ 1000 byte, kết thúc
  bằng `\n`.
- `LOGIN`, `ORDER`, `QUIT` và các lệnh khác luôn có phản hồi **đúng một dòng**: đừng chờ `END`. `LIST` bị lỗi
  (`401 NOT_LOGGED_IN`...) cũng chỉ có một dòng.
- Chỉ dòng **đúng bằng** `END` mới kết thúc phản hồi `LIST`; dòng dữ liệu như `ENDING|x|1|1` thì không.
- Client phải dừng đúng lúc: sau `QUIT` không chờ thêm lệnh từ bàn phím dù `stdin` vẫn mở; server đóng kết nối thì
  không treo ở `fgets`.
- Không gửi gì cho server trước khi người dùng gõ lệnh đầu tiên.

## Bài khởi động
- *tcp-client-stdin*: đọc bàn phím và gửi qua TCP.
- *tcp-read-block*: đọc phản hồi nhiều dòng tới `END`, với `recv` cắt vụn/dồn.
