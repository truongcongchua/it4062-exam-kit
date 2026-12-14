setsockopt thay đổi các tùy chọn của một socket đã tạo. Trong TCP server, nó thường dùng với SO_REUSEADDR  
```
int opt = 1;
setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
```
Tham số:

server_fd: socket cần cấu hình.
SOL_SOCKET: tùy chọn ở mức socket.
SO_REUSEADDR: cho phép bind lại vào địa chỉ/port đang ở trạng thái TIME_WAIT.
&opt, sizeof(opt): giá trị bật tùy chọn (1 là bật).
Vì sao cần

Khi bạn tắt server (Ctrl+C) rồi chạy lại ngay, kết nối cũ có thể còn ở trạng thái TIME_WAIT trong khoảng 30–60 giây. Nếu không có SO_REUSEADDR, bind sẽ thất bại với lỗi:
```
bind: Address already in use
```
Có tùy chọn này, bạn chạy lại server ngay được, rất tiện khi vừa sửa code vừa test.

Có bắt buộc không

Không bắt buộc. Server vẫn chạy đúng nếu thiếu nó, chỉ là sẽ gặp lỗi trên khi restart nhanh. Vì vậy hầu như mọi TCP server đều thêm nó.  
ssize_t la kieu cau truc du lieu gi, khac gi size_t  
int setsockopt(int sockfd, int level, int optname,
               const void *optval, socklen_t optlen); dung de thay doi thiet lap cho mot socket
Trả về 0 nếu thành công, -1 nếu lỗi.  
VD: setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt))  
Phải dùng biến opt rồi truyền &opt (không truyền thẳng số 1), vì tham số yêu cầu con trỏ.  
SO_REUSEADDR làm gì

Cho phép bind vào một cổng mà kết nối cũ trên cổng đó chưa dọn xong.

Khi bạn tắt server, TCP không xóa kết nối ngay. Phía đóng trước sẽ giữ socket ở trạng thái TIME_WAIT khoảng 30 đến 60 giây (để chắc chắn các gói tin muộn trên mạng không lẫn vào kết nối mới). Trong thời gian đó, hệ điều hành coi cổng là "đang bận".

Tại sao cần

Tình huống:
```
chạy server cổng 8000  →  có client kết nối  →  tắt server  →  chạy lại ngay
```
Không có SO_REUSEADDR: bind thất bại, in ra bind: Address already in use, phải đợi khoảng một phút.
Có SO_REUSEADDR: bind thành công ngay, chạy lại được liền. Thứ tự bắt buộc: gọi sau socket và trước bind. Gọi sau bind thì không còn tác dụng.  
SOL_SOCKET = Socket Options Level SOCKET, nghĩa là "mức tùy chọn: socket".
SO_REUSEADDR = Socket Option REUSE ADDRess, nghĩa là "tùy chọn socket: dùng lại địa chỉ". Tiền tố SO_ chỉ là "socket option" (tùy chọn ở mức socket).  


IPPROTO_TCP: macro de chon giao thuc TCP khi khoi tao socket

```
if (client == -1) {
    perror("accept");       // 1. báo lỗi
    close(listener);        // 2. dọn tài nguyên
    exit(EXIT_FAILURE);     // 3. dừng chương trình
}
```
K phai luc nao cung can lam du  
perror: nên có gần như luôn luôn, để biết lỗi ở đâu.
close: về mặt kỹ thuật là thừa khi sắp exit, vì hệ điều hành tự đóng mọi socket khi tiến trình kết thúc. Nhưng viết ra thì code rõ ràng, và bắt buộc phải có khi không thoát (ví dụ chỉ bỏ qua client lỗi rồi chạy tiếp).
exit: chỉ phù hợp khi lỗi là nghiêm trọng, không cứu được.  
socket, setsockopt, bind, listen lỗi thì server không thể hoạt động, nên thoát là đúng. Nhưng accept lỗi thường chỉ là sự cố của một lần kết nối (client ngắt giữa chừng, tín hiệu ngắt...), server vẫn khỏe. Nếu exit ở đây thì chỉ một client lỗi cũng làm sập cả server.  
Trong vòng while (1) nên viết:  
```
int client = accept(listener, NULL, NULL);
if (client == -1) {
    perror("accept");
    continue;          // bỏ qua, chờ client tiếp theo
}
```  

