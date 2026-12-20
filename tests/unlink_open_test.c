#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

int main(void)
{
    const char *path = "unlink_demo.tmp";
    const char *msg = "still readable after unlink\n";
    int fd = open(path, O_CREAT | O_RDWR | O_TRUNC, 0600);
    if (fd < 0) { perror("open"); return 1; }
    if (write(fd, msg, strlen(msg)) < 0) { perror("write"); close(fd); return 1; }
    if (unlink(path) < 0) { perror("unlink"); close(fd); return 1; }

    /* Verify directory entry is gone while fd stays valid */
    if (access(path, F_OK) == 0) {
        fprintf(stderr, "FAIL: file still exists in directory\n");
        close(fd);
        return 1;
    }
    char buf[64] = {0};
    if (lseek(fd, 0, SEEK_SET) < 0) { perror("lseek"); close(fd); return 1; }
    ssize_t n = read(fd, buf, sizeof(buf) - 1);
    if (n < 0) { perror("read"); close(fd); return 1; }
    printf("Directory entry removed, read from open fd: %s", buf);
    close(fd);
    return strcmp(buf, msg) == 0 ? 0 : 1;
}
