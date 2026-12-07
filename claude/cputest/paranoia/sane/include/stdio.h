/* Minimal stdio for the SANE build of Paranoia (see ../sanert.c). */
#ifndef SANE_STDIO_H
#define SANE_STDIO_H
typedef struct sane_file FILE;
extern FILE *stdout;
int printf(const char *fmt, ...);
int fflush(FILE *f);
#endif
