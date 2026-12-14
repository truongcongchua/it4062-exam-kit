/*
 * ============================================================
 *  KHUNG CLIENT TCP — kiểu hỏi/đáp (gõ 1 lệnh -> đọc đủ phản hồi)
 * ============================================================
 *  Cách dùng:  cp templates/client.c client.c   rồi sửa chỗ [SỬA]
 *  Biên dịch:  gcc -Wall -o client client.c
 *  Chạy:       ./client 127.0.0.1 9000
 *
 *  Điểm mấu chốt: đọc THEO DÒNG bằng recv_line() có bộ đệm riêng,
 *  không bao giờ giả định 1 lần recv() = 1 phản hồi.
 * ============================================================
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#define BUF_SIZE 4096
#define HAS_GREETING 1      /* [SỬA] server gửi "200 OK" khi vừa kết nối? 1 = có, 0 = không */

/* ---------- đọc 1 dòng từ socket ----------
 * Bộ đệm static giữ phần thừa giữa các lần gọi (TCP có thể gộp nhiều dòng
 * vào 1 lần recv, hoặc cắt 1 dòng thành nhiều lần).
 * Trả về độ dài dòng (đã bỏ \n, \r), -1 nếu server đóng kết nối. */
char rbuf[BUF_SIZE];
int  rlen = 0;

int recv_line(int fd, char *out, int size) {
    while (1) {
        char *nl = memchr(rbuf, '\n', rlen);
        if (nl != NULL) {
            int linelen = nl - rbuf;                   /* không tính '\n' */
            int copy = linelen < size - 1 ? linelen : size - 1;
            memcpy(out, rbuf, copy);
            out[copy] = '\0';
            if (copy > 0 && out[copy - 1] == '\r') out[--copy] = '\0';
            rlen -= linelen + 1;
            memmove(rbuf, nl + 1, rlen);               /* dồn phần còn lại */
            return copy;
        }
        if (rlen >= BUF_SIZE) rlen = 0;                /* dòng quá dài: bỏ */
        int n = recv(fd, rbuf + rlen, BUF_SIZE - rlen, 0);
        if (n <= 0) return -1;
        rlen += n;
    }
}

/* [SỬA] Sau dòng phản hồi đầu tiên, còn phải đọc thêm dòng nào không?
 *  cmd   = từ đầu tiên của lệnh đã gõ (vd "LIST")
 *  first = dòng phản hồi đầu tiên (vd "200 OK")
 *  Trả 1 nếu phản hồi là KHỐI nhiều dòng kết thúc bằng "END". */
int is_block_reply(const char *cmd, const char *first) {
    if (strcmp(cmd, "LIST") == 0 && strncmp(first, "200", 3) == 0) return 1;
    return 0;
}

int main(int argc, char *argv[]) {
    if (argc != 3) {
        fprintf(stderr, "usage: %s <server_ip> <port>\n", argv[0]);
        return 1;
    }

    int sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (sock < 0) { perror("socket"); return 1; }

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(atoi(argv[2]));
    addr.sin_addr.s_addr = inet_addr(argv[1]);
    if (connect(sock, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("connect");
        close(sock);
        return 1;
    }

    char line[BUF_SIZE];
    if (HAS_GREETING) {
        if (recv_line(sock, line, sizeof(line)) < 0) {
            printf("Server closed connection\n");
            close(sock);
            return 1;
        }
        printf("%s\n", line);
        if (strncmp(line, "200", 3) != 0) {            /* vd 503 SERVER_BUSY */
            close(sock);
            return 0;
        }
    }

    char input[BUF_SIZE];
    while (fgets(input, sizeof(input), stdin) != NULL) {   /* Ctrl+D -> thoát */
        input[strcspn(input, "\r\n")] = '\0';              /* bỏ '\n' của fgets */
        if (input[0] == '\0') continue;                     /* bỏ qua dòng trống */

        /* gửi lệnh + '\n' (giao thức theo dòng) */
        char msg[BUF_SIZE + 2];
        snprintf(msg, sizeof(msg), "%s\n", input);
        if (send(sock, msg, strlen(msg), 0) < 0) { perror("send"); break; }

        /* lấy từ đầu tiên của lệnh để biết kiểu phản hồi */
        char cmd[64] = "";
        sscanf(input, "%63s", cmd);

        /* dòng phản hồi đầu tiên */
        if (recv_line(sock, line, sizeof(line)) < 0) {
            printf("Server closed connection\n");
            break;
        }
        printf("%s\n", line);

        /* khối nhiều dòng: đọc tới END */
        if (is_block_reply(cmd, line)) {
            while (recv_line(sock, line, sizeof(line)) >= 0) {
                printf("%s\n", line);
                if (strcmp(line, "END") == 0) break;
            }
        }

        if (strcmp(cmd, "QUIT") == 0 && strncmp(line, "200", 3) == 0) break;
    }

    close(sock);
    return 0;
}
