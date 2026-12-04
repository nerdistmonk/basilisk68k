// Host oracle: runs fputest4 cases through fs-uae's 68k SoftFloat and applies
// fs-uae's FPSR rules (fpp.cpp fpsr_clear_status/fpsr_make_status/updateaccrued).
#include <cstdio>
#include <cstdint>
#include "softfloat.h"
static float_status fs;
static uint32_t fpsr;
static void mode(uint32_t c) {
	fs = float_status();
	set_float_detect_tininess(float_tininess_before_rounding, &fs);
	int p = c & 0xc0;
	set_floatx80_rounding_precision(p == 0x40 ? 32 : p == 0 ? 80 : 64, &fs);
	int m = c & 0x30;
	set_float_rounding_mode(m == 0 ? float_round_nearest_even : m == 0x10 ? float_round_to_zero :
		m == 0x20 ? float_round_down : float_round_up, &fs);
}
static floatx80 X(uint32_t a, uint32_t b, uint32_t c) { floatx80 f; f.high = a >> 16; f.low = ((uint64_t)b << 32) | c; return f; }
static void status() {
	uint8_t f = fs.float_exception_flags;
	if (f & float_flag_signaling) fpsr |= 0x4000;
	if (f & float_flag_invalid) fpsr |= 0x2000;
	if (f & float_flag_divbyzero) fpsr |= 0x0400;
	if (f & float_flag_overflow) fpsr |= 0x1000;
	if (f & float_flag_underflow) fpsr |= 0x0800;
	if (f & float_flag_inexact) fpsr |= 0x0200;
	if (fpsr & 0x1000) fpsr |= 0x40;
	if (fpsr & 0x1300) fpsr |= 0x08;
	if (fpsr & 0xe000) fpsr |= 0x80;
	if ((fpsr & 0x0800) && (fpsr & 0x0200)) fpsr |= 0x20;
	if (fpsr & 0x0400) fpsr |= 0x10;
}
static void cc(floatx80 r) {
	fpsr &= 0x00ffffff;
	int e = r.high & 0x7fff; bool s = r.high & 0x8000;
	if (s) fpsr |= 0x08000000;
	if (e == 0x7fff && (r.low << 1)) fpsr |= 0x01000000;
	else if (e == 0 && r.low == 0) fpsr |= 0x04000000;
	else if (e == 0x7fff) fpsr |= 0x02000000;
}
static void pr(const char *n, floatx80 r) {
	printf("%-30s %08x %08x %08x %08x\n", n, fpsr, (uint32_t)r.high << 16, (uint32_t)(r.low >> 32), (uint32_t)r.low);
}
typedef floatx80 (*op2)(floatx80, floatx80, float_status *);
typedef floatx80 (*op1)(floatx80, float_status *);
static void t2(const char *n, op2 f, floatx80 a, floatx80 b, uint32_t c = 0) {
	mode(c); fpsr = 0; floatx80 r = f(a, b, &fs); status(); cc(r); pr(n, r);
}
static void t1(const char *n, op1 f, floatx80 a, uint32_t c = 0) {
	mode(c); fpsr = 0; floatx80 r = f(a, &fs); status(); cc(r); pr(n, r);
}
static void ti(const char *n, int sz, floatx80 a, uint32_t c = 0) {
	mode(c); fpsr = 0; uint32_t v;
	if (sz == 4) v = floatx80_to_int32(a, &fs);
	else if (sz == 2) v = (uint16_t)floatx80_to_int16(a, &fs);
	else v = (uint8_t)floatx80_to_int8(a, &fs);
	status(); printf("%-30s %08x %08x %08x %08x\n", n, fpsr, v, 0, 0);
}
static void tq(const char *n, bool rem, floatx80 a, floatx80 b) {
	mode(0); fpsr = 0; uint64_t q = 0; flag s = 0;
	floatx80 r = rem ? floatx80_rem(a, b, &q, &s, &fs) : floatx80_mod(a, b, &q, &s, &fs);
	status(); cc(r); fpsr |= ((s ? 0x80 : 0) | (q & 0x7f)) << 16; pr(n, r);
}
static void ts(const char *n, int sz, floatx80 a, uint32_t c = 0) {
	mode(c); fpsr = 0; uint32_t h, l = 0;
	if (sz == 4) h = floatx80_to_float32(a, &fs);
	else { uint64_t v = floatx80_to_float64(a, &fs); h = v >> 32; l = (uint32_t)v; }
	status(); printf("%-30s %08x %08x %08x %08x\n", n, fpsr, h, l, 0);
}
static floatx80 sub_(floatx80 a, floatx80 b, float_status *s) { return floatx80_sub(a, b, s); }
static floatx80 mv(floatx80 a, float_status *s) { return floatx80_move(a, s); }
int main() {
	floatx80 zero = X(0,0,0), nzero = X(0x80000000,0,0), one = X(0x3fff0000,0x80000000,0), mone = X(0xbfff0000,0x80000000,0);
	floatx80 two = X(0x40000000,0x80000000,0), three = X(0x40000000,0xc0000000,0), inf = X(0x7fff0000,0,0), ninf = X(0xffff0000,0,0);
	floatx80 p25 = X(0x40000000,0xa0000000,0), m25 = X(0xc0000000,0xa0000000,0), p35 = X(0x40000000,0xe0000000,0);
	floatx80 qn1 = X(0x7fff0000,0xc0000000,0x11111111), qn2 = X(0x7fff0000,0xc0000000,0x22222222);
	t2("1/0", floatx80_div, one, zero);
	t2("-1/0", floatx80_div, mone, zero);
	t2("0/0", floatx80_div, zero, zero);
	t1("sqrt(-1)", floatx80_sqrt, mone);
	t2("+inf + -inf", floatx80_add, inf, ninf);
	t2("0 * inf", floatx80_mul, zero, inf);
	t2("1/3", floatx80_div, one, three);
	t2("2^16383*2 overflow", floatx80_mul, X(0x7ffe0000,0x80000000,0), two);
	t2("tiny*2^-10 underflow", floatx80_mul, X(0x00010000,0x80000000,1), X(0x3ff50000,0x80000000,0));
	printf("(1/0 then 1+1 skipped)\n");
	t1("FMOVE.X SNaN load", mv, X(0x7fff0000,0xa0000000,0));
	t2("NaN1 + NaN2 -> dest", floatx80_add, qn1, qn2);
	t2("1 + NaN2 -> src", floatx80_add, one, qn2);
	t2("SNaN3 + NaN2 -> dest quiet", floatx80_add, X(0x7fff0000,0x80000000,0x33333333), qn2);
	ti("FMOVE.L 2.5 RN", 4, p25); ti("FMOVE.L 3.5 RN", 4, p35); ti("FMOVE.L -2.5 RN", 4, m25);
	ti("FMOVE.L -2.5 RZ", 4, m25, 0x10); ti("FMOVE.L 2.5 RM", 4, p25, 0x20); ti("FMOVE.L 2.5 RP", 4, p25, 0x30);
	ti("FMOVE.L -2.5 RM", 4, m25, 0x20);
	ti("FMOVE.L 3e9", 4, X(0x401e0000,0xb2d05e00,0)); ti("FMOVE.L -3e9", 4, X(0xc01e0000,0xb2d05e00,0));
	ti("FMOVE.W 40000", 2, X(0x400e0000,0x9c400000,0)); ti("FMOVE.B 200", 1, X(0x40060000,0xc8000000,0));
	ti("FMOVE.B -200", 1, X(0xc0060000,0xc8000000,0)); ti("FMOVE.L +inf", 4, inf);
	ti("FMOVE.L qNaN", 4, X(0x7fff0000,0xc1234567,0x89abcdef));
	t1("FINT -0.4 RN", floatx80_round_to_int, X(0xbffd0000,0xcccccccc,0xcccccccd));
	t1("FINT 2.5 RN", floatx80_round_to_int, p25);
	t1("FINT 2.5 RP", floatx80_round_to_int, p25, 0x30);
	t1("FINTRZ -2.5", floatx80_round_to_int_toward_zero, m25);
	t2("1+2^-60 extended", floatx80_add, one, X(0x3fc30000,0x80000000,0));
	t2("1+2^-30 single", floatx80_add, one, X(0x3fe10000,0x80000000,0), 0x40);
	t2("1+2^-60 double", floatx80_add, one, X(0x3fc30000,0x80000000,0), 0x80);
	t2("1/3 RZ", floatx80_div, one, three, 0x10);
	t2("-1/3 RP", floatx80_div, mone, three, 0x30);
	t2("-1/3 RM", floatx80_div, mone, three, 0x20);
	t2("1-1 RM = -0", sub_, one, one, 0x20);
	t2("FSGLMUL 2^100*2^100", floatx80_sglmul, X(0x40630000,0x80000000,0), X(0x40630000,0x80000000,0));
	t2("FSGLMUL (1+2^-20)^2", floatx80_sglmul, X(0x3fff0000,0x80000800,0), X(0x3fff0000,0x80000800,0));
	t2("FSGLDIV 1/3", floatx80_sgldiv, one, three);
	printf("(FMOVECR skipped: table)\n");
	floatx80 twelve = X(0x40020000,0xc0000000,0);
	t1("FGETEXP 12", floatx80_getexp, twelve); t1("FGETMAN 12", floatx80_getman, twelve);
	t1("FGETMAN -0", floatx80_getman, nzero); t1("FGETEXP -0", floatx80_getexp, nzero);
	t1("FGETEXP +inf", floatx80_getexp, inf); t1("FGETMAN +inf", floatx80_getman, inf);
	t2("FSCALE 2^16000 by 1000", floatx80_scale, X(0x7e7f0000,0x80000000,0), X(0x40080000,0xfa000000,0));
	t2("FSCALE 1 by -16500", floatx80_scale, one, X(0xc00d0000,0x80e80000,0));
	t2("FSCALE 1.5 by 3", floatx80_scale, X(0x3fff0000,0xc0000000,0), three);
	floatx80 seven = X(0x40010000,0xe0000000,0), p80 = X(0x404f0000,0x80000000,0);
	tq("FMOD 7,2", false, seven, two); tq("FREM 7,2", true, seven, two);
	tq("FMOD -7,2", false, X(0xc0010000,0xe0000000,0), two); tq("FREM 5,2", true, X(0x40010000,0xa0000000,0), two);
	tq("FREM 3,2", true, three, two); tq("FMOD 6,2", false, X(0x40010000,0xc0000000,0), two);
	tq("FMOD 2^80,3", false, p80, three); tq("FREM 2^80,3", true, p80, three);
	printf("-- flag checks\n");
	ts("FMOVE.S 1/3", 4, X(0x3ffd0000,0xaaaaaaaa,0xaaaaaaab));
	ts("FMOVE.S 2^200", 4, X(0x40c70000,0x80000000,0));
	ts("FMOVE.D 2^-1050", 8, X(0x3be50000,0x80000000,0));
	ts("FMOVE.S SNaN", 4, X(0x7fff0000,0xa0000000,0));
	tq("FMOD 1,0", false, one, zero);
	t1("FLOGN 0", floatx80_logn, zero);
	{ mode(0); fpsr = 0; floatx80 r = floatx80_cmp(one, X(0x3fb90000,0x80000000,0), &fs); status(); cc(r); printf("%-30s %08x\n", "FCMP 1,2^-70 (cc only)", fpsr); }
	t1("FMOVE.X denormal", mv, X(0,0x00400000,0));
	t2("FMUL max*1.5 inexact ovfl", floatx80_mul, X(0x7ffe0000,0xffffffff,0xffffffff), X(0x3fff0000,0xc0000000,0));
	mode(0); fpsr = 0; floatx80 r = floatx80_cmp(inf, inf, &fs); status(); cc(r);
	printf("%-30s %08x\n", "FCMP +inf,+inf (cc only)", fpsr);
}
