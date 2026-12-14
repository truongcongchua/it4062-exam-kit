# Các mẫu xử lý lệnh hay gặp (copy vào PHẦN 2)

Mỗi mẫu viết cho khung `handle_command(Session *s, char *line)` — đã có `argv[]`, `argc`, `send_str`, `sendf`, `parse_int`.
Trong `server_thread.c` mọi lệnh chạy dưới 1 mutex → các mẫu dưới đây tự nhiên an toàn đa luồng.

---

## M1. Khung một lệnh — thứ tự kiểm tra

```c
if (strcmp(cmd, "ORDER") == 0) {
    int qty;
    if (argc != 3 || !parse_int(argv[2], &qty) || qty < 1)   // 1) cú pháp         -> 400
        { send_str(s->fd, "400 BAD_REQUEST\n"); return 1; }
    if (!s->logged_in)                                        // 2) quyền          -> 401
        { send_str(s->fd, "401 NOT_LOGGED_IN\n"); return 1; }
    int p = find_product(argv[1]);
    if (p < 0)                                                // 3) tồn tại        -> 404
        { send_str(s->fd, "404 PRODUCT_NOT_FOUND\n"); return 1; }
    if (qty > products[p].stock)                              // 4) trạng thái     -> 409
        { send_str(s->fd, "409 INSUFFICIENT_STOCK\n"); return 1; }
    products[p].stock -= qty;                                 // 5) mới sửa dữ liệu
    sendf(s->fd, "200 OK %lld\n", products[p].price * qty);
    return 1;
}
```

Đề không nói thứ tự → dùng **400 → 401 → 404 → 409** và **ghi rõ trong README nộp bài**.

## M2. Đăng nhập: các biến thể

```c
// (a) Không mật khẩu, nhiều kết nối dùng chung 1 tài khoản được (đề 1)
// (b) Có mật khẩu
if (a < 0 || strcmp(acc_pass[a], argv[2]) != 0) -> 401
// (c) Một tài khoản chỉ đăng nhập trên MỘT client (đề 3)
int acc_online[NUM_ACC];                    // PHẦN 1
if (s->logged_in)   -> 409 ALREADY_LOGGED_IN        // kết nối này đã login rồi
if (acc_online[a])  -> 409 ACCOUNT_IN_USE           // client khác đang dùng
acc_online[a] = 1;  s->logged_in = 1;  s->acc = a;
// và on_disconnect():  acc_online[s->acc] = 0;
// (d) Đăng xuất
if (strcmp(cmd, "LOGOUT") == 0) { on_disconnect(s); send_str(s->fd, "200 OK\n"); return 1; }
// (e) Khoá tài khoản sau 3 lần sai mật khẩu
int acc_fail[NUM_ACC], acc_locked[NUM_ACC];
if (acc_locked[a]) -> 403 ACCOUNT_LOCKED
if (sai) { if (++acc_fail[a] >= 3) acc_locked[a] = 1; -> 401 }
acc_fail[a] = 0;   // đúng thì reset
```

## M3. Nhiều phần tử trong 1 lệnh — "tất cả hoặc không" (đề 2: BOOK 1 3 5)

```c
int k = argc - 1, seats[64], seen[21] = {0};
for (int i = 0; i < k; i++) {                       // B1: kiểm tra cú pháp TẤT CẢ
    if (!parse_int(argv[i+1], &seats[i]) || seats[i] < 1 || seats[i] > 20 || seen[seats[i]])
        { send_str(s->fd, "400 BAD_REQUEST\n"); return 1; }
    seen[seats[i]] = 1;                             // chặn trùng trong cùng 1 lệnh
}
char bad[256] = "";
for (int i = 0; i < k; i++)                          // B2: gom TẤT CẢ phần tử lỗi
    if (booked[seats[i]]) { char t[8]; snprintf(t, 8, " %d", seats[i]); strcat(bad, t); }
if (bad[0]) { sendf(s->fd, "409 CONFLICT%s\n", bad); return 1; }   // không sửa gì
for (int i = 0; i < k; i++) booked[seats[i]] = s->acc + 1;         // B3: sửa tất cả
```

Không bao giờ sửa dữ liệu trong vòng lặp kiểm tra — lỗi ở phần tử thứ 3 thì 2 phần tử đầu đã bị đặt mất.

## M4. Sở hữu — chỉ chủ mới được huỷ/trả (đề 3: LEAVE)

```c
int owner[21];                 // -1 = trống, ngược lại = chỉ số tài khoản
if (owner[x] < 0)        -> 409 SLOT_FREE
if (owner[x] != s->acc)  -> 409 NOT_YOUR_SLOT
owner[x] = -1;
```

Lưu chủ theo **tài khoản** (`s->acc`) nếu dữ liệu phải sống qua nhiều kết nối; theo **phiên**
(chỉ số ô `s - sessions`) nếu mất kết nối là mất luôn.

## M5. Giải phóng khi QUIT / mất kết nối

Viết **một chỗ duy nhất** trong `on_disconnect()` — khung gọi nó cả khi QUIT lẫn khi `recv` trả 0/-1.

