#!/usr/bin/env bash
set -eu
export LC_ALL=C
root=$(cd "$(dirname "$0")/.." && pwd)
mkdir -p "$root/results"
dir=$(mktemp -d "$root/results/E2_E3-XXXXXXXX")
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
echo "Evidence: $dir"
cd "$dir"
{
    date -u
    uname -srm
    grep '^PRETTY_NAME=' /etc/os-release || true
    stat -f -c '%T' .
    grep -m1 'model name' /proc/cpuinfo || true
    gcc --version | head -1
    sha256sum "$root/minishell"
} >environment.txt

python3 - "$root/minishell" "$work" "$dir" <<'PYEOF'
import csv
import os
import subprocess
import sys
import time
from pathlib import Path

minishell = sys.argv[1]
work = Path(sys.argv[2])
out_dir = Path(sys.argv[3])


def run_mydu(args_str: str):
    cmd_input = f"mydu {args_str}\nexit\n"
    t0 = time.perf_counter()
    proc = subprocess.run(
        [minishell],
        input=cmd_input,
        text=True,
        capture_output=True,
        timeout=30,
        check=False,
    )
    elapsed_ms = (time.perf_counter() - t0) * 1000.0
    parsed_bytes = -1
    first_line = proc.stdout.strip().splitlines()[0] if proc.stdout.strip() else ""
    parts = first_line.split()
    if parts and parts[0].isdigit():
        parsed_bytes = int(parts[0])
    err_lines = len([ln for ln in proc.stderr.splitlines() if ln.strip()])
    return proc.returncode, elapsed_ms, parsed_bytes, err_lines


# ---------------- E2: Directory Traversal (RQ2) ----------------
e2_cases = [
    ("S1_shallow_100", 2, 100),
    ("S2_shallow_1000", 2, 1000),
    ("S3_shallow_3000", 2, 3000),
    ("D1_deep_10", 10, 500),
    ("D2_deep_50", 50, 500),
    ("D3_deep_200", 200, 500),
]

e2_file_size = 512
payload_512 = b"A" * e2_file_size
e2_rows = []

for name, depth, nfiles in e2_cases:
    base = work / "e2" / name
    dirs = [base]
    cur = base
    cur.mkdir(parents=True, exist_ok=True)
    for d in range(1, depth):
        cur = cur / f"d{d}"
        cur.mkdir(exist_ok=True)
        dirs.append(cur)
    for i in range(nfiles):
        target_dir = dirs[i % len(dirs)]
        (target_dir / f"f{i:05d}.bin").write_bytes(payload_512)

    expected_bytes = nfiles * e2_file_size
    for run_idx in range(1, 4):
        rc, elapsed_ms, got_bytes, err_count = run_mydu(str(base))
        check = "PASS" if (rc == 0 and got_bytes == expected_bytes and err_count == 0) else "FAIL"
        e2_rows.append(
            {
                "scenario": name,
                "depth": depth,
                "files": nfiles,
                "dirs": len(dirs),
                "run": run_idx,
                "elapsed_ms": f"{elapsed_ms:.3f}",
                "bytes": got_bytes,
                "errors": err_count,
                "check": check,
            }
        )

with open(out_dir / "e2.csv", "w", newline="", encoding="utf8") as f:
    writer = csv.DictWriter(
        f,
        fieldnames=["scenario", "depth", "files", "dirs", "run", "elapsed_ms", "bytes", "errors", "check"],
    )
    writer.writeheader()
    writer.writerows(e2_rows)

# ---------------- E3: Hard-Link Inode Tracking (RQ3 & H3) ----------------
e3_cases = [
    ("HL_0", 20, 0),
    ("HL_10", 20, 10),
    ("HL_50", 20, 50),
    ("HL_100", 20, 100),
]

e3_file_size = 4096
payload_4k = b"B" * e3_file_size
e3_rows = []

for name, unique_files, hard_links in e3_cases:
    base = work / "e3" / name
    sub = base / "links"
    sub.mkdir(parents=True, exist_ok=True)
    orig_paths = []
    for i in range(unique_files):
        p = base / f"orig_{i:03d}.bin"
        p.write_bytes(payload_4k)
        orig_paths.append(p)
    for j in range(hard_links):
        src = orig_paths[j % unique_files]
        os.link(src, sub / f"hl_{j:03d}.bin")

    expected_tracked = unique_files * e3_file_size
    expected_untracked = (unique_files + hard_links) * e3_file_size

    # Verify across 3 repetitions for determinism
    tracked_ok = True
    untracked_ok = True
    tracked_val = -1
    untracked_val = -1
    for _ in range(3):
        rc1, _, b1, e1 = run_mydu(str(base))
        rc2, _, b2, e2 = run_mydu(f"-n {base}")
        tracked_val = b1
        untracked_val = b2
        if rc1 != 0 or e1 != 0 or b1 != expected_tracked:
            tracked_ok = False
        if rc2 != 0 or e2 != 0 or b2 != expected_untracked:
            untracked_ok = False

    inflation_bytes = untracked_val - tracked_val
    inflation_pct = (inflation_bytes / expected_tracked * 100.0) if expected_tracked else 0.0
    check = "PASS" if (tracked_ok and untracked_ok) else "FAIL"
    e3_rows.append(
        {
            "scenario": name,
            "unique_files": unique_files,
            "hard_links": hard_links,
            "expected_bytes": expected_tracked,
            "tracked_bytes": tracked_val,
            "untracked_bytes": untracked_val,
            "inflation_bytes": inflation_bytes,
            "inflation_pct": f"{inflation_pct:.2f}",
            "check": check,
        }
    )

with open(out_dir / "e3.csv", "w", newline="", encoding="utf8") as f:
    writer = csv.DictWriter(
        f,
        fieldnames=[
            "scenario",
            "unique_files",
            "hard_links",
            "expected_bytes",
            "tracked_bytes",
            "untracked_bytes",
            "inflation_bytes",
            "inflation_pct",
            "check",
        ],
    )
    writer.writeheader()
    writer.writerows(e3_rows)
PYEOF

echo "=== E2 (Directory Traversal) ==="
cat e2.csv
echo "=== E3 (Inode Effect) ==="
cat e3.csv
python3 "$root/tests/report_s2.py"
