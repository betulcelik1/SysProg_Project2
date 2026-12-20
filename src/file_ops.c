#include "file_ops.h"
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int parse_octal_mode(const char *s, mode_t *out)
{
    if (!s || !*s)
        return -1;
    errno = 0;
    char *end = NULL;
    unsigned long val = strtoul(s, &end, 8);
    if (errno || !end || *end != '\0' || val > 07777UL)
        return -1;
    *out = (mode_t)val;
    return 0;
}

static int write_all(int fd, const char *buf, size_t len)
{
    size_t written = 0;
    while (written < len) {
        ssize_t n = write(fd, buf + written, len - written);
        if (n < 0)
            return -1;
        written += (size_t)n;
    }
    return 0;
}

int cmd_mylink(int argc, char **argv)
{
    if (argc != 3) {
        fprintf(stderr, "usage: mylink source target\n");
        return 2;
    }
    if (link(argv[1], argv[2]) < 0) {
        perror("mylink");
        return 1;
    }
    return 0;
}

int cmd_mysymlink(int argc, char **argv)
{
    if (argc != 3) {
        fprintf(stderr, "usage: mysymlink target link_name\n");
        return 2;
    }
    if (symlink(argv[1], argv[2]) < 0) {
        perror("mysymlink");
        return 1;
    }
    return 0;
}

int cmd_myreadlink(int argc, char **argv)
{
    if (argc != 2) {
        fprintf(stderr, "usage: myreadlink link_name\n");
        return 2;
    }
    size_t cap = 256;
    char *buf = malloc(cap);
    if (!buf) {
        perror("malloc");
        return 1;
    }
    for (;;) {
        ssize_t n = readlink(argv[1], buf, cap - 1);
        if (n < 0) {
            perror("myreadlink");
            free(buf);
            return 1;
        }
        if ((size_t)n < cap - 1) {
            buf[n] = '\0';
            puts(buf);
            free(buf);
            return 0;
        }
        if (cap > SIZE_MAX / 2) {
            fprintf(stderr, "myreadlink: link target too long\n");
            free(buf);
            return 1;
        }
        cap *= 2;
        char *tmp = realloc(buf, cap);
        if (!tmp) {
            perror("realloc");
            free(buf);
            return 1;
        }
        buf = tmp;
    }
}

int cmd_mychmod(int argc, char **argv)
{
    if (argc != 3) {
        fprintf(stderr, "usage: mychmod mode file\n");
        return 2;
    }
    mode_t mode;
    if (parse_octal_mode(argv[1], &mode) < 0) {
        fprintf(stderr, "mychmod: invalid octal mode '%s'\n", argv[1]);
        return 2;
    }
    if (chmod(argv[2], mode) < 0) {
        perror("mychmod");
        return 1;
    }
    return 0;
}

int cmd_myumask(int argc, char **argv)
{
    if (argc != 2) {
        fprintf(stderr, "usage: myumask mask\n");
        return 2;
    }
    mode_t mask;
    if (parse_octal_mode(argv[1], &mask) < 0) {
        fprintf(stderr, "myumask: invalid octal mask '%s'\n", argv[1]);
        return 2;
    }
    mode_t old_mask = umask(mask);
    printf("previous_umask=%04o new_umask=%04o\n",
           (unsigned)old_mask, (unsigned)mask);

    char tmpl[] = "umask_demo_XXXXXX";
    int fd = mkstemp(tmpl);
    if (fd < 0) {
        perror("myumask mkstemp");
        umask(old_mask);
        return 1;
    }
    close(fd);
    if (unlink(tmpl) < 0) {
        perror("myumask unlink");
        umask(old_mask);
        return 1;
    }
    fd = open(tmpl, O_CREAT | O_EXCL | O_WRONLY, 0666);
    if (fd < 0) {
        perror("myumask open");
        umask(old_mask);
        return 1;
    }
    close(fd);
    struct stat st;
    int rc = 0;
    if (stat(tmpl, &st) < 0) {
        perror("myumask stat");
        rc = 1;
    } else {
        printf("created_mode=%04o (requested 0666 & ~%04o)\n",
               (unsigned)(st.st_mode & 0777), (unsigned)mask);
    }
    unlink(tmpl);
    umask(old_mask);
    return rc;
}

int cmd_myunlink(int argc, char **argv)
{
    if (argc != 2) {
        fprintf(stderr, "usage: myunlink file\n");
        return 2;
    }
    if (unlink(argv[1]) < 0) {
        perror("myunlink");
        return 1;
    }
    return 0;
}

