/*
 * ============================================================
 *  KHUNG CLIENT UDP — gửi lệnh, chờ trả lời có TIMEOUT + gửi lại
 * ============================================================
 *  UDP có thể mất gói -> chờ tối đa 1 giây bằng select(), không có
 *  trả lời thì gửi lại, tối đa 3 lần rồi báo TIMEOUT.
 *  Biên dịch:  gcc -Wall -o client udp_client.c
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

#define BUF_SIZE 2048
#define TRIES 3

int main(int argc, char *argv[]) {
    if (argc != 3) { fprintf(stderr, "usage: %s <server_ip> <port>\n", argv[0]); return 1; }
    int sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    struct sockaddr_in srv;
    memset(&srv, 0, sizeof(srv));
    srv.sin_family = AF_INET;
    srv.sin_port = htons(atoi(argv[2]));
    srv.sin_addr.s_addr = inet_addr(argv[1]);

    char input[BUF_SIZE], buf[BUF_SIZE];
    while (fgets(input, sizeof(input), stdin) != NULL) {
        input[strcspn(input, "\r\n")] = '\0';
        if (input[0] == '\0') continue;

        int got = 0;
        for (int t = 0; t < TRIES && !got; t++) {
            sendto(sock, input, strlen(input), 0, (struct sockaddr *)&srv, sizeof(srv));

            fd_set fds;
            FD_ZERO(&fds);
            FD_SET(sock, &fds);
            struct timeval tv = {1, 0};                 /* 1 giây */
            if (select(sock + 1, &fds, NULL, NULL, &tv) > 0) {
                int n = recvfrom(sock, buf, sizeof(buf) - 1, 0, NULL, NULL);
                if (n >= 0) {
                    buf[n] = '\0';
                    printf("%s", buf);
                    if (n == 0 || buf[n - 1] != '\n') printf("\n");
                    got = 1;
                }
            }
        }
        if (!got) printf("TIMEOUT\n");
        if (strcmp(input, "QUIT") == 0) break;
    }
    close(sock);
    return 0;
}
