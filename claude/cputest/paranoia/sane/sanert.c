/*
 * Runtime for the SANE build of Kahan's Paranoia (see ../build-sane.sh).
 *
 * paranoia.c is compiled with -msoft-float, so GCC turns every double
 * operation into a call to a libgcc routine (__adddf3, __ltdf2, ...). This
 * file supplies those routines, and the math functions Paranoia calls, as
 * calls to the Mac's SANE packages: FP68K (_FP68K, Pack 4) for arithmetic,
 * comparison, conversion and square root, and Elems68K (_Elems68K, Pack 5)
 * for log and pow. That is what MPW SC's code does when it is built without
 * -mc68881, so the arithmetic runs through SANE's 68k code. Nothing here uses
 * the FPU, and this file itself does no floating-point arithmetic in C.
 *
 * Each operation converts its double operands to extended, works in
 * extended (SANE's default precision), and rounds the result to double.
 *
 * There is no C library. printf formats numbers with SANE's binary to
 * decimal conversion and writes only to the results block below, which the
 * host reads from emulator memory (../paranoia.py), as with the FPU build:
 *   0 tag 'B68KPARA', 8 status ('RUN ', then 'DON1'; the host writes 'GO!!',
 *   or 'ABRT' to stop a run that hangs), 12 text length,
 *   16 ErrCnt[4] (failures, serious defects, defects, flaws), 32 the text.
 * After 'ABRT', the next SANE call or printf ends the run, so the Mac can
 * still be shut down from the menu.
 */

#include <stdarg.h>
#include <setjmp.h>
#include <stdio.h>

#define TEXT_MAX 65536

struct results {
	char tag[8];
	volatile char status[4];
	long length;
	long errcnt[4];
	char text[TEXT_MAX];
};

static struct results res;
static jmp_buf stop_buf;

extern int ErrCnt[4];
int paranoia_main(void);

FILE *stdout;

/* ---- SANE calls ---- */

typedef struct { unsigned short w[5]; } extended80;

/* Operand formats (bits 13-11 of the opword) */
#define FFEXT	0x0000
#define FFDBL	0x0800
#define FFSGL	0x1000
#define FFLNG	0x2800
#define FFCOMP	0x3000

/* FP68K operations */
#define FOADD		0x0000
#define FOSUB		0x0002
#define FOMUL		0x0004
#define FODIV		0x0006
#define FOCMP		0x0008
#define FOZ2X		0x000E
#define FOX2Z		0x0010
#define FOSQRT		0x0012
#define FORTI		0x0014
#define FOTTI		0x0016
#define FOSETENV	0x0001
#define FOGETENV	0x0003
#define FOB2D		0x000B
#define FONEG		0x000D
#define FOABS		0x000F

/* Elems68K operations */
#define FOLNX		0x0000
#define FOXPWRY		0x8012

static void poll_stop(void)
{
	if (res.status[0] == 'A' && res.status[1] == 'B' && res.status[2] == 'R' && res.status[3] == 'T')
		longjmp(stop_buf, 1);
}

/* dst = dst op src; for conversions, src and dst as the opword's format says */
static void fp68k2(const void *src, void *dst, unsigned short op)
{
	__asm__ volatile(
		"move.l	%0,-(%%sp)\n\t"
		"move.l	%1,-(%%sp)\n\t"
		"move.w	%2,-(%%sp)\n\t"
		".short	0xA9EB"
		: : "a"(src), "a"(dst), "d"(op) : "d0", "d1", "a0", "a1", "cc", "memory");
}

static void fp68k1(void *dst, unsigned short op)
{
	__asm__ volatile(
		"move.l	%0,-(%%sp)\n\t"
		"move.w	%1,-(%%sp)\n\t"
		".short	0xA9EB"
		: : "a"(dst), "d"(op) : "d0", "d1", "a0", "a1", "cc", "memory");
}

