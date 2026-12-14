// ============================================================================
// Thi thử 10: Giữ ghế máy bay có thời hạn qua TCP Socket (server, ./server <cổng> <T>)
// Bài SurfNeP: mock-seat-hold-tcp   |   đề: DE_BAI_server.md   |   Chạy: ./server <port> <T>
// Viết theo KHUNG server của bạn (bãi đỗ xe): process_line + handle_client + main, pthread + mutex.
// Trạng thái: AC (xem de-thi-thu/README.md)
// ============================================================================
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdbool.h>
#include <time.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <pthread.h>
#define BUFF_SIZE 2048
#define MAX_HOLD 20000
#define MAX_SEAT_PER_HOLD 4
#define MAX_HELD_PER_USER 2

pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
int number_of_client;
long long hold_ms;              // T giây giữ ghế, đổi ra mili giây

typedef struct Account {
    char username[16];
    char pass[16];
    bool used;
} Account;

typedef struct Flight {
    char code[8];
    int nseat;
    char seat[9][4];            // tên ghế theo đúng thứ tự trong đề
    int taken_by[9];            // mã lượt giữ đang chiếm ghế này (HELD hoặc PAID), 0 = còn sẵn
} Flight;

enum { HELD, PAID, EXPIRED, GONE };     // GONE: đã RELEASE hoặc chủ rời đi -> coi như không tồn tại
char *state_name[3] = {"HELD", "PAID", "EXPIRED"};

typedef struct Hold {
    int owner;
    int flight;
    int nseat;
    int seat[MAX_SEAT_PER_HOLD];
    int state;
    long long expire_at;        // thời điểm hết hạn (mili giây, đồng hồ MONOTONIC), chỉ có nghĩa khi HELD
} Hold;

Account accs[32];
Flight flights[2];
Hold holds[MAX_HOLD + 1];       // holds[1..hold_cnt], mã lượt giữ "H<k>"
int hold_cnt;

void init_data() {
    for (int i = 0; i < 32; i++) {
        sprintf(accs[i].username, "user%02d", i + 1);
        strcpy(accs[i].pass, "123456");
        accs[i].used = false;
    }
    char *vn[9] = {"1A", "1B", "1C", "2A", "2B", "2C", "3A", "3B", "3C"};
    char *vj[4] = {"1A", "1B", "2A", "2B"};
    strcpy(flights[0].code, "VN101");
    flights[0].nseat = 9;
    for (int i = 0; i < 9; i++) strcpy(flights[0].seat[i], vn[i]);
    strcpy(flights[1].code, "VJ202");
    flights[1].nseat = 4;
    for (int i = 0; i < 4; i++) strcpy(flights[1].seat[i], vj[i]);
    hold_cnt = 0;
}

