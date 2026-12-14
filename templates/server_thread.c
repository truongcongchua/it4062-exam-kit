/*
 * ============================================================
 *  KHUNG SERVER TCP — pthread + 1 mutex toàn cục   (KHUYÊN DÙNG)
 * ============================================================
 *  Cách dùng trong phòng thi:
 *    cp templates/server_thread.c server.c
 *    Sửa 3 chỗ có dấu  [SỬA]:  hằng số giao thức, PHẦN 1 (dữ liệu),
 *    PHẦN 2 (xử lý lệnh). PHẦN 0 và PHẦN 3 KHÔNG cần đụng tới.
 *
 *  Biên dịch:  gcc -Wall -o server server.c -pthread
 *  Chạy:       ./server 9000
 *
 *  Ý tưởng an toàn luồng: MỌI lệnh được xử lý trong khi giữ 1 mutex
 *  toàn cục  =>  "kiểm tra rồi cập nhật" luôn nguyên tử, không bao giờ
 *  bán âm kho / 2 người cùng đặt 1 ghế. Không cần nghĩ thêm về lock.
 * ============================================================
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdarg.h>
#include <signal.h>
#include <unistd.h>
#include <pthread.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

/* ---------- [SỬA] hằng số giao thức ---------- */
#define MAX_CLIENTS 32
#define BUF_SIZE    4096
#define GREETING    "200 OK\n"            /* đề không có lời chào -> đổi thành NULL */
#define BUSY_MSG    "503 SERVER_BUSY\n"   /* client thứ 33 nhận dòng này rồi bị đóng */

/* Trạng thái RIÊNG của mỗi kết nối. Thêm trường tuỳ đề. */
typedef struct {
    int  used;              /* ô này đang có client? */
    int  fd;
    int  logged_in;
    int  acc;               /* chỉ số tài khoản đang đăng nhập (-1 nếu chưa) */
    char buf[BUF_SIZE];     /* bộ đệm ghép dòng (TCP có thể cắt/gộp) */
    int  len;
} Session;

Session sessions[MAX_CLIENTS];
pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

/* ============================================================
 *  PHẦN 0 — HÀM TIỆN ÍCH (dùng lại, không cần sửa)
 * ============================================================ */

/* Gửi 1 chuỗi */
int send_str(int fd, const char *s) {
    return send(fd, s, strlen(s), 0);
}

/* Gửi kiểu printf:  sendf(fd, "200 OK %lld\n", total); */
int sendf(int fd, const char *fmt, ...) {
    char out[BUF_SIZE];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(out, sizeof(out), fmt, ap);
    va_end(ap);
    return send_str(fd, out);
}

/* Tách dòng thành các từ (theo dấu cách/tab). SỬA trực tiếp line.
 * Trả về số từ.  "BOOK 1 2 3" -> argv = {"BOOK","1","2","3"}, trả 4 */
int split(char *line, char *argv[], int max) {
    int n = 0;
    char *tok = strtok(line, " \t");
    while (tok != NULL && n < max) {
        argv[n++] = tok;
        tok = strtok(NULL, " \t");
    }
    return n;
}

/* Số nguyên dương hợp lệ: chỉ gồm chữ số, 1..9 chữ số.
 * Đúng -> ghi vào *out, trả 1.  Sai ("1x", "-3", "", "abc") -> trả 0 */
int parse_int(const char *s, int *out) {
    int len = strlen(s);
    if (len == 0 || len > 9) return 0;
    for (int i = 0; i < len; i++)
        if (!isdigit((unsigned char)s[i])) return 0;
    *out = atoi(s);
    return 1;
}

/* ============================================================
 *  PHẦN 1 — [SỬA] DỮ LIỆU DÙNG CHUNG CỦA ĐỀ
 * ============================================================ */
#define NUM_ACC 32
char acc_user[NUM_ACC][16];
char acc_pass[NUM_ACC][16];
int  acc_online[NUM_ACC];          /* số kết nối đang đăng nhập tài khoản này */

