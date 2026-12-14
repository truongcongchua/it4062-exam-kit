# Xử lý chuỗi trong C — tra nhanh cho bài giao thức

> Mọi giao thức thi giữa kỳ đều là **dòng chữ** kết thúc bằng `\n`. 90% công việc là:
> cắt dòng → tách từ → so sánh lệnh → kiểm tra số → ghép chuỗi phản hồi.

`#include <string.h>` (str*, mem*), `<stdio.h>` (sscanf, snprintf), `<stdlib.h>` (atoi, strtol), `<ctype.h>` (isdigit, toupper).

---

## 1. So sánh

| Hàm | Ý nghĩa | Ví dụ |
|---|---|---|
| `strcmp(a, b)` | `0` nếu **bằng nhau** | `if (strcmp(cmd, "LOGIN") == 0)` |
| `strncmp(a, b, n)` | so `n` ký tự đầu | `strncmp(line, "200", 3) == 0` → phản hồi thành công |
| `strcasecmp(a, b)` | không phân biệt hoa thường (`<strings.h>`) | `strcasecmp("list", "LIST") == 0` |

```c
if (cmd == "LOGIN")             // SAI: so sánh 2 con trỏ, luôn false
if (strcmp(cmd, "LOGIN"))       // SAI: strcmp trả 0 khi bằng -> điều kiện ngược
if (strcmp(cmd, "LOGIN") == 0)  // ĐÚNG
```

## 2. Độ dài, sao chép, ghép

```c
char s[] = "abc";
strlen(s);        // 3  (không tính '\0')
sizeof(s);        // 4  (tính '\0') — nhưng với char *p thì sizeof(p) = 8 (kích thước con trỏ!)

char dst[16];
strcpy(dst, "user01");                        // nguy hiểm nếu nguồn dài hơn dst
snprintf(dst, sizeof(dst), "%s", src);        // AN TOÀN: luôn có '\0', cắt bớt nếu dài
strncpy(dst, src, sizeof(dst) - 1);           // KHÔNG tự thêm '\0' khi src dài -> phải:
dst[sizeof(dst) - 1] = '\0';

char out[256] = "200 OK";                     // strcat cần chuỗi đích đã có '\0'
strcat(out, " 5");                            // "200 OK 5"
```

**Ghép danh sách** (`1:FREE,2:BOOKED,...`) — dùng `snprintf` vào biến tạm rồi `strcat`:

```c
char out[1024] = "200 OK ";
for (int i = 1; i <= 20; i++) {
    char item[32];
    snprintf(item, sizeof(item), "%d:%s%s", i, booked[i] ? "BOOKED" : "FREE",
             i < 20 ? "," : "\n");            // dấu phẩy giữa các phần tử, '\n' ở cuối
    strcat(out, item);
}
```

Cách khác không cần strcat — cộng dồn vị trí:

```c
int pos = snprintf(out, sizeof(out), "200 OK");
for (...) pos += snprintf(out + pos, sizeof(out) - pos, " %d", seat[i]);
snprintf(out + pos, sizeof(out) - pos, "\n");
```

## 3. Tìm kiếm

```c
char *p = strchr(buf, '\n');      // vị trí '\n' đầu tiên hoặc NULL  -> dùng để cắt dòng
char *q = strrchr(path, '/');     // vị trí xuất hiện CUỐI
char *r = strstr(line, "END");    // tìm chuỗi con, NULL nếu không có
size_t k = strcspn(s, "\r\n");    // số ký tự đầu KHÔNG thuộc "\r\n"
s[strcspn(s, "\r\n")] = '\0';     // MẸO: xoá \n (và \r) cuối dòng sau fgets — 1 dòng
```

## 4. Tách từ — 3 cách

### a) `sscanf` — đếm được số tham số (khuyên dùng khi lệnh có số tham số cố định)

```c
char cmd[64], a1[64], a2[64], extra[64];
int n = sscanf(line, "%63s %63s %63s %63s", cmd, a1, a2, extra);
// "ORDER P01 2"      -> n = 3
// "ORDER P01"        -> n = 2   -> 400
// "ORDER P01 2 x"    -> n = 4   -> 400 (thừa tham số: nhờ biến extra mới bắt được)
// ""                 -> n = -1 (EOF)
```

- `%63s` = đọc tối đa 63 ký tự **không chứa khoảng trắng** → chống tràn mảng 64.
- `%s` bỏ qua mọi khoảng trắng (cách, tab) → "ORDER   P01 2" vẫn OK.
- `%d` **không** kiểm tra nghiêm: `sscanf("12abc", "%d", &x)` → x = 12, vẫn trả 1. Đọc bằng `%s` rồi kiểm tra số riêng (mục 5).

### b) `strtok` — số tham số thay đổi (`BOOK 1 2 3 ...`)

```c
char *argv[32];
int argc = 0;
char *tok = strtok(line, " \t");          // lần đầu: truyền chuỗi
while (tok != NULL && argc < 32) {
    argv[argc++] = tok;
    tok = strtok(NULL, " \t");            // các lần sau: truyền NULL
}
```