```c
void on_disconnect(Session *s) {
    if (s->logged_in) {
        int my = slot_of(s->acc);
        if (my) owner[my] = -1;          // trả vị trí (nếu đề yêu cầu)
        acc_online[s->acc] = 0;          // trả tài khoản
    }
    s->logged_in = 0; s->acc = -1;
}
```

Đọc đề kỹ: đề 2 "ghế đã đặt **vẫn giữ** BOOKED" ≠ đề 3 "giải phóng tài khoản **và vị trí**".

## M6. Phản hồi nhiều dòng — 3 kiểu, client đọc khác nhau

```c
// (a) Kết thúc bằng dòng END  (đề 1)
send_str(fd, "200 OK\n");  for (...) sendf(fd, "%s|%d\n", ...);  send_str(fd, "END\n");
//     client: đọc tới khi dòng == "END"

// (b) Báo trước số dòng
sendf(fd, "200 OK %d\n", k);  for (k lần) sendf(fd, ...);
//     client: sscanf(first, "%*d %*s %d", &k); đọc thêm k dòng

// (c) Tất cả trên 1 dòng  (đề 2, 3)
"200 OK 1:FREE,2:BOOKED,...,20:FREE\n"
//     client: không cần làm gì thêm
```

Client: sửa `is_block_reply()` trong `templates/client.c`. Với kiểu (b):

```c
if (strcmp(cmd, "HISTORY") == 0 && strncmp(line, "200", 3) == 0) {
    int k = 0; sscanf(line, "%*d %*s %d", &k);
    for (int i = 0; i < k && recv_line(sock, line, sizeof(line)) >= 0; i++) printf("%s\n", line);
}
```

## M7. Chuyển giữa 2 bản ghi (chuyển tiền, đổi ghế)

```c
if (from == to)              -> 409 SAME_ACCOUNT
if (balance[from] < amount)  -> 409 INSUFFICIENT_FUNDS
balance[from] -= amount;  balance[to] += amount;      // cả 2 trong CÙNG 1 lần giữ lock
```

Khung dùng 1 mutex toàn cục → không có deadlock. Nếu tự dùng mutex riêng mỗi tài khoản:
khoá theo thứ tự chỉ số `min(from,to)` trước, `max` sau.

## M8. Gửi cho client KHÁC (thông báo, chat, broadcast)

```c
for (int i = 0; i < MAX_CLIENTS; i++)
    if (sessions[i].used && &sessions[i] != s && sessions[i].logged_in)
        sendf(sessions[i].fd, "MSG %s %s\n", acc_user[s->acc], text);
```

Đang giữ lock (khung thread) nên duyệt `sessions[]` an toàn. Client phía nhận phải dùng
`templates/client_select.c` (vì tin đến bất chợt).
Lấy phần còn lại của dòng làm nội dung (có dấu cách): **trước khi** `split()` làm hỏng chuỗi:

```c
char text[1024] = "";
char *sp = strchr(line, ' ');                 // "SAY hello world" -> " hello world"
if (sp) snprintf(text, sizeof(text), "%s", sp + 1);
```

## M9. Giới hạn theo người dùng (tối đa 3 lần mượn, 1 vị trí...)

```c
int borrowed[NUM_ACC];                   // PHẦN 1, theo TÀI KHOẢN
if (borrowed[s->acc] >= 3) -> 409 LIMIT_REACHED
```

## M10. Danh sách có thứ tự / lịch sử N mục gần nhất (vòng tròn)

```c
#define HIST 10
char hist[NUM_ACC][HIST][64];
int  hcount[NUM_ACC];                               // tổng số đã ghi
snprintf(hist[a][hcount[a] % HIST], 64, "%s %d", what, amount);  hcount[a]++;
// in mới nhất trước:
int k = hcount[a] < HIST ? hcount[a] : HIST;
sendf(fd, "200 OK %d\n", k);
for (int i = 0; i < k; i++) sendf(fd, "%s\n", hist[a][(hcount[a] - 1 - i) % HIST]);
```

## M11. Tìm kiếm không phân biệt hoa thường, chuỗi con

```c
int contains_ci(const char *text, const char *key) {
    char a[256], b[256]; int i;
    for (i = 0; text[i] && i < 255; i++) a[i] = tolower((unsigned char)text[i]); a[i] = '\0';
    for (i = 0; key[i]  && i < 255; i++) b[i] = tolower((unsigned char)key[i]);  b[i] = '\0';
    return strstr(a, b) != NULL;
}
```

## M12. Lệnh có thời hạn (giữ chỗ 30 giây rồi tự huỷ)

Không cần luồng hẹn giờ: lưu thời điểm, kiểm tra **lười** mỗi khi có lệnh đụng tới.

```c
time_t hold_until[21];
void expire(void) { time_t now = time(NULL);
    for (int i = 1; i <= 20; i++) if (held[i] && now >= hold_until[i]) held[i] = 0; }
// gọi expire() ở đầu handle_command
```
