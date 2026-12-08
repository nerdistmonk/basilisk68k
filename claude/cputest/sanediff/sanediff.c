/*
 * SANE differential test: calls the ROM's SANE packages (FP68K, Pack 4, and
 * Elems68K, Pack 5) over a grid of inputs, rounding modes and precisions,
 * and records every result exactly, with the condition codes the call left
 * and SANE's environment word afterwards. Run on one machine with the JIT
 * off and on (and on the other ROM), the records must match bit for bit,
 * apart from known differences. Build with build.sh; read with sanediff.py.
 *
 * Results block (NewPtr'd, found by its tag): 0 'B68KSDIF', 8 status ('RUN ',
 * then 'DON1'; the host writes 'GO!!'), 12 record count, 16 record size,
 * then the records from offset 32. A record (RECSZ bytes):
 *   0 test (T_*), 1 environment index (0-11: direction * 3 + precision),
 *   2 input i, 3 input j or small argument index, 4 CCR after the call,
 *   6 environment word after the call, 8 payload (26 bytes: the result).
 */

#include "inputs.h"

typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned long u32;

#define RECSZ	36
#define MAXREC	60000

/* Operand formats (bits 13-11 of the opword) */
#define FFEXT	0x0000
#define FFDBL	0x0800
#define FFSGL	0x1000
#define FFINT	0x2000
#define FFLNG	0x2800
#define FFCOMP	0x3000

/* FP68K */
#define FOADD	0x0000
#define FOSETENV 0x0001
#define FOSUB	0x0002
#define FOGETENV 0x0003
#define FOMUL	0x0004
#define FODIV	0x0006
#define FOCMP	0x0008
#define FOD2B	0x0009
#define FOCPX	0x000A
#define FOB2D	0x000B
#define FOREM	0x000C
#define FONEG	0x000D
#define FOZ2X	0x000E
#define FOABS	0x000F
#define FOX2Z	0x0010
#define FOCPYSGN 0x0011
#define FOSQRT	0x0012
#define FONEXT	0x0013
#define FORTI	0x0014
#define FOTTI	0x0016
#define FOSCALB	0x0018
#define FOLOGB	0x001A
#define FOCLASS	0x001C

/* Elems68K */
#define FOLNX	0x0000
#define FOLOG2X	0x0002
#define FOLN1X	0x0004
#define FOLOG21X 0x0006
#define FOEXPX	0x0008
#define FOEXP2X	0x000A
#define FOEXP1X	0x000C
#define FOEXP21X 0x000E
#define FOXPWRI	0x8010
#define FOXPWRY	0x8012
#define FOCOMPOUND 0xC014
#define FOANNUITY 0xC016
#define FOSINX	0x0018
#define FOCOSX	0x001A
#define FOTANX	0x001C
#define FOATANX	0x001E
#define FORANDX	0x0020

/* Tests, as recorded (sanediff.py has the same list) */
enum {
	T_ADD, T_SUB, T_MUL, T_DIV, T_REM, T_CMP, T_CPX, T_CPYSGN, T_NEXT,
	T_SQRT, T_RTI, T_TTI, T_NEG, T_ABS, T_LOGB, T_CLASS,
	T_X2I, T_X2L, T_X2C, T_X2S, T_X2D, T_I2X, T_L2X, T_C2X, T_S2X, T_D2X,
	T_SCALB, T_B2D, T_D2B,
	T_LN, T_LOG2, T_LN1, T_LOG21, T_EXP, T_EXP2, T_EXP1, T_EXP21, T_SIN, T_COS, T_TAN, T_ATAN, T_RAND,
	T_XPWRI, T_XPWRY, T_COMPOUND, T_ANNUITY
};

struct block {
	char tag[8];
	volatile char status[4];
	u32 count;
	u32 recsz;
	u32 pad[3];
	u8 rec[MAXREC][RECSZ];
};

static struct block *blk;
static u16 cur_env;

static u16 fp1(void *dst, u16 op)
{
	u16 ccr;
	__asm__ volatile(
		"move.l	%1,-(%%sp)\n\t"
		"move.w	%2,-(%%sp)\n\t"
		".short	0xA9EB\n\t"
		"move.w	%%ccr,%0"
		: "=d"(ccr) : "a"(dst), "d"(op) : "d0", "d1", "a0", "a1", "cc", "memory");
	return ccr;
}

