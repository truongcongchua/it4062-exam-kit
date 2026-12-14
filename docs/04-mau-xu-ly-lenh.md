# Các mẫu xử lý lệnh hay gặp (thêm vào `process_line`)

Viết theo khung `templates/server.c`:

```c
bool process_line(int client_socket, char *line, bool *is_logged_in) {
    char cmd[2048], a1[2048], a2[2048], extra[2048];
    cmd[0] = '\0';
    int n = sscanf(line, "%2047s %2047s %2047s %2047s", cmd, a1, a2, extra);
    ...
    return true;    // tiếp tục;  return false = đóng kết nối (QUIT)
}
```

**Quy tắc lock:** mọi đoạn **đọc + kiểm tra + sửa** dữ liệu dùng chung phải nằm trong **một** cặp
`pthread_mutex_lock(&lock)` / `pthread_mutex_unlock(&lock)`. Không `return` giữa hai lệnh đó —
ghi phản hồi vào biến `response`, unlock, rồi mới gửi.

---

## M0. Cần biết "ai" đang đăng nhập → thêm tham số `acc`

Khung chỉ có `bool is_logged_in`. Đề có mật khẩu, giới hạn theo người dùng, sở hữu... thì thêm chỉ số tài khoản:

```c
bool process_line(int client_socket, char *line, bool *is_logged_in, int *acc)   // thêm int *acc
// handle_client:
    int acc = -1;
    client_quit = !process_line(client_socket, line_start, &is_logged_in, &acc);
// LOGIN thành công:
    *is_logged_in = true;  *acc = a;
```

Có mật khẩu → `authenticate` trả chỉ số:

```c
char passwords[MAX_ACC][7];
int authenticate(char *username, char *password) {
    for (int i = 0; i < MAX_ACC; i++)
        if (strcmp(username, accounts[i]) == 0 && strcmp(password, passwords[i]) == 0) return i;
    return -1;
}
// LOGIN: n != 3 -> 400;  authenticate(a1, a2) < 0 -> 401
```

(examples/cinema và examples/parking đã làm đúng như vậy.)

## M1. Khung một lệnh — thứ tự kiểm tra

```c
else if (strcmp(cmd, "ORDER") == 0) {
    if (n != 3 || !is_valid_quant(a2)) { send_str(client_socket, "400 BAD_REQUEST\n"); return true; }   // 1) cú pháp
    if (!(*is_logged_in))             { send_str(client_socket, "401 NOT_LOGGED_IN\n"); return true; } // 2) quyền
    if (!is_valid_id(a1))             { send_str(client_socket, "404 PRODUCT_NOT_FOUND\n"); return true; } // 3) tồn tại
    char response[64];
    pthread_mutex_lock(&lock);
    ... if (q > stocks[i].quant) -> response = 409         // 4) trạng thái — TRONG lock
        else { stocks[i].quant -= q; response = 200 }       // 5) sửa dữ liệu — cùng lần lock
    pthread_mutex_unlock(&lock);
    send_str(client_socket, response);
    return true;
}
```

Đề không nói thứ tự → dùng **400 → 401 → 404 → 409** và **ghi rõ trong README nộp bài**.

## M2. Đăng nhập: các biến thể

```c
// (a) Không mật khẩu, nhiều kết nối dùng chung tài khoản (đề 1) — như khung
// (b) Có mật khẩu — M0
// (c) Một tài khoản chỉ trên MỘT client (đề 3)
bool acc_online[MAX_ACC];                            // biến toàn cục
if (*is_logged_in) -> 409 ALREADY_LOGGED_IN          // kết nối này đã login
pthread_mutex_lock(&lock);
if (acc_online[a]) response = 409 ACCOUNT_IN_USE;    // client khác đang dùng
else { acc_online[a] = true; *is_logged_in = true; *acc = a; response = 200 OK; }
pthread_mutex_unlock(&lock);
// cuối handle_client (mất kết nối/QUIT):  if (is_logged_in) acc_online[acc] = false;   (trong lock)
// (d) LOGOUT
else if (strcmp(cmd, "LOGOUT") == 0) { ...acc_online[*acc] = false; *is_logged_in = false; *acc = -1; 200 OK }
// (e) Khoá tài khoản sau 3 lần sai mật khẩu
int acc_fail[MAX_ACC]; bool acc_locked[MAX_ACC];
```

## M3. Số tham số thay đổi — `BOOK 1 3 5 ...` (đề 2)

`sscanf` chỉ đọc được số tham số cố định → dùng `strtok_r` (an toàn đa luồng) trên **bản sao** của dòng:

```c
char copy[2048];
snprintf(copy, sizeof(copy), "%s", line);
char *save;
char *tok = strtok_r(copy, " \t", &save);    // "BOOK"
tok = strtok_r(NULL, " \t", &save);          // tham số đầu tiên
while (tok != NULL) {
    ... kiểm tra, lưu vào mảng ...
    tok = strtok_r(NULL, " \t", &save);
}
```

## M4. "Tất cả hoặc không"

```c
// B0 (ngoài lock): kiểm tra cú pháp TẤT CẢ phần tử, chặn trùng trong cùng 1 lệnh -> 400
pthread_mutex_lock(&lock);
// B1: gom tất cả phần tử bị lỗi
char conflict[256] = "";
for (i) if (seat_booked[seats[i]]) { snprintf(num, 8, " %d", seats[i]); strcat(conflict, num); }
if (conflict[0] != '\0') snprintf(response, ..., "409 CONFLICT%s\n", conflict);   // KHÔNG sửa gì
else { for (i) seat_booked[seats[i]] = true; ... "200 OK ..." }                   // B2: sửa tất cả
pthread_mutex_unlock(&lock);
send_str(client_socket, response);
```

