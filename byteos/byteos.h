/* byteos/byteos.h - минимальный OS-ABI для порта TinyCC в ByteOS.
 *
 * Сисколлы: int 0x80, номер в RAX, аргументы в RBX, RCX, RDX, RSI, RDI.
 * Заголовок самодостаточен (без системных include): TCC собирается с
 * -nostdinc и опирается только на файлы из byteos/include.
 */
#ifndef BYTEOS_TCC_BYTEOS_H
#define BYTEOS_TCC_BYTEOS_H

typedef signed char        int8_t;
typedef unsigned char      uint8_t;
typedef short              int16_t;
typedef unsigned short     uint16_t;
typedef int                int32_t;
typedef unsigned int       uint32_t;
typedef long long          int64_t;
typedef unsigned long long uint64_t;
typedef unsigned long      size_t;
typedef unsigned long      uintptr_t;
typedef long               intptr_t;
typedef long               ssize_t;
typedef long               ptrdiff_t;
typedef long               off_t;
typedef int                pid_t;
typedef unsigned int       mode_t;

#ifndef NULL
#define NULL ((void *)0)
#endif

/* --- номера сисколлов (зеркало kernel/syscall/syscall.h) --- */
#define BSYS_EXIT            1
#define BSYS_WRITE           2
#define BSYS_GET_PID         4
#define BSYS_SLEEP_MS        5
#define BSYS_EXEC            21
#define BSYS_CONSOLE_WRITE   22
#define BSYS_CONSOLE_READ    23
#define BSYS_WAIT            24
#define BSYS_FS_LOOKUP       60
#define BSYS_FS_READ         61
#define BSYS_ALLOC_PAGES     63
#define BSYS_FS_COUNT        94
#define BSYS_FS_ENTRY        95
#define BSYS_FS_WRITE        101
#define BSYS_FS_MKDIR        102
#define BSYS_FS_DELETE       103
#define BSYS_FS_RENAME       104
#define BSYS_RTC_READ        120
#define BSYS_UPTIME_MS       110
#define BSYS_FS_APPEND       162

#define BSYS_ERR_EMPTY (-6)

static inline long byteos_syscall(long n, long a1, long a2, long a3,
                                  long a4, long a5)
{
    register long rbx __asm__("rbx") = a1;
    register long rcx __asm__("rcx") = a2;
    register long rdx __asm__("rdx") = a3;
    register long rsi __asm__("rsi") = a4;
    register long rdi __asm__("rdi") = a5;
    register long rax __asm__("rax") = n;
    __asm__ volatile ("int $0x80"
                      : "+r"(rax)
                      : "r"(rbx), "r"(rcx), "r"(rdx), "r"(rsi), "r"(rdi)
                      : "memory", "cc");
    return rax;
}

static inline long bs_sys1(long n, long a1) { return byteos_syscall(n, a1, 0, 0, 0, 0); }
static inline long bs_sys2(long n, long a1, long a2) { return byteos_syscall(n, a1, a2, 0, 0, 0); }
static inline long bs_sys3(long n, long a1, long a2, long a3) { return byteos_syscall(n, a1, a2, a3, 0, 0); }

static inline long bs_exit(int code) { return bs_sys1(BSYS_EXIT, code); }
static inline long bs_write_console(const void *buf, unsigned len)
{ return bs_sys2(BSYS_CONSOLE_WRITE, (long)buf, (long)len); }
static inline long bs_console_read(void *buf, unsigned len)
{ return bs_sys2(BSYS_CONSOLE_READ, (long)buf, (long)len); }
static inline long bs_fs_lookup(const char *path, uint64_t out[4])
{ return bs_sys2(BSYS_FS_LOOKUP, (long)path, (long)out); }
static inline long bs_fs_read(uint64_t lba, unsigned sectors, void *buf)
{ return bs_sys3(BSYS_FS_READ, (long)lba, (long)sectors, (long)buf); }
static inline long bs_fs_write(const char *path, const void *data, unsigned size)
{ return bs_sys3(BSYS_FS_WRITE, (long)path, (long)data, (long)size); }
static inline long bs_fs_append(const char *path, const void *data, unsigned size)
{ return bs_sys3(BSYS_FS_APPEND, (long)path, (long)data, (long)size); }
static inline long bs_fs_mkdir(const char *path) { return bs_sys1(BSYS_FS_MKDIR, (long)path); }
static inline long bs_fs_delete(const char *path) { return bs_sys1(BSYS_FS_DELETE, (long)path); }
static inline long bs_fs_rename(const char *a, const char *b)
{ return bs_sys2(BSYS_FS_RENAME, (long)a, (long)b); }
static inline long bs_fs_count(void) { return bs_sys1(BSYS_FS_COUNT, 0); }
static inline void *bs_alloc_pages(unsigned count)
{ return (void *)(uintptr_t)bs_sys1(BSYS_ALLOC_PAGES, (long)count); }
static inline long bs_exec(const char *cmdline) { return bs_sys1(BSYS_EXEC, (long)cmdline); }
static inline long bs_wait(int pid, uint32_t *status)
{ return bs_sys2(BSYS_WAIT, (long)pid, (long)status); }
static inline long bs_sleep(unsigned ms) { return bs_sys1(BSYS_SLEEP_MS, (long)ms); }
static inline long bs_getpid(void) { return bs_sys1(BSYS_GET_PID, 0); }
static inline long bs_uptime_ms(void) { return bs_sys1(BSYS_UPTIME_MS, 0); }

#endif /* BYTEOS_TCC_BYTEOS_H */