static void elems1(void *dst, unsigned short op)
{
	__asm__ volatile(
		"move.l	%0,-(%%sp)\n\t"
		"move.w	%1,-(%%sp)\n\t"
		".short	0xA9EC"
		: : "a"(dst), "d"(op) : "d0", "d1", "a0", "a1", "cc", "memory");
}

static void elems2(const void *src, void *dst, unsigned short op)
{
	__asm__ volatile(
		"move.l	%0,-(%%sp)\n\t"
		"move.l	%1,-(%%sp)\n\t"
		"move.w	%2,-(%%sp)\n\t"
		".short	0xA9EC"
		: : "a"(src), "a"(dst), "d"(op) : "d0", "d1", "a0", "a1", "cc", "memory");
}

/* Compares dst with src (FOCMP). Returns 0 equal, -1 less, 1 greater, 2 unordered. */
static int fp68k_cmp(const void *src, void *dst, unsigned short fmt)
{
	unsigned char eq, lt, un;
	__asm__ volatile(
		"move.l	%3,-(%%sp)\n\t"
		"move.l	%4,-(%%sp)\n\t"
		"move.w	%5,-(%%sp)\n\t"
		".short	0xA9EB\n\t"
		"seq	%0\n\t"
		"smi	%1\n\t"
		"svs	%2"
		: "=d"(eq), "=d"(lt), "=d"(un)
		: "a"(src), "a"(dst), "d"((unsigned short)(FOCMP | fmt))
		: "d0", "d1", "a0", "a1", "cc", "memory");
	if (un)
		return 2;
	if (eq)
		return 0;
	return lt ? -1 : 1;
}

static extended80 d2x(const double *d)
{
	extended80 x;
	fp68k2(d, &x, FOZ2X | FFDBL);
	return x;
}

static double x2d(const extended80 *x)
{
	double d;
	fp68k2(x, &d, FOX2Z | FFDBL);
	return d;
}

static double arith(double a, double b, unsigned short op)
{
	poll_stop();
	extended80 x = d2x(&a);
	fp68k2(&b, &x, op | FFDBL);
	return x2d(&x);
}

static int cmp(double a, double b)
{
	poll_stop();
	extended80 x = d2x(&a);
	return fp68k_cmp(&b, &x, FFDBL);
}

/* ---- libgcc soft-float routines ---- */

double __adddf3(double a, double b) { return arith(a, b, FOADD); }
double __subdf3(double a, double b) { return arith(a, b, FOSUB); }
double __muldf3(double a, double b) { return arith(a, b, FOMUL); }
double __divdf3(double a, double b) { return arith(a, b, FODIV); }

double __negdf2(double a)
{
	poll_stop();
	extended80 x = d2x(&a);
	fp68k1(&x, FONEG);
	return x2d(&x);
}

/* The return value's sign is what the compiler tests; unordered must fail the test. */
int __eqdf2(double a, double b) { return cmp(a, b) != 0; }
int __nedf2(double a, double b) { return cmp(a, b) != 0; }
int __ltdf2(double a, double b) { int c = cmp(a, b); return c == 2 ? 1 : c; }
int __ledf2(double a, double b) { int c = cmp(a, b); return c == 2 ? 1 : c; }
int __gtdf2(double a, double b) { int c = cmp(a, b); return c == 2 ? -1 : c; }
int __gedf2(double a, double b) { int c = cmp(a, b); return c == 2 ? -1 : c; }
int __cmpdf2(double a, double b) { int c = cmp(a, b); return c == 2 ? 1 : c; }
int __unorddf2(double a, double b) { return cmp(a, b) == 2; }

double __floatsidf(long i)
{
	poll_stop();
	extended80 x;
	fp68k2(&i, &x, FOZ2X | FFLNG);
	return x2d(&x);
}

double __floatunsidf(unsigned long u)
{
	poll_stop();
	long comp[2] = { 0, (long)u };
	extended80 x;
	fp68k2(comp, &x, FOZ2X | FFCOMP);
	return x2d(&x);
}

