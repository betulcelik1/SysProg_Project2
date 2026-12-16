#!/usr/bin/env bash
set -eu
export LC_ALL=C
root=$(cd "$(dirname "$0")/.." && pwd)
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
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
echo "$n checks passed"