static u16 fp2(const void *src, void *dst, u16 op)
{
	u16 ccr;
	__asm__ volatile(
		"move.l	%1,-(%%sp)\n\t"
		"move.l	%2,-(%%sp)\n\t"
		"move.w	%3,-(%%sp)\n\t"
		".short	0xA9EB\n\t"
		"move.w	%%ccr,%0"
		: "=d"(ccr) : "a"(src), "a"(dst), "d"(op) : "d0", "d1", "a0", "a1", "cc", "memory");
	return ccr;
}

/* FOREM: also returns the low bits of the quotient in d0 */
static u16 fp2q(const void *src, void *dst, u16 op, u16 *quo)
{
	u16 ccr, q;
	__asm__ volatile(
		"move.l	%2,-(%%sp)\n\t"
		"move.l	%3,-(%%sp)\n\t"
		"move.w	%4,-(%%sp)\n\t"
		".short	0xA9EB\n\t"
		"move.w	%%ccr,%0\n\t"
		"move.w	%%d0,%1"
		: "=d"(ccr), "=d"(q) : "a"(src), "a"(dst), "d"(op) : "d0", "d1", "a0", "a1", "cc", "memory");
	*quo = q;
	return ccr;
}

/* FOB2D: decform, source, destination */
static u16 fp3(const void *a, const void *b, void *c, u16 op)
{
	u16 ccr;
	__asm__ volatile(
		"move.l	%1,-(%%sp)\n\t"
		"move.l	%2,-(%%sp)\n\t"
		"move.l	%3,-(%%sp)\n\t"
		"move.w	%4,-(%%sp)\n\t"
		".short	0xA9EB\n\t"
		"move.w	%%ccr,%0"
		: "=d"(ccr) : "a"(a), "a"(b), "a"(c), "d"(op) : "d0", "d1", "a0", "a1", "cc", "memory");
	return ccr;
}

static u16 el1(void *x, u16 op)
{
	u16 ccr;
	__asm__ volatile(
		"move.l	%1,-(%%sp)\n\t"
		"move.w	%2,-(%%sp)\n\t"
		".short	0xA9EC\n\t"
		"move.w	%%ccr,%0"
		: "=d"(ccr) : "a"(x), "d"(op) : "d0", "d1", "a0", "a1", "cc", "memory");
	return ccr;
}

static u16 el2(const void *src, void *dst, u16 op)
{
	u16 ccr;
	__asm__ volatile(
		"move.l	%1,-(%%sp)\n\t"
		"move.l	%2,-(%%sp)\n\t"
		"move.w	%3,-(%%sp)\n\t"
		".short	0xA9EC\n\t"
		"move.w	%%ccr,%0"
		: "=d"(ccr) : "a"(src), "a"(dst), "d"(op) : "d0", "d1", "a0", "a1", "cc", "memory");
	return ccr;
}

/* Compound and annuity: rate, periods, result */
static u16 el3(const void *r, const void *n, void *x, u16 op)
{
	u16 ccr;
	__asm__ volatile(
		"move.l	%1,-(%%sp)\n\t"
		"move.l	%2,-(%%sp)\n\t"
		"move.l	%3,-(%%sp)\n\t"
		"move.w	%4,-(%%sp)\n\t"
		".short	0xA9EC\n\t"
		"move.w	%%ccr,%0"
		: "=d"(ccr) : "a"(r), "a"(n), "a"(x), "d"(op) : "d0", "d1", "a0", "a1", "cc", "memory");
	return ccr;
}

static void copy(void *d, const void *s, int n)
{
	u8 *dd = d;
	const u8 *ss = s;
	while (n--)
		*dd++ = *ss++;
}

static void zero(void *d, int n)
{
	u8 *dd = d;
	while (n--)
		*dd++ = 0;
}

/* Environment index 0-11: rounding direction (nearest, up, down, toward zero) * 3
   + precision (extended, double, single); flags clear, halts off */
static void set_env(int e)
{
	u16 w = (u16)(((e / 3) << 13) | ((e % 3) << 5));
	cur_env = (u16)e;
	fp1(&w, FOSETENV);
}

