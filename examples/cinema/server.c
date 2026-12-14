/*
 * LỜI GIẢI MẪU  ĐỀ 2 — Đặt vé xem phim (select)
 * Dựng từ templates/server_select.c: chỉ PHẦN 1, PHẦN 2 và 2 hằng số GREETING/BUSY_MSG khác khung.
 * Biên dịch: gcc -Wall -o server server.c
 * Chạy:      ./server 9000
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdarg.h>
#include <signal.h>
#include <unistd.h>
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
 *  PHẦN 1 — DỮ LIỆU: tài khoản user01..user32 / 123456, 20 ghế
 * ============================================================ */
#define NUM_ACC 32
char acc_user[NUM_ACC][16];
char acc_pass[NUM_ACC][16];

#define NUM_SEATS 20
int seat_booked[NUM_SEATS + 1];      /* dùng chỉ số 1..20 cho dễ; 0 = FREE, 1 = BOOKED */

void init_data(void) {
    for (int i = 0; i < NUM_ACC; i++) {
        snprintf(acc_user[i], sizeof(acc_user[i]), "user%02d", i + 1);
        strcpy(acc_pass[i], "123456");
    }
    memset(seat_booked, 0, sizeof(seat_booked));
}

int find_account(const char *user) {
    for (int i = 0; i < NUM_ACC; i++)
        if (strcmp(acc_user[i], user) == 0) return i;
    return -1;
}

/* ============================================================
 *  PHẦN 2 — XỬ LÝ LỆNH
 *  BOOK: "tất cả hoặc không" — kiểm tra HẾT các ghế trước, chỉ khi
 *  không ghế nào bị trùng mới đánh dấu BOOKED.
 * ============================================================ */
