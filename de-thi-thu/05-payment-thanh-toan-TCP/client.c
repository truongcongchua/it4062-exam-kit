// ============================================================================
// Thi thử 9: Cổng thanh toán đơn hàng qua TCP Socket (client)
// Bài SurfNeP: mock-payment-client   |   đề: DE_BAI_client.md   |   Chạy: ./client <ip> <cổng>
// Viết theo KHUNG client của bạn (kết nối + fgets -> gửi -> đọc phản hồi). Phần đọc phản hồi tách thành hàm
// read_line (gợi ý "dùng lại read_line của tcp-read-block") vì WAIT cần đọc đúng một dòng rồi mới quyết định gửi tiếp.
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
#define MAX_BUFFER 8192

char sock_buffer[MAX_BUFFER];   // dữ liệu đã nhận nhưng chưa tách thành dòng
int buffered_len = 0;

// Đọc ĐÚNG MỘT dòng (đã bỏ '\n' và '\r' cuối). Trả 1 nếu được, 0 nếu server đóng / reset trước khi đủ một dòng.
// Chưa có '\n' thì chưa coi là xong dòng (phản hồi có thể đến vụn từng byte hoặc đến chậm).
int read_line(int client_socket, char *line) {
    while (1) {
        char *nl = memchr(sock_buffer, '\n', buffered_len);
        if (nl != NULL) {
            int n = (int)(nl - sock_buffer);
            memcpy(line, sock_buffer, n);
            line[n] = '\0';
            if (n > 0 && line[n - 1] == '\r') line[n - 1] = '\0';
            memmove(sock_buffer, nl + 1, buffered_len - (n + 1));
            buffered_len -= n + 1;
            return 1;
        }
        if (buffered_len == MAX_BUFFER) return 0;
        int bytes_recv = recv(client_socket, sock_buffer + buffered_len, MAX_BUFFER - buffered_len, 0);
        if (bytes_recv <= 0) return 0;
        buffered_len += bytes_recv;
    }
}

int send_line(int client_socket, char *s) {
    char out[MAX_BUFFER + 2];
    snprintf(out, sizeof(out), "%s\n", s);
    size_t len = strlen(out), sent = 0;
    while (sent < len) {
        ssize_t k = send(client_socket, out + sent, len - sent, MSG_NOSIGNAL);
        if (k <= 0) return -1;
        sent += k;
    }
    return 0;
}

// Dòng có đúng dạng "WAIT ORDxxxx n" không? (đúng một dấu cách, không ký tự thừa, ORD + đúng 4 chữ số,
// n = 1..60 viết không có số 0 đứng đầu). Đúng thì trả n và chép mã đơn vào code, sai thì trả -1.
int parse_wait(char *s, char *code) {
    if (strncmp(s, "WAIT ORD", 8) != 0) return -1;
    for (int i = 8; i < 12; i++) {
        if (!isdigit((unsigned char)s[i])) return -1;
    }
    if (s[12] != ' ') return -1;
    char *num = s + 13;
    int len = strlen(num);
    if (len < 1 || len > 2 || num[0] == '0') return -1;
    for (int i = 0; i < len; i++) {
        if (!isdigit((unsigned char)num[i])) return -1;
    }
    int n = atoi(num);
    if (n < 1 || n > 60) return -1;
    memcpy(code, s + 5, 7);     // "ORDxxxx"
    code[7] = '\0';
    return n;
}

// Phản hồi còn đang chờ: bắt đầu bằng "200 OK " và thành phần thứ tư đúng bằng PENDING
bool is_pending(char *resp) {
    char t1[16], t2[16], t3[64], t4[64];
    int n = sscanf(resp, "%15s %15s %63s %63s", t1, t2, t3, t4);
    return n == 4 && strcmp(t1, "200") == 0 && strcmp(t2, "OK") == 0 && strcmp(t4, "PENDING") == 0;
}

int main(int argc, char *argv[]) {
    if (argc != 3) {
        fprintf(stderr, "usage: %s <server_ip> <port>\n", argv[0]);
        return 1;
    }
    int client_socket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (client_socket == -1) {
        perror("socket");
        exit(EXIT_FAILURE);
    }

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(atoi(argv[2]));
    addr.sin_addr.s_addr = inet_addr(argv[1]);

    if (connect(client_socket, (struct sockaddr*)&addr, sizeof(addr)) == -1) {
        perror("connect");
        close(client_socket);
        exit(EXIT_FAILURE);
    }

    // Server KHÔNG gửi lời chào: không đọc, không gửi gì cho tới khi người dùng gõ lệnh đầu tiên.
    char in_buffer[MAX_BUFFER], line[MAX_BUFFER];

    while (fgets(in_buffer, sizeof(in_buffer), stdin) != NULL) {     // stdin hết dữ liệu: thoát mã 0
        in_buffer[strcspn(in_buffer, "\n")] = '\0';                  // bỏ '\n'; gửi nguyên văn phần còn lại

        char code[16];
        int wait_n = parse_wait(in_buffer, code);
        if (wait_n != -1) {
            // WAIT hợp lệ: KHÔNG gửi dòng này, mà hỏi STATUS định kỳ tới khi có kết quả (tối đa wait_n + 1 lần hỏi)
            char status[32];
            snprintf(status, sizeof(status), "STATUS %s", code);
            bool server_gone = false;
            for (int attempt = 0; attempt <= wait_n; attempt++) {
                if (send_line(client_socket, status) == -1 || !read_line(client_socket, line)) {
                    server_gone = true;     // server đóng giữa lúc WAIT: không in gì cho WAIT này
                    break;
                }
                if (is_pending(line) && attempt < wait_n) {
                    sleep(1);               // đúng một giây giữa hai lần hỏi
                    continue;
                }
                printf("%s\n", line);       // chỉ in phản hồi CUỐI (có kết quả, hoặc hỏi hết mà vẫn PENDING)
                fflush(stdout);
                break;
            }
            if (server_gone) break;
            continue;
        }

        // dòng thường: gửi nguyên văn + '\n', đọc ĐÚNG MỘT dòng phản hồi, in ra
        if (send_line(client_socket, in_buffer) == -1) break;
        if (!read_line(client_socket, line)) break;                  // server đóng: thoát mã 0
        printf("%s\n", line);
        fflush(stdout);
        if (strcmp(in_buffer, "QUIT") == 0) break;                   // chỉ dòng ĐÚNG BẰNG QUIT; xong thì thoát dù stdin còn mở
    }
    close(client_socket);
    return 0;
}