static int copy_syscall_byte(const char *src, const char *dst)
{
    int in = open(src, O_RDONLY);
    if (in < 0) {
        perror(src);
        return 1;
    }
    int out = open(dst, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (out < 0) {
        perror(dst);
        close(in);
        return 1;
    }
    char c;
    int rc = 0;
    for (;;) {
        ssize_t n = read(in, &c, 1);
        if (n < 0) {
            perror("read");
            rc = 1;
            break;
        }
        if (n == 0)
            break;
        if (write_all(out, &c, 1) < 0) {
            perror("write");
            rc = 1;
            break;
        }
    }
    if (close(in) < 0) { perror("close input"); rc = 1; }
    if (close(out) < 0) { perror("close output"); rc = 1; }
    return rc;
}

static int copy_syscall_buf(const char *src, const char *dst, size_t bsize)
{
    int in = open(src, O_RDONLY);
    if (in < 0) {
        perror(src);
        return 1;
    }
    int out = open(dst, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (out < 0) {
        perror(dst);
        close(in);
        return 1;
    }
    char *buf = malloc(bsize);
    if (!buf) {
        perror("malloc");
        close(in);
        close(out);
        return 1;
    }
    int rc = 0;
    for (;;) {
        ssize_t n = read(in, buf, bsize);
        if (n < 0) {
            perror("read");
            rc = 1;
            break;
        }
        if (n == 0)
            break;
        if (write_all(out, buf, (size_t)n) < 0) {
            perror("write");
            rc = 1;
            break;
        }
    }
    free(buf);
    if (close(in) < 0) { perror("close input"); rc = 1; }
    if (close(out) < 0) { perror("close output"); rc = 1; }
    return rc;
}

static int copy_stdio_char(const char *src, const char *dst)
{
    FILE *in = fopen(src, "rb");
    if (!in) {
        perror(src);
        return 1;
    }
    FILE *out = fopen(dst, "wb");
    if (!out) {
        perror(dst);
        fclose(in);
        return 1;
    }
    int rc = 0;
    int c;
    while ((c = fgetc(in)) != EOF) {
        if (fputc(c, out) == EOF) {
            perror("fputc");
            rc = 1;
            break;
        }
    }
    if (ferror(in)) {
        fprintf(stderr, "fgetc: read error on %s\n", src);
        rc = 1;
    }
    if (ferror(out)) {
        fprintf(stderr, "fputc: write error on %s\n", dst);
        rc = 1;
    }
    if (fclose(in) != 0) { perror("fclose input"); rc = 1; }
    if (fclose(out) != 0) { perror("fclose output"); rc = 1; }
    return rc;
}

static int copy_stdio_buf(const char *src, const char *dst, size_t bsize)
{
    FILE *in = fopen(src, "rb");
    if (!in) {
        perror(src);
        return 1;
    }
    FILE *out = fopen(dst, "wb");
    if (!out) {
        perror(dst);
        fclose(in);
        return 1;
    }
    char *buf = malloc(bsize);
    if (!buf) {
        perror("malloc");
        fclose(in);
        fclose(out);
        return 1;
    }
    int rc = 0;
    size_t n;
    while ((n = fread(buf, 1, bsize, in)) > 0) {
        if (fwrite(buf, 1, n, out) != n) {
            perror("fwrite");
            rc = 1;
            break;
        }
    }
    if (ferror(in)) {
        fprintf(stderr, "fread: read error on %s\n", src);
        rc = 1;
    }
    if (ferror(out)) {
        fprintf(stderr, "fwrite: write error on %s\n", dst);
        rc = 1;
    }
    free(buf);
    if (fclose(in) != 0) { perror("fclose input"); rc = 1; }
    if (fclose(out) != 0) { perror("fclose output"); rc = 1; }
    return rc;
}

static int parse_bufsize(const char *s, size_t *out)
{
    errno = 0;
    char *end = NULL;
    unsigned long val = strtoul(s, &end, 10);
    if (errno || !end || *end != '\0' || val == 0)
        return -1;
    *out = (size_t)val;
    return 0;
}

int cmd_mycat_bench(int argc, char **argv)
{
    if (argc < 3 || argc > 5) {
        fprintf(stderr, "usage: mycat_bench source target [method [bufsize]]\n");
        return 2;
    }
    const char *src = argv[1];
    const char *dst = argv[2];

    if (argc == 3) {
        char path[PATH_MAX];
        int rc = 0;
        const size_t sizes[] = {128, 1024, 8192, 65536};

        snprintf(path, sizeof path, "%s.sys_byte", dst);
        rc |= copy_syscall_byte(src, path);

        snprintf(path, sizeof path, "%s.stdio_char", dst);
        rc |= copy_stdio_char(src, path);

        for (size_t i = 0; i < 4; i++) {
            snprintf(path, sizeof path, "%s.sys_%zu", dst, sizes[i]);
            rc |= copy_syscall_buf(src, path, sizes[i]);

            snprintf(path, sizeof path, "%s.stdio_%zu", dst, sizes[i]);
            rc |= copy_stdio_buf(src, path, sizes[i]);
        }
        return rc;
    }

    const char *method = argv[3];
    if (!strcmp(method, "sys_byte"))
        return copy_syscall_byte(src, dst);
    if (!strcmp(method, "stdio_char"))
        return copy_stdio_char(src, dst);

    if (argc != 5) {
        fprintf(stderr, "mycat_bench: %s requires bufsize\n", method);
        return 2;
    }
    size_t bsize;
    if (parse_bufsize(argv[4], &bsize) < 0) {
        fprintf(stderr, "mycat_bench: invalid bufsize '%s'\n", argv[4]);
        return 2;
    }
    if (!strcmp(method, "sys_buf"))
        return copy_syscall_buf(src, dst, bsize);
    if (!strcmp(method, "stdio_buf"))
        return copy_stdio_buf(src, dst, bsize);

    fprintf(stderr, "mycat_bench: unknown method '%s'\n", method);
    return 2;
}