// ============================================================================
// Thi thử 1: Đặt chỗ qua TCP (server, ./server <cổng> <N> <S>)
// Bài SurfNeP: mock-booking-tcp   |   đề: DE_BAI_server.md   |   Chạy: ./server <port> <N> <S>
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
#define NAME_MAX_LEN 32

pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
int number_of_client;
int number_of_seat;                     // S: ghế đánh số 1..S
char owner[101][NAME_MAX_LEN + 1];      // owner[g][0] == '\0': ghế g còn trống. Chủ ghế gắn với TÊN, không gắn với kết nối.

int send_str(int client_socket, char *s) {
    return send(client_socket, s, strlen(s), MSG_NOSIGNAL);   // client tắt ngang không làm chết server (SIGPIPE)
}

// Tách theo đúng ký tự ' ' (bỏ thành phần rỗng); trả về số thành phần, chỉ lưu tối đa max con trỏ.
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

// Ghế hợp lệ: số thập phân 1..S, không dấu, không chữ. Trả -1 nếu sai.
int parse_seat(char *s) {
    int len = strlen(s);
    if (len < 1 || len > 4) return -1;
    for (int i = 0; i < len; i++) {
        if (!isdigit((unsigned char)s[i])) return -1;
    }
    int v = atoi(s);
    if (v < 1 || v > number_of_seat) return -1;
    return v;
}

// Ghép "<prefix> k g1 g2 ..." cho các ghế trống (who == NULL) hoặc các ghế của who. Gọi khi đang giữ khóa.
void seat_list(char *res, char *prefix, char *who) {
    char tail[1024] = "";
    int k = 0, len = 0;
    for (int g = 1; g <= number_of_seat; g++) {
        bool match = who != NULL ? strcmp(owner[g], who) == 0 : owner[g][0] == '\0';
        if (match) {
            len += sprintf(tail + len, " %d", g);
            k++;
        }
    }
    sprintf(res, "%s %d%s\n", prefix, k, tail);
}

// name: tên đang đăng nhập của KẾT NỐI này ("" = chưa đăng nhập)
bool process_line(int client_socket, char *line, char *name) {
    char *tok[3] = {"", "", ""};
    int n = split_spaces(line, tok, 3);
    char *cmd = tok[0], *a1 = tok[1];
    char mes[1200];

    if (n == 2 && strcmp(cmd, "LOGIN") == 0 && strlen(a1) <= NAME_MAX_LEN) {
        strcpy(name, a1);                       // đăng nhập lại để đổi tên
        sprintf(mes, "OK %s\n", name);
        send_str(client_socket, mes);
        return true;
    }
    else if (n == 1 && strcmp(cmd, "LIST") == 0) {
        pthread_mutex_lock(&lock);
        seat_list(mes, "FREE", NULL);
        pthread_mutex_unlock(&lock);
        send_str(client_socket, mes);
        return true;
    }
    else if (n == 1 && strcmp(cmd, "QUIT") == 0) {
        send_str(client_socket, "BYE\n");
        return false;
    }
    else if (n == 2 && (strcmp(cmd, "BOOK") == 0 || strcmp(cmd, "CANCEL") == 0)) {
        int g = parse_seat(a1);
        if (name[0] == '\0') {
            send_str(client_socket, "LOGIN_FIRST\n");
            return true;
        }
        if (g == -1) {
            send_str(client_socket, "INVALID\n");
            return true;
        }
        pthread_mutex_lock(&lock);      // kiểm tra + đổi chủ ghế trong CÙNG một lần khóa
        if (strcmp(cmd, "BOOK") == 0) {
            if (owner[g][0] != '\0') sprintf(mes, "TAKEN %d\n", g);
            else {
                strcpy(owner[g], name);
                sprintf(mes, "BOOKED %d\n", g);
            }
        }
        else {
            if (strcmp(owner[g], name) == 0) {
                owner[g][0] = '\0';
                sprintf(mes, "CANCELLED %d\n", g);
            }
            else sprintf(mes, "NOT_YOURS %d\n", g);      // ghế trống hoặc của người khác
        }
        pthread_mutex_unlock(&lock);
        send_str(client_socket, mes);
        return true;
    }
    else if (n == 1 && strcmp(cmd, "MINE") == 0) {
        if (name[0] == '\0') {
            send_str(client_socket, "LOGIN_FIRST\n");
            return true;
        }
        pthread_mutex_lock(&lock);
        seat_list(mes, "MINE", name);
        pthread_mutex_unlock(&lock);
        send_str(client_socket, mes);
        return true;
    }
    else {
        send_str(client_socket, "ERROR\n");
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
    char name[NAME_MAX_LEN + 1] = "";   // tên đăng nhập của KẾT NỐI này ("" = chưa)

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

            client_quit = !process_line(client_socket, line_start, name);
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
    if (argc != 4) {
        fprintf(stderr, "usage: %s <port> <N> <S>\n", argv[0]);
        return 1;
    }

    number_of_client = 0;
    max_client = atoi(argv[2]);         // N
    number_of_seat = atoi(argv[3]);     // S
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
