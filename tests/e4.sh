#!/usr/bin/env bash
set -eu
export LC_ALL=C

root=$(cd "$(dirname "$0")/.." && pwd)
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT

src="$tmp/src_20mib.bin"
dd if=/dev/urandom of="$src" bs=1048576 count=20 2>/dev/null

echo "method,bufsize,run,real_s,user_s,sys_s,verified"
run_case() {
    local method=$1
    local bsize=$2
    local dst="$tmp/out_${method}_${bsize}.bin"
    for r in 1 2 3; do
        rm -f "$dst"
        if [ "$bsize" = "1" ]; then
            cmd="mycat_bench $src $dst $method"
        else
            cmd="mycat_bench $src $dst $method $bsize"
        fi
        t_out=$(/usr/bin/time -p bash -c "printf '%s\n' '$cmd' | '$root/minishell'" 2>&1 >/dev/null)
        real=$(echo "$t_out" | awk '/^real/{print $2}')
        user=$(echo "$t_out" | awk '/^user/{print $2}')
        sys=$(echo "$t_out"  | awk '/^sys/{print $2}')
        if cmp -s "$src" "$dst"; then ok="OK"; else ok="FAIL"; fi
        echo "$method,$bsize,$r,$real,$user,$sys,$ok"
    done
}

run_case sys_byte 1
for b in 128 1024 8192 65536; do
    run_case sys_buf "$b"
done
run_case stdio_char 1
for b in 128 1024 8192 65536; do
    run_case stdio_buf "$b"
done