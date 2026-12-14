/*
 * ============================================================
 *  KHUNG SERVER UDP — 1 luồng, "phiên" theo địa chỉ người gửi
 * ============================================================
 *  UDP không có kết nối: mỗi datagram = 1 lệnh. Muốn nhớ "ai đã LOGIN"
 *  thì tra theo (IP, port) của người gửi -> mảng sessions[].
 *  Biên dịch:  gcc -Wall -o server udp_server.c
 *  Chạy:       ./server 9000
 *  Thử nhanh:  nc -u 127.0.0.1 9000
 * ============================================================
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#define MAX_CLIENTS 32
#define BUF_SIZE 2048

typedef struct {
    int used;
    struct sockaddr_in addr;     /* khoá nhận diện client */
    int logged_in;
    int acc;
} Session;

Session sessions[MAX_CLIENTS];
int sock;

/* Gửi trả lời về đúng người gửi */
void reply(struct sockaddr_in *to, const char *msg) {
    sendto(sock, msg, strlen(msg), 0, (struct sockaddr *)to, sizeof(*to));
}

int same_addr(struct sockaddr_in *a, struct sockaddr_in *b) {
    return a->sin_addr.s_addr == b->sin_addr.s_addr && a->sin_port == b->sin_port;
}

/* Tìm phiên của địa chỉ này; create=1 thì tạo mới nếu chưa có.
 * NULL = không có (hoặc đã đủ 32 phiên). */
Session *get_session(struct sockaddr_in *from, int create) {
    for (int i = 0; i < MAX_CLIENTS; i++)
        if (sessions[i].used && same_addr(&sessions[i].addr, from)) return &sessions[i];
    if (!create) return NULL;
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (!sessions[i].used) {
            memset(&sessions[i], 0, sizeof(Session));
            sessions[i].used = 1;
            sessions[i].addr = *from;
            sessions[i].acc = -1;
            return &sessions[i];
        }
    }
    return NULL;
}

/* [SỬA] xử lý 1 datagram */
void handle(struct sockaddr_in *from, char *line) {
    char cmd[64] = "", a1[64] = "", a2[64] = "", extra[64] = "";
    int n = sscanf(line, "%63s %63s %63s %63s", cmd, a1, a2, extra);

    if (strcmp(cmd, "LOGIN") == 0) {
        if (n != 2) { reply(from, "400 BAD_REQUEST\n"); return; }
        Session *s = get_session(from, 1);
        if (s == NULL) { reply(from, "503 SERVER_BUSY\n"); return; }
        s->logged_in = 1;              /* TODO: kiểm tra tài khoản */
        reply(from, "200 OK\n");
        return;
    }
    Session *s = get_session(from, 0);
    if (strcmp(cmd, "QUIT") == 0) {
        if (s != NULL) s->used = 0;    /* TODO: giải phóng tài nguyên */
        reply(from, "200 OK\n");
        return;
    }
    if (s == NULL || !s->logged_in) { reply(from, "401 NOT_LOGGED_IN\n"); return; }
    /* TODO: các lệnh khác */
    reply(from, "400 BAD_REQUEST\n");
}

int main(int argc, char *argv[]) {
    if (argc != 2) { fprintf(stderr, "usage: %s <port>\n", argv[0]); return 1; }
    sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(atoi(argv[1]));
    addr.sin_addr.s_addr = INADDR_ANY;
    if (bind(sock, (struct sockaddr *)&addr, sizeof(addr)) < 0) { perror("bind"); return 1; }

    while (1) {
        char buf[BUF_SIZE];
        struct sockaddr_in from;
        socklen_t flen = sizeof(from);
        int n = recvfrom(sock, buf, sizeof(buf) - 1, 0, (struct sockaddr *)&from, &flen);
        if (n < 0) continue;
        buf[n] = '\0';
        buf[strcspn(buf, "\r\n")] = '\0';    /* nc -u gửi kèm '\n' */
        handle(&from, buf);
    }
}