Hàm accept()
Hàm được sử dụng ở phía server để chấp nhận một kết nối đến từ client trên
một socket đang ở trạng thái chờ sau khi đã gọi hàm listen(). Hàm này lấy một kết
nối từ hàng đợi các kết nối đã hoàn thành và tạo ra một socket mới để giao tiếp với
client đó. -> Tai sao socket() da tao socket roi, accept() lai tao socket nua?  
Vi socket() tao listening socket, accept() tao connected socket. Listening socket chi de don ket noi moi, con connected socket de noi chuyen voi mot client. Day la quy dinh cua giao thuc TCP, va nhan he dieu hanh dc cai dat dung nhu v
- Theo máy trạng thái của TCP, một socket ở trạng thái LISTEN thì chỉ đón kết nối. Socket đã bắt tay xong thì ở trạng thái ESTABLISHED và mới truyền được dữ liệu.
- Nhan he dieu hanh giữ hàng đợi kết nối cho socket LISTEN và buffer dữ liệu riêng cho mỗi socket ESTABLISHED.  
Listening socket không dùng recv/send vi no ko co doi tac. Ham recv() can biet gui cho ai, send() can biet nhan tu ai.

Y nghia ten tung header
| Header | Đọc là | Ý nghĩa | Nhớ để làm gì |
|---|---|---|---|
| `sys/types.h` | **sys**tem **types** | Các kiểu dữ liệu của hệ thống (`size_t`, `ssize_t`, `pid_t`) | Chỉ là nền, thầy luôn include cho chắc |
| `sys/socket.h` | **sys**tem **socket** | Hàm và hằng của chính socket | `socket`, `bind`, `listen`, `accept`, `send`, `recv`, `AF_INET`, `SOCK_STREAM` |
| `netinet/in.h` | **net**work **inet** → **in**ternet | Kiểu và hằng của họ địa chỉ Internet | `sockaddr_in`, `INADDR_ANY`, `IPPROTO_TCP` |
| `arpa/inet.h` | **ARPA** (mạng Internet đời đầu) + **inet** | Chuyển đổi địa chỉ IP, byte order | `htons`, `htonl`, `inet_addr`, `inet_ntoa` |
| `netdb.h` | **net**work **d**ata**b**ase | "Cơ sở dữ liệu mạng" (DNS, tên host, dịch vụ) | `getaddrinfo`, `gethostbyname` |
| `unistd.h` | **uni**x **std**: chuẩn UNIX | Các lời gọi hệ thống UNIX cơ bản | `close`, `read`, `write`, `fork` |
| `errno.h` | **err**or **no**. | Số hiệu lỗi | `errno`, `EINTR`, `EAGAIN` |
| `sys/select.h` / `poll.h` | select / poll | Chờ nhiều socket cùng lúc | `select`, `poll` |
| `pthread.h` | **p**osix **thread** | Luồng POSIX | `pthread_create` |
| `sys/wait.h` | system **wait** | Chờ tiến trình con | `wait`, `waitpid` |
| `signal.h` | signal | Tín hiệu | `signal`, `SIGCHLD` |  

ssize_t send (
int sockfd, // socket ở trạng thái đã kết nối  
const void *buf, // buffer chứa dữ liệu cần gửi  
size_t len, // số byte cần gửi -> phai la du lieu that, lay bang strlen(buf), chu k phai kich thuoc da khai bao cho buf vì send gửi đúng len byte bắt đầu từ buf  
int flags // cờ quy định cách truyền, mặc định là 0  
)  
Can phan biet sizeof(buf) - suc chua cua mang, luon bang kich thuoc da khai bao va strlen(buf) - do dai chuoi, thay doi theo noi dung.

ssize_t recv (  
int sockfd, // socket ở trạng thái đã kết nối  
void *buf, // buffer chứa dữ liệu sẽ nhận được  
size_t n, // số byte muốn nhận (độ dài của buffer) -> lay bang sizeof(buf) vi chua nhan du lieu nen strlen(buf) k co gi de do  
int flags // cờ quy định cách nhận, mặc định là 0   
)  
exit thuoc thu vien stdlib  

Quy uoc: argv[0] la ten chuong trinh

File descriptor là chỉ mục (int) trỏ tới một cấu trúc dữ liệu thật nằm trong kernel.  
![alt text](image.png)
Số int bạn cầm chỉ là số thứ tự dòng trong bảng. Toàn bộ thông tin thật (địa chỉ, buffer, trạng thái) nằm trong kernel, chương trình của bạn không được chạm trực tiếp. Mỗi lần gọi send(4, ...), kernel tra dòng số 4 để biết nói chuyện với client nào.  
Hàm accept() trả về file descriptor của client, lưu vào biến in client = accept(), sau đó để cho send gọi send(client,...).

Recv() có 3 loại giá trị trả về  
Hai đoạn code khác nhau vì `recv` có **3 loại giá trị trả về**, và mỗi đoạn xử lý một phần khác nhau:

