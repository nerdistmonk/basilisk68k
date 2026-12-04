// dh <seed> <count>: checks our packed decimal conversions (src/uae_cpu/fpu/decimal.cpp, used
// as the fpu_ieee.cpp wrappers use it) against fs-uae's SoftFloat on random inputs, in all four
// rounding modes. Prints the first few differences, then the totals. bad_in should be 0.
// bad_out is not 0: our FMOVE.P out uses Motorola's ILOG estimate (bindec.sa A3/A13), an approved
// departure from fs-uae (completed.md, packed decimal), so about 0.35% of outputs differ, mostly
// k-factor 1 values fs-uae rounds wrong, plus a stale INEX2 fs-uae keeps from a discarded try.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <initializer_list>
#include "softfloat.h"
static float_status fs;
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
static void from_pack(floatx80 a, int kfactor, uint32_t *wrd) {
	floatx80 f = floatx80_to_floatdecimal(a, &kfactor, &fs);
	if ((f.high & 0x7FFF) == 0x7FFF) { wrd[0] = (uint32_t)(f.high << 16); wrd[1] = f.low >> 32; wrd[2] = (uint32_t)f.low; return; }
	uint32_t exponent = f.high & 0x3FFF; uint64_t significand = f.low, pack_frac = 0, digit; uint32_t pack_int = 0, pack_exp = 0, pack_exp4 = 0;
	int len = kfactor;
	while (len > 0) { len--; digit = significand % 10; significand /= 10; if (len == 0) pack_int = (uint32_t)digit; else pack_frac |= digit << (64 - len * 4); }
	len = 4;
	while (len > 0) { len--; digit = exponent % 10; exponent /= 10; if (len == 0) pack_exp4 = (uint32_t)digit; else pack_exp |= digit << (12 - len * 4); }
	wrd[0] = pack_exp << 16 | pack_exp4 << 12 | pack_int | (f.high & 0x4000 ? 0x40000000 : 0) | (f.high & 0x8000 ? 0x80000000 : 0);
	wrd[1] = pack_frac >> 32; wrd[2] = (uint32_t)pack_frac;
}

