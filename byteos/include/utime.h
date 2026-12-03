#ifndef _BS_UTIME_H
#define _BS_UTIME_H
#include <byteos.h>
struct utimbuf { long actime; long modtime; };
int utime(const char *, const struct utimbuf *);
#endif
