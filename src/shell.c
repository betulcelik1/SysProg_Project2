#include "shell.h"
#include "dir_manager.h"
#include "file_ops.h"
#include "redirection.h"
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

typedef struct {
    char **argv;
    size_t argc;
    Redirect *ops;
    size_t count;
    char *storage;
} Command;

static int fail(const char *reason)
{
    fprintf(stderr, "syntax: %s\n", reason);
    return -1;
}

static int space(char c)
{
    return isspace((unsigned char)c);
}

static int special(char c)
{
    return c && strchr("<>|&;", c) != NULL;
}

/* Each word is stored once. Quoted fragments may be adjacent to plain text. */
static int word(const char **cursor, char **out)
{
    const char *p = *cursor;
    if (!*p || space(*p) || special(*p))
        return fail("expected a word or filename");
    while (*p && !space(*p) && !special(*p)) {
        if (*p == '"' || *p == '\'') {
            char quote = *p++;
            while (*p && *p != quote)
                *(*out)++ = *p++;
            if (!*p)
                return fail("unclosed quote");
            p++;
        } else {
            *(*out)++ = *p++;
        }
    }
    *(*out)++ = '\0';
    *cursor = p;
    return 0;
}

static int parse(const char *p, Command *cmd)
{
    size_t n = strlen(p) + 1;
    cmd->argv = calloc(n + 1, sizeof *cmd->argv);
    cmd->ops = calloc(n, sizeof *cmd->ops);
    cmd->storage = calloc(n, 2);
    if (!cmd->argv || !cmd->ops || !cmd->storage) {
        perror("calloc");
        return -1;
    }
    char *out = cmd->storage;
    while (*p) {
        while (space(*p)) p++;
        if (!*p) break;
        if (strchr("|&;", *p))
            return fail("unsupported control operator");
        const char *q = p;
        while (isdigit((unsigned char)*q)) q++;
        if (*p != '<' && *q != '>') {
            cmd->argv[cmd->argc++] = out;
            if (word(&p, &out) < 0) return -1;
            continue;
        }
        Redirect *r = &cmd->ops[cmd->count++];
        r->target = (*p == '<') ? 0 : 1;
        if (q != p) {
            errno = 0;
            long value = strtol(p, NULL, 10);
            if (errno || value > INT_MAX)
                return fail("descriptor out of range");
            r->target = (int)value;
            p = q;
        }
        if (*p == '<') {
            r->mode = INPUT;
            p++;
        } else if (p[1] == '&') {
            if (r->target != 2 || p[2] != '1' ||
                (p[3] && !space(p[3]) && !special(p[3])))
                return fail("only 2>&1 is supported");
            r->mode = MERGE;
            p += 3;
            continue;
        } else {
            p++;
            r->mode = OUTPUT;
            if (*p == '>') {
                r->mode = APPEND;
                p++;
            }
        }
        while (space(*p)) p++;
        r->path = out;
        if (word(&p, &out) < 0) return -1;
    }
    if (!cmd->argc && cmd->count)
        return fail("missing command");
    return 0;
}

static int execute(Command *cmd)
{
    pid_t pid = fork();
    if (pid < 0) {
        perror("fork");
        return 1;
    }
    if (pid == 0) {
        if (apply_redirects(cmd->ops, cmd->count) < 0)
            _exit(1);
        /* Team modules can dispatch here before external command lookup. */
        if (!strcmp(cmd->argv[0], "myls")) {
            int rc = cmd_myls((int)cmd->argc, cmd->argv);
            fflush(stdout);
            fflush(stderr);
            _exit(rc);
        }
        if (!strcmp(cmd->argv[0], "mydu")) {
            int rc = cmd_mydu((int)cmd->argc, cmd->argv);
            fflush(stdout);
            fflush(stderr);
            _exit(rc);
        }
        if (!strcmp(cmd->argv[0], "mylink")) {
            int rc = cmd_mylink((int)cmd->argc, cmd->argv);
            fflush(stdout); fflush(stderr); _exit(rc);
        }
        if (!strcmp(cmd->argv[0], "mysymlink")) {
            int rc = cmd_mysymlink((int)cmd->argc, cmd->argv);
            fflush(stdout); fflush(stderr); _exit(rc);
        }
        if (!strcmp(cmd->argv[0], "myreadlink")) {
            int rc = cmd_myreadlink((int)cmd->argc, cmd->argv);
            fflush(stdout); fflush(stderr); _exit(rc);
        }
        if (!strcmp(cmd->argv[0], "mychmod")) {
            int rc = cmd_mychmod((int)cmd->argc, cmd->argv);
            fflush(stdout); fflush(stderr); _exit(rc);
        }
        if (!strcmp(cmd->argv[0], "myumask")) {
            int rc = cmd_myumask((int)cmd->argc, cmd->argv);
            fflush(stdout); fflush(stderr); _exit(rc);
        }
        if (!strcmp(cmd->argv[0], "myunlink")) {
            int rc = cmd_myunlink((int)cmd->argc, cmd->argv);
            fflush(stdout); fflush(stderr); _exit(rc);
        }
        if (!strcmp(cmd->argv[0], "mycat_bench")) {
            int rc = cmd_mycat_bench((int)cmd->argc, cmd->argv);
            fflush(stdout); fflush(stderr); _exit(rc);
        }
        if (!strcmp(cmd->argv[0], "exit"))
            _exit(0);
        execvp(cmd->argv[0], cmd->argv);
        int code = errno == ENOENT ? 127 : 126;
        perror(cmd->argv[0]);
        _exit(code);
    }
    int status;
    while (waitpid(pid, &status, 0) < 0) {
        if (errno == EINTR) continue;
        perror("waitpid");
        return 1;
    }
    return WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status);
}

int run_shell(void)
{
    char *line = NULL;
    size_t capacity = 0;
    int status = 0;
    int interactive = isatty(STDIN_FILENO);
    /* Avoid buffering input that a child might need to read. */
    setvbuf(stdin, NULL, _IONBF, 0);
    for (;;) {
        if (interactive) {
            fputs("minishell> ", stdout);
            fflush(stdout);
        }
        if (getline(&line, &capacity, stdin) < 0) {
            if (!feof(stdin)) {
                perror("getline");
                status = 1;
            }
            break;
        }
        Command cmd = {0};
        int done = 0;
        if (parse(line, &cmd) < 0) {
            status = 2;
        } else if (cmd.argc) {
            done = !strcmp(cmd.argv[0], "exit") && cmd.argc == 1;
            if (!strcmp(cmd.argv[0], "exit") && !done) {
                fail("exit takes no arguments");
                status = 2;
            } else if (!done || cmd.count) {
                status = execute(&cmd);
            }
            if (cmd.count && status != 0) done = 0;
        }
        free(cmd.storage);
        free(cmd.argv);
        free(cmd.ops);
        if (done) break;
    }
    free(line);
    return status;
}
