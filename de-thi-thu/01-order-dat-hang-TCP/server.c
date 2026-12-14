// ============================================================================
// Thi thử 4: Đặt hàng qua TCP Socket (server)  —  CODE CỦA BẠN, ĐÃ SỬA LỖI
// Bài SurfNeP: mock-order-tcp   |   đề: DE_BAI_server.md
// Chạy: ./server <cổng>
// Bản bạn đã nộp (WA 64/68): server_ban_da_nop_WA_64-68.c.   Mọi chỗ sửa đánh dấu  [SỬA n]
// Đáp án mẫu của judge (để đối chiếu): server_dap_an_mau.c
// ============================================================================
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

bool authenticate(char *username) {
    for (int i = 0; i < 32; i++) {
        if (strcmp(username, accounts[i]) == 0) return true;
    }
    return false;
}

int send_str(int client_socket, char *str) {
    return send(client_socket, str, strlen(str), MSG_NOSIGNAL);
}

bool is_valid_id(char *id) {
    for (int i = 0; i < 3; i++) {
        if (strcmp(stocks[i].id, id) == 0) return true;
    }
    return false;
}

bool is_valid_user(char *s) {
    int len = strlen(s);
    if (len != 6) return false;
    if (strncmp(s, "user", 4) != 0) return false;
    if (!isdigit((unsigned char)s[4]) || !isdigit((unsigned char)s[5])) return false;
    int n = 10 * (s[4] - '0') + s[5] - '0';
    if (n < 1 || n > 32) return false;
    return true;
}

bool is_valid_quant(char *s) {
    int len = strlen(s);
    // [SỬA 1] Kiểm tra độ dài TRƯỚC khi strtol: chuỗi rỗng, hoặc >= 10 chữ số đều sai (đề: 1–9 chữ số).
    //         (Bản gốc gọi strtol trên chuỗi dài tùy ý rồi mới so end - s; kết quả vẫn đúng nhưng khó đọc, dễ sai.)
    if (len < 1 || len > 9) return false;
    for (int i = 0; i < len; i++) {
        if (!isdigit((unsigned char)s[i])) return false; // loại "1x", "x1", "+1", "-1", " 1"
    }
    long quant = strtol(s, NULL, 10);
    if (quant < 1) return false;                         // "0", "000" -> 400
    return true;
}

// [SỬA 2]  *** LỖI CHÍNH làm WA 4 test (64/68) ***
// Bản gốc dùng  sscanf(line, "%s %s %s %s", ...)  để tách lệnh. "%s" BỎ QUA MỌI KHOẢNG TRẮNG ĐẦU, kể cả '\t' và nhiều
// dấu cách, nên "LIST\t", "\tLIST", "ORDER P01 1\t" bị hiểu thành lệnh hợp lệ (đề: các thành phần cách nhau
// ĐÚNG MỘT DẤU CÁCH; ký tự lạ như tab nằm trong thành phần -> lệnh sai -> 400).
//   "LIST\t"      -> bản gốc: LIST hợp lệ (200 OK)     | đúng: 400 BAD_REQUEST
//   "\tLIST"      -> bản gốc: 401 NOT_LOGGED_IN        | đúng: 400 BAD_REQUEST
//   "ORDER P01 1\t" -> bản gốc: ... 401/200            | đúng: 400 (số lượng "1\t" không hợp lệ)
// Sửa: tự tách theo ĐÚNG ký tự ' ' (không dùng sscanf %s); tab/ký tự lạ ở lại trong thành phần. Thành phần RỖNG
// (dấu cách đầu/cuối/liền nhau) bị bỏ qua, như sscanf: "LOGIN " chỉ có 1 thành phần -> sai số thành phần -> 400
// (lần chấm đầu mình để tính cả thành phần rỗng thì "LOGIN " thành 403: sai, đề mong đợi 400).
// Trả về số thành phần; chỉ lưu tối đa max con trỏ, đếm tiếp để biết là "thừa".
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

