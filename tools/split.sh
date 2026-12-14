#!/bin/bash
# Kiểm tra server ghép/cắt dòng đúng (điểm "Nâng cao: phân mảnh/gộp yêu cầu TCP").
#   bash tools/split.sh 9000 "LOGIN user01" "LIST"
# Gửi:  1) lệnh thứ nhất bị cắt làm 3 mảnh cách nhau 0.3s
#       2) các lệnh còn lại GỘP trong 1 lần gửi
# rồi in mọi thứ server trả về trong 1 giây.
PORT=${1:?usage: split.sh <port> "<cmd1>" ["<cmd2>" ...]}
shift
HOST=${HOST:-127.0.0.1}
FIRST=$1; shift

exec {fd}<>"/dev/tcp/$HOST/$PORT" || exit 1
L=${#FIRST}
A=$((L / 3)); B=$((2 * L / 3))
printf '%s' "${FIRST:0:A}"       >&"$fd"; sleep 0.3
printf '%s' "${FIRST:A:B-A}"     >&"$fd"; sleep 0.3
printf '%s\n' "${FIRST:B}"       >&"$fd"
ALL=""
for c in "$@"; do ALL+="$c"$'\n'; done
[ -n "$ALL" ] && printf '%s' "$ALL" >&"$fd"
while read -r -t 1 line <&"$fd"; do echo "$line"; done
exec {fd}>&-
