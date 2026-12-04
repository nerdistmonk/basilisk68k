// Compares the interpreter rounding helper design (later ported into fpu_ieee.cpp) with fs-uae SoftFloat
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <cmath>
#include <cfloat>
#include <cfenv>
#include <random>
#include <initializer_list>
#include "softfloat.h"

typedef long double R;
enum { NEAR = 0, ZERO = 0x10, MINF = 0x20, PINF = 0x30 };
enum { OPERR = 0x2000, OVFL = 0x1000, UNFL = 0x0800, DZ = 0x0400, INEX2 = 0x0200 };

static inline void clear_flags(R &a, R &b) { __asm__ __volatile__("" : "+m"(a), "+m"(b) : : "memory"); feclearexcept(FE_ALL_EXCEPT); __asm__ __volatile__("" : "+m"(a), "+m"(b) : : "memory"); }
static inline int get_flags(R &r) { __asm__ __volatile__("" : "+m"(r) : : "memory"); return fetestexcept(FE_ALL_EXCEPT); }

static const int host_mode[4] = { FE_TONEAREST, FE_TOWARDZERO, FE_DOWNWARD, FE_UPWARD };

static R round_integer(R m, uint32_t mode)
{
	switch (mode) {
	case ZERO: return truncl(m);
	case MINF: return floorl(m);
	case PINF: return ceill(m);
	default: return rintl(m);
	}
}
static R round_significand(R x, int bits, uint32_t mode)
{
	if (x == 0 || std::isinf(x) || std::isnan(x)) return x;
	int e = ilogbl(x);
	return scalbnl(round_integer(scalbnl(x, bits - 1 - e), mode), e - (bits - 1));
}

// ---- planned helpers ----
static R overflow_result(R x, int bits, R max, uint32_t mode, uint32_t &exc)
{
	exc |= OVFL;
	if (round_significand(x, bits, ZERO) != x)
		exc |= INEX2;
	bool neg = std::signbit(x);
	R r = mode == ZERO || mode == (neg ? PINF : MINF) ? max : INFINITY;
	return neg ? -r : r;
}

static R round_to_format(R x, int bits, uint32_t mode, uint32_t &exc, bool overflow = false)
{
	if (x == 0 || std::isinf(x) || std::isnan(x))
		return x;
	int emin = bits == 24 ? -126 : -1022;
	int emax = bits == 24 ? 127 : 1023;
	R max = scalbnl(2 - scalbnl(1, 1 - bits), emax);
	if (overflow)
		return overflow_result(x, bits, max, mode, exc);
	R r;
	if (ilogbl(x) < emin) {
		exc |= UNFL;
		int shift = bits - 1 - emin;
		r = scalbnl(round_integer(scalbnl(x, shift), mode), -shift);
	}
	else {
		r = round_significand(x, bits, mode);
		if (std::isinf(r) || ilogbl(r) > emax)
			return overflow_result(x, bits, max, mode, exc);
	}
	if (r != x)
		exc |= INEX2;
	return r;
}

template <typename Op>
static R odd_rounded(R a, R b, Op op, bool scale_each, uint32_t mode, uint32_t &exc, bool &overflow)
{
	overflow = false;
	fesetround(FE_TOWARDZERO);
	clear_flags(a, b);
	R x = op(a, b);
	int flags = get_flags(x);
	if (flags & FE_OVERFLOW) {
		overflow = true;
		bool lost = false;
		if (scale_each) {
			a = scalbnl(a, -ilogbl(a));
			b = scalbnl(b, -ilogbl(b));
		}
		else {
			R ha = scalbnl(a, -1), hb = scalbnl(b, -1);
			lost = (a != 0 && ha == 0) || (b != 0 && hb == 0);
			a = ha;
			b = hb;
		}
		clear_flags(a, b);
		x = op(a, b);
		flags = get_flags(x) | (lost ? FE_INEXACT : 0);
	}
	fesetround(FE_TONEAREST);
	if (flags & FE_INVALID) exc |= OPERR;
	if (flags & FE_DIVBYZERO) exc |= DZ;
	if (flags & FE_INEXACT) {
		if (x == 0)
			x = copysignl(scalbnl(1, -16445), x);
		else {
			uint64_t m;
			memcpy(&m, &x, 8);
			m |= 1;
			memcpy(&x, &m, 8);
		}
	}
	else if (x == 0 && mode == MINF) {
		fesetround(FE_DOWNWARD);
		clear_flags(a, b);
		x = op(a, b);
		get_flags(x);
		fesetround(FE_TONEAREST);
	}
	return x;
}

static R f_add(R a, R b) { return a + b; }
static R f_sub(R a, R b) { return a - b; }
static R f_mul(R a, R b) { return a * b; }
static R f_div(R a, R b) { return a / b; }
static R f_sqrt(R a, R) { return sqrtl(a); }