bool process_line(int client_socket, char *line, bool *is_logged_in) {
    // [SỬA 3] Bản gốc: char cmd[2048] nhưng sscanf("%2048s") ghi tới 2049 byte (thêm '\0') -> tràn 1 byte.
    //         Dùng con trỏ trỏ thẳng vào line (đã tách bằng '\0') nên không còn mảng để tràn.
    char *tok[4] = {"", "", "", ""};
    int n = split_spaces(line, tok, 4);
    char *cmd = tok[0], *a1 = tok[1], *a2 = tok[2];

    if (strcmp(cmd, "LOGIN") == 0) {
        if (n != 2) {
            send_str(client_socket, "400 BAD_REQUEST\n");
        }
        else if (!is_valid_user(a1) || !authenticate(a1)) {
            // LOGIN sai không đổi trạng thái đăng nhập hiện có (không đụng tới *is_logged_in)
            send_str(client_socket, "403 INVALID_ACCOUNT\n");
        }
        else {
            *is_logged_in = true;
            send_str(client_socket, "200 OK\n");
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
        // [SỬA 4] Bản gốc: gửi "200 OK" rồi gửi từng dòng sản phẩm ngoài vùng khóa và dùng send(..., 0) không có
        //         MSG_NOSIGNAL: client RST giữa chừng -> SIGPIPE giết CẢ server. Dùng send_str (có MSG_NOSIGNAL).
        //         Gộp cả phản hồi vào một bộ đệm dưới khóa: ảnh chụp kho nhất quán, và 1 lần gửi.
        char response[512];
        int len = snprintf(response, sizeof(response), "200 OK\n");
        pthread_mutex_lock(&lock);
        for (int i = 0; i < 3; i++) {
            len += snprintf(response + len, sizeof(response) - len, "%s|%s|%lld|%d\n",
                            stocks[i].id, stocks[i].name, stocks[i].price, stocks[i].quant);
        }
        pthread_mutex_unlock(&lock);
        snprintf(response + len, sizeof(response) - len, "END\n");
        send_str(client_socket, response);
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
        long long q = strtoll(a2, NULL, 10);  // đã kiểm tra: 1–9 chữ số, >= 1
        pthread_mutex_lock(&lock);
        for (int i = 0; i < 3; i++) {
            if (strcmp(stocks[i].id, a1) == 0) {
                if (q > stocks[i].quant) {
                    send_str(client_socket, "409 INSUFFICIENT_STOCK\n");
                }
                else {
                    stocks[i].quant -= q;
                    char response[64];
                    snprintf(response, sizeof(response), "200 OK %lld\n", stocks[i].price * q);
                    // [SỬA 5] cũng là send(..., 0) -> đổi sang send_str (MSG_NOSIGNAL), xem [SỬA 4]
                    send_str(client_socket, response);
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
    bool discarding = false;  // [SỬA 6] đang bỏ qua phần còn lại của một dòng quá dài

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

            if (discarding) {
                discarding = false;  // đây là phần đuôi của dòng quá dài: bỏ, không xử lý
            }
            else {
                client_quit = !process_line(client_socket, line_start, &is_logged_in);
                if (client_quit) break;
            }

            line_start = line_end + 1;
        }

        if (client_quit) break;
        buffered_len -= (line_start - buffer);
        memmove(buffer, line_start, buffered_len);

        // [SỬA 6] Bản gốc: bộ đệm đầy mà chưa thấy '\n' thì gửi "404 BAD_REQUEST" (mã sai, đề không có 404 cho
        //         trường hợp này; đúng là 400) rồi xóa bộ đệm, nhưng phần ĐUÔI của dòng dài vẫn đến sau và bị
        //         hiểu như một lệnh mới. Sửa: trả 400 một lần, rồi bỏ qua mọi byte tới '\n' kế tiếp.
        if (buffered_len >= (int)sizeof(buffer) - 1) {
            if (!discarding) send_str(client_socket, "400 BAD_REQUEST\n");
            buffered_len = 0;
            discarding = true;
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
    number_of_client = 0;
    create_accounts();
    create_stocks();

    int listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listener == -1) {
        perror("socket");
        exit(EXIT_FAILURE);
    }
    // [SỬA 7] Thêm SO_REUSEADDR: tắt server rồi chạy lại ngay không bị "Address already in use" (TIME_WAIT).
    int opt = 1;
    setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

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

        // [SỬA 8] Bản gốc: malloc TRƯỚC khi kiểm tra accept lỗi, rồi `close(-1)` + continue -> rò rỉ ô nhớ mỗi lần
        //         accept lỗi. Kiểm tra lỗi trước, chỉ malloc khi cần.
        if (client_socket == -1) {
            continue;
        }

        // [SỬA 9] Bản gốc đọc number_of_client KHÔNG khóa trong khi các luồng khác giảm nó (data race). Đọc/tăng
        //         trong cùng một lần khóa để kiểm tra "đủ 32" và "chiếm chỗ" là một thao tác nguyên tử.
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
        // [SỬA 10] Bản gốc không kiểm tra pthread_create: lỗi thì chỗ đã chiếm không bao giờ được trả.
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