| Giá trị | Ý nghĩa |
|---|---|
| `> 0` | Nhận được đúng số byte đó |
| `== 0` | Bên kia đã đóng kết nối (đóng bình thường) |
| `== -1` | Có lỗi (xem `errno`) |  

Khi viết bài của mình trong vòng lặp, nên dùng dạng này:
```
ret = recv(client, buf, sizeof(buf) - 1, 0);
if (ret < 0) {
    perror("recv");
    break;
}
if (ret == 0) {
    printf("Client closed connection\n");
    break;
}
buf[ret] = '\0';
```

Vì với flags = 0 thì read(fd, buf, len) và recv(fd, buf, len, 0) làm đúng một việc, nên dùng cái nào cũng được.  
Khi nào mới cần recv  
- Cần MSG_PEEK (xem dữ liệu mà không lấy ra khỏi buffer).
- Cần MSG_DONTWAIT (đọc không chặn).
- Cần MSG_WAITALL (đợi đủ số byte).
- Cần MSG_OOB (dữ liệu khẩn).   
read() không thuộc chuẩn C. Nó là system call của POSIX/Unix, khai báo trong <unistd.h>.  
Khi flag = 0 thì read = recv, write = send  
```
read(sockfd, buf, n)   ≡  recv(sockfd, buf, n, 0)
write(sockfd, buf, n)  ≡  send(sockfd, buf, n, 0)
```  
Hai lưu ý nhỏ  
- Phép tương đương chỉ đúng khi fd là socket. read/write còn dùng được cho file, bàn phím, pipe, còn recv/send thì không.  
- send với flags = 0 có một khác biệt nhỏ: nếu đối phương đã đóng, cả send và write đều có thể gây tín hiệu SIGPIPE. Muốn tránh thì send có cờ MSG_NOSIGNAL, còn write thì không có cách tương đương trực tiếp. Khi bài tập chưa dùng cờ này thì hai hàm giống hệt nhau.

Vòng đời của TCP server: socket → bind → listen → accept → recv/send → close  
Client ngắn hơn vì không cần nhận kết nối: socket → connect → send/recv → close

# Notes: kiểu dữ liệu hệ thống khi lập trình socket

| Chỗ dùng | Kiểu đúng | Header | Ghi chú |
|---|---|---|---|
| Giá trị trả về của `read/write/recv/send` | `ssize_t` | `<sys/types.h>` | Có dấu, vì cần chứa `-1` |
| Độ dài buffer, số byte yêu cầu | `size_t` | `<stddef.h>` | Không dấu |
| Độ dài địa chỉ (`accept`, `connect`, `bind`) | `socklen_t` | `<sys/socket.h>` | Đối số thứ 3 của `accept` là `socklen_t *` |
| Cổng | `uint16_t` | `<stdint.h>` | `htons()` nhận và trả về kiểu này |
| Địa chỉ IPv4 | `uint32_t` hoặc `in_addr_t` | `<stdint.h>`, `<netinet/in.h>` | `htonl()` dùng `uint32_t` |
| File descriptor / socket | `int` | | Giữ nguyên `int`, đây là kiểu chuẩn của fd |

## Lưu ý

- **So sánh có dấu với không dấu**: số có dấu bị đổi sang không dấu, nên `-1` thành số rất lớn. `int i = -1; size_t n = 10; i < n` cho kết quả sai.
- Toàn `int` thì không gặp lỗi trên, nhưng `sizeof` và `strlen` trả về `size_t`, nên `int n` so với chúng vẫn dính bẫy.
- **Luôn kiểm tra lỗi trước, rồi mới ép kiểu**:
  ```c
  ssize_t n = send(fd, buf, len, 0);
  if (n < 0) { /* lỗi */ }
  else if ((size_t)n < len) { /* ghi thiếu */ }
  ```
- Ép `n` (đã `>= 0`) sang `size_t` luôn an toàn. Ép `len` sang `ssize_t` có thể sai nếu `len` quá lớn.
- Đừng lưu kết quả `read/recv` vào `size_t`: `n < 0` sẽ không bao giờ đúng.
- `read` với `recv(..., 0)`, `write` với `send(..., 0)` là tương đương trên socket. `read/write` dùng được cho cả file và stdin.
- `printf`: `size_t` dùng `%zu`, `ssize_t` dùng `%zd`.
- Cổng và IP phải qua `htons/htonl` khi gán vào `sockaddr_in`, và `ntohs/ntohl` khi đọc ra.
- Biên dịch với `-Wall -Wextra` để compiler cảnh báo `-Wsign-compare`.

