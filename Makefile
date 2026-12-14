# Dùng trong thư mục bài làm có server.c và client.c
#   make          biên dịch
#   make debug    thêm -g + AddressSanitizer/UBSan (tìm tràn mảng, con trỏ hỏng)
#   make clean
CC      = gcc
CFLAGS  = -Wall -Wextra -O0
LDLIBS  = -pthread

all: server client

server: server.c
	$(CC) $(CFLAGS) -o $@ $< $(LDLIBS)

client: client.c
	$(CC) $(CFLAGS) -o $@ $< $(LDLIBS)

debug: CFLAGS += -g -fsanitize=address,undefined
debug: clean all

clean:
	rm -f server client

.PHONY: all debug clean