/* C conversions truncate: FOTTI first, then the conversion is exact. */
long __fixdfsi(double a)
{
	poll_stop();
	extended80 x = d2x(&a);
	long i;
	fp68k1(&x, FOTTI);
	fp68k2(&x, &i, FOX2Z | FFLNG);
	return i;
}

unsigned long __fixunsdfsi(double a)
{
	poll_stop();
	extended80 x = d2x(&a);
	long comp[2];
	fp68k1(&x, FOTTI);
	fp68k2(&x, comp, FOX2Z | FFCOMP);
	return (unsigned long)comp[1];
}

double __extendsfdf2(float f)
{
	poll_stop();
	extended80 x;
	fp68k2(&f, &x, FOZ2X | FFSGL);
	return x2d(&x);
}

float __truncdfsf2(double a)
{
	poll_stop();
	extended80 x = d2x(&a);
	float f;
	fp68k2(&x, &f, FOX2Z | FFSGL);
	return f;
}

/* ---- math functions ---- */

double fabs(double a)
{
	poll_stop();
	extended80 x = d2x(&a);
	fp68k1(&x, FOABS);
	return x2d(&x);
}

double sqrt(double a)
{
	poll_stop();
	extended80 x = d2x(&a);
	fp68k1(&x, FOSQRT);
	return x2d(&x);
}

/* Round to integral value with the rounding direction set downward, then restore the environment */
double floor(double a)
{
	poll_stop();
	extended80 x = d2x(&a);
	short env, down;
	fp68k1(&env, FOGETENV);
	down = (short)((env & ~0x6000) | 0x4000);
	fp68k1(&down, FOSETENV);
	fp68k1(&x, FORTI);
	fp68k1(&env, FOSETENV);
	return x2d(&x);
}

double log(double a)
{
	poll_stop();
	extended80 x = d2x(&a);
	elems1(&x, FOLNX);
	return x2d(&x);
}

double pow(double a, double b)
{
	poll_stop();
	extended80 x = d2x(&a), y = d2x(&b);
	elems2(&y, &x, FOXPWRY);
	return x2d(&x);
}

/* ---- C library pieces ---- */

void *memcpy(void *dst, const void *src, unsigned long n)
{
	char *d = dst;
	const char *s = src;
	while (n--)
		*d++ = *s++;
	return dst;
}

void *memset(void *dst, int c, unsigned long n)
{
	char *d = dst;
	while (n--)
		*d++ = (char)c;
	return dst;
}

static unsigned long str_len(const char *s)
{
	unsigned long n = 0;
	while (s[n])
		n++;
	return n;
}

int fflush(FILE *f)
{
	(void)f;
	return 0;
}

void exit(int status)
{
	(void)status;
	longjmp(stop_buf, 2);
}

/* ---- printf ---- */

struct decform { char style; char unused; short digits; };
struct decimal { char sgn; char unused; short exp; unsigned char len; char text[20]; char unused2; };

/* SANE binary to decimal: FLOAT style gives "digits" significant digits, FIXED style "digits" after the point */
static void to_decimal(double d, int fixed, int digits, struct decimal *dec)
{
	struct decform form;
	form.style = (char)fixed;
	form.unused = 0;
	form.digits = (short)digits;
	memset(dec, 0, sizeof(*dec));
	__asm__ volatile(
		"move.l	%0,-(%%sp)\n\t"
		"move.l	%1,-(%%sp)\n\t"
		"move.l	%2,-(%%sp)\n\t"
		"move.w	%3,-(%%sp)\n\t"
		".short	0xA9EB"
		: : "a"(&form), "a"(&d), "a"(dec), "d"((unsigned short)(FOB2D | FFDBL))
		: "d0", "d1", "a0", "a1", "cc", "memory");
}

struct out { char *p; int n; int max; };

static void put(struct out *o, char c)
{
	if (o->n < o->max)
		o->p[o->n] = c;
	o->n++;
}

static void puts_n(struct out *o, const char *s, int n)
{
	while (n-- > 0)
		put(o, *s++);
}

