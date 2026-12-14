<!-- Bài SurfNeP: mock-library-client · client · 120 phút -->
<!-- Lời giải: client.c cùng thư mục — AC toàn bộ test trên judge cục bộ -->

# Thi thử 6: Mượn trả sách qua TCP Socket (client)

> **Thời gian: 120 phút cho cả server (bài *mock-library-tcp*) và client (bài này).** Chỉ các test mẫu hiển thị chi tiết; các test còn lại chỉ báo đúng/sai.

Viết **client** cho server thư viện ở bài *mock-library-tcp*, chạy bằng:

```
./client <địa chỉ IP server> <cổng>
```

Người dùng **gõ trực tiếp các lệnh giao thức từ bàn phím** (`LOGIN <bạn đọc>`, `SEARCH <từ khoá>`,
`BORROW <mã sách>`, `RETURN <mã sách>`, `MYBOOKS`, `QUIT`); không cần menu hay giao diện đồ họa.

## Chương trình làm gì

1. Kết nối TCP tới server. Không kết nối được: in lỗi ra `stderr`, thoát với mã **khác 0**.
2. Đọc **dòng chào** và in ra `stdout`. Nếu dòng chào **không bắt đầu bằng `200`** (ví dụ `503 SERVER_BUSY`) thì
   `close` rồi thoát mã `0`, không đọc bàn phím.
3. Lặp lại, mỗi vòng một lệnh:
   1. Đọc một dòng từ `stdin`.
   2. Gửi dòng đó **nguyên văn**, kèm `\n` (dòng cuối thiếu `\n` vẫn phải gửi kèm `\n`). Không sửa, không bỏ dòng nào.
   3. Đọc **phản hồi đầy đủ** và in ra `stdout`, mỗi dòng phản hồi một dòng:
      - Thông thường phản hồi chỉ có **một dòng**.
      - Dòng vừa gửi **bắt đầu bằng `SEARCH ` (có dấu cách)** hoặc **đúng bằng `MYBOOKS`**, và dòng phản hồi đầu
        **bắt đầu bằng `200`**: còn các dòng dữ liệu, kết thúc ở dòng **đúng bằng** `END`. In tất cả, gồm cả `END`.
   4. **Chỉ sau khi nhận hết phản hồi** mới gửi lệnh kế tiếp.
4. Kết thúc (`close`, thoát mã `0`) khi: vừa nhận xong phản hồi của `QUIT`; `stdin` hết dữ liệu; hoặc server
   đóng/reset kết nối (kể cả giữa chừng một phản hồi nhiều dòng).

Mỗi dòng in ra có đúng một `\n` ở cuối.

## Ví dụ

`stdin`:
```
SEARCH lap
LOGIN sv01
BORROW B02
BORROW B05
MYBOOKS
QUIT
```
`stdout`:
```
200 OK
200 OK
B01|Lap_trinh_mang|2
B05|Lap_trinh_C|2
END
200 OK
200 OK
200 OK
200 OK
B02|Mang_may_tinh
B05|Lap_trinh_C
END
200 OK
```
(Dòng đầu là lời chào; các dòng sau lần lượt là phản hồi của từng lệnh.)

## Ràng buộc
- Phản hồi có thể đến **cắt vụn** (từng byte) hoặc **dồn** vài dòng trong một lần `recv`. Dòng ≤ 1000 byte; một khối
  có thể dài vài nghìn dòng hoặc không có dòng dữ liệu nào (`200 OK` rồi `END`).
- `SEARCH` không khớp (`404 NOT_FOUND`), `MYBOOKS` khi chưa đăng nhập (`401 ...`) chỉ có một dòng: đừng chờ `END`.
- `MYBOOKS x`, `mybooks`, `SEARCHX lap`, `SEARCH` (không có từ khoá) **không** phải lệnh nhiều dòng, dù server trả gì.
- Dòng dữ liệu như `ENDING|x|1`, `END ` (thừa dấu cách) không kết thúc khối.
- Sau `QUIT` không chờ thêm lệnh dù `stdin` vẫn mở; server đóng kết nối thì không treo ở `fgets`.
- Không gửi gì cho server trước khi người dùng gõ lệnh đầu tiên.

## Chỗ khác so với Thi thử 4
Có **hai** lệnh trả nhiều dòng, và một trong hai có tham số: phải nhận ra lệnh theo **từ đầu tiên** chứ không so cả dòng.
