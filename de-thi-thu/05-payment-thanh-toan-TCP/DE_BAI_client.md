<!-- Bài SurfNeP: mock-payment-client · client · 120 phút -->
<!-- Lời giải: client.c cùng thư mục — AC toàn bộ test trên judge cục bộ -->

# Thi thử 9: Cổng thanh toán đơn hàng qua TCP Socket (client)

> **Thời gian: 120 phút cho cả server (bài *mock-payment-tcp*) và client (bài này).** Chỉ các test mẫu hiển thị chi tiết; các test còn lại chỉ báo đúng/sai.

Viết **client** cho hệ thống cổng thanh toán ở bài *mock-payment-tcp*, chạy bằng:

```
./client <địa chỉ IP server> <cổng>
```

Người dùng **gõ trực tiếp các lệnh giao thức từ bàn phím** (`LOGIN <user> <pass>`, `ORDER <số tiền>`, `STATUS <mã đơn>`, `LIST`, `CANCEL <mã đơn>`,
`CONFIRM <mã đơn> <số tiền> <SUCCESS|FAIL>`, `QUIT`); không cần menu hay giao diện đồ họa. Ngoài ra client có **một lệnh riêng của chính nó**: `WAIT` (xem dưới).

## Chương trình làm gì

1. Kết nối TCP tới server. Không kết nối được: in lỗi ra `stderr`, thoát với mã **khác 0**.
2. **Server không gửi lời chào**: client không được chờ đọc trước và không được gửi gì cho đến khi người dùng gõ lệnh đầu tiên.
3. Lặp lại, mỗi vòng một dòng đọc từ `stdin`:
   - **Dòng thường** (mọi dòng không phải lệnh `WAIT` hợp lệ): gửi dòng đó **nguyên văn**, kèm `\n` (dòng cuối thiếu `\n` vẫn phải gửi kèm `\n`; không sửa, không bỏ dòng nào,
     kể cả dòng trống hay lệnh sai); đọc **đúng một dòng phản hồi** (kết thúc bằng `\n`) và in ra `stdout`, kèm một `\n`.
   - **Lệnh `WAIT <mã đơn> <n>`**: xem mục dưới.
   - **Chỉ sau khi xong** dòng hiện tại (đã nhận hết dòng phản hồi, hoặc `WAIT` đã kết thúc) mới được xử lý dòng kế tiếp (dù `stdin` đã có sẵn nhiều dòng).
4. Kết thúc (`close`, thoát mã `0`) khi: vừa nhận xong phản hồi của dòng **đúng bằng `QUIT`**; `stdin` hết dữ liệu (sau khi xử lý xong dòng cuối); hoặc server đóng/reset kết nối
   (kể cả giữa chừng một dòng phản hồi, và kể cả khi người dùng gõ tiếp sau đó).

## Lệnh WAIT

Sau khi khách mở trang thanh toán, client của dự án đặt vé máy bay **hỏi trạng thái đơn định kỳ** cho tới khi đơn có kết quả. `WAIT` làm đúng việc đó.

Một dòng là lệnh `WAIT` khi và chỉ khi nó có dạng **đúng**

```
WAIT ORDxxxx n
```

trong đó giữa các thành phần là **đúng một dấu cách**, không có ký tự nào ở đầu/cuối dòng, mã đơn là `ORD` + **đúng 4 chữ số**, và `n` là số nguyên **1 đến 60** viết
không có số 0 đứng đầu (`1`, `9`, `10`, `60` đúng; `0`, `03`, `61`, `100`, `1.5`, `x` sai). Dòng nào khác (`WAIT`, `WAIT ORD0001`, `wait ORD0001 3`, `WAIT  ORD0001 3`,
`WAIT ORD0001 3 `, `WAIT ORD001 3`…) chỉ là **dòng thường**: gửi nguyên văn và in một dòng phản hồi như mọi lệnh khác.

Với lệnh `WAIT ORDxxxx n` hợp lệ, client **không** gửi dòng đó cho server. Thay vào đó:

1. Gửi `STATUS ORDxxxx\n` (đúng mã người dùng gõ) và đọc **một dòng phản hồi**.
2. Phản hồi **còn đang chờ** khi nó bắt đầu bằng `200 OK ` **và** thành phần thứ tư (các thành phần cách nhau bằng dấu cách) đúng bằng `PENDING`
   (ví dụ `200 OK ORD0007 PENDING 5000`). Mọi phản hồi khác (`PAID`, `FAILED`, `CANCELLED`, `409 CONFLICT ORDER_NOT_FOUND`, `400 BAD_REQUEST`, `401 …`) là **có kết quả**.
3. Nếu còn đang chờ và **chưa hỏi quá `n` lần thêm** (tổng cộng tối đa `n + 1` lần hỏi): `sleep(1)` (**đúng một giây**, không hỏi dồn dập), rồi quay lại bước 1.
4. Khi có kết quả, hoặc đã hỏi hết `n + 1` lần mà vẫn đang chờ: in ra `stdout` **đúng một dòng — phản hồi cuối cùng** (kèm `\n`). **Không** in các phản hồi trung gian.
   Sau đó xử lý dòng kế tiếp của `stdin` bình thường.
5. Nếu server đóng/reset kết nối giữa lúc `WAIT` (trước khi có phản hồi cuối): không in gì cho lệnh `WAIT` đó, thoát mã `0`.

## Ví dụ

`stdin`:
```
LOGIN user01 123456
ORDER 5000
WAIT ORD0001 5
LIST
QUIT
```
Giả sử server trả `PENDING` hai lần rồi `PAID`. Client gửi: `LOGIN user01 123456`, `ORDER 5000`, `STATUS ORD0001` (ngay), `STATUS ORD0001` (1 giây sau),
`STATUS ORD0001` (1 giây sau nữa), rồi `LIST`, `QUIT`. `stdout`:
```
200 OK
200 OK ORD0001
200 OK ORD0001 PAID 5000
200 OK ORD0001:PAID
200 OK
```

## Ràng buộc
- Phản hồi có thể đến **cắt vụn** (từng byte) hoặc **đến chậm**: chưa có `\n` thì chưa coi là xong dòng, và chưa được gửi lệnh tiếp theo hay hỏi lại. Dòng phản hồi ≤ 1000 byte.
- **Mọi** phản hồi chỉ có một dòng, kể cả phản hồi bắt đầu bằng `200`; không được đoán chờ thêm dòng nào.
- `QUIT x`, `quit` (dòng không **đúng bằng** `QUIT`) chỉ là lệnh thường: in phản hồi rồi **tiếp tục** vòng lặp. Sau `QUIT` không chờ thêm lệnh dù `stdin` vẫn mở.
- Trong lúc `WAIT` đang chạy, client **không** gửi bất cứ thứ gì khác (kể cả các dòng đã có sẵn trong `stdin`) ngoài các lần `STATUS`.
- Bộ chấm kiểm tra khoảng cách giữa hai lần hỏi nằm trong khoảng 0,7 – 1,8 giây, và lần hỏi đầu tiên đến trong vòng 0,7 giây sau khi dòng `WAIT` được gõ.
- Server đóng kết nối thì không treo ở `fgets` hay `sleep` quá một lượt.

## Chỗ khác so với Thi thử 8 (client bãi đỗ xe)
Ngoài việc chuyển tiếp từng dòng, client phải **tự quyết định** gửi gì (không phải dòng người dùng gõ), **đợi theo thời gian** (`sleep`) và **biết khi nào dừng** dựa
vào nội dung phản hồi — đúng việc client của một ứng dụng thanh toán phải làm khi chờ ngân hàng.