#include <random>
#include "src/uae_cpu/fpu/decimal.cpp"
// replicas of the fpu_ieee.cpp wrappers' finite paths
static void my_in(uint32_t wrd1, uint32_t wrd2, uint32_t wrd3, int mode, uint32_t *o, bool &inexact) {
	int32_t exp = 0;
	for (int i = 24; i >= 16; i -= 4) exp = exp * 10 + ((wrd1 >> i) & 0xf);
	if (wrd1 & 0x40000000) exp = -exp;
	exp -= 16;
	uint64_t mant = wrd1 & 0xf, frac = ((uint64_t)wrd2 << 32) | wrd3;
	for (int i = 60; i >= 0; i -= 4) mant = mant * 10 + ((frac >> i) & 0xf);
	int32_t zExp; uint64_t zSig;
	decimal::to_extended(wrd1 >> 31, exp < 0, exp < 0 ? -exp : exp, mant, mode, &zExp, &zSig, inexact);
	o[0] = (wrd1 & 0x80000000) | ((uint32_t)zExp << 16); o[1] = zSig >> 32; o[2] = (uint32_t)zSig;
}
static void my_out(uint32_t w1, uint32_t w2, uint32_t w3, int k, int mode, uint32_t *wrd, bool &operr, bool &inexact) {
	wrd[0] = w1 & 0x80000000; wrd[1] = wrd[2] = 0;
	int32_t aExp = (w1 >> 16) & 0x7fff; uint64_t aSig = ((uint64_t)w2 << 32) | w3;
	if (aExp == 0) { int shift = __builtin_clzll(aSig); aSig <<= shift; aExp = -shift; }
	uint64_t digits; int32_t ilog;
	decimal::from_extended(w1 >> 31, aExp, aSig, &k, mode, &digits, &ilog, operr, inexact);
	uint64_t pack_frac = 0;
	for (int len = k; len > 0; ) { len--; uint32_t digit = (uint32_t)(digits % 10); digits /= 10;
		if (len == 0) wrd[0] |= digit; else pack_frac |= (uint64_t)digit << (64 - len * 4); }
	wrd[1] = pack_frac >> 32; wrd[2] = (uint32_t)pack_frac;
	if (ilog < 0) wrd[0] |= 0x40000000;
	uint32_t exp = (uint32_t)(ilog < 0 ? -ilog : ilog);
	wrd[0] |= (exp / 1000 % 10) << 12;
	wrd[0] |= (((exp / 100 % 10) << 8) | ((exp / 10 % 10) << 4) | (exp % 10)) << 16;
}
int main(int argc, char **argv) {
	if (argc != 3) { fprintf(stderr, "usage: dh <seed> <count>\n"); return 1; }
	std::mt19937_64 r(atoi(argv[1])); long n = atol(argv[2]); long bad_in = 0, bad_out = 0;
	for (long i = 0; i < n; i++) {
		int m = (int)(r() & 3); uint32_t cr = (uint32_t)m << 4;
		// input
		uint32_t w[3]; w[0] = (uint32_t)(r() & 0xc0000000); 
		uint32_t e = (uint32_t)(r() % 1000); if (i % 5 == 0) e = (uint32_t)(r() % 40);
		w[0] |= ((e / 100) << 24) | ((e / 10 % 10) << 20) | ((e % 10) << 16);
		w[0] |= (uint32_t)(r() % 10); w[1] = w[2] = 0;
		int nd = (int)(r() % 17);
		for (int d = 0; d < 16; d++) { uint32_t dg = d < nd ? (uint32_t)(r() % 10) : 0; if (i % 97 == 0) dg = (uint32_t)(r() & 15);
			if (d < 8) w[1] |= dg << (28 - d * 4); else w[2] |= dg << (60 - d * 4 - 32); }
		if (i % 89 == 0) w[0] |= (uint32_t)(r() & 0x3000f000);
		if (!((w[0] & 0xf) || w[1] || w[2])) w[0] |= 1;
		mode(cr); fs.float_exception_flags = 0; floatx80 f = to_pack(w);
		bool in1 = (fs.float_exception_flags & float_flag_decimal) != 0;
		uint32_t o[3]; bool myin1 = false; my_in(w[0], w[1], w[2], m, o, myin1);
		if (o[0] != (uint32_t)f.high << 16 || o[1] != (uint32_t)(f.low >> 32) || o[2] != (uint32_t)f.low || in1 != myin1) {
			if (bad_in++ < 5) printf("IN  m%d %08x %08x %08x fsuae %04x %016llx %d mine %08x %08x %08x %d\n", m, w[0], w[1], w[2], f.high, (unsigned long long)f.low, in1, o[0], o[1], o[2], myin1);
		}
		// output
		uint64_t sig = r() | 0x8000000000000000ULL; int32_t ex = (int32_t)(r() % 32766) + 1;
		if (i % 3 == 0) ex = 16383 + (int32_t)(r() % 200) - 100;
		if (i % 7 == 0) sig &= ~((1ULL << (r() % 63)) - 1);
		uint32_t sg = (uint32_t)(r() & 1) << 15;
		floatx80 a; a.high = (uint16_t)(sg | ex); a.low = sig;
		uint32_t w1 = (sg << 16) | ((uint32_t)ex << 16), w2 = sig >> 32, w3 = (uint32_t)sig;
		if (i % 11 == 0) { uint64_t ds = sig >> (1 + r() % 63); a.high = (uint16_t)sg; a.low = ds; w1 = sg << 16; w2 = (uint32_t)(ds >> 32); w3 = (uint32_t)ds; }
		int k = (int)(r() & 127); if (k & 64) k -= 128; if (i % 2) k = (int)(r() % 37) - 18;
		mode(cr); fs.float_exception_flags = 0; uint32_t fw[3]; from_pack(a, k, fw);
		bool fop = (fs.float_exception_flags & float_flag_invalid) != 0, fin = (fs.float_exception_flags & float_flag_inexact) != 0;
		uint32_t mw[3]; bool mop = false, min = false; my_out(w1, w2, w3, k, m, mw, mop, min);
		if (fw[0] != mw[0] || fw[1] != mw[1] || fw[2] != mw[2] || fop != mop || fin != min) {
			if (bad_out++ < 5) printf("OUT m%d %04x %016llx k%d fsuae %08x %08x %08x %d%d mine %08x %08x %08x %d%d\n", m, a.high, (unsigned long long)a.low, k, fw[0], fw[1], fw[2], fop, fin, mw[0], mw[1], mw[2], mop, min);
		}
	}
	printf("n %ld bad_in %ld bad_out %ld\n", n, bad_in, bad_out);
}
