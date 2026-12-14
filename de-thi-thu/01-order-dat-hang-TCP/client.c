// ============================================================================
// Thi thử 4: Đặt hàng qua TCP Socket (client)  —  CODE CỦA BẠN, ĐÃ SỬA LỖI
// Bài SurfNeP: mock-order-client   |   đề: DE_BAI_client.md
// Chạy: ./client <ip> <cổng>
// Giữ nguyên khung của bạn (can_send + vòng recv + tách dòng). Mọi chỗ sửa đánh dấu [SỬA n].
// Bản gốc (chỉ qua 5/26 test): client_ban_viet_goc_WA.c.   Đáp án mẫu để đối chiếu: client_dap_an_mau.c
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
    memset(&addr, 0, sizeof(addr));   // [SỬA 1] bản gốc không xóa struct: sin_zero chứa rác
    addr.sin_family = AF_INET;
    addr.sin_port = htons(atoi(argv[2]));
    addr.sin_addr.s_addr = inet_addr(argv[1]);

    if (connect(client_socket, (struct sockaddr*)&addr, sizeof(addr)) == -1) {
        perror("connect");
        close(client_socket);
        exit(EXIT_FAILURE);
    }

    // [SỬA 2] Bản gốc đọc lời chào bằng một lần recv riêng rồi in cứng "200 OK": mất các byte đến cùng lúc
    //         (nếu có), in sai khi lời chào là 503 SERVER_BUSY, và thoát mã 1 (đề: thoát mã 0). Cho lời chào đi
    //         qua CHÍNH vòng tách dòng bên dưới (cờ got_greeting) -> luôn in đúng dòng server gửi.
    char sock_buffer[MAX_BUFFER];
    int buffered_len = 0;
    bool got_greeting = false;      // đã nhận dòng chào chưa
    bool can_send = false;          // chỉ được đọc bàn phím + gửi khi đã nhận HẾT phản hồi trước (lúc đầu: chờ lời chào)
    bool in_list = false;           // [SỬA 3] đang đọc các dòng dữ liệu của LIST, chờ dòng END
    bool is_list = false;           //         dòng vừa gửi có ĐÚNG BẰNG "LIST" không
    bool is_quit = false;           //         dòng vừa gửi có ĐÚNG BẰNG "QUIT" không
    bool skipping = false;
    bool client_quit = false;
    char in_buffer[MAX_BUFFER];

    while (1) {
        if (can_send) {
            // [SỬA 4] Bản gốc không kiểm tra fgets: stdin hết dữ liệu thì fgets trả NULL, in_buffer giữ nguyên
            //         -> gửi lại lệnh cũ mãi mãi. Đề: stdin hết -> đóng kết nối, thoát mã 0.
            if (fgets(in_buffer, sizeof(in_buffer), stdin) == NULL) break;
            // [SỬA 5] Dòng cuối của stdin có thể thiếu '\n' (đoạn bị comment ở bản gốc định làm việc này nhưng
            //         viết sai). Bỏ '\n' rồi luôn gửi lại đúng một '\n'. Không đụng tới ký tự khác (gửi nguyên văn).
            in_buffer[strcspn(in_buffer, "\n")] = '\0';
            // [SỬA 6] Bản gốc: strcmp(in_buffer, "LIST") với in_buffer còn '\n' ở cuối -> KHÔNG BAO GIỜ bằng
            //         -> không bao giờ đọc tới END, và không bao giờ thoát sau QUIT. Phải so sau khi đã bỏ '\n'.
            is_list = strcmp(in_buffer, "LIST") == 0;
            is_quit = strcmp(in_buffer, "QUIT") == 0;

            char out_buffer[MAX_BUFFER + 2];
            snprintf(out_buffer, sizeof(out_buffer), "%s\n", in_buffer);
            // [SỬA 7] send một lần, không MSG_NOSIGNAL: server đã đóng thì SIGPIPE giết client. Gửi đủ + NOSIGNAL.
            size_t len = strlen(out_buffer), sent = 0;
            while (sent < len) {
                ssize_t k = send(client_socket, out_buffer + sent, len - sent, MSG_NOSIGNAL);
                if (k <= 0) break;
                sent += k;
            }
            can_send = false;
        }

        // [SỬA 8] Bản gốc recv vào ĐẦU mảng (sock_buffer) dù đã có buffered_len byte dở -> đè mất dòng dở.
        //         Phải ghi nối tiếp: sock_buffer + buffered_len.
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

            // [SỬA 9] Logic "khi nào được gửi lệnh tiếp" viết lại thành 3 trạng thái rõ ràng (bản gốc dựa vào
            //         so chuỗi lẫn lộn nên LIST lỗi 401 hoặc lệnh có phản hồi bắt đầu bằng 200 đều bị hiểu sai).
            printf("%s\n", line_start);
            if (!got_greeting) {
                // dòng chào: không phải 200 (ví dụ 503 SERVER_BUSY) -> in rồi thoát mã 0, không đọc bàn phím
                got_greeting = true;
                if (strncmp(line_start, "200", 3) != 0) client_quit = true;
                else can_send = true;
            }
            else if (in_list) {
                // các dòng dữ liệu LIST: chỉ dòng ĐÚNG BẰNG "END" mới kết thúc ("ENDING|x|1|1" thì không)
                if (strcmp(line_start, "END") == 0) {
                    in_list = false;
                    can_send = true;
                }
            }
            else {
                // dòng phản hồi đầu tiên của lệnh vừa gửi
                if (is_list && strncmp(line_start, "200", 3) == 0) in_list = true;   // LIST thành công: còn nhiều dòng
                else can_send = true;                                                  // mọi lệnh khác: đúng 1 dòng
                if (is_quit) client_quit = true;                                       // QUIT: thoát sau phản hồi
            }

            line_start = line_end + 1;
            if (client_quit) break;
        }
        fflush(stdout);   // [SỬA 10] stdout có thể là ống: xả ngay để phản hồi hiện ra trước khi gõ lệnh tiếp

        if (client_quit) break;

        buffered_len -= (line_start - sock_buffer);
        memmove(sock_buffer, line_start, buffered_len);

        if (buffered_len >= MAX_BUFFER - 1) {
            skipping = true;            // [SỬA 11] bản gốc chỉ xóa bộ đệm: phần đuôi dòng dài bị in như dòng mới
            buffered_len = 0;
        }
    }
    close(client_socket);
    return 0;
}
