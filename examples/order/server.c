/*
 * LỜI GIẢI MẪU  ĐỀ 1 — Đặt hàng (pthread)
 * Dựng từ templates/server_thread.c: chỉ PHẦN 1, PHẦN 2 và 2 hằng số GREETING/BUSY_MSG khác khung.
 * Biên dịch: gcc -Wall -o server server.c -pthread
 * Chạy:      ./server 9000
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
#define GREETING    "200 OK\n"            /* đề: kết nối thành công server gửi 200 OK */
#define BUSY_MSG    "503 SERVER_BUSY\n"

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
 *  PHẦN 1 — DỮ LIỆU: 32 tài khoản user01..user32 (không mật khẩu), 3 sản phẩm
 * ============================================================ */
#define NUM_ACC 32
char acc_user[NUM_ACC][16];

typedef struct {
    char id[8];
    char name[32];
    long long price;
    int stock;
} Product;

#define NUM_PRODUCTS 3
Product products[NUM_PRODUCTS];

void init_data(void) {
    for (int i = 0; i < NUM_ACC; i++)
        snprintf(acc_user[i], sizeof(acc_user[i]), "user%02d", i + 1);
    products[0] = (Product){"P01", "Mouse",    100000,  10};
    products[1] = (Product){"P02", "Keyboard", 200000,  20};
    products[2] = (Product){"P03", "Monitor",  2000000, 5};
}

int find_account(const char *user) {
    for (int i = 0; i < NUM_ACC; i++)
        if (strcmp(acc_user[i], user) == 0) return i;
    return -1;
}

int find_product(const char *id) {
    for (int i = 0; i < NUM_PRODUCTS; i++)
        if (strcmp(products[i].id, id) == 0) return i;
    return -1;
}

/* ============================================================
 *  PHẦN 2 — XỬ LÝ LỆNH
 *  Thứ tự kiểm tra: 400 (cú pháp) -> 401 (chưa login) -> 404 -> 409
 * ============================================================ */
int handle_command(Session *s, char *line) {
    char *argv[32];
    int argc = split(line, argv, 32);
    if (argc == 0) { send_str(s->fd, "400 BAD_REQUEST\n"); return 1; }
    char *cmd = argv[0];

    if (strcmp(cmd, "LOGIN") == 0) {
        if (argc != 2) { send_str(s->fd, "400 BAD_REQUEST\n"); return 1; }
        int a = find_account(argv[1]);
        if (a < 0) { send_str(s->fd, "403 INVALID_ACCOUNT\n"); return 1; }
        s->logged_in = 1;              /* nhiều kết nối dùng chung 1 tài khoản: cho phép */
        s->acc = a;
        send_str(s->fd, "200 OK\n");
        return 1;
    }

    if (strcmp(cmd, "LIST") == 0) {
        if (argc != 1)     { send_str(s->fd, "400 BAD_REQUEST\n"); return 1; }
        if (!s->logged_in) { send_str(s->fd, "401 NOT_LOGGED_IN\n"); return 1; }
        send_str(s->fd, "200 OK\n");
        for (int i = 0; i < NUM_PRODUCTS; i++)
            sendf(s->fd, "%s|%s|%lld|%d\n", products[i].id, products[i].name,
                  products[i].price, products[i].stock);
        send_str(s->fd, "END\n");
        return 1;
    }

    if (strcmp(cmd, "ORDER") == 0) {
        int qty;
        if (argc != 3 || !parse_int(argv[2], &qty) || qty < 1) {
            send_str(s->fd, "400 BAD_REQUEST\n");
            return 1;
        }
        if (!s->logged_in) { send_str(s->fd, "401 NOT_LOGGED_IN\n"); return 1; }
        int p = find_product(argv[1]);
        if (p < 0) { send_str(s->fd, "404 PRODUCT_NOT_FOUND\n"); return 1; }
        if (qty > products[p].stock) { send_str(s->fd, "409 INSUFFICIENT_STOCK\n"); return 1; }
        products[p].stock -= qty;                       /* đang giữ lock -> nguyên tử */
        sendf(s->fd, "200 OK %lld\n", products[p].price * qty);
        return 1;
    }

    if (strcmp(cmd, "QUIT") == 0) {
        if (argc != 1) { send_str(s->fd, "400 BAD_REQUEST\n"); return 1; }
        send_str(s->fd, "200 OK\n");
        return 0;
    }

    send_str(s->fd, "400 BAD_REQUEST\n");
    return 1;
}

void on_disconnect(Session *s) {
    s->logged_in = 0;          /* đề này không giữ tài nguyên nào khác */
    s->acc = -1;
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
