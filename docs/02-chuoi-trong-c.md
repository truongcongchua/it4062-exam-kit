# Cheatsheet hàm xử lý chuỗi trong C

## Mục lục

| Hàm | Làm gì | Header |
|---|---|---|
| **Độ dài** | | |
| [strlen](#strlen) | Đếm số ký tự của chuỗi | `<string.h>` |
| **So sánh** | | |
| [strcmp](#strcmp) | So sánh 2 chuỗi (0 = giống nhau) | `<string.h>` |
| [strncmp](#strncmp) | So sánh n ký tự đầu (kiểm tra tiền tố, vd `"200"`) | `<string.h>` |
| [strcasecmp](#strcasecmp) | So sánh không phân biệt hoa thường | `<strings.h>` |
| **Sao chép, ghép, tạo chuỗi** | | |
| [strcpy](#strcpy) | Chép chuỗi sang mảng khác | `<string.h>` |
| [strncpy](#strncpy) | Chép tối đa n ký tự | `<string.h>` |
| [strcat](#strcat) | Nối chuỗi vào cuối chuỗi khác | `<string.h>` |
| [strncat](#strncat) | Nối tối đa n ký tự vào cuối | `<string.h>` |
| [sprintf](#sprintf) | Ghép chuỗi theo định dạng kiểu printf vào mảng | `<stdio.h>` |
| [snprintf](#snprintf) | Như sprintf nhưng giới hạn kích thước, không tràn | `<stdio.h>` |
| **Tách / đọc dữ liệu từ chuỗi** | | |
| [sscanf](#sscanf) | Đọc các từ / số từ chuỗi theo mẫu, đếm được số tham số | `<stdio.h>` |
| [strtok](#strtok) | Tách chuỗi thành từng từ theo dấu phân cách | `<string.h>` |
| [strtok_r](#strtok_r) | Như strtok nhưng an toàn đa luồng | `<string.h>` |
| **Tìm kiếm** | | |
| [strchr](#strchr) | Tìm ký tự xuất hiện đầu tiên (vd tìm `'\n'`) | `<string.h>` |
| [strrchr](#strrchr) | Tìm ký tự xuất hiện cuối cùng | `<string.h>` |
| [strstr](#strstr) | Tìm chuỗi con | `<string.h>` |
| [strcspn](#strcspn) | Độ dài đoạn đầu không chứa các ký tự cho trước (xoá `'\n'`) | `<string.h>` |
| [strspn](#strspn) | Độ dài đoạn đầu chỉ gồm các ký tự cho trước | `<string.h>` |
| **Đổi chuỗi sang số** | | |
| [atoi](#atoi) | Chuỗi → int (không báo lỗi) | `<stdlib.h>` |
| [strtol / strtoll](#strtol--strtoll) | Chuỗi → long / long long, biết được chỗ hết số (phát hiện rác) | `<stdlib.h>` |
| **Ký tự** | | |
| [isdigit, isalpha, isalnum, isspace, isupper, islower](#isdigit--isalpha--isalnum--isspace--isupper--islower) | Kiểm tra loại ký tự (số, chữ, khoảng trắng…) | `<ctype.h>` |
| [toupper / tolower](#toupper--tolower) | Đổi ký tự sang hoa / thường | `<ctype.h>` |
| **Bộ nhớ (theo byte)** | | |
| [memset](#memset) | Gán cùng một giá trị cho n byte (xoá struct về 0) | `<string.h>` |
| [memcpy](#memcpy) | Chép n byte (2 vùng không chồng nhau) | `<string.h>` |
| [memmove](#memmove) | Chép n byte, cho phép chồng nhau (dồn bộ đệm) | `<string.h>` |
| [memcmp](#memcmp) | So sánh n byte | `<string.h>` |
| [memchr](#memchr) | Tìm 1 byte trong n byte đầu | `<string.h>` |
| **Đọc dòng** | | |
| [fgets](#fgets) | Đọc 1 dòng từ bàn phím (giữ lại `'\n'`) | `<stdio.h>` |

---

## Độ dài

### strlen
```c
size_t strlen(const char *s);
```
- `s`: chuỗi kết thúc bằng `'\0'`.
- Trả về: số ký tự đứng trước `'\0'` (không tính `'\0'`). Chuỗi rỗng `""` → `0`.

```c
strlen("LOGIN");   // 5
strlen("");        // 0
```

---

## So sánh

### strcmp
```c
int strcmp(const char *s1, const char *s2);
```
- `s1`, `s2`: hai chuỗi cần so sánh.
- Trả về:
  - `0` nếu hai chuỗi giống hệt nhau;
  - số `< 0` nếu `s1` đứng trước `s2` (theo mã ASCII);
  - số `> 0` nếu `s1` đứng sau `s2`.
  - (Không chắc là đúng `-1`/`1` → chỉ so với 0.)

```c
if (strcmp(cmd, "LIST") == 0) { /* là lệnh LIST */ }
strcmp("abc", "abd");   // < 0
strcmp("b", "a");       // > 0
```

### strncmp
```c
int strncmp(const char *s1, const char *s2, size_t n);
```
- `n`: so tối đa `n` ký tự đầu (dừng sớm nếu gặp `'\0'`).
- Trả về: như `strcmp` nhưng chỉ xét `n` ký tự đầu. `n == 0` → `0`.

```c
strncmp("200 OK", "200", 3);   // 0  -> phản hồi bắt đầu bằng "200"
strncmp("401 X", "200", 3);    // != 0
```

### strcasecmp
```c
int strcasecmp(const char *s1, const char *s2);   // <strings.h>
```
- Trả về: như `strcmp` nhưng **không phân biệt hoa thường**.

```c
strcasecmp("list", "LIST");   // 0
```

---

## Sao chép, ghép

### strcpy
```c
char *strcpy(char *dest, const char *src);
```
- `dest`: mảng đích (phải đủ chỗ cho `strlen(src) + 1`).
- `src`: chuỗi nguồn.
- Trả về: `dest`. Không kiểm tra tràn — `dest` nhỏ hơn thì ghi đè bộ nhớ.

```c
char name[16];
strcpy(name, "user01");   // name = "user01"
```

### strncpy
```c
char *strncpy(char *dest, const char *src, size_t n);
```
- `n`: chép tối đa `n` ký tự.
- Trả về: `dest`.
  - Nếu `strlen(src) < n`: chép hết rồi lấp `'\0'` cho đủ `n` byte.
  - Nếu `strlen(src) >= n`: chép đúng `n` ký tự, **không** thêm `'\0'` → phải tự thêm.

```c
char id[4];
strncpy(id, "P01xyz", sizeof(id) - 1);
id[sizeof(id) - 1] = '\0';   // id = "P01"
```

### strcat
```c
char *strcat(char *dest, const char *src);
```
- `dest`: chuỗi đích (đã có `'\0'`), đủ chỗ cho `strlen(dest) + strlen(src) + 1`.
- `src`: chuỗi nối vào cuối.
- Trả về: `dest`.

```c
char res[64] = "200 OK";
strcat(res, " 5");   // res = "200 OK 5"
```

### strncat
```c
char *strncat(char *dest, const char *src, size_t n);
```
- `n`: nối tối đa `n` ký tự của `src`; **luôn** thêm `'\0'` ở cuối.
- Trả về: `dest`.

```c
char res[16] = "ab";
strncat(res, "cdef", 2);   // res = "abcd"
```

### sprintf
```c
int sprintf(char *str, const char *format, ...);
```
- `str`: mảng đích. `format`: chuỗi định dạng như `printf`.
- Trả về: số ký tự đã ghi (không tính `'\0'`); số âm nếu lỗi. Không kiểm tra tràn.

```c
char mes[64];
int n = sprintf(mes, "200 OK %d\n", 5);   // mes = "200 OK 5\n", n = 9
```

### snprintf
```c
int snprintf(char *str, size_t size, const char *format, ...);
```
- `size`: kích thước mảng `str`; ghi tối đa `size - 1` ký tự + `'\0'` (luôn có `'\0'` nếu `size > 0`).
- Trả về: số ký tự **lẽ ra** được ghi nếu đủ chỗ (không tính `'\0'`):
  - `< size` → ghi đủ;
  - `>= size` → bị cắt bớt;
  - số âm nếu lỗi.

```c
char buf[8];
int n = snprintf(buf, sizeof(buf), "%s", "user01_long");   // buf = "user01_", n = 11 (bị cắt)
```

Định dạng hay dùng: `%d` int · `%ld` long · `%lld` long long · `%s` chuỗi · `%c` ký tự · `%02d` thêm số 0 (`05`) · `%%` ký tự `%`.

---

## Tách / đọc dữ liệu từ chuỗi

### sscanf
```c
int sscanf(const char *str, const char *format, ...);
```
- `str`: chuỗi nguồn. `format`: mẫu đọc. `...`: địa chỉ các biến nhận (`&x`; mảng char thì không cần `&`).
- Trả về:
  - số biến đọc thành công (0, 1, 2…);
  - `0` nếu phần tử đầu tiên đã không khớp;
  - `EOF` (-1) nếu chuỗi rỗng / chỉ toàn khoảng trắng.

```c
char cmd[64], a1[64], a2[64], extra[64];
int n = sscanf("ORDER P01 2", "%63s %63s %63s %63s", cmd, a1, a2, extra);
// n = 3, cmd = "ORDER", a1 = "P01", a2 = "2"
sscanf("", "%63s", cmd);          // -1 (EOF)
int x; sscanf("abc", "%d", &x);   // 0
sscanf("12abc", "%d", &x);        // 1, x = 12 (không báo rác phía sau)
```
`%63s` = đọc tối đa 63 ký tự không chứa khoảng trắng · `%[^|]` = đọc tới dấu `|`.

### strtok
```c
char *strtok(char *str, const char *delim);
```
- `str`: chuỗi cần tách (lần gọi đầu); các lần sau truyền `NULL`. Chuỗi bị **sửa** (chèn `'\0'`).
- `delim`: tập ký tự phân cách (vd `" \t"`). Nhiều dấu phân cách liền nhau tính là một.
- Trả về: con trỏ tới từ tiếp theo; `NULL` khi hết từ.
- Không an toàn khi nhiều luồng gọi cùng lúc → dùng `strtok_r`.

```c
char line[] = "BOOK 1 2 3";
char *tok = strtok(line, " ");
while (tok != NULL) {
    printf("%s\n", tok);          // BOOK / 1 / 2 / 3
    tok = strtok(NULL, " ");
}
```

### strtok_r
```c
char *strtok_r(char *str, const char *delim, char **saveptr);
```
- `saveptr`: địa chỉ một biến `char *` để lưu vị trí đang tách (mỗi luồng một biến riêng).
- Trả về: như `strtok`.

```c
char line[] = "BOOK 1 2";
char *save;
char *tok = strtok_r(line, " ", &save);   // "BOOK"
tok = strtok_r(NULL, " ", &save);         // "1"
```

---

## Tìm kiếm

### strchr
```c
char *strchr(const char *s, int c);
```
- `c`: ký tự cần tìm.
- Trả về: con trỏ tới lần xuất hiện **đầu tiên** của `c`; `NULL` nếu không có. (`c == '\0'` → trỏ tới `'\0'` cuối chuỗi.)

```c
char buf[] = "LIST\nQUIT\n";
char *nl = strchr(buf, '\n');   // nl trỏ tới '\n' đầu tiên (vị trí 4)
```

### strrchr
```c
char *strrchr(const char *s, int c);
```
- Trả về: con trỏ tới lần xuất hiện **cuối cùng** của `c`; `NULL` nếu không có.

```c
strrchr("a/b/c.txt", '/');   // trỏ tới "/c.txt"
```

### strstr
```c
char *strstr(const char *haystack, const char *needle);
```
- `haystack`: chuỗi để tìm trong đó. `needle`: chuỗi con cần tìm.
- Trả về: con trỏ tới vị trí đầu tiên `needle` xuất hiện; `NULL` nếu không có. `needle == ""` → trả `haystack`.

```c
if (strstr("Keyboard", "board") != NULL) { /* có chứa */ }
```

### strcspn
```c
size_t strcspn(const char *s, const char *reject);
```
- `reject`: tập ký tự cần tránh.
- Trả về: độ dài đoạn đầu của `s` **không chứa** ký tự nào trong `reject`. Không gặp ký tự nào → `strlen(s)`.

```c
char in[] = "LIST\n";
in[strcspn(in, "\r\n")] = '\0';   // strcspn = 4 -> in = "LIST" (xoá '\n' sau fgets)
```

### strspn
```c
size_t strspn(const char *s, const char *accept);
```
- Trả về: độ dài đoạn đầu của `s` **chỉ gồm** ký tự trong `accept`.

```c
strspn("123abc", "0123456789");               // 3
strspn("12", "0123456789") == strlen("12");   // true -> toàn chữ số
```

---

## Đổi chuỗi sang số

### atoi
```c
int atoi(const char *nptr);
```
- Bỏ khoảng trắng đầu, đọc dấu `+`/`-` (nếu có) rồi các chữ số đến khi gặp ký tự khác.
- Trả về: giá trị số đọc được; **không có chữ số nào → `0`** (không phân biệt được với `"0"`); tràn số → không xác định.

```c
atoi("42");    // 42
atoi("4x");    // 4
atoi("abc");   // 0
atoi("-7");    // -7
```

### strtol / strtoll
```c
long      strtol (const char *nptr, char **endptr, int base);
long long strtoll(const char *nptr, char **endptr, int base);
```
- `nptr`: chuỗi số.
- `endptr`: nhận con trỏ tới ký tự **đầu tiên không đọc được** (truyền `NULL` nếu không cần).
- `base`: cơ số (`10` thập phân; `0` = tự nhận `0x`, `0`).
- Trả về:
  - giá trị đọc được;
  - không có chữ số nào → `0` và `*endptr = nptr`;
  - tràn → `LONG_MAX`/`LONG_MIN` (`LLONG_MAX`/`LLONG_MIN`), `errno = ERANGE`.

```c
char *end;
long v = strtol("123", &end, 10);   // v = 123, *end == '\0' -> hợp lệ
v = strtol("12a", &end, 10);        // v = 12,  *end == 'a'  -> có rác
v = strtol("abc", &end, 10);        // v = 0,   end == chuỗi gốc -> không phải số
```

---

## Ký tự (`<ctype.h>`)

### isdigit / isalpha / isalnum / isspace / isupper / islower
```c
int isdigit(int c);   int isalpha(int c);   int isalnum(int c);
int isspace(int c);   int isupper(int c);   int islower(int c);
```
- `c`: ký tự (giá trị `unsigned char` hoặc `EOF`).
- Trả về: **khác 0** nếu đúng (không nhất thiết là `1`), `0` nếu sai.
  - `isdigit`: `'0'`–`'9'` · `isalpha`: chữ cái · `isalnum`: chữ hoặc số · `isspace`: cách, tab, `\n`, `\r`…

```c
isdigit('5');   // != 0
isdigit('x');   // 0
```

### toupper / tolower
```c
int toupper(int c);   int tolower(int c);
```
- Trả về: chữ hoa/thường tương ứng; ký tự không phải chữ cái → trả nguyên `c`.

```c
toupper('a');   // 'A'
toupper('1');   // '1'
```

---

## Bộ nhớ (`mem*`: làm việc theo số byte, không cần `'\0'`)

### memset
```c
void *memset(void *s, int c, size_t n);
```
- Gán `n` byte đầu của `s` bằng giá trị `c`.
- Trả về: `s`.

```c
struct sockaddr_in addr;
memset(&addr, 0, sizeof(addr));   // xoá sạch struct
```

### memcpy
```c
void *memcpy(void *dest, const void *src, size_t n);
```
- Chép `n` byte từ `src` sang `dest`. Hai vùng **không được chồng nhau**.
- Trả về: `dest`.

```c
char a[] = "hello", b[6];
memcpy(b, a, 6);   // b = "hello" (6 byte gồm cả '\0')
```

### memmove
```c
void *memmove(void *dest, const void *src, size_t n);
```
- Như `memcpy` nhưng **cho phép** hai vùng chồng nhau.
- Trả về: `dest`.

```c
char buf[] = "LIST\nQUI";
memmove(buf, buf + 5, 4);   // dồn "QUI" + '\0' lên đầu -> buf = "QUI"
```

### memcmp
```c
int memcmp(const void *s1, const void *s2, size_t n);
```
- Trả về: như `strcmp` (`0`, `< 0`, `> 0`) nhưng so đúng `n` byte, không dừng ở `'\0'`.

```c
memcmp("abc", "abd", 2);   // 0
```

### memchr
```c
void *memchr(const void *s, int c, size_t n);
```
- Tìm byte `c` trong `n` byte đầu của `s`.
- Trả về: con trỏ tới byte đó; `NULL` nếu không có.

```c
char *nl = memchr(buf, '\n', len);   // tìm '\n' trong len byte vừa recv
```

---

## Đọc dòng từ bàn phím

### fgets
```c
char *fgets(char *s, int size, FILE *stream);
```
- `s`: mảng nhận. `size`: kích thước mảng (đọc tối đa `size - 1` ký tự). `stream`: `stdin` khi đọc bàn phím.
- Dừng sau khi đọc `'\n'` (**giữ lại** `'\n'` trong `s`) hoặc khi đủ `size - 1` ký tự; luôn thêm `'\0'`.
- Trả về: `s` nếu đọc được; `NULL` nếu hết dữ liệu (Ctrl+D) mà chưa đọc được ký tự nào, hoặc lỗi.

```c
char in[256];
if (fgets(in, sizeof(in), stdin) != NULL) {
    in[strcspn(in, "\r\n")] = '\0';   // bỏ '\n'
}
```
