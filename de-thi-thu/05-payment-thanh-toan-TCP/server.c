// ============================================================================
// Thi thử 9: Cổng thanh toán đơn hàng qua TCP Socket (server)
// Bài SurfNeP: mock-payment-tcp   |   đề: DE_BAI_server.md   |   Chạy: ./server <cổng>
// Viết theo KHUNG server của bạn (bãi đỗ xe): process_line + handle_client + main, pthread + mutex.
// Trạng thái: AC (xem de-thi-thu/README.md)
// ============================================================================
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdbool.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <pthread.h>
#define BUFF_SIZE 2048
#define MAX_ORDER 9999
#define BANK 32                 // chỉ số tài khoản "bank" trong mảng accs (0..31 là user01..user32)

pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
int number_of_client;

typedef struct Account {
    char username[16];
    char pass[16];
    bool used;                  // đang đăng nhập ở một kết nối nào đó
} Account;

enum { PENDING, PAID, FAILED, CANCELLED };
char *state_name[4] = {"PENDING", "PAID", "FAILED", "CANCELLED"};

typedef struct Order {
    int owner;                  // chỉ số tài khoản của khách tạo đơn
    int amount;
    int state;
} Order;

Account accs[33];
Order orders[MAX_ORDER + 1];    // orders[1..order_count], mã ORD0001 = orders[1]
int order_count;                // đơn hàng còn mãi sau khi khách rời đi

void init_acc() {
    for (int i = 0; i < 32; i++) {
        sprintf(accs[i].username, "user%02d", i + 1);
        strcpy(accs[i].pass, "123456");
        accs[i].used = false;
    }
    strcpy(accs[BANK].username, "bank");
    strcpy(accs[BANK].pass, "bank123");
    accs[BANK].used = false;
    order_count = 0;
}

int send_str(int client_socket, char *s) {
    return send(client_socket, s, strlen(s), MSG_NOSIGNAL);   // client tắt ngang không làm chết server (SIGPIPE)
}

// Tách theo đúng ký tự ' ' (bỏ thành phần rỗng, nên dấu cách thừa đầu/cuối/giữa không sao); TAB không phải dấu cách.
// Trả về số thành phần, chỉ lưu tối đa max con trỏ.
static int split_spaces(char *line, char *tok[], int max) {
    int n = 0;
    char *p = line;
    while (1) {
        char *sp = strchr(p, ' ');
        if (sp != NULL) *sp = '\0';
        if (*p != '\0') {
            if (n < max) tok[n] = p;
            n++;
        }
        if (sp == NULL) break;
        p = sp + 1;
    }
    return n;
}

int validate(char *username, char *pass) {
    for (int i = 0; i < 33; i++) {
        if (strcmp(username, accs[i].username) == 0 && strcmp(pass, accs[i].pass) == 0) return i;
    }
    return -1;
}

// Số tiền hợp lệ: 1–9 chữ số thập phân, giá trị >= 1 (cho phép số 0 đứng đầu). Trả -1 nếu sai.
int parse_money(char *s) {
    int len = strlen(s);
    if (len < 1 || len > 9) return -1;
    for (int i = 0; i < len; i++) {
        if (!isdigit((unsigned char)s[i])) return -1;
    }
    int v = atoi(s);
    if (v < 1) return -1;
    return v;
}

// Mã đơn đúng cú pháp = "ORD" + đúng 4 chữ số. Trả số thứ tự (0..9999), -1 nếu sai cú pháp.
int parse_code(char *s) {
    if (strlen(s) != 7 || strncmp(s, "ORD", 3) != 0) return -1;
    for (int i = 3; i < 7; i++) {
        if (!isdigit((unsigned char)s[i])) return -1;
    }
    return atoi(s + 3);
}

