#include <stdio.h>
#include <string.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    if (argc == 2) {
        int fd = !strcmp(argv[1], "3") ? 3 : 9;
        if (write(fd, "FD\n", 3) != 3) {
            perror("write probe");
            return 1;
        }
        return 0;
    }
    if (write(1, "OUT\n", 4) != 4 || write(2, "ERR\n", 4) != 4) {
        perror("write probe");
        return 1;
    }
    return 0;
}
