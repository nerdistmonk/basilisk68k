/*
 * Wrapper for Kahan's Paranoia (paranoia.c, unchanged) as a Mac OS 7 app.
 *
 * Paranoia uses the FPU's default extended rounding precision, so results
 * inside an expression keep 11 more bits than a double and are rounded twice.
 * ParanoiaDouble (PARA_DOUBLE) sets FPCR to round every result to double.
 * sqrt() below replaces the C library's, which is done in software, so that
 * Paranoia's square root tests check the FPU's FSQRT.
 *
 * paranoia.c is compiled with printf renamed to para_printf, which writes to
 * the Retro68 console window and also keeps a copy in the results block
 * below. The host finds the block by its tag in emulator memory
 * (paranoia.py), as with the other test apps:
 *   0 tag 'B68KPARA', 8 status ('RUN ', then 'DON1'; the host writes 'GO!!'),
 *   12 text length, 16 ErrCnt[4] (failures, serious defects, defects, flaws),
 *   32 the report text.
 */

#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <Events.h>
#include <OSUtils.h>

#define TEXT_MAX 65536

struct results {
	char tag[8];
	volatile char status[4];
	long length;
	long errcnt[4];
	char text[TEXT_MAX];
};

static struct results res;

extern int ErrCnt[4];
int paranoia_main(void);

double sqrt(double x)
{
	double r;
	__asm__("fsqrt.x %1,%0" : "=f"(r) : "f"(x));
	return r;
}

int para_printf(const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	int n = vprintf(fmt, ap);
	va_end(ap);
	va_start(ap, fmt);
	long room = TEXT_MAX - 1 - res.length;
	if (room > 0) {
		int m = vsnprintf(res.text + res.length, room + 1, fmt, ap);
		if (m > 0)
			res.length += m < room ? m : room;
	}
	va_end(ap);
	return n;
}

int main(void)
{
	// Built at run time so that the tag is not also in the code
	volatile unsigned long one = 1;
	unsigned long t0 = 0x4236384a + one, t1 = 0x50415240 + one;	// "B68K" "PARA"
	memcpy((char *)res.status, "RUN ", 4);
	memcpy(res.tag, &t0, 4);
	memcpy(res.tag + 4, &t1, 4);

#ifdef PARA_DOUBLE
	__asm__ volatile("fmove.l %0,%%fpcr" : : "d"(0x80));	// double precision, round to nearest
	para_printf("FPCR rounding precision: double\n\n");
#else
	para_printf("FPCR rounding precision: extended (default)\n\n");
#endif
	paranoia_main();

	for (int i = 0; i < 4; i++)
		res.errcnt[i] = ErrCnt[i];
	memcpy((char *)res.status, "DON1", 4);
	printf("\nFinished. Click the mouse or press a key to quit.\n");
	fflush(stdout);

	EventRecord ev;
	FlushEvents(everyEvent, 0);
	while (memcmp((char *)res.status, "GO!!", 4) != 0) {
		if (Button() || GetNextEvent(keyDownMask | mDownMask, &ev))
			break;
		SystemTask();
	}
	return 0;
}
