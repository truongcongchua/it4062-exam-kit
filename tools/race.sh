#!/bin/bash
# N client chạy SONG SONG: mỗi client gửi các lệnh chuẩn bị, chờ cho tất cả sẵn sàng,
# rồi cùng lúc bắn lệnh tranh chấp. In phản hồi của lệnh tranh chấp mỗi client.
#
#   bash tools/race.sh 9000 32 "LOGIN user01" "ORDER P03 1"
#       -> kho P03 có 5: đúng là 5 dòng "200 OK ..." và 27 dòng "409 ..."
#   bash tools/race.sh 9000 20 "LOGIN user01 123456" "BOOK 7"
#       -> đúng 1 dòng 200
#
# Tham số 3 (lệnh chuẩn bị) có thể gồm nhiều lệnh, cách nhau bằng ';'.
# Đề có lời chào: đặt GREET=1 (mặc định). Đề không có: GREET=0 bash tools/race.sh ...
PORT=${1:?usage: race.sh <port> <n> "<setup;cmds>" "<race cmd>"}
N=${2:?n}
SETUP=${3:-}
RACE=${4:?race cmd}
HOST=${HOST:-127.0.0.1}
GREET=${GREET:-1}
GO=$(mktemp -u)

one() {
    local i=$1 fd line
    exec {fd}<>"/dev/tcp/$HOST/$PORT" || { echo "#$i connect FAILED"; return; }
    [ "$GREET" = 1 ] && read -r -t 2 line <&"$fd"
    IFS=';' read -ra cmds <<< "$SETUP"
    for c in "${cmds[@]}"; do
        [ -z "$c" ] && continue
        printf '%s\n' "$c" >&"$fd"
        read -r -t 2 line <&"$fd"
    done
    while [ ! -e "$GO" ]; do :; done           # chờ hiệu lệnh
    printf '%s\n' "$RACE" >&"$fd"
    read -r -t 3 line <&"$fd"
    echo "#$i $line"
    exec {fd}>&-
}

for i in $(seq 1 "$N"); do one "$i" & done
sleep 1
touch "$GO"
wait
rm -f "$GO"
