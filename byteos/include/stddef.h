#ifndef _BS_STDDEF_H
#define _BS_STDDEF_H
#include <byteos.h>
#ifndef offsetof
#define offsetof(t, m) __builtin_offsetof(t, m)
#endif
#endif
