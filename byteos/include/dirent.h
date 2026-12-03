#ifndef _BS_DIRENT_H
#define _BS_DIRENT_H
#include <byteos.h>
typedef struct _BS_DIR DIR;
struct dirent { char d_name[256]; };
DIR *opendir(const char *);
struct dirent *readdir(DIR *);
int closedir(DIR *);
#endif
