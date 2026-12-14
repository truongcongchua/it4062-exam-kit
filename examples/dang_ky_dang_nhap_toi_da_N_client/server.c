// SERVER đăng ký / đăng nhập, tối đa N client (code của bạn đã sửa lỗi; các chỗ sửa đánh dấu [SỬA])
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <pthread.h>

#define MAX_ACCOUNTS 1000
#define BUF_SIZE 2048

typedef struct { char user[40], pass[40]; bool in_use; } Account;

Account accounts[MAX_ACCOUNTS];
pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
int number_of_client;
int number_of_account;

int initAccs(char *src) {
    FILE* f = fopen(src, "r");
    if (f == NULL) return 0;
    int count = 0;
    // [SỬA] %39s: bản cũ %s không giới hạn, dòng trong accounts.txt dài hơn 39 ký tự sẽ tràn mảng user[40]/pass[40]
    while (count < MAX_ACCOUNTS && (fscanf(f, "%39s %39s", accounts[count].user, accounts[count].pass) == 2)) {
        accounts[count].in_use = false;
        count++;
    }
    fclose(f);
    return count;
}

int send_str(int client_socket, char *s) {
    return send(client_socket, s, strlen(s), MSG_NOSIGNAL);
}

int appendAccToFile(char *filename, char* user, char *pass) {
    FILE *f = fopen(filename, "a+");
    if (f == NULL) return 0;

    // [SỬA] tệp cũ không kết thúc bằng '\n' thì dòng mới sẽ dính vào dòng cuối ("an 1234binh abcd")
    if (fseek(f, 0, SEEK_END) == 0 && ftell(f) > 0) {
        fseek(f, -1, SEEK_END);
        if (fgetc(f) != '\n') fputc('\n', f);
        fseek(f, 0, SEEK_END);
    }
    fprintf(f, "%s %s\n", user, pass);

    fflush(f);
    fclose(f);

    return 1;
}

int find_account(char *user) {
    for (int i = 0; i < number_of_account; i++) {
        if (strcmp(user, accounts[i].user) == 0) return i;
    }
    return -1;
}

