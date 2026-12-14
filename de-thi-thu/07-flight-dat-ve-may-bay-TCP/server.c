// ============================================================================
// Thi thử 3: Đặt vé máy bay qua TCP (server, ./server <cổng> <N>)
// Bài SurfNeP: mock-flight-tcp   |   đề: DE_BAI_server.md   |   Chạy: ./server <port> <N>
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
#define MAX_FLIGHT 100
#define MAX_ACC 100
#define MAX_TICKET 10000

pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
int number_of_client;

typedef struct Flight {
    char code[16], airline[16], from[16], to[16], date[16], dep[16], arr[16];
    long long eco_price;
    int eco_seats;              // chỉ dùng hạng ECO
} Flight;

typedef struct Account {
    char username[32];
    char pass[32];
    long long wallet;
} Account;

typedef struct Ticket {
    int flight;                 // chỉ số chuyến bay
    int owner;                  // chỉ số tài khoản
    bool active;                // false: đã hủy (id không bao giờ dùng lại)
} Ticket;

Flight flights[MAX_FLIGHT];
int flight_cnt;
Account accs[MAX_ACC];
int acc_cnt;
Ticket tickets[MAX_TICKET + 1];  // tickets[1..ticket_cnt], id vé = T + 4 chữ số
int ticket_cnt;

// Đọc flights.txt, accounts.txt, wallets.txt trong thư mục hiện hành (chỉ giữ trong bộ nhớ)
void init_data() {
    FILE *f = fopen("flights.txt", "r");
    if (f != NULL) {
        char eco_p[32], eco_s[32], bus_p[32], bus_s[32];
        while (flight_cnt < MAX_FLIGHT) {
            Flight *fl = &flights[flight_cnt];
            if (fscanf(f, "%15s %15s %15s %15s %15s %15s %15s %31s %31s %31s %31s", fl->code, fl->airline, fl->from, fl->to,
                       fl->date, fl->dep, fl->arr, eco_p, eco_s, bus_p, bus_s) != 11) break;
            fl->eco_price = atoll(eco_p);
            fl->eco_seats = atoi(eco_s);
            flight_cnt++;
        }
        fclose(f);
    }
    f = fopen("accounts.txt", "r");
    if (f != NULL) {
        while (acc_cnt < MAX_ACC && fscanf(f, "%31s %31s", accs[acc_cnt].username, accs[acc_cnt].pass) == 2) {
            accs[acc_cnt].wallet = 0;
            acc_cnt++;
        }
        fclose(f);
    }
    f = fopen("wallets.txt", "r");
    if (f != NULL) {
        char user[32];
        long long money;
        while (fscanf(f, "%31s %lld", user, &money) == 2) {
            for (int i = 0; i < acc_cnt; i++) {
                if (strcmp(accs[i].username, user) == 0) accs[i].wallet = money;
            }
        }
        fclose(f);
    }
}

int send_str(int client_socket, char *s) {
    return send(client_socket, s, strlen(s), MSG_NOSIGNAL);   // client tắt ngang không làm chết server (SIGPIPE)
}

// Đề này tách theo TỪNG dấu cách: hai dấu cách liền nhau hay dấu cách đầu/cuối dòng sinh ra thành phần RỖNG và vẫn được
// đếm (vd "BALANCE " có 2 thành phần -> ERROR). Trả về số thành phần, chỉ lưu tối đa max con trỏ. Không dùng sscanf.
static int split_each_space(char *line, char *tok[], int max) {
    int n = 0;
    char *p = line;
    while (1) {
        char *sp = strchr(p, ' ');
        if (sp != NULL) *sp = '\0';
        if (n < max) tok[n] = p;
        n++;
        if (sp == NULL) break;
        p = sp + 1;
    }
    return n;
}

int find_acc(char *user, char *pass) {
    for (int i = 0; i < acc_cnt; i++) {
        if (strcmp(user, accs[i].username) == 0 && strcmp(pass, accs[i].pass) == 0) return i;
    }
    return -1;
}

// "T" + đúng 4 chữ số -> số thứ tự vé; còn lại -1
int parse_ticket(char *s) {
    if (strlen(s) != 5 || s[0] != 'T') return -1;
    for (int i = 1; i < 5; i++) {
        if (!isdigit((unsigned char)s[i])) return -1;
    }
    return atoi(s + 1);
}

