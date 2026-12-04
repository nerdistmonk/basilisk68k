// Host oracle for fputest6 (condition codes of signed NaN results). fs-uae SoftFloat
// with fs-uae's FPSR rules.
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
static floatx80 mv(floatx80 a, float_status *s) { return floatx80_move(a, s); }
static floatx80 fadd(floatx80 a, floatx80 b, float_status *s) { return floatx80_add(a, b, s); }
int main() {
	floatx80 one = X(0x3fff0000,0x80000000,0);
	floatx80 qn = X(0x7fff0000,0xc0000000,0), mqn = X(0xffff0000,0xc0000000,0);
	floatx80 msn = X(0xffff0000,0xa0000000,0);
	t1("FMOVE -QNaN", mv, mqn);
	t1("FMOVE +QNaN", mv, qn);
	t1("FMOVE -SNaN", mv, msn);
	t2("FADD -QNaN to 1", fadd, one, mqn);
	t1("FNEG +QNaN", floatx80_neg, qn);
	t1("FNEG -QNaN", floatx80_neg, mqn);
	t1("FABS -QNaN", floatx80_abs, mqn);
	t1("FSIN -QNaN", floatx80_sin, mqn);
	t1("FSQRT -QNaN", floatx80_sqrt, mqn);
	t1("FTST -QNaN", floatx80_tst, mqn);
	return 0;
}
