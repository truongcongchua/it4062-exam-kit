#!/bin/bash
# Mở N kết nối cùng lúc, giữ chúng, in dòng đầu tiên mỗi kết nối nhận được.
# Kiểm tra giới hạn 32 client: kết nối thứ 33 phải nhận mã lỗi (503/500) rồi bị đóng.
#
#   bash tools/flood.sh 9000          # 33 kết nối tới 127.0.0.1:9000
#   bash tools/flood.sh 9000 40 10.0.0.5
#
# Đề KHÔNG có lời chào: kết nối hợp lệ sẽ in "(không có dữ liệu)" sau 1 giây — bình thường.
# Không cần nc: dùng /dev/tcp có sẵn trong bash.
PORT=${1:?usage: flood.sh <port> [n=33] [host=127.0.0.1]}
N=${2:-33}
HOST=${3:-127.0.0.1}

for i in $(seq 1 "$N"); do
    exec {fd}<>"/dev/tcp/$HOST/$PORT" || { echo "#$i: connect FAILED"; continue; }
    FDS+=("$fd")
    if read -r -t 1 line <&"$fd"; then
        echo "#$i: $line"
    else
        echo "#$i: (không có dữ liệu trong 1s)"
    fi
done
echo "--- đang giữ ${#FDS[@]} kết nối, Enter để đóng hết ---"
read -r
for fd in "${FDS[@]}"; do exec {fd}>&-; done
