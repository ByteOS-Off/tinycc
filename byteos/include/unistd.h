#ifndef _BS_UNISTD_H
#define _BS_UNISTD_H
#include <byteos.h>
extern char **environ;
ssize_t read(int, void *, size_t);
ssize_t write(int, const void *, size_t);
int close(int);
off_t lseek(int, off_t, int);
int unlink(const char *);
int access(const char *, int);
char *getcwd(char *, size_t);
int chdir(const char *);
int isatty(int);
pid_t getpid(void);
int execvp(const char *, char *const[]);
void _exit(int) __attribute__((noreturn));
#define F_OK 0
#define R_OK 4
#define W_OK 2
#define X_OK 1
#endif
