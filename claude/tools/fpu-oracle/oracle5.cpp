// Host oracle for fputest5 (rounding precision and mode). fs-uae SoftFloat with
// fs-uae's FPSR rules; rc() adds the manual's range control (M68000PRM 3.5.2).
#include <cstdio>
#include <cstdint>
#include <initializer_list>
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
static void ts(const char *n, int sz, floatx80 a, uint32_t c = 0) {
	mode(c); fpsr = 0; uint32_t h, l = 0;
	if (sz == 4) h = floatx80_to_float32(a, &fs);
	else { uint64_t v = floatx80_to_float64(a, &fs); h = v >> 32; l = (uint32_t)v; }
	status(); printf("%-30s %08x %08x %08x %08x\n", n, fpsr, h, l, 0);
}
static floatx80 mv(floatx80 a, float_status *s) { return floatx80_move(a, s); }
// result of op at precision c, then range-controlled to single/double (flags: none added)
static floatx80 rc(floatx80 r, uint32_t c) {
	uint8_t f = fs.float_exception_flags;
	floatx80 o = (c & 0xc0) == 0x40 ? float32_to_floatx80(floatx80_to_float32(r, &fs), &fs)
		: float64_to_floatx80(floatx80_to_float64(r, &fs), &fs);
	printf("   (range-controlled flags would add %02x)\n", fs.float_exception_flags & ~f);
	return o;
}
static void t2r(const char *n, op2 f, floatx80 a, floatx80 b, uint32_t c) {
	mode(c); fpsr = 0; floatx80 r = rc(f(a, b, &fs), c); status(); cc(r); pr(n, r);
}
static void t1r(const char *n, op1 f, floatx80 a, uint32_t c) {
	mode(c); fpsr = 0; floatx80 r = rc(f(a, &fs), c); status(); cc(r); pr(n, r);
}
static void tq2(const char *n, bool rem, floatx80 a, floatx80 b, uint32_t c) {
	mode(c); fpsr = 0; uint64_t q = 0; flag s = 0;
	floatx80 r = rem ? floatx80_rem(a, b, &q, &s, &fs) : floatx80_mod(a, b, &q, &s, &fs);
	status(); cc(r); fpsr |= ((s ? 0x80 : 0) | (q & 0x7f)) << 16; pr(n, r);
}
int main() {
	floatx80 one = X(0x3fff0000,0x80000000,0), two = X(0x40000000,0x80000000,0), three = X(0x40000000,0xc0000000,0);
	floatx80 mone = X(0xbfff0000,0x80000000,0), half = X(0x3ffe0000,0x80000000,0);
	floatx80 third = X(0x3ffd0000,0xaaaaaaaa,0xaaaaaaab), mthird = X(0xbffd0000,0xaaaaaaaa,0xaaaaaaab);
	const char *m[] = {"RN","RZ","RM","RP"};
	char b[64];
	printf("-- transcendental mode scan (sgl/dbl)\n");
	struct { const char *n; op1 f; floatx80 a; } tr[] = {
		{"FSIN 1", floatx80_sin, one}, {"FCOS 1", floatx80_cos, one}, {"FETOX 1", floatx80_etox, one},
		{"FLOGN 2", floatx80_logn, two}, {"FATAN 1", floatx80_atan, one}, {"FTWOTOX .5", floatx80_twotox, half},
		{"FTENTOX .5", floatx80_tentox, half}, {"FLOG2 3", floatx80_log2, three}, {"FTAN 1", floatx80_tan, one}};
	for (auto &t : tr) for (int p = 0x40; p <= 0x80; p += 0x40) for (int md = 0; md < 4; md++) {
		snprintf(b, sizeof b, "%s %s %s", t.n, p == 0x40 ? "S" : "D", m[md]); t1(b, t.f, t.a, p | md << 4); }
	for (int c : {0x40, 0x70, 0x90}) { mode(c); fpsr = 0; floatx80 co; floatx80 s = floatx80_sincos(one, &co, &fs);
		status(); cc(s); snprintf(b, sizeof b, "FSINCOS 1 %02x sin", c); pr(b, s);
		fpsr = 0; status(); cc(co); snprintf(b, sizeof b, "FSINCOS 1 %02x cos", c); pr(b, co); }
	printf("-- FMOD/FREM/FSCALE/FGETMAN\n");
	tq2("FMOD 1/3,2 S RN", false, third, two, 0x40);
	{ mode(0); floatx80 s73 = floatx80_div(X(0x40010000,0xe0000000,0), three, &fs); pr("7/3 ext", s73);
	tq2("FREM 7/3,2 D RZ", true, s73, two, 0x90);
	tq2("FREM -7/3,2 S RM", true, floatx80_neg(s73, &fs), two, 0x60);
	tq2("FMOD 7/3,2 S RP", false, s73, two, 0x70); }
	t2("FSCALE 1/3 by 2 S RP", floatx80_scale, third, two, 0x70);
	t1("FGETMAN 1/3 S RN", floatx80_getman, third, 0x40);
	t1("FGETMAN 1/3 D RZ", floatx80_getman, third, 0x90);
	printf("-- FSGLDIV/FSGLMUL modes\n");
	t2("FSGLDIV 1/3 RZ", floatx80_sgldiv, one, three, 0x10);
	t2("FSGLDIV -1/3 RM", floatx80_sgldiv, mone, three, 0x20);
	t2("FSGLDIV -1/3 RP", floatx80_sgldiv, mone, three, 0x30);
	floatx80 a20 = X(0x3fff0000,0x80000800,0);
	t2("FSGLMUL (1+2^-20)^2 RP", floatx80_sglmul, a20, a20, 0x30);
	t2("FSGLMUL (1+2^-20)^2 RZ", floatx80_sglmul, a20, a20, 0x10);
	printf("-- stores\n");
	ts("FMOVE.S 1/3 RZ", 4, third, 0x10); ts("FMOVE.S 1/3 RP", 4, third, 0x30);
	ts("FMOVE.S -1/3 RM", 4, mthird, 0x20); ts("FMOVE.S -1/3 RZ", 4, mthird, 0x10);
	ts("FMOVE.D 1/3 RZ", 8, third, 0x10); ts("FMOVE.D 1/3 RP", 8, third, 0x30);
	ts("FMOVE.D -1/3 RM", 8, mthird, 0x20);
	ts("FMOVE.S 2^200 RZ", 4, X(0x40c70000,0x80000000,0), 0x10);
	ts("FMOVE.S -2^200 RP", 4, X(0xc0c70000,0x80000000,0), 0x30);
	ts("FMOVE.S Dn 1/3 RP", 4, third, 0x30);
	printf("-- range control (manual) with FPCR precision\n");
	floatx80 p100 = X(0x40630000,0x80000000,0), m100 = X(0x3f9b0000,0x80000000,0), p600 = X(0x42570000,0x80000000,0);
	floatx80 dn = X(0x3f730000,0x80000800,0);
	t2("FMUL 2^100*2^100 S fs-uae", floatx80_mul, p100, p100, 0x40);
	t2r("FMUL 2^100*2^100 S manual", floatx80_mul, p100, p100, 0x40);
	t2r("FMUL 2^-100*2^-100 S manual", floatx80_mul, m100, m100, 0x40);
	t2r("FMUL 2^600*2^600 D manual", floatx80_mul, p600, p600, 0x80);
	t1("FMOVE (1+2^-20)2^-140 S fs-uae", mv, dn, 0x40);
	t1r("FMOVE (1+2^-20)2^-140 S manual", mv, dn, 0x40);
	printf("-- 040 FS/FD\n");
	t1("FSMOVE 1/3 RN", mv, third, 0x40); t1("FSMOVE 1/3 RZ", mv, third, 0x50);
	t1("FDMOVE 1/3 RP", mv, third, 0xb0); t1("FDMOVE -1/3 RM", mv, mthird, 0xa0);
	floatx80 a24 = X(0x3fff0000,0x80000080,0), a53 = X(0x3fff0000,0x80000000,0x00000400), e70 = X(0x3fb90000,0x80000000,0);
	t2("FSADD 1+2^-24,2^-70", floatx80_add, a24, e70, 0x40);
	t2("FDADD 1+2^-53,2^-70", floatx80_add, a53, e70, 0x80);
	t2("FSSUB 1/3-1 RP", floatx80_sub, third, one, 0x70);
	t2("FDDIV 1/3 RZ", floatx80_div, one, three, 0x90);
	t2("FSDIV -1/3 RM", floatx80_div, mone, three, 0x60);
	t1("FSSQRT 2 RP", floatx80_sqrt, two, 0x70);
	t1("FDSQRT 2 RZ", floatx80_sqrt, two, 0x90);
	t2("FSMUL 1/3*3 RP", floatx80_mul, third, three, 0x70);
	t2("FDMUL 1/3*1/3 RM", floatx80_mul, third, third, 0xa0);
	t1("FSABS -1/3 RZ", floatx80_abs, mthird, 0x50);
	t1("FDNEG 1/3 RM", floatx80_neg, third, 0xa0);
	t2r("FSMUL 2^100*2^100 manual", floatx80_mul, p100, p100, 0x40);
	t1r("FSMOVE (1+2^-20)2^-140 manual", mv, dn, 0x40);
}
