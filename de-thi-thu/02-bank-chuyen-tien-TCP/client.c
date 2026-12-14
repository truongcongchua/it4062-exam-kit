// ============================================================================
// Thi thử 5: Chuyển tiền qua TCP Socket (client)
// Bài SurfNeP: mock-bank-client   |   đề: DE_BAI_client.md   |   Chạy: ./client <ip> <cổng>
// Viết theo KHUNG client của bạn (đề đặt hàng): can_send + vòng recv + tách dòng theo '\n'.
// Trạng thái: AC (xem de-thi-thu/README.md)
// ============================================================================
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#define MAX_BUFFER 2048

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

    char sock_buffer[MAX_BUFFER];
    int buffered_len = 0;
    bool got_greeting = false;      // đã nhận dòng chào chưa (lời chào đi qua chính vòng tách dòng bên dưới)
    bool can_send = false;          // chỉ được đọc bàn phím + gửi khi đã nhận HẾT phản hồi trước (lúc đầu: chờ lời chào)
    bool in_block = false;          // đang đọc các dòng dữ liệu của phản hồi nhiều dòng
    int remaining = 0;              // số dòng dữ liệu còn phải đọc (phản hồi "200 OK <k>" đếm trước số dòng)
    bool is_multi = false;          // dòng vừa gửi có phải lệnh trả nhiều dòng không
    bool is_quit = false;           // dòng vừa gửi có ĐÚNG BẰNG "QUIT" không
    bool skipping = false;
    bool client_quit = false;
    char in_buffer[MAX_BUFFER];

    while (1) {
        if (can_send) {
            if (fgets(in_buffer, sizeof(in_buffer), stdin) == NULL) break;    // stdin hết dữ liệu: thoát mã 0
            in_buffer[strcspn(in_buffer, "\n")] = '\0';     // bỏ '\n' (dòng cuối có thể thiếu); gửi nguyên văn phần còn lại
            is_multi = strcmp(in_buffer, "HISTORY") == 0;                 // chỉ dòng ĐÚNG BẰNG HISTORY trả nhiều dòng
            is_quit = strcmp(in_buffer, "QUIT") == 0;

            char out_buffer[MAX_BUFFER + 2];
            snprintf(out_buffer, sizeof(out_buffer), "%s\n", in_buffer);
            size_t len = strlen(out_buffer), sent = 0;
            while (sent < len) {
                ssize_t k = send(client_socket, out_buffer + sent, len - sent, MSG_NOSIGNAL);
                if (k <= 0) break;
                sent += k;
            }
            can_send = false;
        }

        int bytes_recv = recv(client_socket, sock_buffer + buffered_len, sizeof(sock_buffer) - buffered_len - 1, 0);
        if (bytes_recv <= 0) break;     // server đóng / reset: thoát mã 0
        buffered_len += bytes_recv;
        sock_buffer[buffered_len] = '\0';

        char *line_start = sock_buffer;
        char *line_end;

        if (skipping) {                 // đang bỏ phần đuôi của một dòng quá dài
            char *new_line = strchr(sock_buffer, '\n');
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

            printf("%s\n", line_start);
            if (!got_greeting) {
                // dòng chào: không phải 200 (ví dụ 503 SERVER_BUSY) -> in rồi thoát mã 0, không đọc bàn phím
                got_greeting = true;
                if (strncmp(line_start, "200", 3) != 0) client_quit = true;
                else can_send = true;
            }
            else if (in_block) {
                // dòng dữ liệu có thể trông như "END" hay "200 OK 5": vẫn chỉ là dữ liệu, phải ĐẾM chứ không đoán
                remaining--;
                if (remaining == 0) {
                    in_block = false;
                    can_send = true;
                }
            }
            else {
                // dòng phản hồi đầu tiên của lệnh vừa gửi
                if (is_multi && strncmp(line_start, "200", 3) == 0) {
                    // dòng đầu "200 OK <k>": k dòng dữ liệu theo sau (k có thể bằng 0)
                    remaining = (strlen(line_start) > 7) ? atoi(line_start + 7) : 0;
                    if (remaining > 0) in_block = true;
                    else can_send = true;
                }
                else can_send = true;                       // mọi lệnh khác (và lỗi): đúng 1 dòng
                if (is_quit) client_quit = true;            // QUIT: thoát sau phản hồi
            }

            line_start = line_end + 1;
            if (client_quit) break;
        }
        fflush(stdout);

        if (client_quit) break;

        buffered_len -= (line_start - sock_buffer);
        memmove(sock_buffer, line_start, buffered_len);

        if (buffered_len >= MAX_BUFFER - 1) {
            skipping = true;
            buffered_len = 0;
        }
    }
    close(client_socket);
    return 0;
}
