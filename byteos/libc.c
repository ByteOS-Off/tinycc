/* byteos/libc.c - минимальный libc для TCC в ByteOS.
 *
 * Всё поверх сисколлов из byteos.h. Файлы читаются целиком в память
 * (у ByteFS нет seek); запись копится в буфере и сбрасывается на close
 * через SYS_FS_WRITE, а для файлов > 64 КиБ — чанками через SYS_FS_APPEND.
 */
#include <byteos.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/stat.h>
#include <time.h>

int errno;

/* ---------------- память / строки ---------------- */
void *memcpy(void *d, const void *s, size_t n)
{
    unsigned char *dd = (unsigned char *)d;
    const unsigned char *ss = (const unsigned char *)s;
    while (n--) *dd++ = *ss++;
    return d;
}

void *memmove(void *d, const void *s, size_t n)
{
    unsigned char *dd = (unsigned char *)d;
    const unsigned char *ss = (const unsigned char *)s;
    if (dd < ss) { while (n--) *dd++ = *ss++; }
    else { dd += n; ss += n; while (n--) *--dd = *--ss; }
    return d;
}

void *memset(void *d, int c, size_t n)
{
    unsigned char *dd = (unsigned char *)d;
    while (n--) *dd++ = (unsigned char)c;
    return d;
}

int memcmp(const void *a, const void *b, size_t n)
{
    const unsigned char *x = (const unsigned char *)a;
    const unsigned char *y = (const unsigned char *)b;
    while (n--) { if (*x != *y) return (int)*x - (int)*y; ++x; ++y; }
    return 0;
}

size_t strlen(const char *s) { size_t n = 0; while (s[n]) ++n; return n; }

int strcmp(const char *a, const char *b)
{
    while (*a && *a == *b) { ++a; ++b; }
    return (int)(unsigned char)*a - (int)(unsigned char)*b;
}

int strncmp(const char *a, const char *b, size_t n)
{
    while (n && *a && *a == *b) { ++a; ++b; --n; }
    if (!n) return 0;
    return (int)(unsigned char)*a - (int)(unsigned char)*b;
}

static int lower(int c) { return (c >= 'A' && c <= 'Z') ? c + 32 : c; }

int strcasecmp(const char *a, const char *b)
{
    while (*a && lower(*a) == lower(*b)) { ++a; ++b; }
    return lower(*a) - lower(*b);
}

char *strcpy(char *d, const char *s) { char *r = d; while ((*d++ = *s++)) {} return r; }

char *strncpy(char *d, const char *s, size_t n)
{
    char *r = d;
    while (n && *s) { *d++ = *s++; --n; }
    while (n--) *d++ = 0;
    return r;
}

char *strcat(char *d, const char *s) { char *r = d; while (*d) ++d; while ((*d++ = *s++)) {} return r; }

char *strncat(char *d, const char *s, size_t n)
{
    char *r = d;
    while (*d) ++d;
    while (n-- && *s) *d++ = *s++;
    *d = 0;
    return r;
}

char *strchr(const char *s, int c)
{
    for (;; ++s) { if (*s == (char)c) return (char *)s; if (!*s) return 0; }
}

char *strrchr(const char *s, int c)
{
    const char *last = 0;
    for (;; ++s) { if (*s == (char)c) last = s; if (!*s) return (char *)last; }
}

char *strstr(const char *h, const char *n)
{
    if (!*n) return (char *)h;
    for (; *h; ++h) {
        const char *a = h, *b = n;
        while (*a && *b && *a == *b) { ++a; ++b; }
        if (!*b) return (char *)h;
    }
    return 0;
}

char *strdup(const char *s)
{
    size_t n = strlen(s) + 1;
    char *p = (char *)malloc(n);
    if (p) memcpy(p, s, n);
    return p;
}