static int fmt_int(char *buf, long v)
{
	char tmp[12];
	int n = 0, k = 0;
	unsigned long u = v < 0 ? 0UL - (unsigned long)v : (unsigned long)v;
	do {
		tmp[n++] = (char)('0' + u % 10);
		u /= 10;
	} while (u);
	if (v < 0)
		buf[k++] = '-';
	while (n)
		buf[k++] = tmp[--n];
	return k;
}

/* Digits d[0..n-1] with the point after "point" digits (point may be <= 0 or > n), "frac" digits after it */
static int fmt_fixed(char *buf, const char *d, int n, int point, int frac, int trim)
{
	int k = 0, i;
	if (point <= 0)
		buf[k++] = '0';
	for (i = 0; i < point; i++)
		buf[k++] = i < n ? d[i] : '0';
	if (frac > 0) {
		int start = k;
		buf[k++] = '.';
		for (i = 0; i < frac; i++) {
			int j = point + i;
			buf[k++] = (j >= 0 && j < n) ? d[j] : '0';
		}
		if (trim) {
			while (k > start + 1 && buf[k - 1] == '0')
				k--;
			if (k == start + 1)
				k = start;
		}
	}
	return k;
}

static int fmt_exp(char *buf, const char *d, int n, int x, int frac, int trim)
{
	int k = fmt_fixed(buf, d, n, 1, frac, trim);
	buf[k++] = 'e';
	buf[k++] = x < 0 ? '-' : '+';
	if (x < 0)
		x = -x;
	if (x >= 100)
		buf[k++] = (char)('0' + x / 100);
	buf[k++] = (char)('0' + x / 10 % 10);
	buf[k++] = (char)('0' + x % 10);
	return k;
}

/* %e, %f and %g of a double; returns the length in buf */
static int fmt_double(char *buf, double v, char conv, int prec)
{
	struct decimal dec;
	char d[24];
	int k = 0, n, x;

	if (prec < 0)
		prec = 6;
	if (conv == 'g' && prec == 0)
		prec = 1;
	if (prec > 19)
		prec = 19;
	if (conv == 'f')
		to_decimal(v, 1, prec, &dec);
	else
		to_decimal(v, 0, conv == 'e' ? prec + 1 : prec, &dec);
	if (dec.sgn)
		buf[k++] = '-';
	n = dec.len > 20 ? 20 : dec.len;
	memcpy(d, dec.text, (unsigned long)n);
	if (n > 0 && (d[0] == 'I' || d[0] == 'N')) {
		memcpy(buf + k, d[0] == 'I' ? "inf" : "nan", 3);
		return k + 3;
	}
	if (n == 0 || d[0] == '0') {	/* zero */
		d[0] = '0';
		n = 1;
		dec.exp = 0;
	}
	x = dec.exp + n - 1;	/* decimal exponent of the first digit */
	if (n == 1 && d[0] == '0')
		x = 0;
	if (conv == 'f')
		return k + fmt_fixed(buf + k, d, n, x + 1, prec, 0);
	if (conv == 'e')
		return k + fmt_exp(buf + k, d, n, x, prec, 0);
	if (x < -4 || x >= prec)
		return k + fmt_exp(buf + k, d, n, x, prec - 1, 1);
	return k + fmt_fixed(buf + k, d, n, x + 1, prec - 1 - x, 1);
}

