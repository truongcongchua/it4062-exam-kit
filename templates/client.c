// TODO: tự #include các thư viện cần dùng (gợi ý: stdio, stdlib, string, unistd, arpa/inet, sys/socket)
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
    // TODO: socket, inet_addr(argv[1]), connect (lỗi -> perror + thoát mã khác 0)
    int client_socket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (client_socket == -1) {
        perror("socket");
        exit(EXIT_FAILURE);
    }

    struct sockaddr_in addr;
    addr.sin_family = AF_INET;
    addr.sin_port = htons(atoi(argv[2]));
    addr.sin_addr.s_addr = inet_addr(argv[1]);

    if (connect(client_socket, (struct sockaddr*)&addr, sizeof(addr)) == -1) {
        perror("connect");
        close(client_socket);
        exit(EXIT_FAILURE);
    }
    // TODO: đọc dòng chào của server, in ra; nếu không phải 200 thì close + thoát mã 0
    // TODO: vòng lặp: fgets từ bàn phím -> gửi (đủ '\n') -> đọc đủ phản hồi -> in
    //       (LIST thành công: đọc tới dòng END; QUIT: thoát sau phản hồi)
    // Gợi ý: dùng lại hàm read_line của bài tcp-read-block.
    char sock_buffer[2048];
    // đọc dòng chào
    int bytes_recv = recv(client_socket, sock_buffer, sizeof(sock_buffer) - 1, 0);
    if (bytes_recv <= 0 || strncmp(sock_buffer, "200", 3) != 0) {
        close(client_socket);
        exit(EXIT_FAILURE);
    }
    printf("200 OK\n");

    int buffered_len = 0;
    bool can_send = true;
    bool skipping = false;
    bool client_quit = false;
    char in_buffer[2048];

    while (1) {
        // đọc từ bàn phím stdin
        if (can_send) {
            fgets(in_buffer, sizeof(in_buffer), stdin);
            send(client_socket, in_buffer, strlen(in_buffer), 0);
            can_send = false;
        }
        // char *end = strchr(in_buffer, '\n');
        // if (end == NULL) {
        //     in_buffer[strlen(in_buffer)] = '\n';
        // }
        int bytes_recv = recv(client_socket, sock_buffer, sizeof(sock_buffer) - buffered_len - 1, 0);
        if (bytes_recv <= 0) break;
        buffered_len += bytes_recv;
        sock_buffer[buffered_len] = '\0';

        char *line_start = sock_buffer;
        char *line_end;

        while (1) {
            line_end = strchr(line_start, '\n');
            if (line_end == NULL) break;
            *line_end = '\0';

            if (line_end > line_start && line_end[-1] == '\r') line_end[-1] = '\0';
            if (strcmp(in_buffer, "LIST") == 0) {
                if (strcmp(line_start, "END") == 0 || strcmp(line_start, "200 OK") != 0) can_send = true;
            }
            else can_send = true;
            if (strcmp(in_buffer, "QUIT") == 0 && strcmp(line_start, "200 OK") == 0) client_quit = true;
            printf("%s\n", line_start);

            line_start = line_end + 1;
        }

        if (client_quit) break;

        buffered_len -= (line_start - sock_buffer);
        memmove(sock_buffer, line_start, buffered_len);

        if (buffered_len >= MAX_BUFFER - 1) {
            buffered_len = 0;
        }
    }
    close(client_socket);
    return 0;
}