write() co the ghi thieu trong cac truong hop:  
bị tín hiệu ngắt giữa chừng;  
hết chỗ ghi (đĩa đầy, vượt giới hạn dung lượng);  
fd ở chế độ non-blocking và bộ đệm gửi đã đầy;  
ghi vào pipe hoặc socket khi bộ đệm của kernel không đủ chỗ.  

send có bị như vậy không

Có, cùng cơ chế. Khác nhau chỉ ở mức thường gặp:  
- Với socket blocking (mặc định), send thường chờ đến khi gửi hết rồi mới trả về, nên ít khi thiếu. Đề của bạn cũng nói vậy ở mục ràng buộc.
- Nhưng chuẩn vẫn cho phép send trả về nhỏ hơn len, chẳng hạn khi bị tín hiệu ngắt. Với socket non-blocking thì thiếu là chuyện bình thường.
- Muốn chắc chắn, vòng lặp gửi đủ vẫn nên viết cho send:  
```
size_t sent = 0;
while (sent < n) {
    ssize_t k = send(fd, buf + sent, n - sent, 0);
    if (k < 0) { /* lỗi */ break; }
    sent += k;
}
```

```
addr.sin_port = htons(atoi(argv[2]));
addr.sin_addr.s_addr = inet_addr(argv[1]);
```  
-> IP k cần htons như port vì inet_addr() đã trả về sẵn giá trị theo network byte order rồi, còn atoi() thì trả về số bình thường theo host byte order.

return: kết thúc hàm hiện tại  
exit: đóng luôn cả chương trình

Các hàm thường dùng khi thao tác với tệp trong C, chia hai nhóm theo hai tầng đã nói ở trên.

## Nhóm 1: `FILE *` (thư viện chuẩn, `<stdio.h>`, có bộ đệm)

**Mở và đóng**

| Hàm | Việc làm |
|---|---|
| `fopen(path, mode)` | Mở tệp, trả `FILE *` hoặc `NULL` |
| `fclose(f)` | Đẩy dữ liệu còn lại, đóng tệp, giải phóng |
| `fflush(f)` | Đẩy bộ đệm ghi xuống tệp mà chưa đóng |

**Đọc và ghi nhị phân (bài này dùng nhóm này)**

| Hàm | Việc làm |
|---|---|
| `fread(buf, size, count, f)` | Đọc tối đa `count` phần tử; trả số phần tử đọc được, `0` khi hết tệp |
| `fwrite(buf, size, count, f)` | Ghi `count` phần tử; trả số phần tử đã ghi |

Gọi với `size = 1` thì giá trị trả về chính là số byte.

**Đọc và ghi văn bản**

| Hàm | Việc làm |
|---|---|
| `fgets(buf, n, f)` | Đọc một dòng, dừng ở `\n` hoặc khi đủ `n-1` byte; trả `NULL` khi hết tệp |
| `fputs(str, f)` | Ghi một xâu (dừng ở `\0`) |
| `fprintf(f, fmt, ...)` | Ghi có định dạng |
| `fscanf(f, fmt, ...)` | Đọc có định dạng |
| `fgetc(f)` / `fputc(c, f)` | Đọc hoặc ghi một ký tự |

**Di chuyển và kiểm tra**

| Hàm | Việc làm |
|---|---|
| `fseek(f, offset, whence)` | Nhảy tới vị trí (`SEEK_SET`, `SEEK_CUR`, `SEEK_END`) |
| `ftell(f)` | Vị trí hiện tại; sau `fseek(f, 0, SEEK_END)` thì là kích thước tệp |
| `rewind(f)` | Về đầu tệp |
| `feof(f)` / `ferror(f)` | Đã hết tệp / có lỗi chưa |

## Nhóm 2: file descriptor (mức thấp, `<unistd.h>`, `<fcntl.h>`, không đệm)

| Hàm | Việc làm |
|---|---|
| `open(path, flags)` | Mở, trả fd (số nguyên) hoặc `-1` |
| `read(fd, buf, n)` | Đọc tối đa `n` byte; trả số byte, `0` khi hết, `-1` khi lỗi |
| `write(fd, buf, n)` | Ghi `n` byte |
| `close(fd)` | Đóng |

Nhóm này cùng kiểu handle với socket. Vì thế `read`/`write`/`close` dùng được cả cho socket, và `stdin-forward` dùng `read(STDIN_FILENO, ...)`.

## Khi nào dùng hàm nào