static void format(struct out *o, const char *fmt, va_list ap)
{
	char buf[64];
	for (; *fmt; fmt++) {
		if (*fmt != '%') {
			put(o, *fmt);
			continue;
		}
		fmt++;
		int left = 0, width = 0, prec = -1, len;
		const char *s = buf;
		if (*fmt == '-') {
			left = 1;
			fmt++;
		}
		while (*fmt >= '0' && *fmt <= '9')
			width = width * 10 + (*fmt++ - '0');
		if (*fmt == '.') {
			prec = 0;
			fmt++;
			while (*fmt >= '0' && *fmt <= '9')
				prec = prec * 10 + (*fmt++ - '0');
		}
		if (*fmt == 'l')
			fmt++;
		switch (*fmt) {
		case 'd':
			len = fmt_int(buf, va_arg(ap, int));
			break;
		case 's':
			s = va_arg(ap, const char *);
			len = (int)str_len(s);
			break;
		case 'e': case 'f': case 'g':
			len = fmt_double(buf, va_arg(ap, double), *fmt, prec);
			break;
		case '%':
			buf[0] = '%';
			len = 1;
			break;
		default:
			buf[0] = '%';
			buf[1] = *fmt;
			len = 2;
			break;
		}
		if (!left)
			while (width-- > len)
				put(o, ' ');
		puts_n(o, s, len);
		if (left)
			while (width-- > len)
				put(o, ' ');
		if (!*fmt)
			break;
	}
}

int printf(const char *fmt, ...)
{
	poll_stop();
	struct out o;
	o.p = res.text + res.length;
	o.n = 0;
	o.max = (int)(TEXT_MAX - 1 - res.length);
	va_list ap;
	va_start(ap, fmt);
	format(&o, fmt, ap);
	va_end(ap);
	res.length += o.n < o.max ? o.n : o.max;
	return o.n;
}

/* ---- main ---- */

static void self_check(void)
{
	volatile double one = 1.0, two = 2.0, three = 3.0, four = 4.0, ten = 10.0, m15 = -1.5;
	volatile double e;
	printf("SANE self-check (expected values in brackets):\n");
	printf("  1+2 = %g [3]  2*3 = %g [6]  1/4 = %g [0.25]  1-10 = %g [-9]  -(-1.5) = %g [1.5]\n",
		one + two, two * three, one / four, one - ten, -m15);
	printf("  sqrt(2) = %.17e [1.41421356237309515e+00]\n", sqrt(two));
	printf("  pow(2,3) = %g [8]  pow(3,2) = %g [9]  log(1) = %g [0]  floor(-1.5) = %g [-2]  fabs(-1.5) = %g [1.5]\n",
		pow(two, three), pow(three, two), log(one), floor(m15), fabs(m15));
	printf("  (int)-1.5 = %d [-1]  (double)7 = %g [7]  (double)3000000000u = %.10g [3000000000]\n",
		(int)m15, (double)(int)7, (double)3000000000u);
	printf("  1<2 %d [1]  2<1 %d [0]  1==1 %d [1]  1!=2 %d [1]  2>=2 %d [1]  1>2 %d [0]\n",
		one < two, two < one, one == one, one != two, two >= two, one > two);
	e = one / (one - one);
	printf("  1/0 = %g [inf]  0/0 = %g [nan]  1/inf = %g [0]  %%f of 2: %f [2.000000]\n\n",
		e, (one - one) / (one - one), one / e, two);
}

int main(void)
{
	/* Built at run time so that the tag is not also in the code */
	volatile unsigned long one = 1;
	unsigned long t0 = 0x4236384a + one, t1 = 0x50415240 + one;	/* "B68K" "PARA" */
	memcpy((char *)res.status, "RUN ", 4);
	memcpy(res.tag, &t0, 4);
	memcpy(res.tag + 4, &t1, 4);

	int why = setjmp(stop_buf);
	if (why == 0) {
		printf("SANE build: every floating-point operation calls FP68K or Elems68K\n\n");
		self_check();
		paranoia_main();
	} else {
		/* printf would poll the stop flag again */
		memcpy((char *)res.status, "RUN ", 4);
		printf(why == 1 ? "\n\n*** Stopped by the host (ABRT) ***\n" : "\n\n*** exit() called ***\n");
	}

	for (int i = 0; i < 4; i++)
		res.errcnt[i] = ErrCnt[i];
	memcpy((char *)res.status, "DON1", 4);

	/* Wait up to 60 seconds for the host to read the results */
	volatile unsigned long *ticks = (volatile unsigned long *)0x16A;
	unsigned long until = *ticks + 3600;
	while (res.status[0] != 'G' && *ticks < until)
		;
	return 0;
}
