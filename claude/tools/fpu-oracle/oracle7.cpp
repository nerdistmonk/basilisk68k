// Host oracle for fputest6 part 2 (SNaN stores, INEX1, exact tiny FS/FD). fs-uae SoftFloat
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
	if (f & float_flag_decimal) fpsr |= 0x0100;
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
// fs-uae fp_to_pack (fpp_softfloat.cpp), without the normalize
static floatx80 to_pack(uint32_t *wrd) {
	if (((wrd[0] >> 16) & 0x7fff) == 0x7fff) return X(wrd[0], wrd[1], wrd[2]);
	if (!(wrd[0] & 0xf) && !wrd[1] && !wrd[2]) return X(wrd[0] & 0x80000000, 0, 0);
	uint32_t pack_exp = (wrd[0] >> 16) & 0xFFF, pack_int = wrd[0] & 0xF, pack_se = (wrd[0] >> 30) & 1, pack_sm = (wrd[0] >> 31) & 1;
	uint64_t pack_frac = ((uint64_t)wrd[1] << 32) | wrd[2];
	int32_t exp = 0; int64_t mant;
	for (int i = 0; i < 3; i++) { exp *= 10; exp += (pack_exp >> (8 - i * 4)) & 0xF; }
	if (pack_se) exp = -exp;
	exp -= 16;
	if (exp < 0) { exp = -exp; pack_se = 1; }
	mant = pack_int;
	for (int i = 0; i < 16; i++) { mant *= 10; mant += (pack_frac >> (60 - i * 4)) & 0xF; }
	floatx80 f; f.high = exp & 0x3FFF; f.high |= pack_se ? 0x4000 : 0; f.high |= pack_sm ? 0x8000 : 0; f.low = mant;
	return floatdecimal_to_floatx80(f, &fs);
}
static void pin(const char *n, uint32_t a, uint32_t b, uint32_t c, uint32_t cr = 0, bool add = false) {
	mode(cr); fpsr = 0; uint32_t w[3] = {a, b, c};
	floatx80 r = to_pack(w);
	r = add ? floatx80_add(X(0x3fff0000,0x80000000,0), r, &fs) : floatx80_move(r, &fs);
	status(); cc(r); pr(n, r);
}
// FMOVE.X/.P to memory: the condition codes are left alone
static void xout(const char *n, floatx80 a) {
	mode(0); fpsr = 0; floatx80 r = floatx80_to_floatx80(a, &fs); status(); pr(n, r);
}
static void pout(const char *n, floatx80 a) {
	mode(0); fpsr = 0; int32_t k = 17; floatx80 r = floatx80_to_floatdecimal(a, &k, &fs); status(); pr(n, r);
}
// op at precision c, FPSR from it; result shown as the double FMOVE.D stores
static void tsd(const char *n, op2 f, floatx80 a, floatx80 b, uint32_t c, bool one = false) {
	mode(c); fpsr = 0; floatx80 r = one ? floatx80_move(a, &fs) : f(a, b, &fs); status(); cc(r);
	uint32_t keep = fpsr; mode(0); uint64_t d = floatx80_to_float64(r, &fs); fpsr = keep;
	printf("%-30s %08x %08x %08x %08x   (x %04x %016llx)\n", n, fpsr, (uint32_t)(d >> 32), (uint32_t)d, 0, r.high, (unsigned long long)r.low);
}
static floatx80 p2(int e) { return X((uint32_t)(0x3fff + e) << 16, 0x80000000, 0); }
int main() {
	xout("FMOVE.X -SNaN out", X(0xffff0000,0xa0000000,0));
	xout("FMOVE.X SNaN low bit out", X(0x7fff0000,0,1));
	pout("FMOVE.P -SNaN out", X(0xffff0000,0xa0000000,0));
	pin("FMOVE.P 0.1", 0x40010001, 0, 0);
	pin("FMOVE.P 1.5", 0x00000001, 0x50000000, 0);
	pin("FADD.P 0.1 to 1", 0x40010001, 0, 0, 0, true);
	pin("FMOVE.P 0.1 RZ", 0x40010001, 0, 0, 0x10);
	tsd("FSMUL 2^-70*2^-70", floatx80_mul, p2(-70), p2(-70), 0x40);
	tsd("FDDIV 2^-1000/2^60", floatx80_div, p2(-1000), p2(60), 0x80);
	tsd("FSMOVE 2^-140", 0, p2(-140), p2(0), 0x40, true);
	return 0;
}