- **Bài 17 và hai bài khởi động:** `fopen` (`"rb"`/`"ab"`), `fread`, `fwrite`, `fclose`. Đây là tập hàm tối thiểu, và đúng những gì code mẫu của thầy (như `html.c`) dùng.
- **Có `0x00` trong dữ liệu:** dùng `fread`/`fwrite`, đừng dùng `fgets`/`fputs`/`strlen`, vì chúng coi `0x00` là hết xâu.
- **Cần dữ liệu nằm trong tệp ngay:** `fclose` (hoặc `fflush`).
- **Lưu ý về giới hạn toolkit:** các hàm tệp thuộc loại libc chung, không phải API mạng. Theo ghi chú trước đó của bạn thì dùng tự do được cho bài tập lớn. Riêng các bài luyện cũ, `fseek`/`ftell` chưa nằm trong code mẫu của thầy, và mình chưa xác nhận bạn có muốn nới cho chúng.

Các cờ mo/doc/ghi file
Mỗi cờ gồm từ gốc, ý nghĩa và mẹo nhớ trong cùng một bảng.

| Cờ | Từ gốc | Ý nghĩa | Mẹo nhớ |
|---|---|---|---|
| `O_RDONLY` | **R**ea**D** **ONLY** | Chỉ đọc | chỉ đọc, không ghi được |
| `O_WRONLY` | **WR**ite **ONLY** | Chỉ ghi | chỉ ghi, không đọc được |
| `O_RDWR` | **R**ea**D** + **WR**ite | Đọc và ghi | đọc cả ghi (RD + WR) |
| `O_CREAT` | **CREAT**e (tạo) | Tạo tệp nếu chưa có. Cần tham số `mode`, ví dụ `0644` | chưa có thì tạo |
| `O_EXCL` | **EXCL**usive (độc quyền) | Dùng cùng `O_CREAT`: lỗi nếu tệp đã tồn tại | "tôi phải là người tạo ra nó" |
| `O_TRUNC` | **TRUNC**ate (cắt cụt) | Cắt tệp về 0 byte, xoá sạch nội dung cũ | xoá đi viết lại |
| `O_APPEND` | **APPEND** (nối thêm) | Mỗi lần `write` tự ghi vào cuối tệp | viết tiếp vào cuối |
| `O_NONBLOCK` | **NON-BLOCK**ing (không chặn) | Chưa có dữ liệu thì trả về ngay với `EAGAIN`, không chờ | không đứng chờ |
| `O_CLOEXEC` | **CLO**se on **EXEC** | Tự đóng descriptor khi `exec` chương trình khác | tránh lộ fd sang chương trình con |
| `O_SYNC` | **SYNC**hronous (đồng bộ) | `write` chờ dữ liệu xuống đĩa mới trả về, chậm | ghi xong là chắc chắn đã lưu |

**Ba tổ hợp cần thuộc**

| Mục đích | Tổ hợp cờ | Đọc là |
|---|---|---|
| Đọc tệp | `O_RDONLY` | chỉ đọc |
| Ghi đè từ đầu | `O_WRONLY \| O_CREAT \| O_TRUNC` | chỉ ghi, chưa có thì tạo, có rồi thì xoá sạch |
| Ghi nối cuối (log) | `O_WRONLY \| O_CREAT \| O_APPEND` | chỉ ghi, chưa có thì tạo, ghi vào cuối |

Quên tham số `mode` khi dùng `O_CREAT` thì quyền tệp là giá trị rác, nên luôn truyền `0644`.

Thiet ke cua Unix tu doi dau: mot chuong trinh khong theo doi qua 1024 fd.  

fd_set dung de quan ly moi fd ma ban muon cho su kien.

Khi có client mới kết nối đến, listening socket trở thành "readable" (sẵn sàng đọc).

Quy tắc của Linux: khi tạo fd mới (socket(), accept(), open()...), kernel luôn cấp số nhỏ nhất đang trống.

Quy trinh server select:  
1. socket()         tạo listener
2. bind()           gắn địa chỉ + cổng
3. listen()         bắt đầu nghe
4. FD_ZERO, FD_SET(listener); max_fd = listener
5. Vòng lặp vô hạn:
   a. read_fds = master        (copy, vì select sẽ sửa tập này)
   b. select(max_fd+1, &read_fds, ...)   ← chờ ở đây
   c. if FD_ISSET(listener):   có client mới
         accept() → thêm vào tập, cập nhật max_fd
   d. for mỗi client:
         if FD_ISSET(client):  client gửi dữ liệu
            recv() > 0  → xử lý, send() trả lời
            recv() == 0 → client ngắt: close(), FD_CLR, xóa khỏi client_list