// acc: chỉ số tài khoản đang đăng nhập của KẾT NỐI này (-1 = chưa đăng nhập)
bool process_line(int client_socket, char *line, int *acc) {
    char *tok[5] = {"", "", "", "", ""};
    int n = split_each_space(line, tok, 5);
    char *cmd = tok[0], *a1 = tok[1], *a2 = tok[2], *a3 = tok[3];
    char mes[2048];

    // 1. BOOK/MYTICKETS/CANCEL/BALANCE khi chưa LOGIN -> LOGIN_FIRST (kiểm tra TRƯỚC cú pháp)
    if ((*acc) == -1 && (strcmp(cmd, "BOOK") == 0 || strcmp(cmd, "MYTICKETS") == 0 ||
                         strcmp(cmd, "CANCEL") == 0 || strcmp(cmd, "BALANCE") == 0)) {
        send_str(client_socket, "LOGIN_FIRST\n");
        return true;
    }

    if (strcmp(cmd, "LOGIN") == 0 && n == 3) {
        int a = find_acc(a1, a2);
        if (a == -1) {
            send_str(client_socket, "FAIL\n");      // giữ nguyên tài khoản đang đăng nhập
            return true;
        }
        *acc = a;                                    // đăng nhập lại để đổi tài khoản
        sprintf(mes, "OK %s\n", accs[a].username);
        send_str(client_socket, mes);
        return true;
    }
    else if (strcmp(cmd, "SEARCH") == 0 && n == 4) {    // không cần LOGIN
        char body[1800] = "";
        int len = 0, k = 0;
        pthread_mutex_lock(&lock);
        for (int i = 0; i < flight_cnt; i++) {
            Flight *fl = &flights[i];
            if (strcmp(fl->from, a1) == 0 && strcmp(fl->to, a2) == 0 && strcmp(fl->date, a3) == 0 && fl->eco_seats >= 1) {
                len += sprintf(body + len, "%s %s %s %lld\n", fl->code, fl->dep, fl->arr, fl->eco_price);
                k++;
            }
        }
        pthread_mutex_unlock(&lock);
        sprintf(mes, "FLIGHTS %d\n%s", k, body);
        send_str(client_socket, mes);
        return true;
    }
    else if (strcmp(cmd, "BOOK") == 0 && n == 3) {
        pthread_mutex_lock(&lock);      // kiểm tra ghế + ví, trừ tiền, cấp id vé trong CÙNG một lần khóa
        int f = -1;
        for (int i = 0; i < flight_cnt; i++) {
            if (strcmp(flights[i].code, a1) == 0 && strcmp(flights[i].date, a2) == 0) f = i;
        }
        if (f == -1) strcpy(mes, "NOT_FOUND\n");
        else if (flights[f].eco_seats <= 0) strcpy(mes, "NO_SEATS\n");
        else if (accs[*acc].wallet < flights[f].eco_price) strcpy(mes, "NO_MONEY\n");
        else if (ticket_cnt >= MAX_TICKET) strcpy(mes, "NO_SEATS\n");
        else {
            flights[f].eco_seats--;
            accs[*acc].wallet -= flights[f].eco_price;
            ticket_cnt++;
            tickets[ticket_cnt].flight = f;
            tickets[ticket_cnt].owner = *acc;
            tickets[ticket_cnt].active = true;
            sprintf(mes, "TICKET T%04d\n", ticket_cnt);
        }
        pthread_mutex_unlock(&lock);
        send_str(client_socket, mes);
        return true;
    }
    else if (strcmp(cmd, "MYTICKETS") == 0 && n == 1) {
        char body[1800] = "";
        int len = 0, k = 0;
        pthread_mutex_lock(&lock);
        for (int i = 1; i <= ticket_cnt; i++) {
            if (tickets[i].active && tickets[i].owner == *acc) {
                len += sprintf(body + len, "T%04d %s %s\n", i, flights[tickets[i].flight].code, flights[tickets[i].flight].date);
                k++;
                if (len > 1700) break;      // chống tràn bộ đệm (đề chỉ có vài vé)
            }
        }
        pthread_mutex_unlock(&lock);
        sprintf(mes, "TICKETS %d\n%s", k, body);
        send_str(client_socket, mes);
        return true;
    }
    else if (strcmp(cmd, "CANCEL") == 0 && n == 2) {
        int id = parse_ticket(a1);
        pthread_mutex_lock(&lock);
        if (id < 1 || id > ticket_cnt || !tickets[id].active) strcpy(mes, "NOT_FOUND\n");   // sai dạng / chưa cấp / đã hủy
        else if (tickets[id].owner != *acc) strcpy(mes, "NOT_YOURS\n");
        else {
            Flight *fl = &flights[tickets[id].flight];
            fl->eco_seats++;
            accs[*acc].wallet += fl->eco_price;
            tickets[id].active = false;
            sprintf(mes, "REFUNDED %lld\n", fl->eco_price);
        }
        pthread_mutex_unlock(&lock);
        send_str(client_socket, mes);
        return true;
    }
    else if (strcmp(cmd, "BALANCE") == 0 && n == 1) {
        pthread_mutex_lock(&lock);
        sprintf(mes, "BALANCE %lld\n", accs[*acc].wallet);
        pthread_mutex_unlock(&lock);
        send_str(client_socket, mes);
        return true;
    }
    else if (strcmp(cmd, "QUIT") == 0 && n == 1) {
        send_str(client_socket, "BYE\n");
        return false;
    }
    else {
        send_str(client_socket, "ERROR\n");      // sai tên lệnh, sai số thành phần, dòng trống
        return true;
    }
}

int max_client = 32;            // số client đồng thời tối đa

void *handle_client(void *arg) {
    int client_socket = *(int*)arg;
    free(arg);
    send_str(client_socket, "WELCOME\n");   // còn chỗ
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
    if (argc != 3) {
        fprintf(stderr, "usage: %s <port> <N>\n", argv[0]);
        return 1;
    }

    number_of_client = 0;
    init_data();                        // đọc flights.txt, accounts.txt, wallets.txt ở thư mục hiện hành
    max_client = atoi(argv[2]);         // N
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
        bool full = (number_of_client >= max_client);
        if (!full) number_of_client++;
        pthread_mutex_unlock(&lock);

        if (full) {
            send_str(client_socket, "FULL\n");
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
