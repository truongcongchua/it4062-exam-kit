/*
 * ============================================================
 *  KHUNG CLIENT TCP — select() trên bàn phím + socket
 * ============================================================
 *  Dùng khi server có thể GỬI BẤT CHỢT (thông báo, chat, broadcast...)
 *  trong lúc người dùng chưa gõ gì. Nếu đề chỉ hỏi/đáp -> dùng client.c.
 *
 *  Biên dịch:  gcc -Wall -o client client_select.c
 *  Chạy:       ./client 127.0.0.1 9000
 * ============================================================
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#define BUF_SIZE 4096

int main(int argc, char *argv[]) {
    if (argc != 3) {
        fprintf(stderr, "usage: %s <server_ip> <port>\n", argv[0]);
        return 1;
    }
    int sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(atoi(argv[2]));
    addr.sin_addr.s_addr = inet_addr(argv[1]);
    if (connect(sock, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("connect");
        return 1;
    }

    char rbuf[BUF_SIZE];
    int rlen = 0;
    int quitting = 0;              /* đã gửi QUIT, chờ server đóng */
    int stdin_open = 1;            /* hết stdin (Ctrl+D / hết file) -> chỉ còn chờ server */

    while (1) {
        fd_set fds;
        FD_ZERO(&fds);
        if (stdin_open) FD_SET(STDIN_FILENO, &fds);        /* 0 = bàn phím */
        FD_SET(sock, &fds);
        /* hết stdin: chờ phản hồi còn lại tối đa 2 giây rồi thoát */
        struct timeval tv = {2, 0};
        int r = select(sock + 1, &fds, NULL, NULL, stdin_open ? NULL : &tv);
        if (r < 0) { perror("select"); break; }
        if (r == 0) break;

        /* --- bàn phím có dòng mới --- */
        if (stdin_open && FD_ISSET(STDIN_FILENO, &fds)) {
            /* Dùng read() chứ KHÔNG dùng fgets(): fgets có bộ đệm riêng của stdio,
             * có thể giữ sẵn dòng thứ 2 mà select() không hề biết -> dòng đó bị "kẹt". */
            char input[BUF_SIZE];
            int n = read(STDIN_FILENO, input, sizeof(input) - 1);
            if (n <= 0) {                                   /* Ctrl+D / hết file */
                stdin_open = 0;
                continue;
            }
            input[n] = '\0';
            send(sock, input, n, 0);                        /* gửi nguyên các dòng đã gõ */
            if (strstr(input, "QUIT") != NULL) quitting = 1;
        }

        /* --- server gửi dữ liệu --- */
        if (FD_ISSET(sock, &fds)) {
            int n = recv(sock, rbuf + rlen, BUF_SIZE - 1 - rlen, 0);
            if (n <= 0) {
                if (!quitting) printf("Server closed connection\n");
                break;
            }
            rlen += n;
            rbuf[rlen] = '\0';
            /* in từng dòng hoàn chỉnh */
            char *start = rbuf, *nl;
            while ((nl = strchr(start, '\n')) != NULL) {
                *nl = '\0';
                if (nl > start && nl[-1] == '\r') nl[-1] = '\0';
                printf("%s\n", start);
                start = nl + 1;
            }
            rlen -= (start - rbuf);
            memmove(rbuf, start, rlen);
            if (rlen >= BUF_SIZE - 1) rlen = 0;
            fflush(stdout);
        }
    }
    close(sock);
    return 0;
}
