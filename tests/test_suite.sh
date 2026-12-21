#!/usr/bin/env bash
set -eu
export LC_ALL=C
root=$(cd "$(dirname "$0")/.." && pwd)
tmp=$(mktemp -d)
trap 'chmod -R u+rwx -- "$tmp" 2>/dev/null || true; rm -rf -- "$tmp"' EXIT
cd "$tmp"
cp "$root/tests/probe" .
n=0
start() {
    n=$((n+1))
    label=$1
    trap 'echo "FAIL $n - $label" >&2' ERR
}
pass() { echo "PASS $n - $label"; }
run() {
    printf '%s\n' "$@" | timeout 6 "$root/minishell" >stdout 2>stderr
}
same() { printf '%s' "$2" | cmp - "$1"; }
start "external commands run in order and wait for the child"
run "sh -c 'sleep 0.1; echo first'" "echo second"
same stdout $'first\nsecond\n'
test ! -s stderr
pass
start "truncate, append and restore stdout"
echo old > out
run 'echo test > out' 'echo more >> out' 'echo terminal'
same out $'test\nmore\n'
same stdout $'terminal\n'
pass
start "read from a separate file"
printf 'abc\nxyz\n' > input
run 'cat <input >copy'
cmp input copy
pass
start "separate standard error"
run './probe 2>errors'
same stdout $'OUT\n'
same errors $'ERR\n'
test ! -s stderr
pass
start "redirect then merge"
run './probe >a 2>&1'
same a $'OUT\nERR\n'
test ! -s stdout
test ! -s stderr
pass
start "merge then redirect"
run './probe 2>&1 >b'
same b $'OUT\n'
same stdout $'ERR\n'
test ! -s stderr
pass
for fd in 3 9; do
    start "write on fd $fd"
    run "./probe $fd $fd>fd$fd"
    same "fd$fd" $'FD\n'
    pass
done
start "empty line, quoted arguments, quoted operator and path"
run '  ' "printf '[%s]' 'a b' \"c d\" '>' '' > \"two words\""
same 'two words' '[a b][c d][>][]'
test ! -s stderr
pass
start "apply all redirects in sequence"
run 'echo 3>one >two' 'echo done >three >four'
test -f one
test ! -s three
same four $'done\n'
same two $'\n'
pass
touch denied
for bad in 'echo >' 'echo "unfinished' 'cat < missing' './denied' 'unknown_cmd_88991' 'echo bad > .' 'echo x 2>&11' 'echo | cat' 'echo 999999999999999999999>bad'; do
    start "report error and recover from $bad"
    run "$bad" 'echo recovered'
    same stdout $'recovered\n'
    test -s stderr
    pass
done
start "exit stops the loop"
run 'echo before' 'exit' 'echo after'
same stdout $'before\n'
pass
start "myls -F classifies regular, dir, symlink, executable and sorts output"
mkdir -p ls_dir/beta_dir
printf 'hello\n' > ls_dir/alpha.txt
printf '#!/bin/sh\nexit 0\n' > ls_dir/exec_bin
chmod +x ls_dir/exec_bin
ln -s alpha.txt ls_dir/link_to_alpha
printf 'secret\n' > ls_dir/.hidden
run 'myls -F ls_dir'
same stdout $'alpha.txt\nbeta_dir/\nexec_bin*\nlink_to_alpha@\n'
test ! -s stderr
pass
start "myls -F works with output redirection and recovers on missing directory"
run 'myls -F ls_dir > ls_out.txt' 'myls -F missing_dir_88991' 'echo recovered'
same ls_out.txt $'alpha.txt\nbeta_dir/\nexec_bin*\nlink_to_alpha@\n'
same stdout $'recovered\n'
test -s stderr
pass
start "mydu avoids double counting hard links and ignores symlink cycles"
mkdir -p du_tree/sub
printf '%01024d' 0 > du_tree/file1.bin
printf '%02048d' 0 > du_tree/sub/file2.bin
ln du_tree/file1.bin du_tree/sub/file1_hardlink.bin
ln -s .. du_tree/sub/loop_link
ln -s ../file1.bin du_tree/sub/file_symlink
run 'mydu du_tree'
same stdout $'3072 bytes (3.00 KiB)\tdu_tree\n'
test ! -s stderr
pass
start "mydu -n disables hard-link tracking for E3 comparison"
run 'mydu -n du_tree'
same stdout $'4096 bytes (4.00 KiB)\tdu_tree\n'
test ! -s stderr
pass
if [ "$(id -u)" -ne 0 ]; then
    start "mydu reports unreadable subdirectory and continues traversal"
    mkdir -p du_err/secret
    printf '%01024d' 0 > du_err/ok.bin
    printf '%01024d' 0 > du_err/secret/hidden.bin
    chmod 000 du_err/secret
    run 'mydu du_err' 'echo recovered'
    chmod 700 du_err/secret
    same stdout $'1024 bytes (1.00 KiB)\tdu_err\nrecovered\n'
    test -s stderr
    pass
fi
start "mylink, mysymlink, myreadlink, mychmod, myumask and myunlink"
printf 'hello link\n' > orig.txt
run 'mylink orig.txt hard.txt' 'mysymlink orig.txt sym.txt' 'myreadlink sym.txt' 'mychmod 600 orig.txt' 'myumask 027' 'myunlink hard.txt'
test ! -e hard.txt
grep -q '^orig.txt$' stdout
grep -q 'created_mode=0640' stdout
test "$(stat -c '%a' orig.txt)" = "600"
test ! -s stderr
pass

start "mycat_bench produces identical copies across all methods"
dd if=/dev/zero of=bench_src.bin bs=1024 count=64 2>/dev/null
run 'mycat_bench bench_src.bin bench_dst_sys.bin sys_buf 8192' 'mycat_bench bench_src.bin bench_dst_stdio.bin stdio_buf 8192' 'mycat_bench bench_src.bin bench_dst_byte.bin sys_byte' 'mycat_bench bench_src.bin bench_dst_char.bin stdio_char'
cmp bench_src.bin bench_dst_sys.bin
cmp bench_src.bin bench_dst_stdio.bin
cmp bench_src.bin bench_dst_byte.bin
cmp bench_src.bin bench_dst_char.bin
test ! -s stderr
pass
start "open file descriptor remains readable after unlink"
"$root/tests/unlink_open_test" > unlink_out 2> stderr
grep -q 'still readable after unlink' unlink_out
test ! -e unlink_demo.tmp
test ! -s stderr
pass

echo "$n checks passed"
