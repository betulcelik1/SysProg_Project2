#!/usr/bin/env bash
set -eu
export LC_ALL=C
root=$(cd "$(dirname "$0")/.." && pwd)
mkdir -p "$root/results"
dir=$(mktemp -d "$root/results/E1-XXXXXXXX")
echo "Evidence: $dir"
cd "$dir"
{
    date -u
    uname -srm
    grep '^PRETTY_NAME=' /etc/os-release || true
    stat -f -c '%T' .
    grep -m1 'model name' /proc/cpuinfo || true
    gcc --version | head -1
    sha256sum "$root/minishell" "$root/tests/probe"
} >environment.txt
echo 'run,scenario,stdout_target,stderr_target,file_bytes,original_stdout_bytes,original_stderr_bytes,status,check' >e1.csv
target() {
    local seen=''
    for file in out.txt original_stdout original_stderr; do
        if grep -qx "$1" "$file"; then seen="$seen+$file"; fi
    done
    if [ -z "$seen" ]; then echo missing; else echo "$seen" | cut -c2-; fi
}
for i in 1 2 3; do
    for caseid in A B; do
        mkdir "$caseid$i"
        (
            cd "$caseid$i"
            cp "$root/tests/probe" .
            if [ "$caseid" = A ]; then
                echo './probe > out.txt 2>&1' >command.txt
                printf 'OUT\nERR\n' >expected
                : >screen
            else
                echo './probe 2>&1 > out.txt' >command.txt
                printf 'OUT\n' >expected
                printf 'ERR\n' >screen
            fi
            rc=0
            timeout 6 "$root/minishell" <command.txt >original_stdout 2>original_stderr || rc=$?
            check=FAIL
            if [ "$rc" = 0 ] && cmp -s expected out.txt && cmp -s screen original_stdout && [ ! -s original_stderr ]; then
                check=PASS
            fi
            bytes=-1
            if [ -f out.txt ]; then bytes=$(wc -c <out.txt); fi
            echo "$i,$caseid,$(target OUT),$(target ERR),$bytes,$(wc -c <original_stdout),$(wc -c <original_stderr),$rc,$check" >>../e1.csv
            rm -f probe
        )
    done
done
cat e1.csv
python3 "$root/tests/report.py"