static void record(int t, int i, int j, u16 ccr, const void *payload, int n)
{
	u16 env;
	u8 *r;
	fp1(&env, FOGETENV);
	if (blk->count >= MAXREC)
		return;
	r = blk->rec[blk->count++];
	zero(r, RECSZ);
	r[0] = (u8)t;
	r[1] = (u8)cur_env;
	r[2] = (u8)i;
	r[3] = (u8)j;
	r[4] = (u8)(ccr >> 8);
	r[5] = (u8)ccr;
	r[6] = (u8)(env >> 8);
	r[7] = (u8)env;
	copy(r + 8, payload, n > 26 ? 26 : n);
}

typedef struct { u16 w[5]; } ext;

static void binary(int t, u16 op, int e, int i, int j)
{
	ext d, s;
	u16 ccr;
	copy(&d, in_x[i], 10);
	copy(&s, in_x[j], 10);
	set_env(e);
	if (t == T_REM) {
		u8 p[12];
		u16 q;
		ccr = fp2q(&s, &d, op, &q);
		copy(p, &d, 10);
		p[10] = (u8)(q >> 8);
		p[11] = (u8)q;
		record(t, i, j, ccr, p, 12);
		return;
	}
	ccr = fp2(&s, &d, op);
	record(t, i, j, ccr, &d, 10);
}

static void unary(int t, u16 op, int e, int i)
{
	ext d;
	u16 ccr;
	copy(&d, in_x[i], 10);
	set_env(e);
	ccr = fp1(&d, op);
	record(t, i, 0, ccr, &d, 10);
}

static const u16 z_fmt[5] = { FFINT, FFLNG, FFCOMP, FFSGL, FFDBL };

/* Conversions out of extended in each format, then back from the result */
static void convert(int e, int i)
{
	int f;
	for (f = 0; f < 5; f++) {
		ext s, d;
		u8 z[8];
		u16 ccr;
		copy(&s, in_x[i], 10);
		zero(z, 8);
		set_env(e);
		ccr = fp2(&s, z, (u16)(FOX2Z | z_fmt[f]));
		record(T_X2I + f, i, 0, ccr, z, 8);
		zero(&d, 10);
		set_env(e);
		ccr = fp2(z, &d, (u16)(FOZ2X | z_fmt[f]));
		record(T_I2X + f, i, 0, ccr, &d, 10);
	}
}

static void classify(int e, int i)
{
	ext s;
	short c = 0x5555;
	u16 ccr;
	copy(&s, in_x[i], 10);
	set_env(e);
	ccr = fp2(&s, &c, (u16)(FOCLASS | FFEXT));
	record(T_CLASS, i, 0, ccr, &c, 2);
}

static const short scal_n[8] = { -16384, -100, -1, 0, 1, 100, 16384, 32767 };

/* Decimal conversion: float style with 1, 5, 10 and 19 digits, fixed with 0, 2 and 10;
   then back to extended */
static const short dec_style[7] = { 0, 0, 0, 0, 1, 1, 1 };
static const short dec_digits[7] = { 1, 5, 10, 19, 0, 2, 10 };

static void decimal(int e, int i)
{
	int k;
	for (k = 0; k < 7; k++) {
		short form[16];
		u8 dec[32];
		ext s, d;
		u16 ccr;
		zero(form, sizeof(form));
		form[0] = dec_style[k];
		form[1] = dec_digits[k];
		copy(&s, in_x[i], 10);
		zero(dec, sizeof(dec));
		set_env(e);
		ccr = fp3(form, &s, dec, FOB2D);
		record(T_B2D, i, k, ccr, dec, 26);
		zero(&d, 10);
		set_env(e);
		ccr = fp2(dec, &d, (u16)(FOD2B | FFEXT));
		record(T_D2B, i, k, ccr, &d, 10);
	}
}

static const u16 el_op[13] = { FOLNX, FOLOG2X, FOLN1X, FOLOG21X, FOEXPX, FOEXP2X, FOEXP1X, FOEXP21X,
	FOSINX, FOCOSX, FOTANX, FOATANX, FORANDX };
static const short pwr_i[7] = { -3, -1, 0, 1, 2, 3, 10 };

