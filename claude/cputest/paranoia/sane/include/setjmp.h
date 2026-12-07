#ifndef SANE_SETJMP_H
#define SANE_SETJMP_H
typedef long jmp_buf[13];
int setjmp(jmp_buf env);
void longjmp(jmp_buf env, int val) __attribute__((noreturn));
#endif
