// TODO: tự #include các thư viện cần dùng (gợi ý: arpa/inet, stdio, stdlib, string, sys/select hoặc pthread, sys/socket, unistd)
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

char accounts[MAX_ACC][7];
pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

typedef struct Product {
    char id[10];
    char name[20];
    long long price;
    int quant;
} Product;

typedef struct Client {
    int fd;
    bool is_logged_in;
} Client;

Client clients[32];
int number_of_client;
Product stocks[3];

void create_stocks() {
    stocks[0] = (Product) {"P01", "Mouse", 100000, 10};
    stocks[1] = (Product) {"P02", "Keyboard", 200000, 20};
    stocks[2] = (Product) {"P03", "Monitor", 2000000, 5};
}

void create_accounts() {
    for (int i = 0; i < MAX_ACC; i++) {
        snprintf(accounts[i], sizeof(accounts[i]), "user%02d", i + 1);
    }
}

bool authenticate(char username[7]) {
    for (int i = 0; i < 32; i++) {
        if (strcmp(username, accounts[i]) == 0) return true;
    }
    return false;
}

int send_str(int client_socket, char *str) {
    return send(client_socket, str, strlen(str), MSG_NOSIGNAL);
}

bool is_valid_id(char id[10]) {
    for (int i = 0; i < 3; i++) {
        if (strcmp(stocks[i].id, id) == 0) return true;
    }
    return false;
}

bool is_valid_user(char *s) {
    int len = strlen(s);
    if (len != 6) return false;
    if (strncmp(s, "user", 4) != 0) return false;
    if (!isdigit(s[4]) || !isdigit(s[5])) return false;
    int n = 10 * (s[4] - '0') + s[5] - '0';
    if (n < 1 || n > 32) return false;
    return true;
}

bool is_valid_quant(char *s) {
    char *end;
    long quant = strtol(s, &end, 10);
    if (*end != '\0') return false; // loại 1x
    int len = strlen(s);
    for (int i = 0; i < len; i++) {
        if (!isdigit(s[i])) return false; // loại x1
    }
    if (end - s > 9) return false;
    if (quant < 1) return false;
    return true;
}

bool process_line(int client_socket, char *line, bool *is_logged_in) {
    char cmd[2048], a1[2048], a2[2048], extra[2048];
    cmd[0] = '\0';
    int n = sscanf(line, "%2048s %2048s %2048s %2048s", cmd, a1, a2, extra);
    if (strcmp(cmd, "LOGIN") == 0) {
        if (n != 2) {
            send_str(client_socket, "400 BAD_REQUEST\n");
        }
        else if (!is_valid_user(a1)) {
            send_str(client_socket, "403 INVALID_ACCOUNT\n");
        }
        else if (authenticate(a1)) {
            *is_logged_in = true;
            send_str(client_socket, "200 OK\n");
        }
        else {
            send_str(client_socket, "403 INVALID_ACCOUNT\n");
        }
        return true;
    }
    else if (strcmp(cmd, "LIST") == 0) {
        if (n != 1) {
            send_str(client_socket, "400 BAD_REQUEST\n");
            return true;
        }
        if (!(*is_logged_in)) {
            send_str(client_socket, "401 NOT_LOGGED_IN\n");
            return true;
        }
        send_str(client_socket, "200 OK\n");
        pthread_mutex_lock(&lock);
        for (int i = 0; i < 3; i++) {
            char response[64];
            snprintf(response, sizeof(response), "%s|%s|%lld|%d\n", stocks[i].id, stocks[i].name, stocks[i].price, stocks[i].quant);
            send(client_socket, response, strlen(response), 0);
        }
        pthread_mutex_unlock(&lock);
        send_str(client_socket, "END\n");
        return true;
    }
    else if (strcmp(cmd, "ORDER") == 0) {
        if (n != 3 || !is_valid_quant(a2)) {
            send_str(client_socket, "400 BAD_REQUEST\n");
            return true;
        }
        if (!(*is_logged_in)) {
            send_str(client_socket, "401 NOT_LOGGED_IN\n");
            return true;
        }
        if (!is_valid_id(a1)) {
            send_str(client_socket, "404 PRODUCT_NOT_FOUND\n");
            return true;
        }
        pthread_mutex_lock(&lock);
        for (int i = 0; i < 3; i++) {
            if (strcmp(stocks[i].id, a1) == 0) {
                char *end;
                long long q = strtoll(a2, &end, 10);
                if (*end != '\0' || q <= 0) {
                    send_str(client_socket, "400 BAD_REQUEST\n");
                }
                else if (q > stocks[i].quant) {
                    send_str(client_socket, "409 INSUFFICIENT_STOCK\n");
                }
                else {
                    stocks[i].quant -= q;
                    char response[64];
                    snprintf(response, sizeof(response), "200 OK %lld\n", stocks[i].price * q);
                    send(client_socket, response, strlen(response), 0);
                }
                break;
            }
        }
        pthread_mutex_unlock(&lock);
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
    send_str(client_socket, "200 OK\n");
    bool is_logged_in = false;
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

            client_quit = !process_line(client_socket, line_start, &is_logged_in);
            if (client_quit) break;

            line_start = line_end + 1;
        }

        if (client_quit) break;
        buffered_len -= (line_start - buffer);
        memmove(buffer, line_start, buffered_len);

        if (buffered_len >= (int)sizeof(buffer) - 1) {
            send_str(client_socket, "404 BAD_REQUEST\n");
            buffered_len = 0;
            continue;
        }
    }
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
    // Dữ liệu sản phẩm khai báo thẳng trong chương trình (mã, tên, đơn giá, tồn kho).
    // Tự chọn kỹ thuật (select / pthread + mutex): tối đa 32 client cùng lúc, kho dùng chung, đăng nhập riêng mỗi kết nối.
    // Gợi ý: làm trước bài order-engine để có sẵn hàm xử lý một dòng lệnh.
    number_of_client = 0;
    create_accounts();
    create_stocks();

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

        int* arg = malloc(sizeof(int));
        *arg = client_socket;

        if (client_socket == -1) {
            close(client_socket);
            continue;
        }

        if (number_of_client == 32) {
            send_str(client_socket, "503 SERVER_BUSY\n");
            close(client_socket);
            free(arg);
            continue;
        }

        pthread_mutex_lock(&lock);
        number_of_client++;
        pthread_mutex_unlock(&lock);

        pthread_t thread;
        pthread_create(&thread, NULL, handle_client, arg);
        pthread_detach(thread);
    }
    return 0;
}

