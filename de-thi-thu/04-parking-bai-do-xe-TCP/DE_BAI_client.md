<!-- Bài SurfNeP: mock-parking-client · client · 120 phút -->
<!-- Lời giải: client.c cùng thư mục — AC toàn bộ test trên judge cục bộ -->

# Thi thử 8: Bãi đỗ xe qua TCP Socket (client)

> **Thời gian: 120 phút cho cả server (bài *mock-parking-tcp*) và client (bài này).** Chỉ các test mẫu hiển thị chi tiết; các test còn lại chỉ báo đúng/sai.

Viết **client** cho hệ thống bãi đỗ xe ở bài *mock-parking-tcp*, chạy bằng:

```
./client <địa chỉ IP server> <cổng>
```

Người dùng **gõ trực tiếp các lệnh giao thức từ bàn phím** (`LOGIN <user> <pass>`, `LIST`, `PARK <slot>`,
`LEAVE <slot>`, `MY_SLOT`, `QUIT`); không cần menu hay giao diện đồ họa.

## Chương trình làm gì

1. Kết nối TCP tới server. Không kết nối được: in lỗi ra `stderr`, thoát với mã **khác 0**.
2. **Server không gửi lời chào**: client không được chờ đọc trước và không được gửi gì cho đến khi người dùng gõ lệnh
   đầu tiên.
3. Lặp lại, mỗi vòng một lệnh:
   1. Đọc một dòng từ `stdin`.
   2. Gửi dòng đó **nguyên văn**, kèm `\n` (dòng cuối thiếu `\n` vẫn phải gửi kèm `\n`). Không sửa, không bỏ dòng nào
      (kể cả dòng trống hay lệnh sai).
   3. Đọc **đúng một dòng phản hồi** (kết thúc bằng `\n`) và in ra `stdout`, kèm một `\n`.
   4. **Chỉ sau khi nhận hết dòng phản hồi** mới gửi lệnh kế tiếp (dù `stdin` đã có sẵn nhiều dòng).
4. Kết thúc (`close`, thoát mã `0`) khi: vừa nhận xong phản hồi của dòng **đúng bằng `QUIT`**; `stdin` hết dữ liệu; hoặc
   server đóng/reset kết nối (kể cả giữa chừng một dòng phản hồi, và kể cả khi người dùng gõ tiếp sau đó).

## Ví dụ

`stdin`:
```
LOGIN user01 123456
PARK 5
LIST
MY_SLOT
LEAVE 5
QUIT
```
`stdout` (nếu server trả như đề):
```
200 OK
200 OK 5
200 OK 1:FREE,2:FREE,3:FREE,4:FREE,5:OCCUPIED,6:FREE,7:FREE,8:FREE,9:FREE,10:FREE,11:FREE,12:FREE,13:FREE,14:FREE,15:FREE,16:FREE,17:FREE,18:FREE,19:FREE,20:FREE
200 OK 5
200 OK 5
200 OK
```

## Ràng buộc
- Phản hồi có thể đến **cắt vụn** (từng byte) hoặc **đến chậm**: chưa có `\n` thì chưa coi là xong dòng, và chưa được gửi
  lệnh tiếp theo. Dòng phản hồi ≤ 1000 byte (`LIST` dài ~200 byte).
- **Mọi** phản hồi chỉ có một dòng, kể cả phản hồi bắt đầu bằng `200`; không được đoán chờ thêm dòng nào.
- `QUIT x`, `quit` (dòng không **đúng bằng** `QUIT`) chỉ là lệnh thường: in phản hồi rồi **tiếp tục** vòng lặp.
- Sau `QUIT` không chờ thêm lệnh dù `stdin` vẫn mở; server đóng kết nối thì không treo ở `fgets`.

## Chỗ khác so với Thi thử 4–7
Không có lời chào của server và không có phản hồi nhiều dòng: mỗi lệnh gõ đúng một dòng trả lời. Phần khó nằm ở việc
**không chờ lời chào**, đọc đúng một dòng khi dữ liệu đến cắt vụn, và thoát đúng chỗ.
