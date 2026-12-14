# Tra nhanh API mạng: socket · pthread

## Server TCP — 5 bước

```c
int listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);       // 1. tạo socket

int yes = 1;                                                     //    (tuỳ chọn) chạy lại ngay
setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));

struct sockaddr_in addr;
memset(&addr, 0, sizeof(addr));
addr.sin_family = AF_INET;
addr.sin_port = htons(atoi(argv[1]));     // htons: đổi sang thứ tự byte mạng — QUÊN là sai cổng
addr.sin_addr.s_addr = INADDR_ANY;        // nghe trên mọi địa chỉ
bind(listener, (struct sockaddr *)&addr, sizeof(addr));         // 2. gắn cổng
listen(listener, 64);                                            // 3. bắt đầu nghe

struct sockaddr_in caddr; socklen_t clen = sizeof(caddr);
int fd = accept(listener, (struct sockaddr *)&caddr, &clen);    // 4. chờ client (chặn)
// inet_ntoa(caddr.sin_addr), ntohs(caddr.sin_port) -> IP, cổng client

recv(...) / send(...)                                            // 5. trao đổi
close(fd);
```

## Client TCP

```c
int sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
struct sockaddr_in addr;
memset(&addr, 0, sizeof(addr));
addr.sin_family = AF_INET;
addr.sin_port = htons(atoi(argv[2]));
addr.sin_addr.s_addr = inet_addr(argv[1]);        // "127.0.0.1" -> số
if (connect(sock, (struct sockaddr *)&addr, sizeof(addr)) < 0) { perror("connect"); return 1; }
```

## send / recv

```c
int n = recv(fd, buf, sizeof(buf) - 1, 0);   // chừa 1 chỗ cho '\0'
// n > 0 : nhận n byte (KHÔNG có '\0' -> tự thêm buf[n] = '\0')
// n == 0: bên kia đã đóng kết nối
// n < 0 : lỗi
send(fd, msg, strlen(msg), 0);                // strlen, KHÔNG phải sizeof(msg) nếu msg là con trỏ
```

**TCP là dòng byte, không có ranh giới tin nhắn:**
- 1 lần `send("A\nB\n")` có thể tới bằng 2 lần `recv` (`"A\nB"` + `"\n"`) → phải **ghép bộ đệm**.
- 2 lần `send` liên tiếp có thể tới chung 1 lần `recv` → phải **cắt theo `\n`**.
- Khung code đã xử lý cả hai (điểm "Nâng cao: phân mảnh/gộp" trong thang điểm).

## UDP

```c
int sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
// server: bind như TCP, KHÔNG listen/accept
struct sockaddr_in from; socklen_t flen = sizeof(from);
int n = recvfrom(sock, buf, sizeof(buf) - 1, 0, (struct sockaddr *)&from, &flen);
sendto(sock, reply, strlen(reply), 0, (struct sockaddr *)&from, sizeof(from));  // trả về người gửi
// client: sendto(địa chỉ server) rồi recvfrom(..., NULL, NULL)
```
1 `sendto` = đúng 1 `recvfrom` (giữ ranh giới), nhưng có thể **mất gói** → client cần timeout + gửi lại.

---

## pthread

```c
#include <pthread.h>          // biên dịch thêm -pthread

void *worker(void *arg) {
    int fd = *(int *)arg;
    free(arg);
    ...
    return NULL;
}

int *p = malloc(sizeof(int));   // MỖI luồng 1 vùng nhớ riêng
*p = fd;
pthread_t tid;
pthread_create(&tid, NULL, worker, p);
pthread_detach(tid);            // tự giải phóng khi luồng kết thúc (không cần join)
```

**Sai kinh điển:** `pthread_create(&tid, NULL, worker, &fd);` — `fd` là biến của vòng lặp `accept`,
client sau ghi đè trước khi luồng kịp đọc → 2 luồng cùng 1 fd. Khung `malloc` 1 `int` riêng cho mỗi luồng (`int *arg`).

### Mutex

```c
pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;   // biến toàn cục

pthread_mutex_lock(&lock);
// đọc + kiểm tra + sửa dữ liệu chung — PHẢI nằm trọn trong lock
if (stock >= q) stock -= q;
pthread_mutex_unlock(&lock);
```

- **Mọi** nhánh `return`/`break` trong vùng lock phải `unlock` trước → nếu không: deadlock lần sau.
  Cách an toàn: trong lock chỉ ghi phản hồi vào biến `response`, unlock rồi mới `send` + `return`.
- 2 mutex trở lên: luôn khoá theo **cùng một thứ tự** (vd theo chỉ số tăng dần) để tránh deadlock.
- Đếm số client (`number_of_clients++/--`) cũng là dữ liệu chung → trong lock.

---

## Lỗi `bind: Address already in use`

Server vừa tắt, cổng còn ở TIME_WAIT. Đợi ~1 phút, đổi cổng, hoặc thêm trước `bind`: `int yes = 1; setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));`. Server cũ còn chạy →
`pkill server` hoặc đổi cổng.

## SIGPIPE

`send()` tới socket mà client đã đóng → Linux gửi tín hiệu SIGPIPE → **server chết im lặng**.
Khung: `send_str` dùng `MSG_NOSIGNAL` → `send` chỉ trả -1. Lưu ý: các `send(..., 0)` trực tiếp (dòng LIST, phản hồi ORDER) không có cờ này. Cách chặn hết một lần: `signal(SIGPIPE, SIG_IGN);` đầu `main` (`#include <signal.h>`).
