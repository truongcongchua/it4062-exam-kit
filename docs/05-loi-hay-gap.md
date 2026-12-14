# Lỗi hay gặp — rút từ chính các bài đã nộp trên SurfNeP

Nguồn: **60 bài nộp** (23 bài tập), trong đó **35 bài nộp không AC** (WA 21, CE 6, NL 4, RE 2, LIMIT 1, IE 1).
Với mỗi bài tập, mình so code lần nộp lỗi với lần nộp sau đó (chính là chỗ bạn sửa) và đọc test thất bại.
Mã `#id` là số thứ tự bài nộp. Sắp xếp theo mức hay gặp.

| # | Nhóm lỗi | Số bài nộp bị ảnh hưởng | Bài |
|---|---|---|---|
| 1 | [Lỗi biên dịch: gõ nhầm, thói quen C++](#1-lỗi-biên-dịch-gõ-nhầm-và-thói-quen-c) | 6 CE + 2 cảnh báo bị bỏ qua | tcp-echo, tcp-accept-close, thread-echo, byte-order, io-strtod-check |
| 2 | [Kiểm tra dữ liệu vào quá lỏng hoặc sai](#2-kiểm-tra-dữ-liệu-vào-quá-lỏng-hoặc-sai) | 12 | mock-order-tcp, fly-auth, io-* |
| 3 | [Server không mở cổng hoặc không nhận kịp client](#3-server-không-mở-cổng-hoặc-không-nhận-kịp-client) | 5 | tcp-echo, select-echo, select-two-ports, thread-echo |
| 4 | [Ghép dòng TCP và trạng thái đặt sai chỗ](#4-ghép-dòng-tcp-và-biến-trạng-thái-đặt-sai-chỗ) | 2 | tcp-read-block |
| 5 | [Dùng `strlen` cho dữ liệu nhị phân, quên `fflush`](#5-dữ-liệu-nhị-phân-strlen-và-fflush) | 2 | thread-client |
| 6 | [Server đầy: gửi 500 nhưng không đóng, không trả chỗ](#6-server-đầy-gửi-500-nhưng-không-đóng-và-không-trả-chỗ) | 1 | fly-auth |
| 7 | [Đa luồng: dữ liệu dùng chung và đối số luồng](#7-đa-luồng-biến-dùng-chung-và-đối-số-luồng) | 1 | thread-echo |
| 8 | [Mảng nhỏ hơn dữ liệu (cắt chuỗi, tràn mảng)](#8-mảng-nhỏ-hơn-dữ-liệu) | 4 | fly-auth, mock-order-tcp |

---

## 1. Lỗi biên dịch: gõ nhầm và thói quen C++

Chiếm 6/35 bài không AC (mỗi lần CE mất một lượt nộp).

| Code sai | Báo lỗi | Đúng |
|---|---|---|
| `IPPROTOCO_TCP` (#9) | `undeclared; did you mean IPPROTO_TCP` | `IPPROTO_TCP` |
| `AF_NET` (#15) | `undeclared; did you mean AF_INET` | `AF_INET` |
| `sizef(addr)` (#16) | `undefined reference to sizef` | `sizeof(addr)` |
| `struct sockadd_in addr;` (#34) | `storage size of 'addr' isn't known` | `struct sockaddr_in` |
| `thread_t thread;` (#34) | `unknown type name 'thread_t'` | `pthread_t` |
| `setsockopt(SO_REUSEADDR);` (#9) | `too few arguments` | 5 tham số: xem dưới |
| `bind(listener, (sockaddr*)&addr, ...)` (#9, #10) | `'sockaddr' undeclared` | `(struct sockaddr*)` — trong C phải có `struct` |
| `while (ssize_t n = recv(...) > 0)` (#10) | `expected expression before 'ssize_t'` | khai báo ngoài vòng, rồi `while ((n = recv(...)) > 0)` |
| `&opt` dùng mà chưa khai báo `int opt = 1;` (#12) | `'opt' undeclared` | khai báo trước |
| `number_of_client` khai báo trong `main` nhưng dùng trong hàm khác (#34) | `undeclared` | khai báo toàn cục ở đầu file |

```c
int opt = 1;
setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));   // đủ 5 tham số
```

**Hai lỗi nặng hơn gõ nhầm:**
- Bỏ quên `#include` mà chỉ bị *cảnh báo* (không lỗi): `strtoull` thiếu `<stdlib.h>` (#1), `isspace` thiếu `<ctype.h>` (#59).
  Hàm không khai báo mặc định trả `int` → `strtoull` bị cắt còn 32 bit nên `u32 4294967295` thành `ERROR`.
  **Luôn đọc phần `warning: implicit declaration` ở compile log**; biên dịch bằng `-Wall -Wextra`.
- `if (a && b || c)` (#59, cảnh báo `suggest parentheses`): `&&` ưu tiên hơn `||`, rất hay không phải ý bạn. Thêm ngoặc.

## 2. Kiểm tra dữ liệu vào quá lỏng hoặc sai

Lỗi lặp nhiều nhất về nghiệp vụ: 12 bài nộp, ở 3 bài tập khác nhau.

**a. `strtol` / `strtod` / `atoi` chấp nhận nhiều hơn bạn nghĩ.**

```c
strtol("+1", &end, 10)   // = 1, *end == '\0'  -> "ORDER P01 +1" bị nhận là hợp lệ (#43: mong đợi 400, nhận 200 OK)
strtol(" 5", &end, 10)   // = 5  (bỏ khoảng trắng đầu)
atoi("abc")              // = 0, không báo lỗi
strtod(grade, NULL)      // "5x" -> 5.0, "abc" -> 0.0 : không biết có rác phía sau (#55, #57)
```

Cách chắc chắn (đã dùng để qua mock-order ở #44):

```c
bool is_valid_quant(char *s) {
    int len = strlen(s);
    if (len == 0 || len > 9) return false;                 // chặn tràn int
    for (int i = 0; i < len; i++)
        if (!isdigit((unsigned char)s[i])) return false;   // loại "+1", "-1", "1x", "x1", " 1"
    return atoi(s) >= 1;
}
```

Với số thực (`strtod`): kiểm tra `end == chuỗi` (không đọc được gì) và `*end != '\0'` (còn rác). Chỉ cần như vậy là đủ cho "5x", "abc", "5,5" (#58).

**b. Không kiểm tra giá trị trả về của `sscanf`.**
- `sscanf(line, "%255s %255s %255s", name, qty, price)` với dòng trống: không gán biến nào, code vẫn dùng biến cũ → in dòng toàn số 0 (#53).
  Sửa: `int n = sscanf(...); if (n != 3) continue;`.
- Dòng trống / toàn dấu cách: `sscanf` trả `EOF`, `cmd` chưa gán → rơi vào nhánh sai. Phải khởi tạo `cmd[0] = '\0'` và để dòng trống rơi vào nhánh "lệnh lạ" (fly-auth #38–#40 báo `201 INVALID`, đề muốn `999 UNKNOWN ERROR`).

**c. Kiểm tra định dạng tên/mã quá thiếu hoặc sai ngoặc.**
- `LOGIN user33`, `LOGIN user1` phải bị từ chối, không chỉ so tên có trong danh sách (bạn thêm `is_valid_user` ở #44).
- Điều kiện lồng ngoặc sai (fly-auth #37): 
  ```c
  if (!((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z')) || (ch >= '0' && ch <= '9')) return false;   // SAI: chữ số vẫn bị loại
  if (!((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9'))) return false;   // ĐÚNG
  ```
  Tên có chữ số (`user01`) bị báo `201 INVALID`.

**d. `sscanf` coi tab/nhiều dấu cách như một dấu phân cách.** mock-order lần nộp cuối (#44, 64/68) chỉ còn rớt các test gửi `LIST\t` và `ORDER P01 1\t`
(mong đợi `400 BAD_REQUEST`, code trả `200 OK`). Nếu đề yêu cầu **đúng một dấu cách** thì phải tách chặt (`strchr(' ')` hoặc `strtok` rồi đếm); nếu đề không nói thì `sscanf` là đủ.

**e. Lấy dòng cuối không có `\n`:**

```c
char *end = strchr(line, '\n');
if (end != NULL && ...) ... else *end = '\0';     // end == NULL khi dòng cuối không có '\n' -> SIGSEGV (#55, #57, test no_final_newline)
line[strcspn(line, "\r\n")] = '\0';               // ĐÚNG, không bao giờ NULL
```

## 3. Server không mở cổng hoặc không nhận kịp client

- **Cổng gõ cứng / không `atoi`:** `htons(8000)` (#11) và `htons(argv[1])` (#13, `argv[1]` là chuỗi, trình biên dịch chỉ cảnh báo) → test báo
  `server không mở cổng TCP ... sau 2.0s`. Đúng: `htons(atoi(argv[1]))`.
- **Quên `listen()` (#34):** `bind` xong nhảy thẳng vào `accept` → `accept` lỗi ngay. Thứ tự: `socket → (setsockopt) → bind → listen → accept`.
- **`listen(listener, 5)` quá nhỏ (#30, select-echo):** 50 client cùng kết nối thì client thứ 42 bị `timed out`. Dùng `listen(listener, 64)` hoặc ≥ số client tối đa.
- **Không `SO_REUSEADDR` (#28, select-two-ports):** chấm liên tiếp nhiều lượt thì `bind` lỗi vì cổng còn TIME_WAIT; sau khi thêm 2 dòng `setsockopt` thì AC (#29).
  (Mình suy ra từ chỗ bạn sửa; log chỉ báo "không kết nối được".) Thêm vào **mọi** server.
- Luôn kiểm tra `bind`/`listen` và `perror` khi lỗi, để biết vì sao server không chạy.

## 4. Ghép dòng TCP và biến trạng thái đặt sai chỗ

Tất cả đều xuất hiện ở tcp-read-block (#45, #46 → AC ở #47).

| Code sai | Hậu quả | Sửa |
|---|---|---|
| `recv(sock, buffer, sizeof(buffer) - buffered_len - 1, 0)` | phần dòng dở bị ghi đè | `recv(sock, buffer + buffered_len, ...)` rồi `buffer[buffered_len] = '\0'` trước khi `strchr` |
| `bool is_first = true;` khai báo **bên trong** vòng `recv` | mỗi lần `recv` coi lại dòng đầu là "dòng chào", dòng dữ liệu bị đem so với `"200 OK"` → client dừng sớm, đóng kết nối (`Broken pipe` ở phía chấm, test "phản hồi gửi từng byte") | khai báo `is_first` **trước** vòng `while` |
| `strncmp(line, "END", 3) == 0` | `ENDING`, `END|x` cũng bị coi là kết thúc | so cả dòng: `strcmp(line, "END") == 0` |
| `strncmp(line, "200 OK", 6)` / `"200", 3` | `200 OKAY`, `2000` vẫn qua | `strcmp(line, "200 OK") == 0` |
| `if (buffered_len >= 2048) buffered_len = 0;` | dòng dài 1000 byte + nhiều dòng bị mất | đệm đủ lớn (4096), hoặc cờ `skipping` như code mới của bạn |

Quy tắc: **mọi trạng thái xuyên qua nhiều lần `recv`** (đã đọc dòng đầu chưa, đang bỏ dòng dài, phần dư) phải nằm **ngoài** vòng `recv`.

## 5. Dữ liệu nhị phân, `strlen` và `fflush`

thread-client (#49–#51):

```c
buffer[bytes_recv] = '\0';
fwrite(buffer, 1, strlen(buffer), stdout);    // SAI: gặp byte 0x00 là cắt; in thiếu
fwrite(buffer, 1, bytes_recv, stdout);        // ĐÚNG: dùng số byte recv trả về
fflush(stdout);                               // stdout là pipe thì bị đệm: không flush thì "tung byte mot" không hiện ra

fgets(buffer, ...); send(sock, buffer, strlen(buffer), 0);       // SAI với dữ liệu có 0x00
n = read(STDIN_FILENO, buffer, sizeof(buffer)); send(sock, buffer, n, 0);   // ĐÚNG
```

- Với **dòng chữ** (đề giữa kỳ) `strlen` + `fgets` là đủ. Chỉ phải đổi khi đề nói dữ liệu nhị phân hoặc "gửi đúng từng byte".
- Thread phụ nhận dữ liệu mà server đóng kết nối thì chương trình **không tự thoát** nếu luồng chính đang chờ `fgets` (#49): luồng phụ phải gọi `exit(0)`, không phải `break`.

## 6. Server đầy: gửi 500 nhưng không đóng và không trả chỗ

fly-auth #37 (kết quả `LIMIT` — "server lẽ ra phải đóng kết nối sau 1.5s"):

```c
if (number_of_client + 1 > N) {
    send_str(client_socket, "500 FULL\n");
    // thiếu close + continue -> vẫn đi tiếp xuống nhánh tạo luồng, giữ chỗ
}
```

Sửa: `unlock` (nếu đang giữ lock) → `close(client_socket)` → `free(arg)` (nếu đã malloc) → `continue`.
Và khi client rời đi: trả chỗ **và** đăng xuất tài khoản **trước** khi `close` (nếu không, client nối lại ngay sẽ nhận nhầm `207 ALREADY LOGGED IN` hoặc `500 FULL`).

## 7. Đa luồng: biến dùng chung và đối số luồng

thread-echo #34 (nhiều lỗi trong một lần nộp):

```c
pthread_create(&thread, NULL, handle_client, &client_socket);   // SAI: biến vòng lặp, client sau ghi đè
int *arg = malloc(sizeof(int)); *arg = client_socket;           // ĐÚNG: mỗi luồng 1 ô riêng; luồng free(arg)

clients[number_of_client++] = client_socket; number_of_client--;   // tăng rồi giảm ngay
int number_of_client = 0;  // trong main: che mất biến toàn cục, các hàm khác dùng biến khác
for (...) if (clients[i] == fd) { clients[i] = clients[n-1]; n--; }   // thiếu break
```

Danh sách dùng chung (mảng client, đếm số client) chỉ sửa trong `pthread_mutex_lock/unlock`.

## 8. Mảng nhỏ hơn dữ liệu

- `char mes[16]; snprintf(mes, sizeof(mes), "100 OK %s\n", user);` (fly-auth #37, #38): tên 32 ký tự → phản hồi bị cắt **mất cả `\n`** → client chờ mãi.
  Tính: độ dài lớn nhất của phần thay thế + phần cố định + `\n` + `\0`. Rộng tay: `char mes[128]`. (Compiler đã cảnh báo `-Wformat-truncation` — đừng bỏ qua.)
- `char cmd[16], a1[16], a2[16]` với `%15s`: tham số dài ~900 byte bị tách làm nhiều từ → `n` sai (mock-order #43: test "tham số dài ~900 byte").
  Dùng mảng ≥ độ dài dòng tối đa.
- Độ rộng trong `sscanf` phải **nhỏ hơn kích thước mảng 1** (chừa chỗ `'\0'`):
  `char cmd[2048]` → `%2047s`. (#44 viết `%2048s` với mảng 2048: tràn 1 byte.)
- `fscanf(f, "%s %s", user, pass)` không giới hạn → dòng dài trong tệp tràn mảng. Dùng `%39s` với `user[40]`.
- Độ dài buffer ghép dòng khi nhận (`BUF_SIZE`) nên lớn hơn dòng dài nhất mà đề cho.

---

## Checklist 2 phút trước khi nộp

1. `gcc -Wall -Wextra` — **đọc hết cảnh báo** (implicit declaration, format-truncation, parentheses).
2. `htons(atoi(argv[1]))`; đủ `socket → setsockopt → bind → listen`; `listen` ≥ N.
3. Mọi `strtol/strtod/atoi` có kiểm tra chữ số / `end`; mọi `sscanf` có kiểm tra giá trị trả về; `cmd` khởi tạo `""`.
4. `recv(..., buf + len, ...)`; trạng thái xuyên nhiều `recv` khai báo ngoài vòng; so cả dòng (`strcmp`), không `strncmp`.
5. Nhánh "server đầy": gửi mã → `close` → `continue`.
6. Khi client thoát/rớt: trả tài khoản, vị trí, chỗ **trước** `close`.
7. Mảng phản hồi đủ lớn; độ rộng `%Ns` nhỏ hơn kích thước mảng 1.
8. Thử tay: lệnh dòng trống, lệnh lạ, thiếu / thừa tham số, số `0`, `-1`, `+1`, `1x`, rồi 33 client, rồi Ctrl+C giữa chừng.

## Chưa gặp trong bài nộp nhưng kinh điển (giữ lại để dò)

- Quên `htons`/`ntohs` khi so sánh cổng; `send(fd, msg, sizeof(msg), 0)` với `char *msg` (gửi 8 byte).
- `send` tới socket đã đóng giết server bằng SIGPIPE: dùng `MSG_NOSIGNAL` (cả những chỗ `send(..., 0)` viết trực tiếp, không chỉ trong `send_str`).
- `pthread_mutex_lock` mà `return` giữa chừng không `unlock` → deadlock (`PARK` conflict trong code parking của bạn gõ nhầm `lock` thay `unlock`).
- Kiểm tra và cập nhật dữ liệu dùng chung tách thành hai lần lock → bán âm kho.
- Không `close(fd)` khi client thoát → hết file descriptor sau ~1000 kết nối.
- `strtok` (không `_r`) gọi song song nhiều luồng.
- Lệnh nhiều phần tử (`BOOK 1 3 5`) sửa dữ liệu ngay trong vòng kiểm tra → lỗi ở phần tử sau thì phần tử trước đã đổi.
