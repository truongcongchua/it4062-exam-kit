/*
 * LỜI GIẢI MẪU  ĐỀ 3 — Bãi đỗ xe (pthread)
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
#define GREETING    NULL                  /* đề không nói có lời chào -> client nói trước */
#define BUSY_MSG    "500 SERVER_ERROR SERVER_BUSY\n"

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
 *  PHẦN 1 — DỮ LIỆU: tài khoản user01..user32 / 123456, 20 vị trí
 * ============================================================ */
#define NUM_ACC 32
char acc_user[NUM_ACC][16];
char acc_pass[NUM_ACC][16];
int  acc_online[NUM_ACC];            /* 1 = đang đăng nhập trên 1 client nào đó */

#define NUM_SLOTS 20
int slot_owner[NUM_SLOTS + 1];       /* chỉ số 1..20; -1 = FREE, ngược lại = chỉ số tài khoản */

void init_data(void) {
    for (int i = 0; i < NUM_ACC; i++) {
        snprintf(acc_user[i], sizeof(acc_user[i]), "user%02d", i + 1);
        strcpy(acc_pass[i], "123456");
        acc_online[i] = 0;
    }
    for (int i = 0; i <= NUM_SLOTS; i++) slot_owner[i] = -1;
}

int find_account(const char *user) {
    for (int i = 0; i < NUM_ACC; i++)
        if (strcmp(acc_user[i], user) == 0) return i;
    return -1;
}

/* Vị trí mà tài khoản a đang chiếm, 0 nếu không có */
int slot_of(int a) {
    for (int i = 1; i <= NUM_SLOTS; i++)
        if (slot_owner[i] == a) return i;
    return 0;
}

#define REPLY(msg) do { send_str(s->fd, msg); return 1; } while (0)

/* ============================================================
 *  PHẦN 2 — XỬ LÝ LỆNH
 * ============================================================ */
int handle_command(Session *s, char *line) {
    char *argv[32];
    int argc = split(line, argv, 32);
    if (argc == 0) REPLY("400 BAD_REQUEST\n");
    char *cmd = argv[0];

    if (strcmp(cmd, "LOGIN") == 0) {
        if (argc != 3) REPLY("400 BAD_REQUEST\n");
        int a = find_account(argv[1]);
        if (a < 0 || strcmp(acc_pass[a], argv[2]) != 0) REPLY("401 UNAUTHORIZED BAD_CREDENTIALS\n");
        if (s->logged_in) REPLY("409 CONFLICT ALREADY_LOGGED_IN\n");
        if (acc_online[a]) REPLY("409 CONFLICT ACCOUNT_IN_USE\n");   /* 1 tài khoản = 1 client */
        acc_online[a] = 1;
        s->logged_in = 1;
        s->acc = a;
        REPLY("200 OK\n");
    }

    if (strcmp(cmd, "QUIT") == 0) {
        if (argc != 1) REPLY("400 BAD_REQUEST\n");
        send_str(s->fd, "200 OK\n");
        return 0;                       /* on_disconnect sẽ trả tài khoản + vị trí */
    }

    if (strcmp(cmd, "LIST") == 0) {
        if (argc != 1) REPLY("400 BAD_REQUEST\n");
        if (!s->logged_in) REPLY("401 UNAUTHORIZED NOT_LOGGED_IN\n");
        char out[BUF_SIZE] = "200 OK ";
        for (int i = 1; i <= NUM_SLOTS; i++) {
            char item[32];
            snprintf(item, sizeof(item), "%d:%s%s", i,
                     slot_owner[i] < 0 ? "FREE" : "OCCUPIED", i < NUM_SLOTS ? "," : "\n");
            strcat(out, item);
        }
        send_str(s->fd, out);
        return 1;
    }

    if (strcmp(cmd, "MY_SLOT") == 0) {
        if (argc != 1) REPLY("400 BAD_REQUEST\n");
        if (!s->logged_in) REPLY("401 UNAUTHORIZED NOT_LOGGED_IN\n");
        int my = slot_of(s->acc);
        if (my == 0) REPLY("200 OK NONE\n");
        sendf(s->fd, "200 OK %d\n", my);
        return 1;
    }

    if (strcmp(cmd, "PARK") == 0 || strcmp(cmd, "LEAVE") == 0) {
        int slot;
        if (argc != 2 || !parse_int(argv[1], &slot) || slot < 1 || slot > NUM_SLOTS)
            REPLY("400 BAD_REQUEST\n");
        if (!s->logged_in) REPLY("401 UNAUTHORIZED NOT_LOGGED_IN\n");

        if (strcmp(cmd, "PARK") == 0) {
            if (slot_of(s->acc) != 0) REPLY("409 CONFLICT ALREADY_PARKED\n");
            if (slot_owner[slot] >= 0) REPLY("409 CONFLICT SLOT_OCCUPIED\n");
            slot_owner[slot] = s->acc;
        } else {
            if (slot_owner[slot] < 0) REPLY("409 CONFLICT SLOT_FREE\n");
            if (slot_owner[slot] != s->acc) REPLY("409 CONFLICT NOT_YOUR_SLOT\n");
            slot_owner[slot] = -1;
        }
        sendf(s->fd, "200 OK %d\n", slot);
        return 1;
    }

    REPLY("400 BAD_REQUEST\n");
}

/* QUIT hoặc mất kết nối: trả tài khoản VÀ vị trí */
void on_disconnect(Session *s) {
    if (s->logged_in) {
        int my = slot_of(s->acc);
        if (my != 0) slot_owner[my] = -1;
        acc_online[s->acc] = 0;
    }
    s->logged_in = 0;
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
