// ============================================================================
// Thi thử 8: Bãi đỗ xe qua TCP Socket (server)  —  CODE CỦA BẠN (đề 3), đã sửa lỗi
// Bài SurfNeP: mock-parking-tcp   |   đề: DE_BAI_server.md   |   Chạy: ./server <cổng>
// [SỬA]      = chỗ sửa lỗi trong code gốc của bạn (làm từ trước).
// [SỬA-SN n] = chỗ đổi để khớp ĐÚNG đề SurfNeP (đề thầy để ngỏ: mật khẩu, mã lỗi, lời chào...).
// server_dap_an_mau.c = đáp án mẫu của SurfNeP, chỉ để đối chiếu.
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

pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
int number_of_client;
int number_of_used;

typedef struct Account {
    char username[64];
    char pass[64];
    bool used;
} Account;

bool slot_status[25];

Account accs[35];

int send_str(int client_socket, char *s) {
    return send(client_socket, s, strlen(s), MSG_NOSIGNAL);   // [SỬA] client tắt ngang không làm chết server (SIGPIPE)
}

void init_acc() {
    int cnt = 1;
    for (int i = 0; i < 32; i++) {
        sprintf(accs[i].username, "user%02d", cnt);
        strcpy(accs[i].pass, "123456");   // [SỬA-SN 1] đề SurfNeP: mật khẩu của mọi tài khoản là 123456
        accs[i].used = false;
        cnt++;
    }
}

int validate(char *username, char *pass) {
    for (int i = 0; i < 32; i++) {
        if (strcmp(username, accs[i].username) == 0 && strcmp(pass, accs[i].pass) == 0) return i;
    }
    return -1;
}

// [SỬA] mới: vị trí hợp lệ = chỉ gồm chữ số, giá trị 1..20 (atoi("5x") = 5, atoi("abc") = 0 không đủ)
int parse_slot(char *s) {
    int len = strlen(s);
    if (len == 0 || len > 3) return -1;
    for (int i = 0; i < len; i++) {
        if (!isdigit((unsigned char)s[i])) return -1;
    }
    int v = atoi(s);
    if (v < 1 || v > 20) return -1;
    return v;
}