// ---- fs-uae ----
static float_status fs;
static void sf_mode(int prec, uint32_t mode)
{
	fs = float_status();
	set_float_detect_tininess(float_tininess_before_rounding, &fs);
	set_floatx80_rounding_precision(prec, &fs);
	set_float_rounding_mode(mode == NEAR ? float_round_nearest_even : mode == ZERO ? float_round_to_zero :
		mode == MINF ? float_round_down : float_round_up, &fs);
}
static uint32_t sf_exc()
{
	uint8_t f = fs.float_exception_flags;
	uint32_t e = 0;
	if (f & float_flag_invalid) e |= OPERR;
	if (f & float_flag_divbyzero) e |= DZ;
	if (f & float_flag_overflow) e |= OVFL;
	if (f & float_flag_underflow) e |= UNFL;
	if (f & float_flag_inexact) e |= INEX2;
	return e;
}
static floatx80 to_fx(R v)
{
	floatx80 f; uint64_t m; uint16_t h; memcpy(&m, &v, 8); memcpy(&h, (char *)&v + 8, 2); f.low = m; f.high = h;
	if ((h & 0x7fff) == 0 && m) { f.low = (uint64_t)ldexpl(fabsl(v), 16446); f.high = h & 0x8000; }
	return f;
}
static R from_fx(floatx80 f)
{
	int e = f.high & 0x7fff; bool s = f.high & 0x8000;
	R v;
	if (e == 0x7fff) v = (f.low << 1) ? NAN : INFINITY;
	else v = ldexpl((R)f.low, e - 16383 - 63);
	return s ? -v : v;
}

static std::mt19937_64 rng(12345);
static R rand_val(int prec)
{
	uint64_t m = rng() | 0x8000000000000000ull;
	int k = rng() % 6;
	if (k == 0) m &= ~((1ull << (rng() % 64)) - 1);    // short significands for ties
	if (k == 1) m |= (1ull << (rng() % 40)) - 1;
	int emax = prec == 32 ? 127 : 1023;
	int e;
	switch (rng() % 5) {
	case 0: e = (int)(rng() % 40) - 20; break;
	case 1: e = (int)(rng() % 70) - 35 + emax / 2; break;     // products near the top
	case 2: e = -(int)(rng() % 70) + 35 - emax / 2; break;    // products near the bottom
	case 3: e = (int)(rng() % 120) - 60 + (rng() & 1 ? emax : -emax); break;
	default: e = (int)(rng() % 32000) - 16000; break;
	}
	R v = ldexpl((R)m, e - 63);
	return rng() & 1 ? -v : v;
}

int main()
{
	const char *opn[] = { "add", "sub", "mul", "div", "sqrt", "move", "sgldiv", "sglmul" };
	long bad = 0, n = 0;
	for (long it = 0; it < 3000000; it++) {
		int prec = rng() & 1 ? 32 : 64, bits = prec == 32 ? 24 : 53;
		uint32_t mode = (rng() & 3) << 4;
		int op = rng() % 8;
		R a = rand_val(prec), b = rand_val(prec);
		if (op == 1 && rng() % 8 == 0) b = a;      // exact zeros
		if (op == 0 && rng() % 8 == 0) b = -a;
		if (op == 4) a = fabsl(a);
		if (op == 2 && rng() % 4 == 0) { a = ldexpl(a, -ilogbl(a)); b = scalbnl(rand_val(prec), 0); }
		uint32_t exc = 0;
		R x;
		bool ov = false;
		switch (op) {
		case 0: x = odd_rounded(a, b, f_add, false, mode, exc, ov); break;
		case 1: x = odd_rounded(a, b, f_sub, false, mode, exc, ov); break;
		case 2: x = odd_rounded(a, b, f_mul, true, mode, exc, ov); break;
		case 3: x = odd_rounded(a, b, f_div, true, mode, exc, ov); break;
		case 4: x = odd_rounded(a, b, f_sqrt, false, mode, exc, ov); break;
		case 6: x = odd_rounded(a, b, f_div, true, mode, exc, ov); break;
		case 7: x = odd_rounded(round_significand(a, 24, ZERO), round_significand(b, 24, ZERO), f_mul, true, mode, exc, ov); break;
		default: x = a; break;
		}
		R r;
		if (op >= 6) {
			if (x != 0 && fabsl(x) < 0x1p-16383L)
				r = scalbnl(round_integer(scalbnl(x, 16406), mode), -16406);
			else
				r = round_significand(x, 24, mode);
			if (ov || std::isinf(r))
				r = overflow_result(x, 24, LDBL_MAX, mode, exc);
			else {
				if (r != x) exc |= INEX2;
				if (x != 0 && fabsl(x) < 0x1p-16383L) exc |= UNFL;
			}
		}
		else
			r = round_to_format(x, bits, mode, exc, ov);
		sf_mode(prec, mode);
		floatx80 fa = to_fx(a), fb = to_fx(b), fr;
		switch (op) {
		case 0: fr = floatx80_add(fa, fb, &fs); break;
		case 1: fr = floatx80_sub(fa, fb, &fs); break;
		case 2: fr = floatx80_mul(fa, fb, &fs); break;
		case 3: fr = floatx80_div(fa, fb, &fs); break;
		case 4: fr = floatx80_sqrt(fa, &fs); break;
		case 5: fr = floatx80_move(fa, &fs); break;
		case 6: fr = floatx80_sgldiv(fa, fb, &fs); break;
		default: fr = floatx80_sglmul(fa, fb, &fs); break;
		}
		R w = from_fx(fr);
		uint32_t wexc = sf_exc();
		n++;
		bool same = (r == w && std::signbit(r) == std::signbit(w)) || (std::isnan(r) && std::isnan(w));
		if (!same || exc != wexc) {
						if (++bad <= 30)
				printf("%s p%d m%x a=%La b=%La\n  got %La exc %04x\n  want %La exc %04x\n", opn[op], prec, mode, a, b, r, exc, w, wexc);
		}
	}
	printf("%ld cases, %ld differ\n", n, bad);
}
