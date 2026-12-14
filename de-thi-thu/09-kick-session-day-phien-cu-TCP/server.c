// ============================================================================
// Thi thử 11: Đăng nhập nơi mới thì đẩy phiên cũ ra, nhắn tin cho mọi người (server)
// Bài SurfNeP: mock-kick-session   |   đề: DE_BAI_server.md   |   Chạy: ./server <port>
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
#define MAX_SAY 200

pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
int number_of_client;

// Thông tin của MỘT kết nối. Sống trên ngăn xếp của luồng phục vụ kết nối đó.
typedef struct Conn {
    int fd;
    int acc;                    // chỉ số tài khoản (-1 = chưa đăng nhập)
} Conn;

Conn *session_of[32];           // session_of[a]: kết nối đang giữ tài khoản a (NULL = không ai). Mỗi tài khoản đúng một phiên.

char usernames[32][8];

void init_acc() {
    for (int i = 0; i < 32; i++) {
        sprintf(usernames[i], "user%02d", i + 1);
        session_of[i] = NULL;
    }
}

int send_str(int client_socket, char *s) {
    return send(client_socket, s, strlen(s), MSG_NOSIGNAL);   // client tắt ngang không làm chết server (SIGPIPE)
}

// Gửi cho KẾT NỐI KHÁC trong lúc đang giữ khóa: không chờ (DONTWAIT) để một client không đọc không làm kẹt cả server
int push_str(int fd, char *s) {
    return send(fd, s, strlen(s), MSG_NOSIGNAL | MSG_DONTWAIT);
}

// Tách theo đúng ký tự ' ' (bỏ thành phần rỗng, nên dấu cách thừa không sao); TAB không phải dấu cách.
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
    if (strcmp(pass, "123456") != 0) return -1;
    for (int i = 0; i < 32; i++) {
        if (strcmp(username, usernames[i]) == 0) return i;
    }
    return -1;
}

// me: kết nối đang xử lý lệnh. Trả false nếu phải đóng kết nối này (QUIT hoặc đã bị đẩy ra).
bool process_line(int client_socket, char *line, Conn *me) {
    // Bị đẩy ra rồi thì thôi: bỏ các lệnh còn lại và đóng (tài khoản đã thuộc về kết nối mới)
    if (me->acc != -1) {
        pthread_mutex_lock(&lock);
        bool kicked = (session_of[me->acc] != me);
        pthread_mutex_unlock(&lock);
        if (kicked) return false;
    }

    // SAY: chỉ "SAY" + ĐÚNG MỘT dấu cách + nội dung. Nội dung là phần còn lại của dòng NGUYÊN VĂN (kể cả dấu cách
    // đầu/cuối), nên phải xử lý TRƯỚC khi tách dòng thành các thành phần (split_spaces sẽ làm mất dấu cách).
    if (strncmp(line, "SAY", 3) == 0 && (line[3] == '\0' || line[3] == ' ')) {
        char *content = (line[3] == ' ') ? line + 4 : line + 3;
        int len = strlen(content);
        if (len < 1 || len > MAX_SAY) {
            send_str(client_socket, "400 BAD_REQUEST\n");
            return true;
        }
        if (me->acc == -1) {
            send_str(client_socket, "401 UNAUTHORIZED NOT_LOGGED_IN\n");
            return true;
        }
        char msg[MAX_SAY + 64];
        sprintf(msg, "200 OK MSG %s %s\n", usernames[me->acc], content);
        int count = 0;
        pthread_mutex_lock(&lock);      // duyệt các phiên + gửi trong một lần khóa -> đúng thứ tự gửi
        for (int a = 0; a < 32; a++) {
            if (session_of[a] != NULL && session_of[a] != me) {
                push_str(session_of[a]->fd, msg);
                count++;
            }
        }
        pthread_mutex_unlock(&lock);
        char mes[32];
        sprintf(mes, "200 OK %d\n", count);
        send_str(client_socket, mes);
        return true;
    }

    char *tok[4] = {"", "", "", ""};
    int n = split_spaces(line, tok, 4);
    char *cmd = tok[0], *a1 = tok[1], *a2 = tok[2];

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
        if (me->acc != -1) {
            send_str(client_socket, "409 CONFLICT ALREADY_LOGGED_IN\n");   // không đẩy ai ra
            return true;
        }
        pthread_mutex_lock(&lock);
        Conn *old = session_of[a];
        if (old != NULL) {
            // Đẩy phiên cũ ra: báo cho nó, rồi shutdown để luồng của nó thoát khỏi recv và tự đóng + dọn.
            // KHÔNG close(old->fd) ở đây: fd thuộc về luồng kia (nó vẫn có thể đang dùng), và nó chỉ được đóng sau
            // khi đã gỡ mình khỏi session_of (xem phần dọn dẹp ở handle_client) nên không thể đóng nhầm fd của người khác.
            push_str(old->fd, "409 CONFLICT KICKED\n");
            shutdown(old->fd, SHUT_RDWR);
        }
        session_of[a] = me;             // phiên mới thắng
        me->acc = a;
        // Gửi "200 OK" khi VẪN đang giữ khóa: nếu nhả khóa trước, kết nối đăng nhập sau có thể đẩy mình ra và dòng
        // KICKED tới trước dòng 200 OK của chính lệnh LOGIN này (đề: mọi LOGIN đều phải nhận 200 OK trước).
        send_str(client_socket, "200 OK\n");
        pthread_mutex_unlock(&lock);
        return true;
    }
    else if (strcmp(cmd, "WHOAMI") == 0) {
        if (n != 1) {
            send_str(client_socket, "400 BAD_REQUEST\n");
            return true;
        }
        if (me->acc == -1) {
            send_str(client_socket, "401 UNAUTHORIZED NOT_LOGGED_IN\n");
            return true;
        }
        char mes[32];
        sprintf(mes, "200 OK %s\n", usernames[me->acc]);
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

int max_client = 32;            // số client đồng thời tối đa

void *handle_client(void *arg) {
    int client_socket = *(int*)arg;
    free(arg);
    int buffered_len = 0;
    char buffer[BUFF_SIZE];
    bool client_quit = false;
    bool skipping = false;
    Conn me = {client_socket, -1};      // trạng thái của KẾT NỐI này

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

            client_quit = !process_line(client_socket, line_start, &me);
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
    // gỡ mình khỏi session_of NẾU còn là chủ phiên (nếu đã bị đẩy ra thì tài khoản thuộc kết nối mới: không đụng vào)
    if (me.acc != -1 && session_of[me.acc] == &me) session_of[me.acc] = NULL;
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
        bool full = (number_of_client >= max_client);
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
