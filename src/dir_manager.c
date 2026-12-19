#include "dir_manager.h"
#include <dirent.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

typedef struct {
    char **items;
    size_t count;
    size_t capacity;
} StringList;

static void list_free(StringList *list)
{
    for (size_t i = 0; i < list->count; i++)
        free(list->items[i]);
    free(list->items);
    list->items = NULL;
    list->count = 0;
    list->capacity = 0;
}

static int list_push(StringList *list, const char *text)
{
    if (list->count == list->capacity) {
        size_t next = list->capacity ? list->capacity * 2 : 16;
        char **grown = realloc(list->items, next * sizeof *grown);
        if (!grown) {
            perror("realloc");
            return -1;
        }
        list->items = grown;
        list->capacity = next;
    }
    char *copy = strdup(text);
    if (!copy) {
        perror("strdup");
        return -1;
    }
    list->items[list->count++] = copy;
    return 0;
}

static char *join_path(const char *dir, const char *name)
{
    size_t dlen = strlen(dir);
    size_t nlen = strlen(name);
    int need_sep = (dlen > 0 && dir[dlen - 1] != '/');
    size_t total = dlen + (size_t)need_sep + nlen + 1;
    char *full = malloc(total);
    if (!full) {
        perror("malloc");
        return NULL;
    }
    memcpy(full, dir, dlen);
    size_t pos = dlen;
    if (need_sep)
        full[pos++] = '/';
    memcpy(full + pos, name, nlen + 1);
    return full;
}

static int cmp_names(const void *a, const void *b)
{
    const char *sa = *(const char *const *)a;
    const char *sb = *(const char *const *)b;
    return strcmp(sa, sb);
}

/* Classify entry using lstat() metadata so symbolic links are not followed. */
static char type_suffix(const struct stat *st)
{
    if (S_ISDIR(st->st_mode))
        return '/';
    if (S_ISLNK(st->st_mode))
        return '@';
    if (S_ISREG(st->st_mode) && (st->st_mode & (S_IXUSR | S_IXGRP | S_IXOTH)))
        return '*';
    return '\0';
}

int cmd_myls(int argc, char **argv)
{
    int classify = 0;
    const char *dir_path = ".";
    int has_path = 0;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-F") == 0) {
            classify = 1;
        } else if (argv[i][0] == '-' && argv[i][1] != '\0') {
            fprintf(stderr, "myls: unsupported option '%s'\n", argv[i]);
            fprintf(stderr, "usage: myls [-F] [directory]\n");
            return 2;
        } else if (!has_path) {
            dir_path = argv[i];
            has_path = 1;
        } else {
            fprintf(stderr, "myls: too many arguments\n");
            fprintf(stderr, "usage: myls [-F] [directory]\n");
            return 2;
        }
    }

    DIR *dir = opendir(dir_path);
    if (!dir) {
        perror(dir_path);
        return 1;
    }

    StringList names = {0};
    int status = 0;

    for (;;) {
        errno = 0;
        struct dirent *entry = readdir(dir);
        if (!entry) {
            if (errno != 0) {
                perror(dir_path);
                status = 1;
            }
            break;
        }
        /* Skip '.' and '..' as well as hidden dotfiles, matching ls -F. */
        if (entry->d_name[0] == '.')
            continue;
        if (list_push(&names, entry->d_name) < 0) {
            status = 1;
            break;
        }
    }

    if (closedir(dir) < 0) {
        perror(dir_path);
        status = 1;
    }

    if (status == 0 && names.count > 1)
        qsort(names.items, names.count, sizeof *names.items, cmp_names);

    for (size_t i = 0; status == 0 && i < names.count; i++) {
        if (!classify) {
            printf("%s\n", names.items[i]);
            continue;
        }
        char *full = join_path(dir_path, names.items[i]);
        if (!full) {
            status = 1;
            break;
        }
        struct stat st;
        if (lstat(full, &st) < 0) {
            perror(full);
            free(full);
            status = 1;
            continue;
        }
        char suffix = type_suffix(&st);
        if (suffix)
            printf("%s%c\n", names.items[i], suffix);
        else
            printf("%s\n", names.items[i]);
        free(full);
    }

    list_free(&names);
    return status;
}

typedef struct {
    dev_t dev;
    ino_t ino;
    int used;
} InodeSlot;

typedef struct {
    InodeSlot *slots;
    size_t count;
    size_t capacity;
} InodeSet;

static uint64_t hash_inode(dev_t dev, ino_t ino)
{
    uint64_t h = ((uint64_t)dev * 0x9e3779b97f4a7c15ULL) ^ (uint64_t)ino;
    h ^= h >> 30;
    h *= 0xbf58476d1ce4e5b9ULL;
    h ^= h >> 27;
    h *= 0x94d049bb133111ebULL;
    h ^= h >> 31;
    return h;
}

static void inode_set_free(InodeSet *set)
{
    free(set->slots);
    set->slots = NULL;
    set->count = 0;
    set->capacity = 0;
}

static int inode_set_rehash(InodeSet *set, size_t new_cap)
{
    InodeSlot *fresh = calloc(new_cap, sizeof *fresh);
    if (!fresh) {
        perror("calloc");
        return -1;
    }
    size_t mask = new_cap - 1;
    for (size_t i = 0; i < set->capacity; i++) {
        if (!set->slots[i].used)
            continue;
        size_t idx = (size_t)(hash_inode(set->slots[i].dev, set->slots[i].ino) & mask);
        while (fresh[idx].used)
            idx = (idx + 1) & mask;
        fresh[idx] = set->slots[i];
    }
    free(set->slots);
    set->slots = fresh;
    set->capacity = new_cap;
    return 0;
}