// acc: chỉ số tài khoản đang đăng nhập của KẾT NỐI này (-1 = chưa đăng nhập)
bool process_line(int client_socket, char *line, int *acc) {
    char *tok[5] = {"", "", "", "", ""};
    int n = split_spaces(line, tok, 5);
    char *cmd = tok[0], *a1 = tok[1], *a2 = tok[2], *a3 = tok[3];
    char mes[128];

    if (strcmp(cmd, "LOGIN") == 0) {
        if (n != 3) {
            send_str(client_socket, "400 BAD_REQUEST\n");
            return true;
        }
        int a = validate(a1, a2);
        if (a == -1) {
            send_str(client_socket, "401 UNAUTHORIZED BAD_CREDENTIALS\n");
            return true;
        }
        if ((*acc) != -1) {
            send_str(client_socket, "409 CONFLICT ALREADY_LOGGED_IN\n");
            return true;
        }
        pthread_mutex_lock(&lock);
        bool in_use = accs[a].used;
        if (!in_use) accs[a].used = true;
        pthread_mutex_unlock(&lock);
        if (in_use) {
            send_str(client_socket, "409 CONFLICT ACCOUNT_IN_USE\n");
            return true;
        }
        *acc = a;
        send_str(client_socket, "200 OK\n");
        return true;
    }
    else if (strcmp(cmd, "ORDER") == 0) {
        int amount = (n == 2) ? parse_money(a1) : -1;
        if (amount == -1) {
            send_str(client_socket, "400 BAD_REQUEST\n");
            return true;
        }
        if ((*acc) == -1) {
            send_str(client_socket, "401 UNAUTHORIZED NOT_LOGGED_IN\n");
            return true;
        }
        if ((*acc) == BANK) {
            send_str(client_socket, "401 UNAUTHORIZED FORBIDDEN\n");
            return true;
        }
        pthread_mutex_lock(&lock);      // cấp mã + ghi đơn trong CÙNG một lần khóa -> mã không bao giờ trùng
        if (order_count >= MAX_ORDER) {
            pthread_mutex_unlock(&lock);
            send_str(client_socket, "500 SERVER_ERROR\n");
            return true;
        }
        order_count++;
        orders[order_count].owner = *acc;
        orders[order_count].amount = amount;
        orders[order_count].state = PENDING;
        sprintf(mes, "200 OK ORD%04d\n", order_count);
        pthread_mutex_unlock(&lock);
        send_str(client_socket, mes);
        return true;
    }
    else if (strcmp(cmd, "STATUS") == 0) {
        int id = (n == 2) ? parse_code(a1) : -1;
        if (id == -1) {
            send_str(client_socket, "400 BAD_REQUEST\n");
            return true;
        }
        if ((*acc) == -1) {
            send_str(client_socket, "401 UNAUTHORIZED NOT_LOGGED_IN\n");
            return true;
        }
        pthread_mutex_lock(&lock);
        if (id < 1 || id > order_count) {
            pthread_mutex_unlock(&lock);
            send_str(client_socket, "409 CONFLICT ORDER_NOT_FOUND\n");
            return true;
        }
        if ((*acc) != BANK && orders[id].owner != *acc) {
            pthread_mutex_unlock(&lock);
            send_str(client_socket, "409 CONFLICT NOT_YOUR_ORDER\n");
            return true;
        }
        sprintf(mes, "200 OK ORD%04d %s %d\n", id, state_name[orders[id].state], orders[id].amount);
        pthread_mutex_unlock(&lock);
        send_str(client_socket, mes);
        return true;
    }
    else if (strcmp(cmd, "LIST") == 0) {
        if (n != 1) {
            send_str(client_socket, "400 BAD_REQUEST\n");
            return true;
        }
        if ((*acc) == -1) {
            send_str(client_socket, "401 UNAUTHORIZED NOT_LOGGED_IN\n");
            return true;
        }
        if ((*acc) == BANK) {
            send_str(client_socket, "401 UNAUTHORIZED FORBIDDEN\n");
            return true;
        }
        char *res = malloc(MAX_ORDER * 20 + 32);    // mỗi đơn tối đa ",ORDxxxx:CANCELLED" = 18 byte
        if (res == NULL) {
            send_str(client_socket, "500 SERVER_ERROR\n");
            return true;
        }
        int len = sprintf(res, "200 OK ");
        int found = 0;
        pthread_mutex_lock(&lock);
        for (int i = 1; i <= order_count; i++) {
            if (orders[i].owner == *acc) {
                len += sprintf(res + len, "%sORD%04d:%s", found ? "," : "", i, state_name[orders[i].state]);
                found++;
            }
        }
        pthread_mutex_unlock(&lock);
        if (found == 0) len += sprintf(res + len, "NONE");
        strcpy(res + len, "\n");
        send_str(client_socket, res);
        free(res);
        return true;
    }
    else if (strcmp(cmd, "CANCEL") == 0) {
        int id = (n == 2) ? parse_code(a1) : -1;
        if (id == -1) {
            send_str(client_socket, "400 BAD_REQUEST\n");
            return true;
        }
        if ((*acc) == -1) {
            send_str(client_socket, "401 UNAUTHORIZED NOT_LOGGED_IN\n");
            return true;
        }
        if ((*acc) == BANK) {
            send_str(client_socket, "401 UNAUTHORIZED FORBIDDEN\n");
            return true;
        }
        pthread_mutex_lock(&lock);
        char *err = NULL;
        if (id < 1 || id > order_count) err = "409 CONFLICT ORDER_NOT_FOUND\n";
        else if (orders[id].owner != *acc) err = "409 CONFLICT NOT_YOUR_ORDER\n";
        else if (orders[id].state != PENDING) err = "409 CONFLICT ALREADY_FINAL\n";
        else orders[id].state = CANCELLED;
        pthread_mutex_unlock(&lock);
        if (err != NULL) {
            send_str(client_socket, err);
            return true;
        }
        sprintf(mes, "200 OK ORD%04d CANCELLED\n", id);
        send_str(client_socket, mes);
        return true;
    }
    else if (strcmp(cmd, "CONFIRM") == 0) {
        int id = (n == 4) ? parse_code(a1) : -1;
        int amount = (id != -1) ? parse_money(a2) : -1;
        bool success = strcmp(a3, "SUCCESS") == 0;
        if (id == -1 || amount == -1 || (!success && strcmp(a3, "FAIL") != 0)) {
            send_str(client_socket, "400 BAD_REQUEST\n");
            return true;
        }
        if ((*acc) == -1) {
            send_str(client_socket, "401 UNAUTHORIZED NOT_LOGGED_IN\n");
            return true;
        }
        if ((*acc) != BANK) {
            send_str(client_socket, "401 UNAUTHORIZED FORBIDDEN\n");
            return true;
        }
        int want = success ? PAID : FAILED;     // trạng thái cuối mà bank báo
        pthread_mutex_lock(&lock);
        if (id < 1 || id > order_count) {
            pthread_mutex_unlock(&lock);
            send_str(client_socket, "409 CONFLICT ORDER_NOT_FOUND\n");
            return true;
        }
        if (orders[id].amount != amount) {
            pthread_mutex_unlock(&lock);
            send_str(client_socket, "409 CONFLICT AMOUNT_MISMATCH\n");
            return true;
        }
        if (orders[id].state == PENDING) {
            orders[id].state = want;
            sprintf(mes, "200 OK ORD%04d %s\n", id, state_name[want]);
        }
        else if (orders[id].state == want) {    // xác nhận lặp: không đổi gì
            sprintf(mes, "200 OK ORD%04d %s ALREADY\n", id, state_name[want]);
        }
        else {                                  // đã ở trạng thái cuối khác (kể cả CANCELLED)
            strcpy(mes, "409 CONFLICT ALREADY_FINAL\n");
        }
        pthread_mutex_unlock(&lock);
        send_str(client_socket, mes);
        return true;
    }
    else if (strcmp(cmd, "QUIT") == 0) {
        if (n != 1) {
            send_str(client_socket, "400 BAD_REQUEST\n");
            return true;
        }
        send_str(client_socket, "200 OK\n");
        return false;
    }
    else {
        send_str(client_socket, "400 BAD_REQUEST\n");
        return true;
    }
}

