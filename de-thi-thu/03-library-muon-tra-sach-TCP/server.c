// ============================================================================
// Thi thử 6: Mượn trả sách qua TCP Socket (server)
// Bài SurfNeP: mock-library-tcp   |   đề: DE_BAI_server.md   |   Chạy: ./server <cổng>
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
#define MAX_BORROW 3

pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
int number_of_client;

typedef struct Book {
    char id[8];
    char name[32];
    int quant;              // số bản còn lại
} Book;

typedef struct Reader {
    char name[8];
    int borrowed[MAX_BORROW];   // chỉ số sách, theo THỨ TỰ MƯỢN (cũ nhất trước)
    int cnt;
} Reader;

Book books[6];
Reader readers[32];

void init_data() {
    books[0] = (Book) {"B01", "Lap_trinh_mang", 2};
    books[1] = (Book) {"B02", "Mang_may_tinh", 1};
    books[2] = (Book) {"B03", "He_dieu_hanh", 3};
    books[3] = (Book) {"B04", "Co_so_du_lieu", 1};
    books[4] = (Book) {"B05", "Lap_trinh_C", 2};
    books[5] = (Book) {"B06", "Cau_truc_du_lieu", 1};
    for (int i = 0; i < 32; i++) {
        sprintf(readers[i].name, "sv%02d", i + 1);
        readers[i].cnt = 0;
    }
}

int send_str(int client_socket, char *s) {
    return send(client_socket, s, strlen(s), MSG_NOSIGNAL);   // client tắt ngang không làm chết server (SIGPIPE)
}

// Tách theo đúng ký tự ' ' (bỏ thành phần rỗng); trả về số thành phần, chỉ lưu tối đa max con trỏ.
// Không dùng sscanf("%s"): nó nuốt cả TAB, và cắt từ khoá dài (đề cho tới 1000 byte) thành nhiều token.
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

int find_reader(char *name) {
    for (int i = 0; i < 32; i++) {
        if (strcmp(name, readers[i].name) == 0) return i;
    }
    return -1;
}

int find_book(char *id) {
    for (int i = 0; i < 6; i++) {
        if (strcmp(id, books[i].id) == 0) return i;
    }
    return -1;
}

// tên sách có CHỨA từ khoá, không phân biệt hoa thường
bool match_keyword(char *name, char *kw) {
    int ln = strlen(name), lk = strlen(kw);
    for (int i = 0; i + lk <= ln; i++) {
        int j = 0;
        while (j < lk && tolower((unsigned char)name[i + j]) == tolower((unsigned char)kw[j])) j++;
        if (j == lk) return true;
    }
    return false;
}

// acc: chỉ số bạn đọc đang đăng nhập của KẾT NỐI này (-1 = chưa đăng nhập)
bool process_line(int client_socket, char *line, int *acc) {
    char *tok[3] = {"", "", ""};
    int n = split_spaces(line, tok, 3);
    char *cmd = tok[0], *a1 = tok[1];

    if (strcmp(cmd, "LOGIN") == 0) {
        if (n != 2) {
            send_str(client_socket, "400 BAD_REQUEST\n");
            return true;
        }
        int r = find_reader(a1);
        if (r == -1) {
            send_str(client_socket, "403 INVALID_ACCOUNT\n");   // LOGIN sai: không đổi *acc
            return true;
        }
        *acc = r;                                               // LOGIN đúng khi đã đăng nhập: đổi bạn đọc
        send_str(client_socket, "200 OK\n");
        return true;
    }
    else if (strcmp(cmd, "SEARCH") == 0) {      // không cần đăng nhập
        if (n != 2) {
            send_str(client_socket, "400 BAD_REQUEST\n");
            return true;
        }
        char res[1024] = "";
        int len = 0, found = 0;
        pthread_mutex_lock(&lock);
        for (int i = 0; i < 6; i++) {
            if (match_keyword(books[i].name, a1)) {
                len += sprintf(res + len, "%s|%s|%d\n", books[i].id, books[i].name, books[i].quant);
                found++;
            }
        }
        pthread_mutex_unlock(&lock);
        if (found == 0) {
            send_str(client_socket, "404 NOT_FOUND\n");
            return true;
        }
        send_str(client_socket, "200 OK\n");
        strcat(res, "END\n");
        send_str(client_socket, res);
        return true;
    }
    else if (strcmp(cmd, "BORROW") == 0) {
        if (n != 2) {
            send_str(client_socket, "400 BAD_REQUEST\n");
            return true;
        }
        if ((*acc) == -1) {
            send_str(client_socket, "401 NOT_LOGGED_IN\n");
            return true;
        }
        int b = find_book(a1);
        if (b == -1) {
            send_str(client_socket, "404 BOOK_NOT_FOUND\n");
            return true;
        }
        char *err = NULL;
        pthread_mutex_lock(&lock);      // kiểm tra + cập nhật trong CÙNG một lần khóa (nhiều kết nối cùng bạn đọc)
        Reader *r = &readers[*acc];
        bool already = false;
        for (int i = 0; i < r->cnt; i++) {
            if (r->borrowed[i] == b) already = true;
        }
        if (already) err = "409 ALREADY_BORROWED\n";
        else if (r->cnt >= MAX_BORROW) err = "403 LIMIT_EXCEEDED\n";
        else if (books[b].quant <= 0) err = "409 NOT_AVAILABLE\n";
        else {
            books[b].quant--;
            r->borrowed[r->cnt++] = b;
        }
        pthread_mutex_unlock(&lock);
        send_str(client_socket, err != NULL ? err : "200 OK\n");
        return true;
    }
    else if (strcmp(cmd, "RETURN") == 0) {
        if (n != 2) {
            send_str(client_socket, "400 BAD_REQUEST\n");
            return true;
        }
        if ((*acc) == -1) {
            send_str(client_socket, "401 NOT_LOGGED_IN\n");
            return true;
        }
        int b = find_book(a1);
        if (b == -1) {
            send_str(client_socket, "404 BOOK_NOT_FOUND\n");
            return true;
        }
        bool ok = false;
        pthread_mutex_lock(&lock);
        Reader *r = &readers[*acc];
        for (int i = 0; i < r->cnt; i++) {
            if (r->borrowed[i] == b) {
                // dồn các cuốn phía sau lên để giữ nguyên thứ tự mượn của những cuốn còn lại
                for (int j = i; j + 1 < r->cnt; j++) r->borrowed[j] = r->borrowed[j + 1];
                r->cnt--;
                books[b].quant++;
                ok = true;
                break;
            }
        }
        pthread_mutex_unlock(&lock);
        send_str(client_socket, ok ? "200 OK\n" : "409 NOT_BORROWED\n");
        return true;
    }
    else if (strcmp(cmd, "MYBOOKS") == 0) {
        if (n != 1) {
            send_str(client_socket, "400 BAD_REQUEST\n");
            return true;
        }
        if ((*acc) == -1) {
            send_str(client_socket, "401 NOT_LOGGED_IN\n");
            return true;
        }
        char res[256] = "200 OK\n";
        int len = strlen(res);
        pthread_mutex_lock(&lock);
        Reader *r = &readers[*acc];
        for (int i = 0; i < r->cnt; i++) {
            len += sprintf(res + len, "%s|%s\n", books[r->borrowed[i]].id, books[r->borrowed[i]].name);
        }
        pthread_mutex_unlock(&lock);
        strcat(res, "END\n");
        send_str(client_socket, res);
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
    init_data();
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
