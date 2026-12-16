# SysProg Project 2

Linux/POSIX mini-shell and file system analysis project in C. This revision contains
the Student 1 module and the shared entry point. Directory analysis, link operations
and the copy benchmark belong to the other two modules.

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
exit
```

The shell groups single- and double-quoted text, keeps empty quoted arguments,
and processes <, >, >>, 2>, 2>&1 and N> from left to right. An unquoted number
immediately before > selects a descriptor. Use a space in `echo 42 > file` to print 42.
Use Ctrl+D or exit to leave. Pipes, background jobs, escaping, globbing, expansion,
multiline quoting and built-ins such as cd are outside this implementation.
Do not use the same file as input and output.

## Tests and evidence

`make test` runs cases 1–5 of the assignment plus parser and recovery checks in
a temporary directory. A failure names the case and returns a nonzero status.
`make experiment` creates a unique results/E1-* directory. Open Student1_Report.html
and print to PDF (A4, no browser headers). Keep e1.csv, environment.txt and the
six raw run folders. Each folder preserves the command, out.txt, original_stdout,
original_stderr and expected captures. A missing file is recorded as -1 bytes.
The generated section is intended for the team's combined report. Renumber the
table and figure during integration. make clean preserves experiment evidence.

## Integration

Keep one main function. Add module sources in src and headers in include.
Dispatch team commands inside execute() after apply_redirects() and before execvp().
Flush buffered output before using _exit() for an internal command. Any persistent
parent state such as umask needs a parent-side implementation. Extend tests/test_suite.sh
with cases 6–10 and combine all sections in doc/Project_Report.pdf before submission.
