# SysProg Project 2 — Custom Mini-Shell and File System Analysis Tool

Modular C11/POSIX application developed on Linux for Sakarya University Software Engineering Department (2026–2027 System Programming Term Project 2). It integrates an interactive mini-shell with ordered file-descriptor redirection, directory/inode analysis tools, file/link management utilities, and a four-method I/O buffering benchmark.

## Team Modules
- **Student 1 — Mini-Shell & Redirection (`src/shell.c`, `src/redirection.c`):** Interactive command loop, whitespace/quote-aware argument parsing, `fork()`/`execvp()`/`waitpid()` execution, and left-to-right `dup2()` redirection (`>`, `>>`, `<`, `2>`, `2>&1`, `N>`). Investigates **RQ1** and **H4** (Experiment E1).
- **Student 2 — Directory Traversal & Inode Analysis (`src/dir_manager.c`):** `myls -F` (`lstat()`, type suffixes `/`, `@`, `*`, lexicographical sort) and `mydu [-n]` (recursive logical `st_size` sum, `.`/`..` skipping, no symlink following, `(st_dev, st_ino)` tracking for hard links and directory cycles, bounded `DIR*` streams). Investigates **RQ2**, **RQ3**, and **H3** (Experiments E2 & E3).
- **Student 3 — File/Link Operations & I/O Benchmark (`src/file_ops.c`):** `mylink`, `mysymlink`, `myreadlink`, `mychmod`, `myumask`, `myunlink`, open-fd `unlink()` verification (`tests/unlink_open_test.c`), and `mycat_bench` comparing byte-level syscalls, buffered syscalls, char-level `stdio`, and buffered `stdio`. Investigates **RQ4**, **H1**, and **H2** (Experiment E4).

## Build and Run

Requirements on Ubuntu/Linux: `gcc`, `make`, `bash`, `coreutils`, `time` (`/usr/bin/time`), and `python3` (for experiment reports/plots).

```sh
make clean
make
./minishell
```

The build uses `-std=c11 -Wall -Wextra -Wpedantic -O2` and produces the `minishell` executable with zero compiler warnings. `make clean` removes object files, `minishell`, and test binaries while preserving experiment outputs.

## Supported Commands & Redirection Examples

```sh
# External commands & ordered redirections
echo "hello world" > demo.txt
echo again >> demo.txt
cat < demo.txt
./tests/probe 2> errors.txt
./tests/probe > a.txt 2>&1
./tests/probe 2>&1 > b.txt
./tests/probe 3 3> fd3.txt

# Directory & inode analysis
myls -F [directory]
mydu [directory]
mydu -n [directory]

# File & link operations
mylink source target
mysymlink target link_name
myreadlink link_name
mychmod 600 file
myumask 027
myunlink file

# I/O buffering benchmark
mycat_bench source target                          # runs all methods to separate targets
mycat_bench source target sys_byte                 # 1-byte read/write
mycat_bench source target sys_buf 8192             # buffered read/write
mycat_bench source target stdio_char               # fgetc/fputc
mycat_bench source target stdio_buf 8192           # fread/fwrite

# Exit the shell
exit
```

## Automated Tests and Experiments

```sh
make test           # Runs all 10 mandatory scenarios (28 checks) in a temporary directory
make experiment-e1  # Experiment E1: redirection order (results/E1-*)
make experiment-s2  # Experiments E2 & E3: traversal scaling and hard-link inode tracking (results/E2_E3-*)
make experiment-e4  # Experiment E4: 20 MiB 4-method I/O benchmark (3 repetitions)
make experiment     # Runs E1, E2/E3, and E4
```

## Known Limitations
- Pipes (`|`), background execution (`&`), job control, environment variable expansion, globbing, backslash escaping, multiline quotes, and `cd` are outside the mandatory project scope.
- `myumask` executes in a child process to demonstrate the mask effect on newly created files without altering the parent shell's persistent process state.
- Source and target files must be kept distinct in copy and redirection operations (e.g., never run `cat out.txt >> out.txt`).
- Timing in E4 uses `/usr/bin/time -p` (0.01 s resolution), so sub-10 ms buffered copies can round to `0.00`–`0.01` s.

## Project Structure
```text
SysProg_Project2/
├── Makefile
├── README.md
├── doc/
│   ├── Project_Report.pdf
│   └── e4_benchmark.png
├── include/
│   ├── shell.h
│   ├── redirection.h
│   ├── dir_manager.h
│   └── file_ops.h
├── src/
│   ├── main.c
│   ├── shell.c
│   ├── redirection.c
│   ├── dir_manager.c
│   └── file_ops.c
└── tests/
    ├── test_suite.sh
    ├── probe.c
    ├── unlink_open_test.c
    ├── e1.sh
    ├── e2_e3.sh
    ├── e4.sh
    ├── report.py
    ├── report_s2.py
    └── plot_e4.py
```