void *handle_client(void *arg) {
    int client_socket = *(int*)arg;
    free(arg);
    int buffered_len = 0;
    char buffer[BUFF_SIZE];
    bool client_quit = false;
    bool skipping = false;
    int acc = -1;                       // tài khoản/bạn đọc đang đăng nhập của KẾT NỐI này (-1 = chưa)

    while (1) {
        int bytes_recv = recv(client_socket, buffer + buffered_len, sizeof(buffer) - buffered_len - 1, 0);
        if (bytes_recv <= 0) break;
        buffered_len += bytes_recv;
        buffer[buffered_len] = '\0';
        char *line_start = buffer;
        char *line_end;

        if (skipping) {                 // đang bỏ phần đuôi của một dòng quá dài
            char *new_line = strchr(buffer, '\n');
            if (new_line == NULL) {
                buffered_len = 0;
                continue;
            }
            line_start = new_line + 1;
            skipping = false;
        }

        while (1) {
            line_end = strchr(line_start, '\n');
            if (line_end == NULL) break;
            *line_end = '\0';

            if (line_end > line_start && line_end[-1] == '\r') line_end[-1] = '\0';

            client_quit = !process_line(client_socket, line_start, &acc);
            line_start = line_end + 1;
            if (client_quit) break;     // bỏ các lệnh dính sau QUIT
        }

        if (client_quit) break;

        buffered_len -= (line_start - buffer);
        memmove(buffer, line_start, buffered_len);

        if (buffered_len >= BUFF_SIZE - 1) {
            skipping = true;
            buffered_len = 0;
        }
    }

    // QUIT hoặc mất kết nối: trả lại những gì kết nối này đang giữ và trả chỗ trong 32 client
    pthread_mutex_lock(&lock);
    if (acc != -1) accs[acc].used = false;      // trả tài khoản (đơn hàng thì ở lại)
    number_of_client--;
    pthread_mutex_unlock(&lock);

    close(client_socket);
    return NULL;
}