int handle_command(Session *s, char *line) {
    char *argv[64];
    int argc = split(line, argv, 64);
    if (argc == 0) { send_str(s->fd, "400 BAD_REQUEST\n"); return 1; }
    char *cmd = argv[0];

    if (strcmp(cmd, "LOGIN") == 0) {
        if (argc != 3) { send_str(s->fd, "400 BAD_REQUEST\n"); return 1; }
        int a = find_account(argv[1]);
        if (a < 0 || strcmp(acc_pass[a], argv[2]) != 0) {
            send_str(s->fd, "401 UNAUTHORIZED\n");
            return 1;
        }
        s->logged_in = 1;
        s->acc = a;
        send_str(s->fd, "200 OK\n");
        return 1;
    }

    if (strcmp(cmd, "LIST") == 0) {
        if (argc != 1)     { send_str(s->fd, "400 BAD_REQUEST\n"); return 1; }
        if (!s->logged_in) { send_str(s->fd, "401 UNAUTHORIZED\n"); return 1; }
        /* 1 dòng: 200 OK 1:FREE,2:BOOKED,...,20:FREE */
        char out[BUF_SIZE] = "200 OK ";
        for (int i = 1; i <= NUM_SEATS; i++) {
            char item[32];
            snprintf(item, sizeof(item), "%d:%s%s", i,
                     seat_booked[i] ? "BOOKED" : "FREE", i < NUM_SEATS ? "," : "\n");
            strcat(out, item);
        }
        send_str(s->fd, out);
        return 1;
    }

    if (strcmp(cmd, "BOOK") == 0) {
        if (argc < 2) { send_str(s->fd, "400 BAD_REQUEST\n"); return 1; }
        int seats[64], k = argc - 1;
        int seen[NUM_SEATS + 1] = {0};
        for (int i = 0; i < k; i++) {
            /* phải là số 1..20 và không lặp lại trong cùng lệnh */
            if (!parse_int(argv[i + 1], &seats[i]) || seats[i] < 1 || seats[i] > NUM_SEATS
                || seen[seats[i]]) {
                send_str(s->fd, "400 BAD_REQUEST\n");
                return 1;
            }
            seen[seats[i]] = 1;
        }
        if (!s->logged_in) { send_str(s->fd, "401 UNAUTHORIZED\n"); return 1; }

        /* Bước 1: gom các ghế bị trùng */
        char conflict[BUF_SIZE] = "";
        for (int i = 0; i < k; i++) {
            if (seat_booked[seats[i]]) {
                char num[16];
                snprintf(num, sizeof(num), " %d", seats[i]);
                strcat(conflict, num);
            }
        }
        if (conflict[0] != '\0') {                     /* có ghế trùng -> KHÔNG đặt ghế nào */
            sendf(s->fd, "409 CONFLICT%s\n", conflict);
            return 1;
        }
        /* Bước 2: tất cả trống -> đặt hết */
        char ok[BUF_SIZE] = "";
        for (int i = 0; i < k; i++) {
            seat_booked[seats[i]] = 1;
            char num[16];
            snprintf(num, sizeof(num), " %d", seats[i]);
            strcat(ok, num);
        }
        sendf(s->fd, "200 OK%s\n", ok);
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
    s->logged_in = 0;          /* ghế đã đặt vẫn giữ BOOKED */
    s->acc = -1;
}

/* ============================================================
 *  PHẦN 3 — MẠNG bằng select() (KHÔNG cần sửa)
 *  1 luồng duy nhất -> không có tranh chấp, không cần mutex.
 * ============================================================ */
void drop_client(Session *s) {
    int fd = s->fd;
    on_disconnect(s);
    memset(s, 0, sizeof(*s));
    s->acc = -1;
    close(fd);
}

/* Đọc dữ liệu mới của 1 client, xử lý mọi dòng hoàn chỉnh.
 * Trả 0 nếu cần đóng kết nối. */
int on_readable(Session *s) {
    int n = recv(s->fd, s->buf + s->len, BUF_SIZE - 1 - s->len, 0);
    if (n <= 0) return 0;
    s->len += n;
    s->buf[s->len] = '\0';

    char *start = s->buf;
    char *nl;
    while ((nl = strchr(start, '\n')) != NULL) {
        *nl = '\0';
        if (nl > start && nl[-1] == '\r') nl[-1] = '\0';
        if (!handle_command(s, start)) return 0;      /* QUIT */
        start = nl + 1;
    }
    s->len -= (start - s->buf);
    memmove(s->buf, start, s->len);
    if (s->len >= BUF_SIZE - 1) {
        send_str(s->fd, "400 BAD_REQUEST\n");
        s->len = 0;
    }
    return 1;
}

int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "usage: %s <port>\n", argv[0]);
        return 1;
    }
    signal(SIGPIPE, SIG_IGN);
    init_data();

    int listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listener < 0) { perror("socket"); return 1; }
    int yes = 1;
    setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(atoi(argv[1]));
    addr.sin_addr.s_addr = INADDR_ANY;
    if (bind(listener, (struct sockaddr *)&addr, sizeof(addr)) < 0) { perror("bind"); return 1; }
    if (listen(listener, 64) < 0) { perror("listen"); return 1; }
    printf("Server listening on port %s\n", argv[1]);

    fd_set readfds;
    while (1) {
        /* select() XOÁ các fd chưa sẵn sàng -> phải dựng lại tập mỗi vòng */
        FD_ZERO(&readfds);
        FD_SET(listener, &readfds);
        int maxfd = listener;
        for (int i = 0; i < MAX_CLIENTS; i++) {
            if (sessions[i].used) {
                FD_SET(sessions[i].fd, &readfds);
                if (sessions[i].fd > maxfd) maxfd = sessions[i].fd;
            }
        }

        if (select(maxfd + 1, &readfds, NULL, NULL, NULL) < 0) {
            perror("select");
            continue;
        }

        if (FD_ISSET(listener, &readfds)) {
            struct sockaddr_in caddr;
            socklen_t clen = sizeof(caddr);
            int fd = accept(listener, (struct sockaddr *)&caddr, &clen);
            if (fd >= 0) {
                Session *s = NULL;
                for (int i = 0; i < MAX_CLIENTS; i++)
                    if (!sessions[i].used) { s = &sessions[i]; break; }
                if (s == NULL) {                         /* đủ 32 */
                    if (BUSY_MSG != NULL) send_str(fd, BUSY_MSG);
                    close(fd);
                } else {
                    memset(s, 0, sizeof(*s));
                    s->used = 1;
                    s->fd = fd;
                    s->acc = -1;
                    printf("Client %s:%d connected (fd=%d)\n",
                           inet_ntoa(caddr.sin_addr), ntohs(caddr.sin_port), fd);
                    if (GREETING != NULL) send_str(fd, GREETING);
                }
            }
        }

        for (int i = 0; i < MAX_CLIENTS; i++) {
            if (sessions[i].used && FD_ISSET(sessions[i].fd, &readfds)) {
                if (!on_readable(&sessions[i])) drop_client(&sessions[i]);
            }
        }
    }
    return 0;
}
