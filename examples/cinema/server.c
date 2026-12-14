// LỜI GIẢI ĐỀ 2 — Đặt vé xem phim (20 ghế), viết theo khung templates/server.c
// Khác khung: tài khoản có mật khẩu, không gửi lời chào, BOOK nhiều ghế "tất cả hoặc không",
// lưu thêm chỉ số tài khoản (acc) của mỗi kết nối.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdbool.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <pthread.h>
#include <sys/socket.h>
#define MAX_ACC 32
#define NUM_SEATS 20

char accounts[MAX_ACC][7];
char passwords[MAX_ACC][7];
pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

int number_of_client;
bool seat_booked[NUM_SEATS + 1];   // dùng chỉ số 1..20

void create_accounts() {
    for (int i = 0; i < MAX_ACC; i++) {
        snprintf(accounts[i], sizeof(accounts[i]), "user%02d", i + 1);
        snprintf(passwords[i], sizeof(passwords[i]), "123456");
    }
}

int authenticate(char *username, char *password) {
    for (int i = 0; i < MAX_ACC; i++) {
        if (strcmp(username, accounts[i]) == 0 && strcmp(password, passwords[i]) == 0) return i;
    }
    return -1;
}

int send_str(int client_socket, char *str) {
    return send(client_socket, str, strlen(str), MSG_NOSIGNAL);
}

// số ghế hợp lệ: chỉ gồm chữ số, giá trị 1..20
int parse_seat(char *s) {
    int len = strlen(s);
    if (len == 0 || len > 2) return -1;
    for (int i = 0; i < len; i++) {
        if (!isdigit(s[i])) return -1;
    }
    int n = atoi(s);
    if (n < 1 || n > NUM_SEATS) return -1;
    return n;
}

bool process_line(int client_socket, char *line, bool *is_logged_in, int *acc) {
    char cmd[2048], a1[2048], a2[2048], extra[2048];
    cmd[0] = '\0';
    int n = sscanf(line, "%2047s %2047s %2047s %2047s", cmd, a1, a2, extra);
    if (strcmp(cmd, "LOGIN") == 0) {
        if (n != 3) {
            send_str(client_socket, "400 BAD_REQUEST\n");
            return true;
        }
        int a = authenticate(a1, a2);
        if (a < 0) {
            send_str(client_socket, "401 UNAUTHORIZED\n");
            return true;
        }
        *is_logged_in = true;
        *acc = a;
        send_str(client_socket, "200 OK\n");
        return true;
    }
    else if (strcmp(cmd, "LIST") == 0) {
        if (n != 1) {
            send_str(client_socket, "400 BAD_REQUEST\n");
            return true;
        }
        if (!(*is_logged_in)) {
            send_str(client_socket, "401 UNAUTHORIZED\n");
            return true;
        }
        // 1 dòng: 200 OK 1:FREE,2:BOOKED,...,20:FREE
        char response[512] = "200 OK ";
        pthread_mutex_lock(&lock);
        for (int i = 1; i <= NUM_SEATS; i++) {
            char item[32];
            snprintf(item, sizeof(item), "%d:%s%s", i, seat_booked[i] ? "BOOKED" : "FREE", i < NUM_SEATS ? "," : "\n");
            strcat(response, item);
        }
        pthread_mutex_unlock(&lock);
        send_str(client_socket, response);
        return true;
    }
    else if (strcmp(cmd, "BOOK") == 0) {
        // số ghế thay đổi -> tách bằng strtok_r (an toàn đa luồng) trên bản sao của dòng
        char copy[2048];
        snprintf(copy, sizeof(copy), "%s", line);
        char *save;
        char *tok = strtok_r(copy, " \t", &save);     // "BOOK"
        int seats[NUM_SEATS + 1], k = 0;
        bool seen[NUM_SEATS + 1] = {false};
        bool bad = false;
        tok = strtok_r(NULL, " \t", &save);
        while (tok != NULL) {
            int s = parse_seat(tok);
            if (s < 0 || seen[s]) { bad = true; break; }   // sai số ghế hoặc lặp ghế
            seen[s] = true;
            seats[k++] = s;
            tok = strtok_r(NULL, " \t", &save);
        }
        if (bad || k == 0) {
            send_str(client_socket, "400 BAD_REQUEST\n");
            return true;
        }
        if (!(*is_logged_in)) {
            send_str(client_socket, "401 UNAUTHORIZED\n");
            return true;
        }
        char response[512];
        pthread_mutex_lock(&lock);
        // B1: gom các ghế đã bị đặt
        char conflict[256] = "";
        for (int i = 0; i < k; i++) {
            if (seat_booked[seats[i]]) {
                char num[8];
                snprintf(num, sizeof(num), " %d", seats[i]);
                strcat(conflict, num);
            }
        }
        if (conflict[0] != '\0') {
            // có ghế trùng -> không đặt ghế nào
            snprintf(response, sizeof(response), "409 CONFLICT%s\n", conflict);
        }
        else {
            // B2: tất cả trống -> đặt hết
            char ok[256] = "";
            for (int i = 0; i < k; i++) {
                seat_booked[seats[i]] = true;
                char num[8];
                snprintf(num, sizeof(num), " %d", seats[i]);
                strcat(ok, num);
            }
            snprintf(response, sizeof(response), "200 OK%s\n", ok);
        }
        pthread_mutex_unlock(&lock);
        send_str(client_socket, response);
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
    bool is_logged_in = false;
    int acc = -1;
    char buffer[2048];
    int buffered_len = 0;
    bool client_quit = false;

    while (1) {
        int bytes_recv = recv(client_socket, buffer + buffered_len, sizeof(buffer) - buffered_len - 1, 0);
        if (bytes_recv <= 0) break;
        buffered_len += bytes_recv;
        buffer[buffered_len] = '\0';

        char *line_start = buffer;
        char *line_end;

        while (1) {
            line_end = strchr(line_start, '\n');
            if (line_end == NULL) break;
            *line_end = '\0';

            if (line_end > line_start && line_end[-1] == '\r') line_end[-1] = '\0';

            client_quit = !process_line(client_socket, line_start, &is_logged_in, &acc);
            if (client_quit) break;

            line_start = line_end + 1;
        }

        if (client_quit) break;
        buffered_len -= (line_start - buffer);
        memmove(buffer, line_start, buffered_len);

        if (buffered_len >= (int)sizeof(buffer) - 1) {
            send_str(client_socket, "400 BAD_REQUEST\n");
            buffered_len = 0;
            continue;
        }
    }
    // QUIT / mất kết nối: chỉ giải phóng đăng nhập, ghế đã đặt vẫn BOOKED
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
    create_accounts();

    int listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listener == -1) {
        exit(EXIT_FAILURE);
    }

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(atoi(argv[1]));
    addr.sin_addr.s_addr = INADDR_ANY;
    if (bind(listener, (struct sockaddr*)&addr, sizeof(addr)) == -1) {
        close(listener);
        exit(EXIT_FAILURE);
    }

    listen(listener, 32);

    while (1) {
        int client_socket = accept(listener, NULL, NULL);
        if (client_socket == -1) {
            continue;
        }

        pthread_mutex_lock(&lock);
        bool full = (number_of_client == 32);
        if (!full) number_of_client++;
        pthread_mutex_unlock(&lock);

        if (full) {
            send_str(client_socket, "500 SERVER_ERROR SERVER_BUSY\n");
            close(client_socket);
            continue;
        }

        int* arg = malloc(sizeof(int));
        *arg = client_socket;
        pthread_t thread;
        pthread_create(&thread, NULL, handle_client, arg);
        pthread_detach(thread);
    }
    return 0;
}
