#ifndef _BS_SYS_WAIT_H
#define _BS_SYS_WAIT_H
#include <byteos.h>
pid_t wait(int *);
#define WIFEXITED(s) (((s) & 0x7f) == 0)
#define WEXITSTATUS(s) (((s) >> 8) & 0xff)
#endif