void init_data(void) {
    for (int i = 0; i < NUM_ACC; i++) {
        snprintf(acc_user[i], sizeof(acc_user[i]), "user%02d", i + 1);   /* user01..user32 */
        strcpy(acc_pass[i], "123456");
        acc_online[i] = 0;
    }
    /* TODO: khởi tạo kho hàng / ghế / vị trí ... */
}

int find_account(const char *user) {
    for (int i = 0; i < NUM_ACC; i++)
        if (strcmp(acc_user[i], user) == 0) return i;
    return -1;
}

/* ============================================================
 *  PHẦN 2 — [SỬA] XỬ LÝ 1 DÒNG LỆNH
 *  - Được gọi khi ĐANG GIỮ lock -> cứ đọc/ghi dữ liệu chung thoải mái.
 *  - line đã bỏ '\n' và '\r'.
 *  - Trả 1 = tiếp tục,  0 = đóng kết nối (QUIT).
 * ============================================================ */
int handle_command(Session *s, char *line) {
    char *argv[32];
    int argc = split(line, argv, 32);

    if (argc == 0) {                                   /* dòng trống */
        send_str(s->fd, "400 BAD_REQUEST\n");
        return 1;
    }
    char *cmd = argv[0];

    if (strcmp(cmd, "LOGIN") == 0) {
        if (argc != 3) { send_str(s->fd, "400 BAD_REQUEST\n"); return 1; }
        int a = find_account(argv[1]);
        if (a < 0 || strcmp(acc_pass[a], argv[2]) != 0) {
            send_str(s->fd, "401 UNAUTHORIZED\n");
            return 1;
        }
        if (s->logged_in) acc_online[s->acc]--;        /* đăng nhập lại -> bỏ tk cũ */
        s->logged_in = 1;
        s->acc = a;
        acc_online[a]++;
        send_str(s->fd, "200 OK\n");
        return 1;
    }

    if (strcmp(cmd, "QUIT") == 0) {
        if (argc != 1) { send_str(s->fd, "400 BAD_REQUEST\n"); return 1; }
        send_str(s->fd, "200 OK\n");
        return 0;                                      /* PHẦN 3 sẽ gọi on_disconnect */
    }

    /* ---- các lệnh cần đăng nhập ---- */
    if (strcmp(cmd, "LIST") == 0) {
        if (argc != 1)     { send_str(s->fd, "400 BAD_REQUEST\n"); return 1; }
        if (!s->logged_in) { send_str(s->fd, "401 UNAUTHORIZED\n"); return 1; }
        /* TODO: in dữ liệu. Mẫu khối nhiều dòng:
         *   send_str(s->fd, "200 OK\n");
         *   for (...) sendf(s->fd, "%s|%d\n", ...);
         *   send_str(s->fd, "END\n");                                   */
        send_str(s->fd, "200 OK\n");
        send_str(s->fd, "END\n");      /* khung client.c đọc LIST tới END */
        return 1;
    }

    /* TODO: thêm lệnh khác theo mẫu:
     *  if (strcmp(cmd, "XXX") == 0) {
     *      1) sai số tham số / tham số không phải số     -> 400
     *      2) chưa đăng nhập                             -> 401
     *      3) không tồn tại                              -> 404
     *      4) KIỂM TRA HẾT mọi điều kiện, lỗi nào -> trả lỗi, KHÔNG sửa dữ liệu
     *      5) mới cập nhật dữ liệu rồi trả 200
     *  }                                                                 */

    send_str(s->fd, "400 BAD_REQUEST\n");              /* lệnh không tồn tại */
    return 1;
}

/* [SỬA] Gọi khi client QUIT hoặc rớt mạng (ĐANG GIỮ lock).
 * Giải phóng mọi thứ kết nối này đang giữ: trạng thái đăng nhập, vị trí... */
void on_disconnect(Session *s) {
    if (s->logged_in) acc_online[s->acc]--;
    s->logged_in = 0;
    s->acc = -1;
    /* TODO: trả vị trí / huỷ giữ chỗ ... nếu đề yêu cầu */
}