Trong server select, phai dung lai tap fd moi vong lap. Vì select() sửa trực tiếp read_fds: sau khi trả về, nó chỉ giữ lại bit của các fd đang sẵn sàng, tắt hết bit còn lại. Nếu không dựng lại, vòng sau bạn chỉ theo dõi đúng những fd vừa sẵn sàng.


Client thường chỉ có một socket nên hay không cần select. Nó dùng select khi phải chờ hai nguồn cùng lúc: bàn phím và socket (ví dụ chương trình chat).  
1. socket()
2. connect()         tới server
3. Vòng lặp:
   a. FD_ZERO(&fds)
      FD_SET(0, &fds)          ← 0 = stdin (bàn phím)
      FD_SET(sockfd, &fds)     ← socket tới server
   b. select(sockfd+1, &fds, ...)
   c. if FD_ISSET(0, &fds):        người dùng gõ phím
         fgets() → send() lên server
   d. if FD_ISSET(sockfd, &fds):   server gửi tin
         recv() → in ra màn hình


Nếu chưa có ai kết nối mà gọi accept() thì cả server bị đứng.
Hàm select thuộc thư viện sys/select
Select() ghi đè read_fds -> sau ham select() neu muon dung fd nao thi phai kiem tra bit cua fd do con la 1 khong bang fd_isset

Gần đúng, nhưng vế đầu cần sửa lại.

**Sau `select()`: đúng.** Bit 1 nghĩa là fd đó sẵn sàng đọc, tức là có sự kiện (có dữ liệu đến, có kết nối mới đến listener, hoặc đối phương đã đóng kết nối).

**Trước `select()`: chưa chính xác.** Bit 1 không nói fd có sẵn sàng hay không. Bit 1 chỉ là **yêu cầu** của bạn: "hãy theo dõi fd này". Lúc đó chưa ai kiểm tra trạng thái của fd cả. Fd có thể chưa có gì để đọc, và đó chính là lý do bạn gọi `select` để chờ.

Y nghia cua bit trong fd_set truoc va sau select():

| | Bit 1 nghĩa là | Bit 0 nghĩa là |
|---|---|---|
| Trước `select` | tôi muốn theo dõi fd này | tôi không quan tâm fd này |
| Sau `select` | fd này sẵn sàng đọc | fd này chưa sẵn sàng (hoặc tôi vốn không theo dõi) |


listener chỉ readable khi có kết nối mới. client socket readable khi:
- Client gửi dữ liệu tới. Có byte nằm sẵn trong buffer nhận, recv trả về số byte > 0.
- Client đóng kết nối bình thường (close hoặc shutdown). Kernel nhận gói FIN, recv trả về 0 (EOF).
- Có lỗi trên kết nối, ví dụ client bị ngắt đột ngột hoặc gửi gói RST. recv trả về -1 và errno cho biết lý do (ví dụ ECONNRESET).

recv chỉ chép các byte thô vào buffer, không tự thêm ký tự kết thúc chuỗi -> can co thao tac buffer[bytes_received] = '\0';
Quy tắc: cần thêm '\0' khi bạn đưa buffer vào một hàm dò tìm '\0' để biết độ dài. Không cần khi hàm đó nhận độ dài tường minh.

Cần '\0' (hàm coi buffer là chuỗi C):
printf("%s", buffer), puts(buffer)
strlen, strcpy, strcat, strcmp, strstr, strtok
atoi, atof, strtol, sscanf(buffer, ...)

Không cần '\0' (hàm nhận độ dài riêng):
send(fd, buffer, bytes_received, 0)
write(fd, buffer, n), fwrite(buffer, 1, n, fp)
memcpy, memcmp, memchr
printf("%.*s", n, buffer) (in đúng n byte)

Khi client đóng kết nối hàm recv phía server vẫn trả về 0, ko bị block nên hàm select vẫn báo cho server là socket đó readable dù thực chất client đã đóng kết nối (vi ham select chi tra loi cau hoi recv co block k) -> Can xet rieng truong hop bytes_recv = 0.
Linux kiểm tra từng fd có bit 1 trong các tập trước khi bắt đầu chờ, và trả lỗi ngay nếu gặp một fd không còn mở. -> Neu fd_set nham mot socket khong con mo, roi select kiem tra socket do se tra ve loi -1. -> Khi bytes_recv = 0 can xoa client socket khoi client list de tranh FD_SET ca socket do.

Kỹ thuật xóa phần tử khỏi mảng không cần dịch cả mảng: lấy phần tử cuối đè lên ô cần xóa, rồi giảm số phần tử đi 1