static void run(void)
{
	static const u16 bin_op[9] = { FOADD, FOSUB, FOMUL, FODIV, FOREM, FOCMP, FOCPX, FOCPYSGN, FONEXT };
	static const u16 un_op[6] = { FOSQRT, FORTI, FOTTI, FONEG, FOABS, FOLOGB };
	int i, j, k, e;

	/* Every pair, default environment */
	for (k = 0; k < 9; k++)
		for (i = 0; i < NIN; i++)
			for (j = 0; j < NIN; j++)
				binary(T_ADD + k, bin_op[k], 0, i, j);
	/* Add, subtract, multiply and divide in every direction and precision */
	for (e = 1; e < 12; e++)
		for (k = 0; k < 4; k++)
			for (i = 0; i < NSUB; i++)
				for (j = 0; j < NSUB; j++)
					binary(T_ADD + k, bin_op[k], e, in_sub[i], in_sub[j]);
	/* One-operand operations and conversions in every direction and precision */
	for (e = 0; e < 12; e++)
		for (i = 0; i < NIN; i++) {
			for (k = 0; k < 6; k++)
				unary(T_SQRT + k, un_op[k], e, i);
			classify(e, i);
			convert(e, i);
		}
	for (i = 0; i < NIN; i++)
		for (k = 0; k < 8; k++) {
			ext d;
			short n = scal_n[k];
			u16 ccr;
			copy(&d, in_x[i], 10);
			set_env(0);
			ccr = fp2(&n, &d, (u16)(FOSCALB | FFINT));
			record(T_SCALB, i, k, ccr, &d, 10);
		}
	/* Decimal and elementary functions in each rounding direction */
	for (e = 0; e < 12; e += 3)
		for (i = 0; i < NIN; i++) {
			decimal(e, i);
			for (k = 0; k < 13; k++) {
				ext d;
				u16 ccr;
				copy(&d, in_x[i], 10);
				set_env(e);
				ccr = el1(&d, el_op[k]);
				record(T_LN + k, i, 0, ccr, &d, 10);
			}
		}
	for (i = 0; i < NIN; i++) {
		for (k = 0; k < 7; k++) {
			ext d;
			short n = pwr_i[k];
			u16 ccr;
			copy(&d, in_x[i], 10);
			set_env(0);
			ccr = el2(&n, &d, FOXPWRI);
			record(T_XPWRI, i, k, ccr, &d, 10);
		}
		for (j = 0; j < NIN; j++) {
			ext d, y;
			u16 ccr;
			copy(&d, in_x[i], 10);
			copy(&y, in_x[j], 10);
			set_env(0);
			ccr = el2(&y, &d, FOXPWRY);
			record(T_XPWRY, i, j, ccr, &d, 10);
		}
	}
	for (i = 0; i < NSUB; i++)
		for (j = 0; j < NSUB; j++)
			for (k = 0; k < 2; k++) {
				ext r, n, x;
				u16 ccr;
				copy(&r, in_x[in_sub[i]], 10);
				copy(&n, in_x[in_sub[j]], 10);
				zero(&x, 10);
				set_env(0);
				ccr = el3(&r, &n, &x, k ? FOANNUITY : FOCOMPOUND);
				record(k ? T_ANNUITY : T_COMPOUND, in_sub[i], in_sub[j], ccr, &x, 10);
			}
	set_env(0);
}

static void *NewPtrSysClear(u32 size)
{
	void *p;
	__asm__ volatile(
		"move.l	%1,%%d0\n\t"
		".short	0xA71E\n\t"		/* _NewPtrSysClear: the system heap grows as needed */
		"move.l	%%a0,%0"
		: "=g"(p) : "g"(size) : "d0", "d1", "a0", "a1", "cc", "memory");
	return p;
}

int main(void)
{
	u32 deadline;
	blk = NewPtrSysClear(sizeof(struct block));
	if (!blk)
		return 1;
	blk->recsz = RECSZ;
	blk->status[0] = 'R'; blk->status[1] = 'U'; blk->status[2] = 'N'; blk->status[3] = ' ';
	/* 'B68K' 'SDIF', written at run time so the tag is not in the code */
	blk->tag[0] = 'B'; blk->tag[1] = '6'; blk->tag[2] = '8'; blk->tag[3] = 'K';
	blk->tag[4] = 'S'; blk->tag[5] = 'D'; blk->tag[6] = 'I'; blk->tag[7] = 'F';
	run();
	blk->status[0] = 'D'; blk->status[1] = 'O'; blk->status[2] = 'N'; blk->status[3] = '1';
	deadline = *(volatile u32 *)0x16a + 3600;
	while (!(blk->status[0] == 'G' && blk->status[1] == 'O') && *(volatile u32 *)0x16a < deadline)
		;
	return 0;
}