Không bao giờ sửa dữ liệu trong vòng lặp kiểm tra — lỗi ở phần tử thứ 3 thì 2 phần tử đầu đã bị đặt mất.

## M5. Sở hữu — chỉ chủ mới được trả/huỷ (đề 3: LEAVE)

```c
int slot_owner[NUM_SLOTS + 1];          // -1 = trống, ngược lại = chỉ số tài khoản
if (slot_owner[x] < 0)        -> 409 SLOT_FREE
else if (slot_owner[x] != *acc) -> 409 NOT_YOUR_SLOT
else slot_owner[x] = -1;
```

## M6. Giải phóng khi QUIT / mất kết nối

Cả hai trường hợp đều đi tới **cuối `handle_client`** (sau vòng `while`) → dọn dẹp một chỗ duy nhất ở đó:

```c
    pthread_mutex_lock(&lock);
    if (is_logged_in) {
        int my = slot_of(acc);
        if (my != 0) slot_owner[my] = -1;     // trả vị trí (nếu đề yêu cầu)
        acc_online[acc] = false;              // trả tài khoản
    }
    number_of_client--;
    pthread_mutex_unlock(&lock);
    close(client_socket);
```

Đọc đề kỹ: đề 2 "ghế đã đặt **vẫn giữ** BOOKED" ≠ đề 3 "giải phóng tài khoản **và vị trí**".

## M7. Phản hồi nhiều dòng — 3 kiểu

```c
// (a) Kết thúc bằng END (đề 1 — như khung):  "200 OK\n" + các dòng + "END\n"
// (b) Báo trước số dòng:  "200 OK 3\n" + 3 dòng      -> client đọc thêm đúng k dòng
// (c) Tất cả 1 dòng (đề 2, 3):  "200 OK 1:FREE,2:BOOKED,...,20:FREE\n"
char response[512] = "200 OK ";
for (int i = 1; i <= 20; i++) {
    char item[32];
    snprintf(item, sizeof(item), "%d:%s%s", i, booked[i] ? "BOOKED" : "FREE", i < 20 ? "," : "\n");
    strcat(response, item);
}
```

## M8. Chuyển giữa 2 bản ghi (chuyển tiền)

```c
pthread_mutex_lock(&lock);
if (from == to)                 response = 409 SAME_ACCOUNT;
else if (balance[from] < amount) response = 409 INSUFFICIENT_FUNDS;
else { balance[from] -= amount; balance[to] += amount; response = 200 OK; }   // cùng 1 lần lock
pthread_mutex_unlock(&lock);
```

Chỉ 1 mutex `lock` toàn cục → không thể deadlock.

## M9. Gửi cho client KHÁC (thông báo, chat)

Khung chỉ lưu `number_of_client`. Cần danh sách socket:

```c
int client_fds[32]; int client_count = 0;                 // toàn cục, sửa trong lock
// main, sau khi nhận client:   client_fds[client_count++] = client_socket;
// cuối handle_client: tìm và xoá client_socket khỏi mảng (đổi chỗ với phần tử cuối)
pthread_mutex_lock(&lock);
for (int i = 0; i < client_count; i++)
    if (client_fds[i] != client_socket) send_str(client_fds[i], msg);
pthread_mutex_unlock(&lock);
```

Lấy cả phần còn lại của dòng làm nội dung (có dấu cách):

```c
char *text = strchr(line, ' ');       // "SAY hello world" -> " hello world"
if (text != NULL) text++;             // "hello world"
```

## M10. Giới hạn theo người dùng (tối đa 3 lần mượn…)

```c
int borrowed[MAX_ACC];               // theo TÀI KHOẢN -> giữ qua nhiều kết nối
if (borrowed[*acc] >= 3) -> 409 LIMIT_REACHED
```

## M11. Lịch sử N mục gần nhất (vòng tròn)

```c
#define HIST 10
char hist[MAX_ACC][HIST][64];
int  hcount[MAX_ACC];
snprintf(hist[a][hcount[a] % HIST], 64, "%s %d", what, amount);  hcount[a]++;
int k = hcount[a] < HIST ? hcount[a] : HIST;        // in mới nhất trước:
for (int i = 0; i < k; i++) ... hist[a][(hcount[a] - 1 - i) % HIST]
```

## M12. Tìm kiếm không phân biệt hoa thường

```c
bool contains_ci(const char *text, const char *key) {
    char a[256], b[256]; int i;
    for (i = 0; text[i] && i < 255; i++) a[i] = tolower(text[i]); a[i] = '\0';
    for (i = 0; key[i]  && i < 255; i++) b[i] = tolower(key[i]);  b[i] = '\0';
    return strstr(a, b) != NULL;
}
```

## M13. Có thời hạn (giữ chỗ 30 giây)

Không cần luồng hẹn giờ: lưu thời điểm hết hạn, kiểm tra **lười** mỗi khi có lệnh đụng tới.

```c
time_t hold_until[21];
// trong lock, đầu lệnh:  if (held[i] && time(NULL) >= hold_until[i]) held[i] = 0;
```
