// LỜI GIẢI ĐỀ 3 — Bãi đỗ xe (20 vị trí), viết theo khung templates/server.c
// Khác khung: tài khoản có mật khẩu, không gửi lời chào, 1 tài khoản chỉ đăng nhập trên 1 client,
// mỗi tài khoản chiếm tối đa 1 vị trí, QUIT/mất kết nối thì trả tài khoản + vị trí.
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
#define NUM_SLOTS 20

char accounts[MAX_ACC][7];
char passwords[MAX_ACC][7];
bool acc_online[MAX_ACC];          // tài khoản đang đăng nhập trên 1 client nào đó
int slot_owner[NUM_SLOTS + 1];     // chỉ số 1..20; -1 = FREE, ngược lại = chỉ số tài khoản
pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

int number_of_client;

void create_accounts() {
    for (int i = 0; i < MAX_ACC; i++) {
        snprintf(accounts[i], sizeof(accounts[i]), "user%02d", i + 1);
        snprintf(passwords[i], sizeof(passwords[i]), "123456");
        acc_online[i] = false;
    }
}

void create_slots() {
    for (int i = 0; i <= NUM_SLOTS; i++) slot_owner[i] = -1;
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

// số vị trí hợp lệ: chỉ gồm chữ số, giá trị 1..20
int parse_slot(char *s) {
    int len = strlen(s);
    if (len == 0 || len > 3) return -1;
    for (int i = 0; i < len; i++) {
        if (!isdigit(s[i])) return -1;
    }
    int n = atoi(s);
    if (n < 1 || n > NUM_SLOTS) return -1;
    return n;
}

// vị trí tài khoản a đang chiếm, 0 nếu không có (gọi khi đang giữ lock)
int slot_of(int a) {
    for (int i = 1; i <= NUM_SLOTS; i++) {
        if (slot_owner[i] == a) return i;
    }
    return 0;
}

bool process_line(int client_socket, char *line, bool *is_logged_in, int *acc) {
    char cmd[2048], a1[2048], a2[2048], extra[2048];
    cmd[0] = '\0';
    int n = sscanf(line, "%2047s %2047s %2047s %2047s", cmd, a1, a2, extra);
    char response[512];

    if (strcmp(cmd, "LOGIN") == 0) {
        if (n != 3) {
            send_str(client_socket, "400 BAD_REQUEST\n");
            return true;
        }
        int a = authenticate(a1, a2);
        if (a < 0) {
            send_str(client_socket, "401 UNAUTHORIZED BAD_CREDENTIALS\n");
            return true;
        }
        if (*is_logged_in) {
            send_str(client_socket, "409 CONFLICT ALREADY_LOGGED_IN\n");
            return true;
        }
        pthread_mutex_lock(&lock);
        if (acc_online[a]) {
            snprintf(response, sizeof(response), "409 CONFLICT ACCOUNT_IN_USE\n");
        }
        else {
            acc_online[a] = true;
            *is_logged_in = true;
            *acc = a;
            snprintf(response, sizeof(response), "200 OK\n");
        }
        pthread_mutex_unlock(&lock);
        send_str(client_socket, response);
        return true;
    }
    else if (strcmp(cmd, "LIST") == 0) {
        if (n != 1) {
            send_str(client_socket, "400 BAD_REQUEST\n");
            return true;
        }
        if (!(*is_logged_in)) {
            send_str(client_socket, "401 UNAUTHORIZED NOT_LOGGED_IN\n");
            return true;
        }
        snprintf(response, sizeof(response), "200 OK ");
        pthread_mutex_lock(&lock);
        for (int i = 1; i <= NUM_SLOTS; i++) {
            char item[32];
            snprintf(item, sizeof(item), "%d:%s%s", i, slot_owner[i] < 0 ? "FREE" : "OCCUPIED", i < NUM_SLOTS ? "," : "\n");
            strcat(response, item);
        }
        pthread_mutex_unlock(&lock);
        send_str(client_socket, response);
        return true;
    }
    else if (strcmp(cmd, "MY_SLOT") == 0) {
        if (n != 1) {
            send_str(client_socket, "400 BAD_REQUEST\n");
            return true;
        }
        if (!(*is_logged_in)) {
            send_str(client_socket, "401 UNAUTHORIZED NOT_LOGGED_IN\n");
            return true;
        }
        pthread_mutex_lock(&lock);
        int my = slot_of(*acc);
        pthread_mutex_unlock(&lock);
        if (my == 0) snprintf(response, sizeof(response), "200 OK NONE\n");
        else snprintf(response, sizeof(response), "200 OK %d\n", my);
        send_str(client_socket, response);
        return true;
    }
    else if (strcmp(cmd, "PARK") == 0 || strcmp(cmd, "LEAVE") == 0) {
        int slot = (n == 2) ? parse_slot(a1) : -1;
        if (slot < 0) {
            send_str(client_socket, "400 BAD_REQUEST\n");
            return true;
        }
        if (!(*is_logged_in)) {
            send_str(client_socket, "401 UNAUTHORIZED NOT_LOGGED_IN\n");
            return true;
        }
        // kiểm tra + cập nhật trong CÙNG một lần giữ lock
        pthread_mutex_lock(&lock);
        if (strcmp(cmd, "PARK") == 0) {
            if (slot_of(*acc) != 0) snprintf(response, sizeof(response), "409 CONFLICT ALREADY_PARKED\n");
            else if (slot_owner[slot] >= 0) snprintf(response, sizeof(response), "409 CONFLICT SLOT_OCCUPIED\n");
            else {
                slot_owner[slot] = *acc;
                snprintf(response, sizeof(response), "200 OK %d\n", slot);
            }
        }
        else {
            if (slot_owner[slot] < 0) snprintf(response, sizeof(response), "409 CONFLICT SLOT_FREE\n");
            else if (slot_owner[slot] != *acc) snprintf(response, sizeof(response), "409 CONFLICT NOT_YOUR_SLOT\n");
            else {
                slot_owner[slot] = -1;
                snprintf(response, sizeof(response), "200 OK %d\n", slot);
            }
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
    // QUIT / mất kết nối: trả tài khoản và vị trí
    pthread_mutex_lock(&lock);
    if (is_logged_in) {
        int my = slot_of(acc);
        if (my != 0) slot_owner[my] = -1;
        acc_online[acc] = false;
    }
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
    create_slots();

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