int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "usage: %s <port>\n", argv[0]);
        return 1;
    }

    number_of_client = 0;
    init_acc();
    int listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listener == -1) {
        perror("socket");
        exit(EXIT_FAILURE);
    }
    int opt = 1;
    setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));   // chạy lại server ngay không bị "Address already in use"

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(atoi(argv[1]));
    addr.sin_addr.s_addr = INADDR_ANY;

    if (bind(listener, (struct sockaddr*)&addr, sizeof(addr)) == -1) {
        perror("bind");
        close(listener);
        exit(EXIT_FAILURE);
    }

    listen(listener, 32);

    while (1) {
        int client_socket = accept(listener, NULL, NULL);
        if (client_socket == -1) {
            perror("accept");
            continue;                   // 1 lần accept lỗi không được làm chết cả server
        }

        // đọc và tăng number_of_client trong CÙNG một lần lock
        pthread_mutex_lock(&lock);
        bool full = (number_of_client >= 32);
        if (!full) number_of_client++;
        pthread_mutex_unlock(&lock);

        if (full) {
            send_str(client_socket, "500 SERVER_ERROR SERVER_BUSY\n");
            close(client_socket);
            continue;
        }

        int *arg = malloc(sizeof(int));
        *arg = client_socket;

        pthread_t thread;
        if (pthread_create(&thread, NULL, handle_client, arg) != 0) {
            free(arg);
            close(client_socket);
            pthread_mutex_lock(&lock);
            number_of_client--;
            pthread_mutex_unlock(&lock);
            continue;
        }
        pthread_detach(thread);
    }

    return 0;
}
