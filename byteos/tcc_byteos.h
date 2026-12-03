#ifndef BYTEOS_TCC_OUT_H
#define BYTEOS_TCC_OUT_H
#include <stddef.h>

/* 1 = писать .byte (по умолчанию), 0 = ELF (--elf). */
extern int bs_byte_mode;
/* Каталог из --cd (пусто = текущий). */
extern char bs_cd[128];

/* Собрать <basename(src)>.byte в bs_cd. */
void byteos_make_outname(char *dst, size_t cap, const char *src);

/* ELF -> PBYTE v2 + плоский образ в out_path. 0 = успех. */
int byteos_wrap_elf(const char *elf_path, const char *out_path);
#endif
