#ifndef _BS_SYS_TIME_H
#define _BS_SYS_TIME_H
#include <byteos.h>
struct timeval { long tv_sec; long tv_usec; };
int gettimeofday(struct timeval *, void *);
#endif
