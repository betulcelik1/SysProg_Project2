#include "redirection.h"
#include <fcntl.h>
#include <stdio.h>
#include <unistd.h>

int apply_redirects(const Redirect *items, size_t count)
{
    for (size_t i = 0; i < count; i++) {
        Redirect r = items[i];
        /* Copy stdout as it exists at this point in the command. */
        if (r.mode == MERGE) {
            if (dup2(STDOUT_FILENO, STDERR_FILENO) < 0) {
                perror("dup2 2>&1");
                return -1;
            }
            continue;
        }

        int flags = O_RDONLY;
        if (r.mode != INPUT)
            flags = O_WRONLY | O_CREAT | (r.mode == APPEND ? O_APPEND : O_TRUNC);
        int fd = open(r.path, flags, 0666);
        if (fd < 0) {
            perror(r.path);
            return -1;
        }
        /* open() may have returned the requested descriptor itself, e.g. 3. */
        if (fd == r.target)
            continue;
        int result = dup2(fd, r.target);
        if (result < 0)
            perror("dup2 file");
        if (close(fd) < 0) {
            perror("close redirection");
            return -1;
        }
        if (result < 0)
            return -1;
    }
    return 0;
}
