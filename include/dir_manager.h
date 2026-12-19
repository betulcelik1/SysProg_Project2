#ifndef DIR_MANAGER_H
#define DIR_MANAGER_H

/* Lists directory entries in sorted order with type suffixes (-F). */
int cmd_myls(int argc, char **argv);

/* Computes recursive logical size of regular files; -n disables hard-link tracking. */
int cmd_mydu(int argc, char **argv);

#endif
