/* byteos/tcc_byteos.c - вывод .byte для ByteOS (ELF -> PBYTE v2).
 *
 * TCC линкует обычный ELF; здесь мы читаем его PT_LOAD-сегменты, складываем
 * плоский образ по базовому адресу (16 ТиБ), дописываем 64-байтный заголовок
 * PBYTE v2 и сохраняем <имя>.byte.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "tcc_byteos.h"

int bs_byte_mode = 1;
char bs_cd[128];

typedef struct {
    unsigned char  e_ident[16];
    unsigned short e_type, e_machine;
    unsigned int   e_version;
    unsigned long  e_entry, e_phoff, e_shoff;
    unsigned int   e_flags;
    unsigned short e_ehsize, e_phentsize, e_phnum, e_shentsize, e_shnum, e_shstrndx;
} Elf64_Ehdr;

typedef struct {
    unsigned int  p_type, p_flags;
    unsigned long p_offset, p_vaddr, p_paddr, p_filesz, p_memsz, p_align;
} Elf64_Phdr;

#define PT_LOAD 1u

static void put16(unsigned char *p, unsigned v) { p[0] = (unsigned char)v; p[1] = (unsigned char)(v >> 8); }
static void put32(unsigned char *p, unsigned long v)
{
    p[0] = (unsigned char)v; p[1] = (unsigned char)(v >> 8);
    p[2] = (unsigned char)(v >> 16); p[3] = (unsigned char)(v >> 24);
}
static void put64(unsigned char *p, unsigned long long v)
{
    put32(p, (unsigned long)v); put32(p + 4, (unsigned long)(v >> 32));
}

static const char *leaf_of(const char *p)
{
    const char *leaf = p;
    for (; p && *p; ++p) if (*p == '/' || *p == '\\') leaf = p + 1;
    return leaf ? leaf : "out";
}

void byteos_make_outname(char *dst, size_t cap, const char *src)
{
    const char *leaf = leaf_of(src);
    char base[64];
    size_t n = 0;
    while (leaf[n] && leaf[n] != '.' && n + 1 < sizeof(base)) { base[n] = leaf[n]; ++n; }
    base[n] = 0;
    if (!base[0]) strcpy(base, "out");
    if (bs_cd[0])
        snprintf(dst, cap, "%s/%s.byte", bs_cd, base);
    else
        snprintf(dst, cap, "%s.byte", base);
}

int byteos_wrap_elf(const char *elf_path, const char *out_path)
{
    FILE *f = fopen(elf_path, "rb");
    unsigned char *img = 0, *elf = 0;
    unsigned char hdr[64];
    long size;
    Elf64_Ehdr eh;
    Elf64_Phdr ph;
    unsigned long long base = 0, end = 0, total;
    unsigned long i;
    unsigned long fnv = 2166136261u;
    const char *leaf;

    if (!f) return -1;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return -1; }
    size = ftell(f);
    if (size < (long)sizeof(eh)) { fclose(f); return -1; }
    if (fseek(f, 0, SEEK_SET) != 0) { fclose(f); free(elf); return -1; }
    elf = (unsigned char *)malloc((size_t)size);
    if (!elf) { fclose(f); return -1; }
    if (fread(elf, 1, (size_t)size, f) != (size_t)size) { fclose(f); free(elf); return -1; }
    fclose(f);

    memcpy(&eh, elf, sizeof(eh));
    if (memcmp(eh.e_ident, "\177ELF", 4) != 0 || eh.e_phnum == 0) { free(elf); return -1; }

    /* 1-й проход: границы образа */
    for (i = 0; i < eh.e_phnum; ++i) {
        memcpy(&ph, elf + eh.e_phoff + i * sizeof(ph), sizeof(ph));
        if (ph.p_type != PT_LOAD || ph.p_memsz == 0) continue;
        if (base == 0 || ph.p_vaddr < base) base = ph.p_vaddr;
        if (ph.p_vaddr + ph.p_memsz > end) end = ph.p_vaddr + ph.p_memsz;
    }
    if (!base || end <= base) { free(elf); return -1; }
    total = end - base;
    img = (unsigned char *)calloc(1, (size_t)total);
    if (!img) { free(elf); return -1; }

    /* 2-й проход: копируем сегменты */
    for (i = 0; i < eh.e_phnum; ++i) {
        memcpy(&ph, elf + eh.e_phoff + i * sizeof(ph), sizeof(ph));
        if (ph.p_type != PT_LOAD || ph.p_filesz == 0) continue;
        if (ph.p_offset + ph.p_filesz > (unsigned long)size) continue;
        memcpy(img + (ph.p_vaddr - base), elf + ph.p_offset, ph.p_filesz);
    }
    free(elf);

    for (i = 0; i < total; ++i) { fnv ^= img[i]; fnv *= 16777619u; }

    leaf = leaf_of(out_path);
    memset(hdr, 0, sizeof(hdr));
    memcpy(hdr, "PBYTE\1\0\0", 8);
    put16(hdr + 8, 64);
    put16(hdr + 10, 0x8664);
    put32(hdr + 12, 0);
    put32(hdr + 16, 64);
    put32(hdr + 20, (unsigned long)total);
    put32(hdr + 24, (unsigned long)total);
    put64(hdr + 28, base);
    put32(hdr + 36, fnv);
    put32(hdr + 40, 2);
    put32(hdr + 44, 0);              /* kind = app */
    strncpy((char *)hdr + 48, leaf, 15);

    {
        FILE *o = fopen(out_path, "wb");
        if (!o) { free(img); return -1; }
        if (fwrite(hdr, 1, 64, o) != 64 || fwrite(img, 1, (size_t)total, o) != (size_t)total) {
            fclose(o); free(img); return -1;
        }
        fclose(o);
    }
    free(img);
    return 0;
}