/* ---------------- ctype ---------------- */
int isdigit(int c) { return c >= '0' && c <= '9'; }
int isalpha(int c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
int isalnum(int c) { return isdigit(c) || isalpha(c); }
int isspace(int c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v'; }
int isupper(int c) { return c >= 'A' && c <= 'Z'; }
int islower(int c) { return c >= 'a' && c <= 'z'; }
int isxdigit(int c) { return isdigit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'); }
int isprint(int c) { return c >= 32 && c < 127; }
int tolower(int c) { return isupper(c) ? c + 32 : c; }
int toupper(int c) { return islower(c) ? c - 32 : c; }

/* ---------------- malloc: bump-арена над страницами ---------------- */
static char *heap_ptr;
static size_t heap_left;

static void *heap_alloc(size_t n)
{
    void *p;
    n = (n + 15u) & ~(size_t)15u;
    if (n > heap_left) {
        size_t pages = (n + 4095u) / 4096u;
        if (pages < 16u) pages = 16u;
        void *blk = bs_alloc_pages((unsigned)pages);
        if (!blk) { errno = ENOMEM; return 0; }
        heap_ptr = (char *)blk;
        heap_left = pages * 4096u;
    }
    p = heap_ptr;
    heap_ptr += n;
    heap_left -= n;
    return p;
}

void *malloc(size_t n) { if (!n) n = 1; return heap_alloc(n); }

void *calloc(size_t a, size_t b)
{
    size_t n = a * b;
    void *p = heap_alloc(n);
    if (p) memset(p, 0, n);
    return p;
}

void free(void *p) { (void)p; }

void *realloc(void *p, size_t n)
{
    void *q;
    if (!p) return malloc(n);
    q = heap_alloc(n);
    if (q && n) memcpy(q, p, n);
    return q;
}

/* ---------------- FILE / fd ---------------- */
struct _BS_FILE {
    char *buf;
    size_t len, cap, pos;
    int mode;           /* 1 = read, 2 = write */
    int fd;
    int eof, err;
    char path[128];
};

#define BS_MAX_FD 16
static FILE *fd_table[BS_MAX_FD];
static FILE bs_stdin  = { 0, 0, 0, 0, 1, 0, 1, 0, "" };
static FILE bs_stdout = { 0, 0, 0, 0, 2, 1, 0, 0, "" };
static FILE bs_stderr = { 0, 0, 0, 0, 2, 2, 0, 0, "" };
FILE *stdin = &bs_stdin;
FILE *stdout = &bs_stdout;
FILE *stderr = &bs_stderr;

static void path_normalize(char *p)
{
    size_t i = 0, j = 0;
    if ((p[0] == 'a' || p[0] == 'A') && p[1] == ':') {
        i = 2;
        if (p[i] == '/' || p[i] == '\\') ++i;
    }
    while (p[i]) { p[j++] = p[i] == '\\' ? '/' : p[i]; ++i; }
    p[j] = 0;
}

static char bs_cwd[128] = "system/programs";

/* Абсолютный путь (от корня тома) или существующий от корня — как есть;
 * иначе относительно текущего каталога. */
static void path_resolve(const char *in, char *out, size_t cap)
{
    size_t n = 0;
    uint64_t info[4];
    int absolute = 0;
    if (!in) in = "";
    if (in[0] == '/') absolute = 1;
    else if ((in[0] == 'a' || in[0] == 'A') && in[1] == ':') absolute = 1;
    else if (bs_fs_lookup(in, info) == 0) absolute = 1;
    if (!absolute) {
        for (size_t i = 0; bs_cwd[i] && n + 1 < cap; ++i) out[n++] = bs_cwd[i];
        if (n && out[n - 1] != '/' && n + 1 < cap) out[n++] = '/';
    }
    for (size_t i = 0; in[i] && n + 1 < cap; ++i) out[n++] = in[i];
    out[n] = 0;
    path_normalize(out);
}

static int flush_file(FILE *f)
{
    if (!f || f->mode != 2 || !f->path[0]) return 0;
    if (f->len <= 64u * 1024u) {
        if (bs_fs_write(f->path, f->buf, (unsigned)f->len) != 0) return -1;
    } else {
        size_t off = 0;
        while (off < f->len) {
            size_t chunk = f->len - off;
            if (chunk > 256u * 1024u) chunk = 256u * 1024u;
            if (bs_fs_append(f->path, f->buf + off, (unsigned)chunk) != 0)
                return -1;
            off += chunk;
        }
    }
    f->len = 0;
    f->pos = 0;
    return 0;
}

static int alloc_fd(FILE *f)
{
    for (int i = 0; i < BS_MAX_FD; ++i) {
        if (!fd_table[i]) { fd_table[i] = f; f->fd = i; return i; }
    }
    return -1;
}

int open(const char *path, int flags, ...)
{
    FILE *f;
    char norm[128];
    uint64_t info[4];
    int fd;

    errno = 0;
    if (!path) { errno = ENOENT; return -1; }
    path_resolve(path, norm, sizeof(norm));

    f = (FILE *)calloc(1, sizeof(FILE));
    if (!f) return -1;
    strncpy(f->path, norm, sizeof(f->path) - 1);

    if ((flags & O_WRONLY) || (flags & O_RDWR) || (flags & O_CREAT)) {
        f->mode = 2;
        fd = alloc_fd(f);
        if (fd < 0) { free(f); errno = ENOSPC; return -1; }
        return fd;
    }

    if (bs_fs_lookup(norm, info) != 0) {
        free(f);
        errno = ENOENT;
        return -1;
    }
    f->mode = 1;
    f->len = (size_t)info[2];
    f->cap = f->len ? f->len : 1;
    f->buf = (char *)malloc(f->cap);
    if (!f->buf) { free(f); errno = ENOMEM; return -1; }
    {
        size_t done = 0;
        while (done < f->len) {
            unsigned sectors = (unsigned)((f->len - done + 511u) / 512u);
            if (sectors > 128u) sectors = 128u;
            if (bs_fs_read((uint64_t)info[0] + done / 512u, sectors,
                           f->buf + done) != 0) {
                free(f->buf); free(f);
                errno = EIO;
                return -1;
            }
            done += (size_t)sectors * 512u;
        }
    }
    fd = alloc_fd(f);
    if (fd < 0) { free(f->buf); free(f); errno = ENOSPC; return -1; }
    return fd;
}

ssize_t write(int fd, const void *buf, size_t n)
{
    FILE *f;
    if (fd == 1 || fd == 2) {
        /* Ядро принимает не больше 256 байт за вызов SYS_CONSOLE_WRITE. */
        const char *p = (const char *)buf;
        size_t done = 0;
        while (done < n) {
            size_t chunk = n - done;
            if (chunk > 128u) chunk = 128u;
            if (bs_write_console(p + done, (unsigned)chunk) < 0) return -1;
            done += chunk;
        }
        return (ssize_t)n;
    }
    if (fd < 0 || fd >= BS_MAX_FD || !(f = fd_table[fd])) { errno = EBADF; return -1; }
    if (f->mode != 2) { errno = EBADF; return -1; }
    if (f->pos + n > f->cap) {
        size_t cap = f->cap ? f->cap : 4096u;
        while (cap < f->pos + n) cap *= 2u;
        f->buf = (char *)realloc(f->buf, cap);
        if (!f->buf) { errno = ENOMEM; return -1; }
        f->cap = cap;
    }
    memcpy(f->buf + f->pos, buf, n);
    f->pos += n;
    if (f->pos > f->len) f->len = f->pos;
    return (ssize_t)n;
}

ssize_t read(int fd, void *buf, size_t n)
{
    FILE *f;
    if (fd == 0) return 0;
    if (fd < 0 || fd >= BS_MAX_FD || !(f = fd_table[fd])) { errno = EBADF; return -1; }
    if (f->mode != 1) { errno = EBADF; return -1; }
    if (f->pos >= f->len) { f->eof = 1; return 0; }
    if (n > f->len - f->pos) n = f->len - f->pos;
    memcpy(buf, f->buf + f->pos, n);
    f->pos += n;
    return (ssize_t)n;
}

int close(int fd)
{
    FILE *f;
    int r = 0;
    if (fd < 0 || fd >= BS_MAX_FD || !(f = fd_table[fd])) { errno = EBADF; return -1; }
    if (f->mode == 2 && flush_file(f) != 0) r = -1;
    free(f->buf);
    free(f);
    fd_table[fd] = 0;
    return r;
}

off_t lseek(int fd, off_t off, int whence)
{
    FILE *f;
    long np;
    if (fd < 0 || fd >= BS_MAX_FD || !(f = fd_table[fd])) { errno = EBADF; return -1; }
    np = (long)f->pos;
    if (whence == SEEK_SET) np = (long)off;
    else if (whence == SEEK_CUR) np = (long)f->pos + (long)off;
    else if (whence == SEEK_END) np = (long)f->len + (long)off;
    if (np < 0) np = 0;
    f->pos = (size_t)np;
    return (off_t)f->pos;
}

int stat(const char *path, struct stat *st)
{
    uint64_t info[4];
    char norm[128];
    if (!path || !st) return -1;
    path_resolve(path, norm, sizeof(norm));
    if (bs_fs_lookup(norm, info) != 0) { errno = ENOENT; return -1; }
    st->st_size = (unsigned long)info[2];
    st->st_type = (unsigned int)info[3];
    st->st_mode = info[3] == 2u ? (S_IFDIR | 0755u) : (S_IFREG | 0644u);
    return 0;
}

int fstat(int fd, struct stat *st)
{
    FILE *f;
    if (fd < 0 || fd >= BS_MAX_FD || !(f = fd_table[fd])) { errno = EBADF; return -1; }
    if (f->path[0]) return stat(f->path, st);
    if (st) { st->st_size = (unsigned long)f->len; st->st_mode = S_IFREG | 0644u; }
    return 0;
}

int access(const char *path, int mode)
{
    uint64_t info[4];
    char norm[128];
    (void)mode;
    if (!path) return -1;
    path_resolve(path, norm, sizeof(norm));
    return bs_fs_lookup(norm, info) == 0 ? 0 : -1;
}

int unlink(const char *path)
{
    char norm[128];
    path_resolve(path, norm, sizeof(norm));
    return bs_fs_delete(norm) == 0 ? 0 : -1;
}

int mkdir(const char *path, unsigned int mode)
{
    char norm[128];
    (void)mode;
    path_resolve(path, norm, sizeof(norm));
    return bs_fs_mkdir(norm) == 0 ? 0 : -1;
}

int rename(const char *a, const char *b)
{
    char na[128], nb[128];
    path_resolve(a, na, sizeof(na));
    path_resolve(b, nb, sizeof(nb));
    return bs_fs_rename(na, nb) == 0 ? 0 : -1;
}

char *getcwd(char *buf, size_t size)
{
    if (!buf || size < strlen(bs_cwd) + 1u) { errno = EINVAL; return 0; }
    strcpy(buf, bs_cwd);
    return buf;
}

int chdir(const char *path)
{
    char tmp[128];
    if (!path) return -1;
    path_resolve(path, tmp, sizeof(tmp));
    strncpy(bs_cwd, tmp, sizeof(bs_cwd) - 1);
    bs_cwd[sizeof(bs_cwd) - 1] = 0;
    return 0;
}

int isatty(int fd) { (void)fd; return 0; }
pid_t getpid(void) { return (pid_t)bs_getpid(); }

/* ---------------- stdio ---------------- */
int fputc(int c, FILE *f)
{
    char ch = (char)c;
    if (f == stdout || f == stderr) return write(f->fd, &ch, 1) == 1 ? (int)(unsigned char)ch : EOF;
    if (f && f->mode == 2 && f->fd >= 0) return write(f->fd, &ch, 1) == 1 ? (int)(unsigned char)ch : EOF;
    return EOF;
}

int fputs(const char *s, FILE *f)
{
    size_t n = strlen(s);
    if (f == stdout || f == stderr) return write(f->fd, s, n) == (ssize_t)n ? 0 : EOF;
    if (f && f->mode == 2 && f->fd >= 0) return write(f->fd, s, n) == (ssize_t)n ? 0 : EOF;
    return EOF;
}

int puts(const char *s) { if (fputs(s, stdout) == EOF) return EOF; return fputc('\n', stdout) == EOF ? EOF : 0; }
int putchar(int c) { return fputc(c, stdout); }

int fgetc(FILE *f)
{
    unsigned char ch;
    if (!f) return EOF;
    if (f == stdin) return EOF;
    if (f->mode == 1 && f->pos < f->len) return (int)(unsigned char)f->buf[f->pos++];
    f->eof = 1;
    return EOF;
}

int ungetc(int c, FILE *f)
{
    if (!f || f->mode != 1 || f->pos == 0) return EOF;
    f->buf[--f->pos] = (char)c;
    return c;
}

size_t fread(void *buf, size_t sz, size_t n, FILE *f)
{
    size_t want = sz * n, got;
    if (!f || f->mode != 1) return 0;
    got = (size_t)read(f->fd, buf, want);
    return sz ? got / sz : 0;
}

size_t fwrite(const void *buf, size_t sz, size_t n, FILE *f)
{
    size_t want = sz * n, put;
    if (!f) return 0;
    put = (size_t)write(f == stdout || f == stderr ? f->fd : f->fd, buf, want);
    return sz ? put / sz : 0;
}

int fseek(FILE *f, long off, int whence)
{
    if (!f) return -1;
    return lseek(f == stdout || f == stderr ? f->fd : f->fd, off, whence) < 0 ? -1 : 0;
}

long ftell(FILE *f)
{
    if (!f) return -1;
    return (long)f->pos;
}

int fflush(FILE *f)
{
    if (!f) return 0;
    if (f == stdout || f == stderr) return 0;
    return flush_file(f);
}

int feof(FILE *f) { return f ? f->eof : 0; }
int ferror(FILE *f) { return f ? f->err : 0; }
void clearerr(FILE *f) { if (f) { f->eof = 0; f->err = 0; } }
int fileno(FILE *f) { return f ? f->fd : -1; }
int remove(const char *p) { return unlink(p); }

FILE *fopen(const char *path, const char *mode)
{
    int flags;
    int fd;
    FILE *f;
    if (!mode) return 0;
    if (mode[0] == 'r') flags = O_RDONLY;
    else flags = O_WRONLY | O_CREAT | O_TRUNC;
    fd = open(path, flags);
    if (fd < 0) return 0;
    f = fd_table[fd];
    return f;
}

FILE *fdopen(int fd, const char *mode)
{
    (void)mode;
    if (fd < 0 || fd >= BS_MAX_FD) return 0;
    return fd_table[fd];
}

int fclose(FILE *f)
{
    if (!f || f == stdout || f == stderr || f == stdin) return EOF;
    return close(f->fd);
}

/* ---------------- форматирование ---------------- */
static void emit_str(char *out, size_t cap, size_t *o, const char *s, int n,
                     int width, int left, int zero, int zero_ok)
{
    int pad = width > n ? width - n : 0;
    char padc = (zero && zero_ok) ? '0' : ' ';
    if (!left) while (pad-- > 0) { if (*o + 1 < cap) out[*o] = padc; ++*o; }
    for (int i = 0; i < n; ++i) { if (*o + 1 < cap) out[*o] = s[i]; ++*o; }
    if (left) while (pad-- > 0) { if (*o + 1 < cap) out[*o] = ' '; ++*o; }
}

int vsnprintf(char *out, size_t cap, const char *fmt, va_list ap)
{
    size_t o = 0;
    if (!cap) { cap = 1; }
    while (fmt && *fmt) {
        if (*fmt != '%') { if (o + 1 < cap) out[o] = *fmt; ++o; ++fmt; continue; }
        ++fmt;
        {
            int left = 0, zero = 0, plus = 0;
            int width = 0, len = 0;
            char conv;
            char tok[72];
            int n = 0;
            for (;;) {
                if (*fmt == '-') { left = 1; ++fmt; }
                else if (*fmt == '0') { zero = 1; ++fmt; }
                else if (*fmt == '+') { plus = 1; ++fmt; }
                else if (*fmt == ' ') { ++fmt; }
                else if (*fmt == '#') { ++fmt; }
                else break;
            }
            while (*fmt >= '0' && *fmt <= '9') { width = width * 10 + (*fmt - '0'); ++fmt; }
            if (*fmt == '.') { ++fmt; while (*fmt >= '0' && *fmt <= '9') ++fmt; }
            while (*fmt == 'l') { ++len; ++fmt; }
            if (*fmt == 'z') { len = 2; ++fmt; }
            else if (*fmt == 'h') { ++fmt; if (*fmt == 'h') ++fmt; }
            conv = *fmt ? *fmt++ : '?';

            if (conv == 's') {
                const char *s = va_arg(ap, const char *);
                if (!s) s = "(null)";
                emit_str(out, cap, &o, s, (int)strlen(s), width, left, 0, 0);
            } else if (conv == 'c') {
                tok[0] = (char)va_arg(ap, int); n = 1;
                emit_str(out, cap, &o, tok, n, width, left, 0, 0);
            } else if (conv == '%') {
                tok[0] = '%'; n = 1; emit_str(out, cap, &o, tok, n, 0, 0, 0, 0);
            } else {
                unsigned long long uv;
                long long sv = 0;
                int neg = 0, base = 10, upper = 0;
                const char *dig = "0123456789abcdef";
                if (conv == 'p') {
                    uv = (unsigned long long)(uintptr_t)va_arg(ap, void *);
                    base = 16; tok[n++] = '0'; tok[n++] = 'x';
                } else if (conv == 'x' || conv == 'X') {
                    uv = (conv == 'x') ? (unsigned long long)va_arg(ap, unsigned int)
                                       : (unsigned long long)va_arg(ap, unsigned int);
                    base = 16; upper = (conv == 'X');
                } else if (conv == 'o') {
                    uv = (unsigned long long)va_arg(ap, unsigned int); base = 8;
                } else if (conv == 'u') {
                    uv = (len >= 2) ? (unsigned long long)va_arg(ap, unsigned long long)
                        : (len == 1) ? (unsigned long long)va_arg(ap, unsigned long)
                                     : (unsigned long long)va_arg(ap, unsigned int);
                } else { /* d, i */
                    if (len >= 2) sv = va_arg(ap, long long);
                    else if (len == 1) sv = va_arg(ap, long);
                    else sv = va_arg(ap, int);
                    if (sv < 0) { neg = 1; uv = (unsigned long long)(-sv); }
                    else uv = (unsigned long long)sv;
                }
                if (upper) dig = "0123456789ABCDEF";
                {
                    char tmp[24];
                    int t = 0;
                    if (uv == 0) tmp[t++] = '0';
                    while (uv) { tmp[t++] = dig[uv % (unsigned long long)base];
                                 uv /= (unsigned long long)base; }
                    if (neg) tok[n++] = '-';
                    else if (plus) tok[n++] = '+';
                    while (t > 0) tok[n++] = tmp[--t];
                }
                emit_str(out, cap, &o, tok, n, width, left, zero, !left);
            }
        }
    }
    if (cap) out[o < cap ? o : cap - 1] = 0;
    return (int)o;
}

int snprintf(char *out, size_t cap, const char *fmt, ...)
{
    va_list ap; int r;
    va_start(ap, fmt); r = vsnprintf(out, cap, fmt, ap); va_end(ap);
    return r;
}

int sprintf(char *out, const char *fmt, ...)
{
    va_list ap; int r;
    va_start(ap, fmt); r = vsnprintf(out, (size_t)1 << 28, fmt, ap); va_end(ap);
    return r;
}

static int vprint_stream(FILE *f, const char *fmt, va_list ap)
{
    char buf[2048];
    int n = vsnprintf(buf, sizeof(buf), fmt, ap);
    if (n < 0) return n;
    if (f == stdout || f == stderr) {
        if (write(f->fd, buf, (size_t)n) < 0) return -1;
    } else if (f && f->mode == 2) {
        if (write(f->fd, buf, (size_t)n) < 0) return -1;
    }
    return n;
}

int vfprintf(FILE *f, const char *fmt, va_list ap) { return vprint_stream(f, fmt, ap); }
int vprintf(const char *fmt, va_list ap) { return vprint_stream(stdout, fmt, ap); }
int fprintf(FILE *f, const char *fmt, ...)
{
    va_list ap; int r;
    va_start(ap, fmt); r = vprint_stream(f, fmt, ap); va_end(ap);
    return r;
}
int printf(const char *fmt, ...)
{
    va_list ap; int r;
    va_start(ap, fmt); r = vprint_stream(stdout, fmt, ap); va_end(ap);
    return r;
}

/* ---------------- числа / прочее ---------------- */
long strtol(const char *s, char **end, int base)
{
    long v = 0; int neg = 0;
    while (*s == ' ' || *s == '\t' || *s == '\n') ++s;
    if (*s == '-') { neg = 1; ++s; } else if (*s == '+') ++s;
    if ((base == 0 || base == 16) && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) { base = 16; s += 2; }
    else if (base == 0 && s[0] == '0') { base = 8; }
    else if (base == 0) base = 10;
    for (;;) {
        int d;
        if (*s >= '0' && *s <= '9') d = *s - '0';
        else if (*s >= 'a' && *s <= 'f') d = *s - 'a' + 10;
        else if (*s >= 'A' && *s <= 'F') d = *s - 'A' + 10;
        else break;
        if (d >= base) break;
        v = v * base + d; ++s;
    }
    if (end) *end = (char *)s;
    return neg ? -v : v;
}

unsigned long strtoul(const char *s, char **end, int base)
{
    unsigned long v = 0;
    while (*s == ' ' || *s == '\t') ++s;
    if (*s == '+') ++s;
    if ((base == 0 || base == 16) && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) { base = 16; s += 2; }
    else if (base == 0) base = 10;
    for (;;) {
        int d;
        if (*s >= '0' && *s <= '9') d = *s - '0';
        else if (*s >= 'a' && *s <= 'f') d = *s - 'a' + 10;
        else if (*s >= 'A' && *s <= 'F') d = *s - 'A' + 10;
        else break;
        if (d >= base) break;
        v = v * (unsigned long)base + (unsigned long)d; ++s;
    }
    if (end) *end = (char *)s;
    return v;
}

long long strtoll(const char *s, char **end, int base)
{
    long v = strtol(s, end, base);
    return (long long)v;
}

int atoi(const char *s) { return (int)strtol(s, 0, 10); }
long atol(const char *s) { return strtol(s, 0, 10); }
int abs(int v) { return v < 0 ? -v : v; }
long labs(long v) { return v < 0 ? -v : v; }

static void swap_bytes(char *a, char *b, size_t n)
{
    while (n--) { char t = *a; *a++ = *b; *b++ = t; }
}

void qsort(void *base, size_t n, size_t sz, int (*cmp)(const void *, const void *))
{
    char *p = (char *)base;
    for (size_t i = 1; i < n; ++i) {
        size_t j = i;
        while (j > 0 && cmp(p + (j - 1) * sz, p + j * sz) > 0) {
            swap_bytes(p + (j - 1) * sz, p + j * sz, sz);
            --j;
        }
    }
}

char *getenv(const char *name) { (void)name; return 0; }
int system(const char *cmd) { (void)cmd; return -1; }

void exit(int code) { bs_exit(code); for (;;) {} }
void abort(void) { bs_exit(127); for (;;) {} }
void _exit(int code) { bs_exit(code); for (;;) {} }

time_t time(time_t *t)
{
    time_t v = (time_t)(bs_uptime_ms() / 1000);
    if (t) *t = v;
    return v;
}

/* ---------------- scanf ---------------- */
static int vscan(const char **ps, const char *fmt, va_list ap)
{
    int count = 0;
    while (fmt && *fmt) {
        if (*fmt == ' ' || *fmt == '\t' || *fmt == '\n') {
            while (**ps == ' ' || **ps == '\t' || **ps == '\n' || **ps == '\r') ++*ps;
            ++fmt;
            continue;
        }
        if (*fmt != '%') { if (**ps != *fmt) break; ++*ps; ++fmt; continue; }
        ++fmt;
        {
            int width = 0, len = 0;
            char conv;
            while (*fmt >= '0' && *fmt <= '9') { width = width * 10 + (*fmt - '0'); ++fmt; }
            while (*fmt == 'l') { ++len; ++fmt; }
            if (*fmt == 'h') { ++fmt; if (*fmt == 'h') ++fmt; }
            conv = *fmt ? *fmt++ : '?';
            while (**ps == ' ' || **ps == '\t') ++*ps;
            if (conv == 'd' || conv == 'i') {
                int neg = 0, any = 0;
                long v = 0;
                if (**ps == '-') { neg = 1; ++*ps; } else if (**ps == '+') ++*ps;
                while (**ps >= '0' && **ps <= '9') { v = v * 10 + (**ps - '0'); ++*ps; any = 1; }
                if (!any) break;
                if (len >= 2) *(long long *)va_arg(ap, long long *) = neg ? -v : v;
                else if (len == 1) *(long *)va_arg(ap, long *) = neg ? -v : v;
                else *(int *)va_arg(ap, int *) = (int)(neg ? -v : v);
                ++count;
            } else if (conv == 'u' || conv == 'x' || conv == 'o') {
                unsigned long v = 0;
                int base = conv == 'x' ? 16 : (conv == 'o' ? 8 : 10), any = 0;
                while (**ps) {
                    int d, ch = (unsigned char)**ps;
                    if (ch >= '0' && ch <= '9') d = ch - '0';
                    else if (ch >= 'a' && ch <= 'f') d = ch - 'a' + 10;
                    else if (ch >= 'A' && ch <= 'F') d = ch - 'A' + 10;
                    else break;
                    if (d >= base) break;
                    v = v * (unsigned long)base + (unsigned long)d;
                    ++*ps; any = 1;
                }
                if (!any) break;
                if (len) *(unsigned long *)va_arg(ap, unsigned long *) = v;
                else *(unsigned int *)va_arg(ap, unsigned int *) = (unsigned int)v;
                ++count;
            } else if (conv == 's') {
                char *d = va_arg(ap, char *);
                int n = 0;
                while (**ps && **ps != ' ' && **ps != '\t' && **ps != '\n' &&
                       (!width || n < width)) { d[n++] = **ps; ++*ps; }
                d[n] = 0;
                if (!n) break;
                ++count;
            } else if (conv == 'c') {
                char *d = va_arg(ap, char *);
                if (!**ps) break;
                *d = **ps; ++*ps; ++count;
            } else if (conv == '%') {
                if (**ps != '%') break;
                ++*ps;
            } else break;
        }
    }
    return count;
}

int sscanf(const char *s, const char *fmt, ...)
{
    va_list ap; int r;
    va_start(ap, fmt); r = vscan(&s, fmt, ap); va_end(ap);
    return r;
}

int fscanf(FILE *f, const char *fmt, ...)
{
    char buf[1024];
    const char *p = buf;
    int n;
    va_list ap;
    if (!f) return EOF;
    n = (int)fread(buf, 1, sizeof(buf) - 1, f);
    buf[n] = 0;
    va_start(ap, fmt); n = vscan(&p, fmt, ap); va_end(ap);
    return n;
}

int scanf(const char *fmt, ...)
{
    char buf[512];
    const char *p = buf;
    int n;
    va_list ap;
    n = (int)fread(buf, 1, sizeof(buf) - 1, stdin);
    buf[n] = 0;
    va_start(ap, fmt); n = vscan(&p, fmt, ap); va_end(ap);
    return n;
}

/* ---------------- математика ---------------- */
double fabs(double x) { return x < 0 ? -x : x; }
double trunc(double x) { return (double)(long long)x; }
double floor(double x) { double t = trunc(x); return (x < 0 && t != x) ? t - 1 : t; }
double ceil(double x) { double t = trunc(x); return (x > 0 && t != x) ? t + 1 : t; }
double round(double x) { return x < 0 ? -floor(-x + 0.5) : floor(x + 0.5); }
double fmod(double x, double y) { if (y == 0) return 0; return x - trunc(x / y) * y; }
double fmin(double a, double b) { return a < b ? a : b; }
double fmax(double a, double b) { return a > b ? a : b; }

double sqrt(double x)
{
    double r;
    int i;
    if (x <= 0) return 0;
    r = x > 1 ? x : 1;
    for (i = 0; i < 40; ++i) r = 0.5 * (r + x / r);
    return r;
}

double pow(double b, double e)
{
    double r = 1;
    long n;
    int neg = 0;
    if (e < 0) { neg = 1; e = -e; }
    n = (long)(e + 0.5);
    for (long i = 0; i < n; ++i) r *= b;
    if ((double)n != e) r *= 1.0 + (e - (double)n) * 0.6931471805599453 * 0.0;
    return neg ? 1.0 / r : r;
}

/* ---------------- дополнения ABI ---------------- */
#include <signal.h>
#include <sys/time.h>
#include <utime.h>
#include <dirent.h>
#include <libgen.h>
#include <dlfcn.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <math.h>
#include <assert.h>
char **environ;

char *strpbrk(const char *s, const char *accept)
{
    for (; *s; ++s)
        for (const char *a = accept; *a; ++a)
            if (*s == *a) return (char *)s;
    return 0;
}

char *strerror(int e)
{
    switch (e) {
    case 0: return "Success";
    case 1: return "Operation not permitted";
    case 2: return "No such file or directory";
    case 5: return "I/O error";
    case 9: return "Bad file descriptor";
    case 12: return "Out of memory";
    case 13: return "Permission denied";
    case 17: return "File exists";
    case 22: return "Invalid argument";
    case 28: return "No space left on device";
    case 38: return "Function not implemented";
    default: return "Unknown error";
    }
}

unsigned long long strtoull(const char *s, char **end, int base)
{
    unsigned long long v = 0;
    while (*s == ' ' || *s == '\t') ++s;
    if (*s == '+') ++s;
    if ((base == 0 || base == 16) && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) { base = 16; s += 2; }
    else if (base == 0) base = 10;
    for (;;) {
        int d;
        if (*s >= '0' && *s <= '9') d = *s - '0';
        else if (*s >= 'a' && *s <= 'f') d = *s - 'a' + 10;
        else if (*s >= 'A' && *s <= 'F') d = *s - 'A' + 10;
        else break;
        if (d >= base) break;
        v = v * (unsigned long long)base + (unsigned long long)d;
        ++s;
    }
    if (end) *end = (char *)s;
    return v;
}

double strtod(const char *s, char **end)
{
    double v = 0, frac = 0.1;
    int neg = 0, any = 0;
    while (*s == ' ' || *s == '\t') ++s;
    if (*s == '-') { neg = 1; ++s; } else if (*s == '+') ++s;
    while (*s >= '0' && *s <= '9') { v = v * 10 + (*s - '0'); ++s; any = 1; }
    if (*s == '.') {
        ++s;
        while (*s >= '0' && *s <= '9') { v += (*s - '0') * frac; frac *= 0.1; ++s; any = 1; }
    }
    if (any && (*s == 'e' || *s == 'E')) {
        int en = 0, es = 0;
        ++s;
        if (*s == '-') { es = 1; ++s; } else if (*s == '+') ++s;
        while (*s >= '0' && *s <= '9') { en = en * 10 + (*s - '0'); ++s; }
        while (en-- > 0) v = es ? v / 10.0 : v * 10.0;
    }
    if (end) *end = (char *)s;
    return neg ? -v : v;
}

double ldexp(double x, int e)
{
    if (e > 0) while (e-- > 0) x *= 2.0;
    else while (e++ < 0) x /= 2.0;
    return x;
}

long double ldexpl(long double x, int e)
{
    return (long double)ldexp((double)x, e);
}

static long bs_civil_from_days(long z)
{
    (void)z;
    return 0;
}

struct tm bs_tm;
struct tm *localtime(const time_t *t)
{
    long days, rem, y;
    unsigned m, d;
    time_t v = t ? *t : time(0);
    days = (long)(v / 86400);
    rem = (long)(v % 86400);
    if (rem < 0) { rem += 86400; --days; }
    bs_tm.tm_hour = (int)(rem / 3600);
    bs_tm.tm_min = (int)((rem % 3600) / 60);
    bs_tm.tm_sec = (int)(rem % 60);
    zz:
    ;
    {
        long z = days + 719468L;
        long era = (z >= 0 ? z : z - 146096) / 146097;
        unsigned doe = (unsigned)(z - era * 146097);
        unsigned yoe = (doe - doe / 1460u + doe / 36524u - doe / 146096u) / 365u;
        unsigned doy = doe - (365u * yoe + yoe / 4u - yoe / 100u);
        unsigned mp = (5u * doy + 2u) / 153u;
        d = doy - (153u * mp + 2u) / 5u + 1u;
        m = mp + (mp < 10u ? 3u : (unsigned)-9);
        y = (long)yoe + era * 400 + (m <= 2u);
    }
    (void)bs_civil_from_days(0);
    bs_tm.tm_year = (int)(y - 1900);
    bs_tm.tm_mon = (int)m - 1;
    bs_tm.tm_mday = (int)d;
    bs_tm.tm_wday = (int)((days + 4) % 7);
    if (bs_tm.tm_wday < 0) bs_tm.tm_wday += 7;
    bs_tm.tm_yday = 0;
    bs_tm.tm_isdst = 0;
    return &bs_tm;
}

struct tm *gmtime(const time_t *t) { return localtime(t); }

int execvp(const char *file, char *const argv[])
{
    char line[512];
    size_t o = 0;
    int i;
    line[0] = 0;
    for (i = 0; argv && argv[i]; ++i) {
        if (i) { if (o + 1 < sizeof(line)) line[o++] = ' '; }
        for (size_t k = 0; argv[i][k] && o + 1 < sizeof(line); ++k)
            line[o++] = argv[i][k];
    }
    line[o] = 0;
    (void)file;
    return (int)bs_exec(line) < 0 ? -1 : 0;
}

FILE *freopen(const char *path, const char *mode, FILE *f)
{
    if (f && f != stdin && f != stdout && f != stderr) fclose(f);
    return fopen(path, mode);
}

void *mmap(void *addr, size_t len, int prot, int flags, int fd, long off)
{
    (void)addr; (void)prot; (void)flags; (void)fd; (void)off;
    {
        size_t pages = (len + 4095u) / 4096u;
        if (!pages) pages = 1;
        return bs_alloc_pages((unsigned)pages);
    }
}

int munmap(void *addr, size_t len) { (void)addr; (void)len; return 0; }
int mprotect(void *addr, size_t len, int prot) { (void)addr; (void)len; (void)prot; return 0; }
void *dlopen(const char *f, int m) { (void)f; (void)m; return 0; }
void *dlsym(void *h, const char *s) { (void)h; (void)s; return 0; }
int dlclose(void *h) { (void)h; return 0; }
char *dlerror(void) { return "no dynamic loader"; }
sighandler_t signal(int s, sighandler_t h) { (void)s; (void)h; return 0; }
int raise(int s) { (void)s; return 0; }
int gettimeofday(struct timeval *tv, void *tz) { (void)tz; if (tv) { tv->tv_sec = (long)(bs_uptime_ms() / 1000); tv->tv_usec = 0; } return 0; }
int utime(const char *p, const struct utimbuf *u) { (void)p; (void)u; return 0; }
pid_t wait(int *st) { (void)st; return -1; }
DIR *opendir(const char *p) { (void)p; return 0; }
struct dirent *readdir(DIR *d) { (void)d; return 0; }
int closedir(DIR *d) { (void)d; return 0; }
char *basename(char *p) { char *s = p; if (!p) return (char *)"."; for (; *p; ++p) if (*p == '/') s = p + 1; return s; }
char *dirname(char *p) { static char dot[2] = "."; char *s = 0; if (!p) return dot; for (char *q = p; *q; ++q) if (*q == '/') s = q; if (!s) return dot; if (s == p) s[1] = 0; else *s = 0; return p; }

char *realpath(const char *path, char *resolved)
{
    char norm[128];
    if (!path) return 0;
    path_resolve(path, norm, sizeof(norm));
    if (resolved) { strcpy(resolved, norm); return resolved; }
    return strdup(norm);
}

float strtof(const char *s, char **end) { return (float)strtod(s, end); }
long double strtold(const char *s, char **end) { return (long double)strtod(s, end); }