/* ============================================================
 *  PHẦN 3 — MẠNG (KHÔNG cần sửa)
 * ============================================================ */
void *client_thread(void *arg) {
    Session *s = (Session *)arg;
    int fd = s->fd;
    int alive = 1;

    if (GREETING != NULL) send_str(fd, GREETING);

    while (alive) {
        int n = recv(fd, s->buf + s->len, BUF_SIZE - 1 - s->len, 0);
        if (n <= 0) break;                          /* 0 = client đóng, <0 = lỗi */
        s->len += n;
        s->buf[s->len] = '\0';

        /* Cắt từng dòng hoàn chỉnh trong bộ đệm */
        char *start = s->buf;
        char *nl;
        while (alive && (nl = strchr(start, '\n')) != NULL) {
            *nl = '\0';
            if (nl > start && nl[-1] == '\r') nl[-1] = '\0';   /* chấp nhận \r\n */
            pthread_mutex_lock(&lock);
            alive = handle_command(s, start);
            pthread_mutex_unlock(&lock);
            start = nl + 1;
        }
        /* Dồn phần dòng chưa xong lên đầu bộ đệm */
        s->len -= (start - s->buf);
        memmove(s->buf, start, s->len);

        if (s->len >= BUF_SIZE - 1) {               /* dòng quá dài, không có '\n' */
            send_str(fd, "400 BAD_REQUEST\n");
            s->len = 0;
        }
    }

    pthread_mutex_lock(&lock);
    on_disconnect(s);
    memset(s, 0, sizeof(*s));                        /* trả ô cho client mới */
    s->acc = -1;
    pthread_mutex_unlock(&lock);
    close(fd);
    return NULL;
}

int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "usage: %s <port>\n", argv[0]);
        return 1;
    }
    signal(SIGPIPE, SIG_IGN);       /* client đóng đột ngột -> send() trả -1 thay vì giết server */
    init_data();

    int listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listener < 0) { perror("socket"); return 1; }
    int yes = 1;                    /* chạy lại server ngay không bị "Address already in use" */
    setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(atoi(argv[1]));
    addr.sin_addr.s_addr = INADDR_ANY;
    if (bind(listener, (struct sockaddr *)&addr, sizeof(addr)) < 0) { perror("bind"); return 1; }
    if (listen(listener, 64) < 0) { perror("listen"); return 1; }
    printf("Server listening on port %s\n", argv[1]);

    while (1) {
        struct sockaddr_in caddr;
        socklen_t clen = sizeof(caddr);
        int fd = accept(listener, (struct sockaddr *)&caddr, &clen);
        if (fd < 0) continue;

        /* Tìm ô trống — trong lock vì luồng khác có thể đang trả ô */
        Session *s = NULL;
        pthread_mutex_lock(&lock);
        for (int i = 0; i < MAX_CLIENTS; i++) {
            if (!sessions[i].used) {
                s = &sessions[i];
                memset(s, 0, sizeof(*s));
                s->used = 1;
                s->fd = fd;
                s->acc = -1;
                break;
            }
        }
        pthread_mutex_unlock(&lock);

        if (s == NULL) {                             /* đủ 32 -> từ chối */
            if (BUSY_MSG != NULL) send_str(fd, BUSY_MSG);
            close(fd);
            continue;
        }
        printf("Client %s:%d connected (fd=%d)\n",
               inet_ntoa(caddr.sin_addr), ntohs(caddr.sin_port), fd);

        pthread_t tid;
        /* Truyền con trỏ tới ô RIÊNG (không truyền &fd: biến fd bị ghi đè ở vòng sau) */
        if (pthread_create(&tid, NULL, client_thread, s) != 0) {
            pthread_mutex_lock(&lock);
            s->used = 0;
            pthread_mutex_unlock(&lock);
            close(fd);
            continue;
        }
        pthread_detach(tid);
    }
    return 0;
}
