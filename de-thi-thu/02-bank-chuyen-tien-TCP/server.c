// ============================================================================
// Thi thử 5: Chuyển tiền qua TCP Socket (server)
// Bài SurfNeP: mock-bank-tcp   |   đề: DE_BAI_server.md   |   Chạy: ./server <cổng>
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
#define MAX_HIST 10

pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;   // MỘT khóa chung cho mọi dữ liệu -> không thể deadlock khi A->B và B->A
int number_of_client;

typedef struct History {
    bool is_out;            // true: OUT (tiền đi), false: IN (tiền đến)
    char other[8];          // tài khoản bên kia
    long long amount;
} History;

typedef struct Account {
    char id[8];
    char pin[8];
    long long balance;
    History hist[MAX_HIST];  // hist[0] là mới nhất
    int hist_cnt;
} Account;

Account accs[5];

void init_acc() {
    char *ids[5] = {"1001", "1002", "1003", "1004", "1005"};
    char *pins[5] = {"1111", "2222", "3333", "4444", "5555"};
    long long money[5] = {5000000, 3000000, 1000000, 0, 200000};
    for (int i = 0; i < 5; i++) {
        strcpy(accs[i].id, ids[i]);
        strcpy(accs[i].pin, pins[i]);
        accs[i].balance = money[i];
        accs[i].hist_cnt = 0;
    }
}

int send_str(int client_socket, char *s) {
    return send(client_socket, s, strlen(s), MSG_NOSIGNAL);   // client tắt ngang không làm chết server (SIGPIPE)
}

// Tách theo đúng ký tự ' ' (bỏ thành phần rỗng); trả về số thành phần, chỉ lưu tối đa max con trỏ.
// Không dùng sscanf("%s"): nó nuốt cả TAB và nhiều dấu cách -> "BALANCE\t" thành BALANCE hợp lệ (đề: phải là 400).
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

int find_acc(char *id) {
    for (int i = 0; i < 5; i++) {
        if (strcmp(id, accs[i].id) == 0) return i;
    }
    return -1;
}

// Số tiền hợp lệ: 1–9 chữ số thập phân, giá trị >= 1 (cho phép số 0 đứng đầu). Trả -1 nếu sai.
long long parse_money(char *s) {
    int len = strlen(s);
    if (len < 1 || len > 9) return -1;
    for (int i = 0; i < len; i++) {
        if (!isdigit((unsigned char)s[i])) return -1;   // loại "+5", "-5", "5x", "1.0"
    }
    long long v = atoll(s);
    if (v < 1) return -1;
    return v;
}

// Thêm một giao dịch vào đầu lịch sử của tài khoản, chỉ giữ 10 giao dịch gần nhất (gọi khi đang giữ khóa)
void add_history(Account *a, bool is_out, char *other, long long amount) {
    int keep = a->hist_cnt < MAX_HIST ? a->hist_cnt : MAX_HIST - 1;
    memmove(&a->hist[1], &a->hist[0], keep * sizeof(History));
    a->hist[0].is_out = is_out;
    strcpy(a->hist[0].other, other);
    a->hist[0].amount = amount;
    if (a->hist_cnt < MAX_HIST) a->hist_cnt++;
}

// acc: chỉ số tài khoản đang đăng nhập của KẾT NỐI này (-1 = chưa đăng nhập)
bool process_line(int client_socket, char *line, int *acc) {
    char *tok[4] = {"", "", "", ""};
    int n = split_spaces(line, tok, 4);
    char *cmd = tok[0], *a1 = tok[1], *a2 = tok[2];

    if (strcmp(cmd, "LOGIN") == 0) {
        if (n != 3) {
            send_str(client_socket, "400 BAD_REQUEST\n");
            return true;
        }
        int a = find_acc(a1);
        if (a == -1 || strcmp(accs[a].pin, a2) != 0) {
            send_str(client_socket, "403 INVALID_ACCOUNT\n");   // LOGIN sai: không đổi *acc
            return true;
        }
        *acc = a;                                               // LOGIN đúng khi đã đăng nhập: đổi tài khoản
        send_str(client_socket, "200 OK\n");
        return true;
    }
    else if (strcmp(cmd, "BALANCE") == 0) {
        if (n != 1) {
            send_str(client_socket, "400 BAD_REQUEST\n");
            return true;
        }
        if ((*acc) == -1) {
            send_str(client_socket, "401 NOT_LOGGED_IN\n");
            return true;
        }
        char mes[64];
        pthread_mutex_lock(&lock);
        sprintf(mes, "200 OK %lld\n", accs[*acc].balance);
        pthread_mutex_unlock(&lock);
        send_str(client_socket, mes);
        return true;
    }
    else if (strcmp(cmd, "TRANSFER") == 0) {
        long long amount = (n == 3) ? parse_money(a2) : -1;
        if (amount == -1) {
            send_str(client_socket, "400 BAD_REQUEST\n");
            return true;
        }
        if ((*acc) == -1) {
            send_str(client_socket, "401 NOT_LOGGED_IN\n");
            return true;
        }
        int to = find_acc(a1);
        if (to == -1) {
            send_str(client_socket, "404 ACCOUNT_NOT_FOUND\n");
            return true;
        }
        if (to == *acc) {
            send_str(client_socket, "409 SAME_ACCOUNT\n");
            return true;
        }
        char mes[64];
        pthread_mutex_lock(&lock);      // kiểm tra số dư + trừ + cộng + ghi lịch sử trong CÙNG một lần khóa
        if (amount > accs[*acc].balance) {
            pthread_mutex_unlock(&lock);
            send_str(client_socket, "409 INSUFFICIENT_FUNDS\n");
            return true;
        }
        accs[*acc].balance -= amount;
        accs[to].balance += amount;
        add_history(&accs[*acc], true, accs[to].id, amount);
        add_history(&accs[to], false, accs[*acc].id, amount);
        sprintf(mes, "200 OK %lld\n", accs[*acc].balance);
        pthread_mutex_unlock(&lock);
        send_str(client_socket, mes);
        return true;
    }
    else if (strcmp(cmd, "HISTORY") == 0) {
        if (n != 1) {
            send_str(client_socket, "400 BAD_REQUEST\n");
            return true;
        }
        if ((*acc) == -1) {
            send_str(client_socket, "401 NOT_LOGGED_IN\n");
            return true;
        }
        char res[1024];
        pthread_mutex_lock(&lock);
        Account *a = &accs[*acc];
        int len = sprintf(res, "200 OK %d\n", a->hist_cnt);
        for (int i = 0; i < a->hist_cnt; i++) {
            len += sprintf(res + len, "%s|%s|%lld\n", a->hist[i].is_out ? "OUT" : "IN", a->hist[i].other, a->hist[i].amount);
        }
        pthread_mutex_unlock(&lock);
        send_str(client_socket, res);   // gửi sau khi nhả khóa; cả phản hồi trong MỘT lần send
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
    send_str(client_socket, "200 OK\n");   // lời chào: còn chỗ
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
            send_str(client_socket, "503 SERVER_BUSY\n");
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