bool is_valid_user(char *username) {
    int len = strlen(username);
    if (len < 1 || len > 32) return false;
    for (int i = 0; i < len; i++) {
        char ch = username[i];
        if (!((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9'))) return false;
    }
    return true;
}

bool is_valid_pass(char *pass) {
    int len = strlen(pass);
    if (len < 4 || len > 32) return false;
    for (int i = 0; i < len; i++) {
        unsigned char ch = (unsigned char)pass[i];
        if (ch < 0x21 || ch > 0x7E) return false;
    }
    return true;
}

bool process_line(int client_socket, char *line, int *session_acc) {
    char cmd[16] = "", p1[64] = "", p2[64] = "", p3[64] = "";
    int n = sscanf(line, "%15s %63s %63s %62s", cmd, p1, p2, p3);
    if (strcmp(cmd, "REGISTER") == 0) {
        if (n != 3 || !is_valid_user(p1) || !is_valid_pass(p2)) {
            send_str(client_socket, "201 INVALID\n");
            return true;
        }
        pthread_mutex_lock(&lock);
        if (find_account(p1) != -1) {
            send_str(client_socket, "200 USERNAME IN USE\n");
            pthread_mutex_unlock(&lock);
            return true;
        }
        // [SỬA] bản cũ: đủ 1000 tài khoản thì unlock + return mà KHÔNG trả lời -> client chờ mãi;
        // và kiểm tra này đặt trước find_account nên tên trùng cũng không được trả lời. Dùng đúng thứ tự cú pháp -> trùng -> ghi.
        if (number_of_account == MAX_ACCOUNTS) {
            send_str(client_socket, "200 USERNAME IN USE\n");
            pthread_mutex_unlock(&lock);
            return true;
        }
        strcpy(accounts[number_of_account].user, p1);
        strcpy(accounts[number_of_account].pass, p2);
        accounts[number_of_account].in_use = false;
        number_of_account++;
        appendAccToFile("accounts.txt", p1, p2);
        pthread_mutex_unlock(&lock);

        send_str(client_socket, "100 OK\n");
    }
    else if (strcmp(cmd, "LOGIN") == 0) {
        if (n != 3 || !is_valid_user(p1) || !is_valid_pass(p2)) {
            send_str(client_socket, "201 INVALID\n");
            return true;
        }
        if (*session_acc != -1) {
            send_str(client_socket, "207 ALREADY LOGGED IN\n");
            return true;
        }
        pthread_mutex_lock(&lock);
        int acc = find_account(p1);
        if (acc == -1 || strcmp(p2, accounts[acc].pass) != 0) {
            send_str(client_socket, "203 DENIED\n");
            pthread_mutex_unlock(&lock);
            return true;
        }
        if (accounts[acc].in_use) {
            send_str(client_socket, "207 ALREADY LOGGED IN\n");
            pthread_mutex_unlock(&lock);
            return true;
        }

        accounts[acc].in_use = true;
        pthread_mutex_unlock(&lock);

        char mes[128];
        snprintf(mes, sizeof(mes), "100 OK %s\n", p1);
        send_str(client_socket, mes);
        *session_acc = acc;
    }
    else if (strcmp(cmd, "LOGOUT") == 0) {
        if (n != 1) {
            send_str(client_socket, "201 INVALID\n");
            return true;
        }
        if (*session_acc == -1) {
            send_str(client_socket, "204 LOGIN FIRST\n");
            return true;
        }
        pthread_mutex_lock(&lock);
        accounts[*session_acc].in_use = false;
        pthread_mutex_unlock(&lock);
        *session_acc = -1;
        send_str(client_socket, "100 OK\n");
    }
    else if (strcmp(cmd, "WHOAMI") == 0) {
        if (n != 1) {
            send_str(client_socket, "201 INVALID\n");
            return true;
        }
        if (*session_acc == -1) {
            send_str(client_socket, "204 LOGIN FIRST\n");
            return true;
        }
        char mes[128];
        snprintf(mes, sizeof(mes), "100 OK %s\n", accounts[*session_acc].user);
        send_str(client_socket, mes);
    }
    else if (strcmp(cmd, "QUIT") == 0) {
        if (n != 1) {
            send_str(client_socket, "201 INVALID\n");
            return true;
        }

        send_str(client_socket, "100 OK\n");
        return false;
    }
    else {
        send_str(client_socket, "999 UNKNOWN ERROR\n");
        return true;
    }
    return true;
}

void *handle_client(void *arg) {
    int client_socket = *(int*)arg;
    free(arg);
    char recv_buff[2048];
    int buffered_len = 0;
    int session_acc = -1;
    bool client_quit = false;
    bool skipping = false;

    while (1) {
        int bytes_recv = recv(client_socket, recv_buff + buffered_len, sizeof(recv_buff) - buffered_len - 1, 0);
        if (bytes_recv <= 0) break;
        buffered_len += bytes_recv;
        recv_buff[buffered_len] = '\0';

        char *line_start = recv_buff;
        char *line_end;

        if (skipping) {
            char *new_line = strchr(line_start, '\n');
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

            if (!process_line(client_socket, line_start, &session_acc)) {
                client_quit = true;
                break;
            }
            line_start = line_end + 1;
        }

        if (client_quit) break;

        buffered_len -= (line_start - recv_buff);
        memmove(recv_buff, line_start, buffered_len);

        if (buffered_len >= BUF_SIZE - 1) {
            fprintf(stderr, "line too long\n");
            buffered_len = 0;
            skipping = true;
        }
    }

    // [SỬA] trả tài khoản + chỗ TRƯỚC khi close. Bản cũ close trước: client vừa thấy kết nối đóng
    // đã kết nối lại và LOGIN cùng tài khoản thì nhận nhầm "207 ALREADY LOGGED IN" (hoặc "500 FULL").
    pthread_mutex_lock(&lock);
    if (session_acc != -1) {
        accounts[session_acc].in_use = false;
    }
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
    int limit = atoi(argv[2]);
    number_of_client = 0;
    number_of_account = 0;

    pthread_mutex_lock(&lock);
    number_of_account = initAccs("accounts.txt");
    pthread_mutex_unlock(&lock);

    int listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listener == -1) {
        exit(EXIT_FAILURE);
    }

    // [SỬA] chạy lại server ngay sau khi tắt không bị "bind: Address already in use" (cổng còn TIME_WAIT)
    int yes = 1;
    setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(atoi(argv[1]));
    addr.sin_addr.s_addr = INADDR_ANY;
    if (bind(listener, (struct sockaddr*)&addr, sizeof(addr)) == -1) {
        close(listener);
        exit(EXIT_FAILURE);
    }
    listen(listener, limit > 0 ? limit : 1);
    while (1) {
        int client_socket = accept(listener, NULL, NULL);
        if (client_socket == -1) continue;

        // [SỬA] kiểm tra + tăng đếm trong lock, nhưng gửi lời chào/500 FULL SAU khi unlock (không send khi đang giữ lock)
        pthread_mutex_lock(&lock);
        bool full = (number_of_client + 1 > limit);
        if (!full) number_of_client++;
        pthread_mutex_unlock(&lock);

        if (full) {
            send_str(client_socket, "500 FULL\n");
            close(client_socket);
            continue;
        }
        send_str(client_socket, "100 OK WELCOME\n");

        int *arg = malloc(sizeof(int));
        *arg = client_socket;
        pthread_t thread;
        pthread_create(&thread, NULL, handle_client, arg);
        pthread_detach(thread);
    }
    return 0;
}