fflush(stdout) ép đẩy ngay dữ liệu đang nằm trong bộ đệm của stdout ra ngoài, thay vì đợi hệ thống tự đẩy.
Vì sao có bộ đệm: printf, fwrite không ghi thẳng ra màn hình. Chúng gom chữ vào một bộ đệm trong bộ nhớ, rồi mới đẩy ra một lượt, cho đỡ tốn lệnh gọi hệ thống. Khi nào bộ đệm tự đẩy phụ thuộc stdout đang nối với gì:
stdout nối với	Chế độ đệm	Tự đẩy khi
Terminal	theo dòng	gặp \n
Tệp hoặc pipe	theo khối	bộ đệm đầy (thường vài KB) hoặc chương trình kết thúc
Khi nào cần fflush: khi bạn muốn chữ hiện ra ngay mà chưa chắc có \n hay bộ đệm chưa đầy.
Ko đc FD_SET(client, &read_fds); ngay sau accept. Sau select, bit 1 nghĩa là "fd này sẵn sàng đọc" (kết quả, không phải yêu cầu). Client vừa accept thì mới chỉ kết nối xong, chưa chắc đã gửi gì. Nếu bạn FD_SET(client) thủ công, bạn đang tự khai báo sai rằng "client này có dữ liệu". Vòng for ngay bên dưới tin lời khai đó, gọi recv, và recv block vì thực tế chưa có byte nào.

K dc quen \n o tin nhan gui di neu de bai yeu cau.

Fille descriptor cua stdin, stdout, stderr lan luot la 0 (STDIN_FILENO), 1 (STDOUT_FILENO), 2 (STDERR_FILENO).

TAI SAO CAN XU LY RIENG TRUONG HOP HAM SELECT() TRA VE -1
Khi lỗi, nội dung fd_set không còn đáng tin: nó không được cập nhật theo kết quả nào cả. Nếu bạn bỏ qua -1 và đi tiếp xuống FD_ISSET, bạn đang đọc một tập có thể còn nguyên như lúc bạn đưa vào. Chương trình sẽ tưởng cả stdin và socket đều sẵn sàng, rồi recv/read chạy trên fd không có dữ liệu. Hậu quả thường là treo hoặc xử lý dữ liệu sai.

recv không dùng được cho stdin. recv chỉ chạy trên socket.

Chỉ số âm không áp dụng được cho mảng thật đứng ở đầu mảng (arr[-1] khi arr là mảng), vì nó đọc ra ngoài mảng. Nhưng áp dụng bình thường với con trỏ đang trỏ vào giữa một vùng nhớ, như line_end trỏ vào giữa recv_buf.

Theo chuẩn C, các chỉ thị chuyển đổi %s, %d, %lld, %f... đều bắt đầu bằng việc bỏ qua mọi khoảng trắng đứng trước trong dữ liệu, rồi mới đọc.

2 co che rieng biet cung nam trong mot format
![alt text](image-1.png)

strtol cho phép dấu +/- và khoảng trắng ở đầu chuỗi

sscanf với %Ns và token dài hơn N
%Ns chỉ đọc tối đa N ký tự rồi dừng, phần còn lại của token không bị bỏ đi. Nó nằm lại trong chuỗi và bị specifier kế tiếp đọc như một token mới. Ví dụ sscanf("LOGIN uuuu…(dài)", "%15s %15s %15s", cmd, a1, a2) cắt username thành hai mảnh, nên n = 3 thay vì 2 và lệnh bị coi là sai cú pháp (400) thay vì sai tài khoản (403).

sscanf coi là khoảng trắng mọi ký tự mà isspace() trả true (trong locale "C"):
Ký tự	Mã
space	' '
tab ngang	'\t'
xuống dòng	'\n'
tab dọc	'\v'
form feed	'\f'
carriage return	'\r'
Cách sscanf dùng khoảng trắng:
Với %s, %d, %f..., nó bỏ qua khoảng trắng ở đầu, rồi đọc đến khi gặp khoảng trắng tiếp theo thì dừng.
Một khoảng trắng trong chuỗi định dạng (như dấu cách giữa %s %s) khớp với số lượng bất kỳ khoảng trắng, kể cả không có.
%c, %[...] và %n thì không bỏ khoảng trắng đầu.

Khi nào dùng STDIN_FILENO, khi nào dùng stdin?
stdin và STDIN_FILENO cùng chỉ luồng nhập chuẩn, nhưng ở hai tầng khác nhau.
![alt text](image-2.png)
Quy tắc: hàm nhận int fd thì dùng STDIN_FILENO hoặc STDOUT_FILENO. Hàm nhận FILE * thì dùng stdin hoặc stdout.