int send_str(int client_socket, char *s) {
    return send(client_socket, s, strlen(s), MSG_NOSIGNAL);   // client tắt ngang không làm chết server (SIGPIPE)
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

// Đồng hồ có độ phân giải dưới 1 giây (đề cấm dùng time())
long long now_ms() {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (long long)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

// Hết hạn tính theo thời gian thực, không cần có ai gửi lệnh: mỗi lần cần dùng dữ liệu thì quét lại.
// Lượt HELD quá hạn -> EXPIRED và nhả ghế (nhưng lượt vẫn còn trong MYHOLDS). Gọi khi đang giữ khóa.
void expire_holds() {
    long long now = now_ms();
    for (int i = 1; i <= hold_cnt; i++) {
        if (holds[i].state == HELD && now >= holds[i].expire_at) {
            holds[i].state = EXPIRED;
            for (int j = 0; j < holds[i].nseat; j++) flights[holds[i].flight].taken_by[holds[i].seat[j]] = 0;
        }
    }
}

// Client rời đi: trả tài khoản + các lượt HELD chưa thanh toán (PAID và EXPIRED ở lại). Gọi khi đang giữ khóa.
void release_account(int acc) {
    expire_holds();     // lượt đã quá hạn phải là EXPIRED chứ không phải biến mất
    accs[acc].used = false;
    for (int i = 1; i <= hold_cnt; i++) {
        if (holds[i].owner == acc && holds[i].state == HELD) {
            holds[i].state = GONE;
            for (int j = 0; j < holds[i].nseat; j++) flights[holds[i].flight].taken_by[holds[i].seat[j]] = 0;
        }
    }
}

int validate(char *username, char *pass) {
    for (int i = 0; i < 32; i++) {
        if (strcmp(username, accs[i].username) == 0 && strcmp(pass, accs[i].pass) == 0) return i;
    }
    return -1;
}

int find_flight(char *code) {
    for (int i = 0; i < 2; i++) {
        if (strcmp(code, flights[i].code) == 0) return i;
    }
    return -1;
}

// Tên ghế đúng cú pháp: chữ số 1–9 rồi chữ cái in hoa A–Z
bool valid_seat_name(char *s) {
    return strlen(s) == 2 && s[0] >= '1' && s[0] <= '9' && s[1] >= 'A' && s[1] <= 'Z';
}

// Mã lượt giữ đúng cú pháp: 'H' + 1–5 chữ số, không bắt đầu bằng 0. Trả số k, -1 nếu sai.
int parse_hold_code(char *s) {
    int len = strlen(s);
    if (len < 2 || len > 6 || s[0] != 'H' || s[1] == '0') return -1;
    for (int i = 1; i < len; i++) {
        if (!isdigit((unsigned char)s[i])) return -1;
    }
    return atoi(s + 1);
}

// Tách danh sách ghế "1A,1B" thành tên ghế. Trả số ghế (1..4), hoặc -1 nếu sai cú pháp
// (quá 4 ghế, trùng, phần tử rỗng, sai tên). names[] trỏ vào list (list bị sửa).
int parse_seat_list(char *list, char *names[MAX_SEAT_PER_HOLD]) {
    int cnt = 0;
    char *p = list;
    while (1) {
        char *comma = strchr(p, ',');
        if (comma != NULL) *comma = '\0';
        if (cnt >= MAX_SEAT_PER_HOLD || !valid_seat_name(p)) return -1;
        for (int i = 0; i < cnt; i++) {
            if (strcmp(names[i], p) == 0) return -1;
        }
        names[cnt++] = p;
        if (comma == NULL) break;
        p = comma + 1;
    }
    return cnt;
}

// acc: chỉ số tài khoản đang đăng nhập của KẾT NỐI này (-1 = chưa đăng nhập)
bool process_line(int client_socket, char *line, int *acc) {
    char *tok[4] = {"", "", "", ""};
    int n = split_spaces(line, tok, 4);
    char *cmd = tok[0], *a1 = tok[1], *a2 = tok[2];
    char mes[256];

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
    else if (strcmp(cmd, "SEATS") == 0) {
        if (n != 2) {
            send_str(client_socket, "400 BAD_REQUEST\n");
            return true;
        }
        if ((*acc) == -1) {
            send_str(client_socket, "401 UNAUTHORIZED NOT_LOGGED_IN\n");
            return true;
        }
        int f = find_flight(a1);
        if (f == -1) {
            send_str(client_socket, "409 CONFLICT FLIGHT_NOT_FOUND\n");
            return true;
        }
        int len = sprintf(mes, "200 OK ");
        int k = 0;
        pthread_mutex_lock(&lock);
        expire_holds();
        for (int i = 0; i < flights[f].nseat; i++) {
            if (flights[f].taken_by[i] == 0) len += sprintf(mes + len, "%s%s", k++ ? "," : "", flights[f].seat[i]);
        }
        pthread_mutex_unlock(&lock);
        if (k == 0) len += sprintf(mes + len, "NONE");
        strcpy(mes + len, "\n");
        send_str(client_socket, mes);
        return true;
    }
    else if (strcmp(cmd, "HOLD") == 0) {
        char *names[MAX_SEAT_PER_HOLD];
        int cnt = (n == 3) ? parse_seat_list(a2, names) : -1;
        if (cnt == -1) {
            send_str(client_socket, "400 BAD_REQUEST\n");
            return true;
        }
        if ((*acc) == -1) {
            send_str(client_socket, "401 UNAUTHORIZED NOT_LOGGED_IN\n");
            return true;
        }
        int f = find_flight(a1);
        if (f == -1) {
            send_str(client_socket, "409 CONFLICT FLIGHT_NOT_FOUND\n");
            return true;
        }
        int idx[MAX_SEAT_PER_HOLD];
        for (int i = 0; i < cnt; i++) {
            idx[i] = -1;
            for (int j = 0; j < flights[f].nseat; j++) {
                if (strcmp(flights[f].seat[j], names[i]) == 0) idx[i] = j;
            }
            if (idx[i] == -1) {
                send_str(client_socket, "409 CONFLICT SEAT_NOT_FOUND\n");
                return true;
            }
        }
        pthread_mutex_lock(&lock);      // kiểm tra TẤT CẢ ghế rồi mới giữ -> hoặc giữ đủ hoặc không giữ ghế nào
        expire_holds();
        int held = 0;
        for (int i = 1; i <= hold_cnt; i++) {
            if (holds[i].owner == *acc && holds[i].state == HELD) held++;
        }
        char *err = NULL;
        if (held >= MAX_HELD_PER_USER) err = "409 CONFLICT TOO_MANY_HOLDS\n";
        else {
            for (int i = 0; i < cnt; i++) {
                if (flights[f].taken_by[idx[i]] != 0) err = "409 CONFLICT SEAT_UNAVAILABLE\n";
            }
        }
        if (err == NULL && hold_cnt >= MAX_HOLD) err = "500 SERVER_ERROR\n";
        if (err == NULL) {
            hold_cnt++;
            holds[hold_cnt].owner = *acc;
            holds[hold_cnt].flight = f;
            holds[hold_cnt].nseat = cnt;
            holds[hold_cnt].state = HELD;
            holds[hold_cnt].expire_at = now_ms() + hold_ms;
            for (int i = 0; i < cnt; i++) {
                holds[hold_cnt].seat[i] = idx[i];
                flights[f].taken_by[idx[i]] = hold_cnt;
            }
            sprintf(mes, "200 OK H%d\n", hold_cnt);
        }
        pthread_mutex_unlock(&lock);
        send_str(client_socket, err != NULL ? err : mes);
        return true;
    }
    else if (strcmp(cmd, "PAY") == 0 || strcmp(cmd, "RELEASE") == 0) {
        int id = (n == 2) ? parse_hold_code(a1) : -1;
        if (id == -1) {
            send_str(client_socket, "400 BAD_REQUEST\n");
            return true;
        }
        if ((*acc) == -1) {
            send_str(client_socket, "401 UNAUTHORIZED NOT_LOGGED_IN\n");
            return true;
        }
        bool is_pay = strcmp(cmd, "PAY") == 0;
        pthread_mutex_lock(&lock);
        expire_holds();
        if (id > hold_cnt || holds[id].owner != *acc || holds[id].state == GONE) strcpy(mes, "409 CONFLICT HOLD_NOT_FOUND\n");
        else if (holds[id].state == PAID) strcpy(mes, "409 CONFLICT ALREADY_PAID\n");
        else if (holds[id].state == EXPIRED) strcpy(mes, "409 CONFLICT HOLD_EXPIRED\n");
        else if (is_pay) {
            holds[id].state = PAID;     // ghế ở lại với khách mãi mãi
            sprintf(mes, "200 OK H%d PAID\n", id);
        }
        else {
            holds[id].state = GONE;     // RELEASE: nhả ghế, lượt giữ biến mất hẳn
            for (int j = 0; j < holds[id].nseat; j++) flights[holds[id].flight].taken_by[holds[id].seat[j]] = 0;
            sprintf(mes, "200 OK H%d\n", id);
        }
        pthread_mutex_unlock(&lock);
        send_str(client_socket, mes);
        return true;
    }
    else if (strcmp(cmd, "MYHOLDS") == 0) {
        if (n != 1) {
            send_str(client_socket, "400 BAD_REQUEST\n");
            return true;
        }
        if ((*acc) == -1) {
            send_str(client_socket, "401 UNAUTHORIZED NOT_LOGGED_IN\n");
            return true;
        }
        char *res = malloc(MAX_HOLD * 16 + 32);     // mỗi lượt ",H20000:EXPIRED" = 15 byte
        if (res == NULL) {
            send_str(client_socket, "500 SERVER_ERROR\n");
            return true;
        }
        int len = sprintf(res, "200 OK ");
        int k = 0;
        pthread_mutex_lock(&lock);
        expire_holds();
        for (int i = 1; i <= hold_cnt; i++) {
            if (holds[i].owner == *acc && holds[i].state != GONE) {
                len += sprintf(res + len, "%sH%d:%s", k++ ? "," : "", i, state_name[holds[i].state]);
            }
        }
        pthread_mutex_unlock(&lock);
        if (k == 0) len += sprintf(res + len, "NONE");
        strcpy(res + len, "\n");
        send_str(client_socket, res);
        free(res);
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
    if (acc != -1) release_account(acc);        // trả tài khoản + các lượt HELD chưa thanh toán
    number_of_client--;
    pthread_mutex_unlock(&lock);

    close(client_socket);
    return NULL;
}

int main(int argc, char *argv[]) {
    if (argc != 3) {
        fprintf(stderr, "usage: %s <port> <T>\n", argv[0]);
        return 1;
    }

    number_of_client = 0;
    init_data();
    hold_ms = atoll(argv[2]) * 1000;    // T giây giữ ghế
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
