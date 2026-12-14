// CLIENT đăng ký / đăng nhập, theo khung client của bạn (templates/client.c, examples/parking/client.c)
// Khác parking: server CÓ lời chào ("100 OK WELCOME" hoặc "500 FULL"); mã thành công là 100.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#define BUFF_SIZE 2048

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

    char sock_buffer[BUFF_SIZE];
    bool can_send = false;          // chưa gửi gì: vòng đầu tiên chỉ nhận dòng chào
    bool greeted = false;           // đã nhận dòng chào chưa
    int buffered_len = 0;
    bool skipping = false;
    char in_buffer[BUFF_SIZE] = "";
    bool client_quit = false;

    while (1) {
        if (can_send) {
            if (fgets(in_buffer, sizeof(in_buffer), stdin) == NULL) break;   // hết stdin (Ctrl+D) thì thoát
            in_buffer[strcspn(in_buffer, "\r\n")] = '\0';
            char out_buffer[BUFF_SIZE + 1] = "";
            sprintf(out_buffer, "%s\n", in_buffer);
            can_send = false;
            send(client_socket, out_buffer, strlen(out_buffer), 0);
        }

        int bytes_recv = recv(client_socket, sock_buffer + buffered_len, sizeof(sock_buffer) - buffered_len - 1, 0);
        if (bytes_recv <= 0) break;
        buffered_len += bytes_recv;
        sock_buffer[buffered_len] = '\0';

        char *line_start = sock_buffer;
        char *line_end;

        if (skipping) {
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
            if (line_end > line_start) can_send = true;
            printf("%s\n", line_start);
            if (!greeted) {
                greeted = true;
                // dòng chào không phải 100 (vd "500 FULL"): thoát, không gửi gì
                if (strncmp(line_start, "100", 3) != 0) client_quit = true;
            }
            else if (strcmp(in_buffer, "QUIT") == 0 && strncmp(line_start, "100", 3) == 0) {
                client_quit = true;
            }

            line_start = line_end + 1;
        }
        if (client_quit) break;

        buffered_len -= (line_start - sock_buffer);
        memmove(sock_buffer, line_start, buffered_len);

        if (buffered_len >= BUFF_SIZE - 1) {
            perror("Line too long\n");
            skipping = true;
            buffered_len = 0;
        }
    }

    close(client_socket);
    return 0;
}
