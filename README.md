# SysProg Project 2

Linux/POSIX mini-shell and file system analysis project in C. This revision contains
the Student 1 module (mini-shell and redirection), the Student 2 module (directory
traversal and inode analysis), and the shared entry point. Link operations and the
copy benchmark belong to Student 3.

## Build and run

On Ubuntu use GCC, GNU Make, Bash, coreutils and Python 3 (only for E1 reporting).
Run these commands at the repository root.

```sh
make clean
make
make test
make experiment
./minishell
```

Try these inside minishell in a fresh working directory at the project root,
using unused filenames. The probe is built by make test or make experiment.

```sh
echo "hello world" > demo.txt
echo again >> demo.txt
cat < demo.txt
./tests/probe 2> errors.txt
./tests/probe > a.txt 2>&1
cat a.txt
./tests/probe 2>&1 > b.txt
cat b.txt
./tests/probe 3 3> fd.txt
cat fd.txt
myls -F
mydu .
mydu -n .
exit
```

The shell groups single- and double-quoted text, keeps empty quoted arguments,
and processes <, >, >>, 2>, 2>&1 and N> from left to right. An unquoted number
immediately before > selects a descriptor. Use a space in `echo 42 > file` to print 42.
Use Ctrl+D or exit to leave. Pipes, background jobs, escaping, globbing, expansion,
multiline quoting and built-ins such as cd are outside this implementation.
Do not use the same file as input and output.

## Tests and evidence

`make test` runs cases 1–7 of the assignment plus parser, redirection, directory
classification, inode tracking and error-recovery checks in a temporary directory.
A failure names the case and returns a nonzero status.
`make experiment` runs both `experiment-e1` (`results/E1-*` with `Student1_Report.html`)
and `experiment-s2` (`results/E2_E3-*` with `e2.csv`, `e3.csv`, `environment.txt` and
`Student2_Report.html`). Open the HTML reports and print to PDF (A4, no browser headers).
Keep all CSVs, `environment.txt` files and raw E1 run folders. A missing E1 file is
recorded as -1 bytes. The generated sections are intended for the team's combined report.
Renumber tables and figures during integration. `make clean` preserves experiment evidence.

## Student 2 notes (`myls` and `mydu`)

- `myls [-F] [directory]` lists non-hidden entries sorted lexicographically with `strcmp()`
  and uses `lstat()` so symbolic links are labeled `@` without following targets (`/` for
  directories, `*` for executable regular files).
- `mydu [-n] [directory]` computes total logical size (`st_size`) of regular files in bytes
  and KiB/MiB. It skips `.` and `..`, does not follow symbolic links, tracks visited
  `(st_dev, st_ino)` pairs for both regular files and directories, and closes each `DIR*`
  stream before descending into subdirectories. Pass `-n` to disable hard-link tracking
  for Experiment E3.

## Integration

Keep one main function. Add module sources in src and headers in include.
Dispatch team commands inside execute() after apply_redirects() and before execvp().
Flush buffered output before using _exit() for an internal command. Any persistent
parent state such as umask needs a parent-side implementation. Extend tests/test_suite.sh
with cases 6–10 and combine all sections in doc/Project_Report.pdf before submission.
