# Kiểm thử nhanh trong phòng thi

## Biên dịch

```bash
make                      # server + client, -Wall, -pthread
make debug                # thêm -g -fsanitize=address,undefined: bắt tràn mảng, dùng con trỏ hỏng
make clean
```

Không có Makefile:

```bash
gcc -Wall -o server server.c -pthread
gcc -Wall -o client client.c
```

Cảnh báo `-Wall` hay chỉ ra lỗi thật: biến chưa khởi tạo, `%d` cho `long long`, so sánh `char*` bằng `==`.

## Thử tay

```bash
./server 9000                           # cửa sổ 1
./client 127.0.0.1 9000                 # cửa sổ 2
nc 127.0.0.1 9000                       # cửa sổ 3 — thử server bằng "client chuẩn"
nc -C 127.0.0.1 9000                    # gửi \r\n (giả lập telnet/Windows)
nc -u 127.0.0.1 9000                    # UDP
```

Không có `nc`: `telnet 127.0.0.1 9000`, hoặc bash thuần:

```bash
exec 3<>/dev/tcp/127.0.0.1/9000; cat <&3 &   # in mọi thứ server gửi
echo "LOGIN user01" >&3
echo "LIST" >&3
exec 3>&-                                     # đóng
```

## Kịch bản tự động — chạy client với file lệnh

```bash
printf 'LOGIN user01\nLIST\nORDER P01 2\nORDER P01 20\nQUIT\n' | ./client 127.0.0.1 9000
```

So với ví dụ trong đề: lưu đầu ra đúng vào `expected.txt` rồi `diff <(printf '...' | ./client 127.0.0.1 9000) expected.txt`.

## Công cụ trong `tools/` (bash thuần, không cần nc)

```bash
bash tools/flood.sh 9000                         # 33 kết nối: #33 phải nhận 503/500 và bị đóng
bash tools/race.sh 9000 32 "LOGIN user01" "ORDER P03 1"     # đề 1: đúng 5 dòng 200
GREET=0 bash tools/race.sh 9000 20 "LOGIN user01 123456" "PARK 5"   # đề không có lời chào
bash tools/split.sh 9000 "LOGIN user01" "LIST"   # lệnh 1 cắt 3 mảnh, các lệnh sau gộp 1 gói
```

## Danh sách ca thử theo nhóm

| Nhóm | Ca thử |
|---|---|
| Cú pháp | lệnh lạ; chữ thường `list`; dòng trống; thiếu tham số; **thừa** tham số; số `0`, `-1`, `1x`, `abc`, `99999999999` |
| Đăng nhập | lệnh cần login khi chưa login; tài khoản sai; mật khẩu sai; login 2 lần; 2 client cùng tài khoản |
| Nghiệp vụ | ví dụ trong đề; đúng biên (mua hết sạch kho, ghế 1 và 20); vượt biên (ghế 0, 21) |
| Nguyên tử | lệnh nhiều phần tử có 1 phần tử lỗi → dữ liệu KHÔNG đổi (LIST lại để xem) |
| Đồng thời | `race.sh`: chỉ đúng số lượng thành công; số liệu cuối đúng |
| Giới hạn | `flood.sh`: client 33; đóng 1 → client mới vào được |
| Mất kết nối | Ctrl+C client giữa chừng → server sống; tài khoản/vị trí được trả (nếu đề yêu cầu) |
| QUIT | phản hồi 200 rồi server đóng kết nối; client tự thoát |
| TCP | `split.sh`; `nc -C` (\r\n) |

## Server treo / chết — tìm nhanh

```bash
gdb -q ./server -ex 'run 9000'      # crash: gõ bt để xem dòng lỗi
# treo (deadlock): Ctrl+C trong gdb, rồi:  thread apply all bt
ss -tlnp | grep 9000                # ai đang chiếm cổng
pkill -f './server'                 # tắt server cũ
```