/* Returns 1 if newly inserted, 0 if already present, -1 on allocation failure. */
static int inode_set_insert(InodeSet *set, dev_t dev, ino_t ino)
{
    if (set->capacity == 0 || (set->count + 1) * 2 >= set->capacity) {
        size_t next = set->capacity ? set->capacity * 2 : 64;
        if (inode_set_rehash(set, next) < 0)
            return -1;
    }
    size_t mask = set->capacity - 1;
    size_t idx = (size_t)(hash_inode(dev, ino) & mask);
    while (set->slots[idx].used) {
        if (set->slots[idx].dev == dev && set->slots[idx].ino == ino)
            return 0;
        idx = (idx + 1) & mask;
    }
    set->slots[idx].dev = dev;
    set->slots[idx].ino = ino;
    set->slots[idx].used = 1;
    set->count++;
    return 1;
}

static void print_du_total(uint64_t bytes, const char *path)
{
    if (bytes >= 1024ULL * 1024ULL) {
        printf("%llu bytes (%.2f MiB)\t%s\n",
               (unsigned long long)bytes,
               (double)bytes / (1024.0 * 1024.0),
               path);
    } else {
        printf("%llu bytes (%.2f KiB)\t%s\n",
               (unsigned long long)bytes,
               (double)bytes / 1024.0,
               path);
    }
}

int cmd_mydu(int argc, char **argv)
{
    int track_hardlinks = 1;
    const char *root_path = ".";
    int has_path = 0;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-n") == 0) {
            track_hardlinks = 0;
        } else if (argv[i][0] == '-' && argv[i][1] != '\0') {
            fprintf(stderr, "mydu: unsupported option '%s'\n", argv[i]);
            fprintf(stderr, "usage: mydu [-n] [directory]\n");
            return 2;
        } else if (!has_path) {
            root_path = argv[i];
            has_path = 1;
        } else {
            fprintf(stderr, "mydu: too many arguments\n");
            fprintf(stderr, "usage: mydu [-n] [directory]\n");
            return 2;
        }
    }

    struct stat root_st;
    if (lstat(root_path, &root_st) < 0) {
        perror(root_path);
        return 1;
    }

    /* Non-directory roots: regular file counts once; symlinks are not followed. */
    if (!S_ISDIR(root_st.st_mode)) {
        uint64_t bytes = (S_ISREG(root_st.st_mode) && root_st.st_size > 0)
                             ? (uint64_t)root_st.st_size
                             : 0;
        print_du_total(bytes, root_path);
        return 0;
    }

    InodeSet seen_files = {0};
    InodeSet seen_dirs = {0};
    StringList pending = {0};
    uint64_t total_bytes = 0;
    int had_error = 0;
    int fatal = 0;

    if (inode_set_insert(&seen_dirs, root_st.st_dev, root_st.st_ino) < 0 ||
        list_push(&pending, root_path) < 0) {
        fatal = 1;
    }

    /* Iterative traversal keeps at most one DIR* open at any time. */
    while (!fatal && pending.count > 0) {
        char *current = pending.items[--pending.count];
        DIR *dir = opendir(current);
        if (!dir) {
            perror(current);
            had_error = 1;
            free(current);
            continue;
        }

        StringList children = {0};
        for (;;) {
            errno = 0;
            struct dirent *entry = readdir(dir);
            if (!entry) {
                if (errno != 0) {
                    perror(current);
                    had_error = 1;
                }
                break;
            }
            if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
                continue;

            char *full = join_path(current, entry->d_name);
            if (!full) {
                fatal = 1;
                break;
            }

            struct stat st;
            if (lstat(full, &st) < 0) {
                perror(full);
                had_error = 1;
                free(full);
                continue;
            }

            if (S_ISLNK(st.st_mode)) {
                free(full);
                continue;
            }

            if (S_ISREG(st.st_mode)) {
                int count_it = 1;
                if (track_hardlinks) {
                    int added = inode_set_insert(&seen_files, st.st_dev, st.st_ino);
                    if (added < 0) {
                        free(full);
                        fatal = 1;
                        break;
                    }
                    count_it = (added == 1);
                }
                if (count_it && st.st_size > 0)
                    total_bytes += (uint64_t)st.st_size;
            } else if (S_ISDIR(st.st_mode)) {
                int added = inode_set_insert(&seen_dirs, st.st_dev, st.st_ino);
                if (added < 0) {
                    free(full);
                    fatal = 1;
                    break;
                }
                if (added == 1 && list_push(&children, full) < 0) {
                    free(full);
                    fatal = 1;
                    break;
                }
            }
            free(full);
        }

        if (closedir(dir) < 0) {
            perror(current);
            had_error = 1;
        }
        free(current);

        /* Transfer collected subdirectories to pending stack after closing DIR*. */
        for (size_t i = children.count; !fatal && i > 0; i--) {
            if (list_push(&pending, children.items[i - 1]) < 0)
                fatal = 1;
        }
        list_free(&children);
    }

    list_free(&pending);
    inode_set_free(&seen_files);
    inode_set_free(&seen_dirs);

    if (fatal)
        return 1;

    print_du_total(total_bytes, root_path);
    return had_error ? 1 : 0;
}
