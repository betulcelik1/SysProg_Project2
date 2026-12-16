#ifndef REDIRECTION_H
#define REDIRECTION_H
#include <stddef.h>

typedef enum { INPUT, OUTPUT, APPEND, MERGE } Mode;
typedef struct {
    int target;
    Mode mode;
    const char *path;
} Redirect;

int apply_redirects(const Redirect *items, size_t count);
#endif