- `strtok` **sửa** chuỗi gốc (chèn `'\0'`) → không dùng trên chuỗi hằng `"..."`.
- `strtok` dùng biến static bên trong → **không an toàn đa luồng**. Trong khung `server_thread.c`
  mọi lệnh chạy dưới 1 mutex nên vẫn ổn. Nếu tự gọi ngoài lock → dùng `strtok_r`:

```c
char *save;
char *tok = strtok_r(line, " \t", &save);
while (tok) { ...; tok = strtok_r(NULL, " \t", &save); }
```

### c) Tách theo ký tự khác (`P01|Mouse|100000|10`)

```c
char id[8], name[32]; long long price; int stock;
sscanf(line, "%7[^|]|%31[^|]|%lld|%d", id, name, &price, &stock);  // %[^|] = đọc tới '|'
// hoặc strtok(line, "|")
```

## 5. Kiểm tra & đổi số

```c
int x = atoi("42");        // 42 — nhưng atoi("4x") = 4, atoi("abc") = 0: KHÔNG báo lỗi
```

**Cách chắc chắn (dùng trong khung):** mọi ký tự là chữ số, giới hạn độ dài để không tràn `int`:

```c
int parse_int(const char *s, int *out) {
    int len = strlen(s);
    if (len == 0 || len > 9) return 0;                 // 9 chữ số < 2^31
    for (int i = 0; i < len; i++)
        if (!isdigit((unsigned char)s[i])) return 0;   // loại "1x", "-3", "+3", "1.5"
    *out = atoi(s);
    return 1;
}
// sau đó tự kiểm tra miền giá trị: if (q < 1) -> 400 ;  if (seat < 1 || seat > 20) -> 400
```

**Dùng `strtol`** (báo được ký tự rác, số âm):

```c
char *end;
long v = strtol(s, &end, 10);
if (end == s || *end != '\0') -> không phải số (rỗng hoặc có rác "12a")
// strtol chấp nhận "-5", " 5", "+5" -> nếu đề chỉ cho số dương thì vẫn cần kiểm tra v >= 1
```

Số tiền lớn (2.000.000 × 999) → dùng `long long` và `%lld`.

## 6. Ký tự (`<ctype.h>`)

```c
isdigit(c)  isalpha(c)  isalnum(c)  isspace(c)  isupper(c)  islower(c)
toupper(c)  tolower(c)
// Viết hoa cả chuỗi (nếu đề cho lệnh không phân biệt hoa thường):
for (char *p = cmd; *p; p++) *p = toupper((unsigned char)*p);
```

Kiểm tra định dạng `user01..user32`:

```c
int valid_user(const char *s) {
    if (strlen(s) != 6 || strncmp(s, "user", 4) != 0) return 0;
    if (!isdigit((unsigned char)s[4]) || !isdigit((unsigned char)s[5])) return 0;
    int n = (s[4] - '0') * 10 + (s[5] - '0');
    return n >= 1 && n <= 32;
}
```

## 7. Bộ nhớ (`mem*`) — dùng cho bộ đệm socket

```c
memset(&addr, 0, sizeof(addr));        // xoá sạch struct trước khi dùng
memcpy(dst, src, n);                   // chép n byte (vùng KHÔNG chồng nhau)
memmove(buf, buf + k, len - k);        // chép khi vùng CHỒNG nhau — dồn phần dư lên đầu bộ đệm
memchr(buf, '\n', len);                // như strchr nhưng giới hạn len byte (buf chưa có '\0')
```

## 8. Định dạng in

```c
snprintf(out, sizeof(out), "200 OK %lld\n", total);   // long long
"%d" int   "%ld" long   "%lld" long long   "%u" unsigned   "%zu" size_t
"%s" chuỗi "%c" ký tự  "%5d" căn phải 5   "%-10s" căn trái 10   "%02d" thêm 0: 05
"%.2f" 2 chữ số thập phân   "%%" ký tự %
```

## 9. Cắt dòng từ bộ đệm recv — đoạn mã cốt lõi

```c
// buf chứa len byte, buf[len] = '\0'
char *start = buf, *nl;
while ((nl = strchr(start, '\n')) != NULL) {
    *nl = '\0';                                       // kết thúc dòng
    if (nl > start && nl[-1] == '\r') nl[-1] = '\0';  // chấp nhận "\r\n" (telnet, Windows)
    xu_ly(start);                                     // start = 1 dòng hoàn chỉnh
    start = nl + 1;
}
len -= start - buf;                                   // phần dư (dòng chưa đủ)
memmove(buf, start, len);                             // dồn lên đầu, đợi recv tiếp
```

## 10. Thời gian & ngẫu nhiên (đề hay hỏi thêm)

```c
#include <time.h>
time_t now = time(NULL);
struct tm *t = localtime(&now);
char ts[32];
strftime(ts, sizeof(ts), "%Y-%m-%d %H:%M:%S", t);   // 2026-12-15 08:30:00

srand(time(NULL));          // 1 lần ở main
int r = rand() % 100;       // 0..99
```