void show_list(char *res) {
    strcpy(res, "200 OK ");                 // [SỬA] LIST = 1 dòng "200 OK 1:FREE,...,20:FREE"
    for (int i = 0; i < 20; i++) {
        char status[64] = "";
        if (slot_status[i]) sprintf(status, "%d:OCCUPIED", i + 1);
        else sprintf(status, "%d:FREE", i + 1);
        if (i < 19) strcat(status, ",");
        strcat(res, status);
    }
    strcat(res, "\n");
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

// [SỬA] mọi nhánh đều return true (bản cũ: hàm bool chạy hết mà không return -> kết quả ngẫu nhiên)
bool process_line(int client_socket, char* line, int *acc, int *slot) {
    // [SỬA-SN 2] sscanf("%s") bỏ qua mọi khoảng trắng đầu (kể cả TAB) và cắt token dài 63 ký tự thành 2 token ->
    //            "LIST\t" thành LIST hợp lệ (đề: phải là 400). Dùng split_spaces: chỉ tách theo đúng ' '.
    char *tok[4] = {"", "", "", ""};
    int n = split_spaces(line, tok, 4);
    char *cmd = tok[0], *a1 = tok[1], *a2 = tok[2];

    if (strcmp(cmd, "LOGIN") == 0) {
        if (n != 3) {
            send_str(client_socket, "400 BAD_REQUEST\n");      // [SỬA] 404 -> 400
            return true;
        }
        // [SỬA-SN 3] thứ tự đề: 400 -> 401 BAD_CREDENTIALS -> 409 ALREADY_LOGGED_IN -> 409 ACCOUNT_IN_USE
        //            (bản cũ kiểm tra "đã đăng nhập" trước, và dùng 401 cho cả hai lỗi 409)
        int a = validate(a1, a2);       // [SỬA] dùng biến tạm: bản cũ gán *acc ngay, đăng nhập thất bại mà *acc vẫn khác -1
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
    else if (strcmp(cmd, "LIST") == 0) {
        if (n != 1) {
            send_str(client_socket, "400 BAD_REQUEST\n");
            return true;
        }
        if ((*acc) == -1) {             // [SỬA] thiếu kiểm tra đăng nhập
            send_str(client_socket, "401 UNAUTHORIZED NOT_LOGGED_IN\n");
            return true;
        }
        char list[2048];
        pthread_mutex_lock(&lock);
        show_list(list);
        pthread_mutex_unlock(&lock);
        send_str(client_socket, list);  // [SỬA] gửi sau khi unlock
        return true;
    }
    else if (strcmp(cmd, "PARK") == 0) {
        int target_slot = (n == 2) ? parse_slot(a1) : -1;   // [SỬA] kiểm tra số hợp lệ 1..20 (bản cũ atoi không kiểm tra -> ghi ngoài mảng)
        if (target_slot == -1) {
            send_str(client_socket, "400 BAD_REQUEST\n");
            return true;
        }
        if ((*acc) == -1) {             // [SỬA] thiếu kiểm tra đăng nhập
            send_str(client_socket, "401 UNAUTHORIZED NOT_LOGGED_IN\n");
            return true;
        }
        if ((*slot) != -1) {
            send_str(client_socket, "409 CONFLICT ALREADY_PARKED\n");
            return true;
        }
        // [SỬA] bản cũ: lock rồi return mà "unlock" gõ nhầm thành lock -> deadlock; kiểm tra slot_status[*slot] (= [-1]) thay vì [target_slot - 1]
        pthread_mutex_lock(&lock);
        bool occupied = slot_status[target_slot - 1];
        if (!occupied) slot_status[target_slot - 1] = true;     // kiểm tra + chiếm trong CÙNG một lần lock
        pthread_mutex_unlock(&lock);
        if (occupied) {
            send_str(client_socket, "409 CONFLICT SLOT_OCCUPIED\n");
            return true;
        }
        *slot = target_slot;
        char mes[64] = "";
        sprintf(mes, "200 OK %d\n", target_slot);
        send_str(client_socket, mes);
        return true;
    }
    else if (strcmp(cmd, "LEAVE") == 0) {
        int target_slot = (n == 2) ? parse_slot(a1) : -1;
        if (target_slot == -1) {
            send_str(client_socket, "400 BAD_REQUEST\n");
            return true;
        }
        if ((*acc) == -1) {
            send_str(client_socket, "401 UNAUTHORIZED NOT_LOGGED_IN\n");
            return true;
        }
        if (target_slot != (*slot)) {
            pthread_mutex_lock(&lock);
            bool is_free = !slot_status[target_slot - 1];
            pthread_mutex_unlock(&lock);
            if (is_free) send_str(client_socket, "409 CONFLICT SLOT_FREE\n");
            else send_str(client_socket, "409 CONFLICT NOT_YOUR_SLOT\n");
            return true;
        }
        pthread_mutex_lock(&lock);
        slot_status[(*slot) - 1] = false;
        pthread_mutex_unlock(&lock);
        *slot = -1;
        char mes[64] = "";
        sprintf(mes, "200 OK %d\n", target_slot);
        send_str(client_socket, mes);
        return true;
    }
    else if (strcmp(cmd, "MY_SLOT") == 0) {
        if (n != 1) {
            send_str(client_socket, "400 BAD_REQUEST\n");
            return true;
        }
        if ((*acc) == -1) {
            send_str(client_socket, "401 UNAUTHORIZED NOT_LOGGED_IN\n");
            return true;
        }
        char mes[64] = "";
        if (*slot == -1) sprintf(mes, "200 OK NONE\n");     // [SỬA] bản cũ in "200 OK -1"
        else sprintf(mes, "200 OK %d\n", *slot);
        send_str(client_socket, mes);
        return true;
    }
    else if (strcmp(cmd, "QUIT") == 0) {
        if (n != 1) {
            send_str(client_socket, "400 BAD_REQUEST\n");
            return true;
        }
        send_str(client_socket, "200 OK\n");    // [SỬA] bản cũ không trả lời QUIT -> client không bao giờ thoát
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
    int acc = -1;
    int slot = -1;

    while (1) {
        // [SỬA] buffer + buffered_len: bản cũ ghi đè lên phần dòng dở còn trong bộ đệm
        int bytes_recv = recv(client_socket, buffer + buffered_len, sizeof(buffer) - buffered_len - 1, 0);
        if (bytes_recv <= 0) break;
        buffered_len += bytes_recv;
        buffer[buffered_len] = '\0';
        char *line_start = buffer;
        char *line_end;

        if (skipping) {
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

            if (line_end > line_start && line_end[-1] == '\r') line_end[-1] = '\0';   // [SỬA] '\r' -> '\0'

            client_quit = !process_line(client_socket, line_start, &acc, &slot);
            line_start = line_end + 1;
            if (client_quit) break;     // [SỬA] bản cũ không break: lệnh sau QUIT ghi đè client_quit
        }

        if (client_quit) break;

        buffered_len -= (line_start - buffer);
        memmove(buffer, line_start, buffered_len);

        if (buffered_len >= BUFF_SIZE - 1) {
            perror("Line too long\n");
            skipping = true;
            buffered_len = 0;
        }
    }

    // [SỬA] QUIT hoặc mất kết nối: trả tài khoản VÀ vị trí (bản cũ chỉ giảm số client)
    pthread_mutex_lock(&lock);
    if (acc != -1) accs[acc].used = false;
    if (slot != -1) slot_status[slot - 1] = false;
    number_of_client--;
    pthread_mutex_unlock(&lock);

    close(client_socket);
    return NULL;                        // [SỬA] hàm void* phải return
}

int main(int argc, char *argv[]) {
    if (argc != 2) return 0;

    number_of_client = 0;
    number_of_used = 0;

    init_acc();

    int listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listener == -1) {
        perror("socket");
        exit(EXIT_FAILURE);
    }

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
            continue;                   // [SỬA] 1 lần accept lỗi không được làm chết cả server
        }

        // [SỬA] đọc và tăng number_of_client trong CÙNG một lần lock
        pthread_mutex_lock(&lock);
        bool full = (number_of_client == 32);
        if (!full) number_of_client++;
        pthread_mutex_unlock(&lock);

        if (full) {
            send_str(client_socket, "500 SERVER_ERROR SERVER_BUSY\n");     // [SỬA-SN 4] đề SurfNeP: payload là SERVER_BUSY
            close(client_socket);
            continue;
        }

        // [SỬA] bỏ lời chào "200 OK": đề không có, lệnh đầu tiên của client sẽ nhận nhầm nó

        int *arg = malloc(sizeof(int));
        *arg = client_socket;

        pthread_t thread;
        pthread_create(&thread, NULL, handle_client, arg);
        pthread_detach(thread);
    }

    return 0;
}