send và recv chỉ dùng cho socket, nên có thêm tham số flags để điều khiển riêng việc gửi và nhận. read và write dùng cho mọi loại file descriptor (file, pipe, stdin, socket), nên không có tham số đó.

Tràn trên (overflow) trong strtod xảy ra khi số trong chuỗi đầu vào lớn hơn giá trị tối đa mà kiểu double có thể lưu trữ (khoảng 1.79769 × 10³⁰⁸).

## Ghi chú về `strtod` và đọc số trong C

**Tràn số**
- Tràn trên (overflow) là trị tuyệt đối quá lớn. `strtod` trả về `±HUGE_VAL` (±inf) và đặt `errno = ERANGE`.
- Tràn dưới (underflow) là trị tuyệt đối quá nhỏ, gần 0. `strtod` trả về `0` hoặc số denormal và cũng đặt `ERANGE`.
- Nói về độ lớn chứ không về dấu: `-inf` vẫn là tràn trên (quá âm), không phải tràn dưới.
- Phân biệt hai loại: khi `errno == ERANGE`, dùng `isinf(v)` thì là tràn trên, ngược lại là tràn dưới.

**Cách gọi đúng**
- Phải gán `errno = 0` trước khi gọi, vì `strtod` không tự xóa `errno`.
- `end == s` nghĩa là không đọc được chữ số nào. `*end != '\0'` nghĩa là còn ký tự thừa phía sau.
- Chỉ kiểm tra `errno` là chưa đủ. Cần thêm `isfinite(v)` để bắt `inf` và `nan`, vì chúng hợp lệ và không đặt `ERANGE`.

**Những thứ `strtod` chấp nhận mà có thể không mong muốn**
- Khoảng trắng ở đầu (`isspace`) được bỏ qua, nhưng khoảng trắng ở cuối thì không. Dòng đọc bằng `fgets` có `\n` cuối sẽ làm `*end != '\0'`, nên phải cắt `\n` trước.
- Số hex (`0x10` = 16.0, `0x1.8p3` = 12.0), từ C99.
- `inf`, `infinity`, `nan`, không phân biệt hoa thường.
- Dấu `+`/`-` và dạng mũ `1e5`.

**So sánh với hàm khác**
- `atoi("0x10")` trả về 0 vì chỉ đọc thập phân, và không báo lỗi gì.
- `strtol(s, &e, 16)` hoặc `strtol(s, &e, 0)` mới đọc được hex thành số nguyên.

**Kiểm tra chặt chẽ đầu vào**
- Chặn các dạng không mong muốn bằng whitelist: `strspn(s, "0123456789+-.eE") == strlen(s)`. Nó loại được hex, `inf`, `nan` và khoảng trắng.
- Whitelist chỉ kiểm tra ký tự, còn `strtod` kiểm tra ngữ pháp. Các trường hợp như `1e`, `1e+`, `1-2`, `.` sẽ bị bắt bởi `end == s` hoặc `*end != '\0'`.
- Dòng rỗng phải xử lý riêng, vì `strspn` trả về 0 và `strlen` cũng 0 nên whitelist không bắt được.

**Chi tiết khi in kết quả**
- Tràn dưới có thể cho `-0.0`, và `%g` sẽ in `-0`. Dùng `if (v == 0) v = 0.0;` để đổi thành `0`.
- Không nên in cứng `0` khi tràn dưới, vì số denormal (như `1e-310`) có thể vẫn khác 0. Nên in luôn giá trị `v` thật.

**Lưu ý nhỏ**
- `isspace` cần `#include <ctype.h>` và ép kiểu `(unsigned char)` khi truyền `char`.
- Dòng dài hơn buffer bị `fgets` cắt thành nhiều dòng. Với test tràn số, nên để buffer lớn, ví dụ 4096.

strtod co the doc duoc -0.0

Bước 4: Test server mà không cần viết client
Trong bài thi, client có thể chưa có hoặc bị lỗi. Dùng nc (netcat) để gửi lệnh tay:
nc 127.0.0.1 5500
Sau đó gõ LEFT, BUY 10, QUIT. Nếu muốn gửi nhanh một lệnh:
printf 'BUY 10\n' | nc 127.0.0.1 5500

**sizeof với tham số mảng**
- Mảng truyền vào hàm bị "phân rã" (decay) thành con trỏ, nên `sizeof(buf)` bên trong hàm chỉ là kích thước con trỏ (8 byte trên 64-bit), không phải kích thước mảng.
- Vì vậy phải tính `sizeof` ở nơi khai báo mảng rồi truyền xuống hàm qua tham số riêng (cặp `buf, cap` như `recv`, `fgets`).
