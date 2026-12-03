#ifndef _BS_SYS_STAT_H
#define _BS_SYS_STAT_H
#include <byteos.h>
struct stat {
    unsigned long st_size;
    unsigned int  st_mode;
    unsigned int  st_type;
};
int stat(const char *, struct stat *);
int fstat(int, struct stat *);
int mkdir(const char *, unsigned int);
#define S_IFMT  0170000
#define S_IFDIR 0040000
#define S_IFREG 0100000
#define S_ISDIR(m) (((m) & S_IFMT) == S_IFDIR)
#endif
