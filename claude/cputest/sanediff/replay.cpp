// replay <log> <68882|68040> [opmode]: replays an FPU_LOG (written by a build with fpulog.patch)
// through fs-uae's SoftFloat and prints the operations whose result, condition codes, FMOD/FREM
// quotient or exception byte differ, with [opmode] printing only that one. Operations with a
// denormal, pseudo-denormal or unnormal operand or result are counted apart (a known x87 limit).
// The log holds the source after conversion, so a signalling NaN loaded from memory shows as quiet
// and its SNAN looks like a difference. Transcendental opmodes are skipped (host library).
// Build: g++ -O2 -I$FS -I$FS/softfloat replay.cpp $FS/softfloat/softfloat.cpp (FS: the fs-uae tree).
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <cstdlib>
#include <map>
#include <string>
#include "softfloat.h"
static float_status fs;
static uint32_t be(const uint8_t *p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
static floatx80 ext(const uint8_t *p) { floatx80 f; f.high = be(p) >> 16; f.low = (uint64_t)be(p + 4) << 32 | be(p + 8); return f; }
static void mode(uint32_t c, int prec_override) {
	uint8_t special = fs.floatx80_special_flags;
	fs = float_status(); fs.floatx80_special_flags = special;
	set_float_detect_tininess(float_tininess_before_rounding, &fs);
	int p = c & 0xc0;
	set_floatx80_rounding_precision(prec_override ? prec_override : p == 0x40 ? 32 : p == 0 ? 80 : 64, &fs);
	int m = c & 0x30;
	set_float_rounding_mode(m == 0 ? float_round_nearest_even : m == 0x10 ? float_round_to_zero :
		m == 0x20 ? float_round_down : float_round_up, &fs);
}
static uint32_t cc(floatx80 r) {
	uint32_t c = (r.high & 0x8000) ? 0x08000000 : 0;
	bool nan = (r.high & 0x7fff) == 0x7fff && (r.low << 1);
	bool inf = (r.high & 0x7fff) == 0x7fff && !(r.low << 1);
	bool zero = (r.high & 0x7fff) == 0 && r.low == 0;
	if (nan) c |= 0x01000000; else if (zero) c |= 0x04000000; else if (inf) c |= 0x02000000;
	return c;
}
static uint32_t excbyte() {
	uint32_t e = 0; int f = fs.float_exception_flags;
	if (f & float_flag_signaling) e |= 0x4000;
	if (f & float_flag_invalid) e |= 0x2000;
	if (f & float_flag_divbyzero) e |= 0x0400;
	if (f & float_flag_overflow) e |= 0x1000;
	if (f & float_flag_underflow) e |= 0x0800;
	if (f & float_flag_inexact) e |= 0x0200;
	return e;
}
int main(int argc, char **argv) {
	int only = argc > 3 ? (int)strtol(argv[3], 0, 16) : -1;
	FILE *f = fopen(argv[1], "rb"); bool m040 = argc > 2 && !strcmp(argv[2], "68040");
	set_special_flags(m040 ? cmp_signed_nan : addsub_swap_inf, &fs);
	uint8_t r[56]; long n = 0, skipped = 0; std::map<std::string, long> bad, total; int shown = 0;
	while (fread(r, 56, 1, f) == 1) {
		n++;
		uint32_t opx = be(r), op = opx & 0x7f, pc = be(r + 4), fpcr = be(r + 8), fpsr = be(r + 48);
		floatx80 s = ext(r + 12), d = ext(r + 24), got = ext(r + 36), want;
		int prec = 0; bool cmp = false; uint64_t q = 0; flag qs = 0; bool quo = false;
		if (op >= 0x40) { prec = (op & 4) ? 64 : 32; }
		mode(fpcr, prec);
		switch (op) {
		case 0x00: case 0x40: case 0x44: want = floatx80_move(s, &fs); break;
		case 0x01: want = floatx80_round_to_int(s, &fs); break;
		case 0x03: want = floatx80_round_to_int_toward_zero(s, &fs); break;
		case 0x04: case 0x41: case 0x45: want = floatx80_sqrt(s, &fs); break;
		case 0x18: case 0x58: case 0x5c: want = floatx80_abs(s, &fs); break;
		case 0x1a: case 0x5a: case 0x5e: want = floatx80_neg(s, &fs); break;
		case 0x1e: want = floatx80_getexp(s, &fs); break;
		case 0x1f: want = floatx80_getman(s, &fs); break;
		case 0x20: case 0x60: case 0x64: want = floatx80_div(d, s, &fs); break;
		case 0x21: want = floatx80_mod(d, s, &q, &qs, &fs); quo = true; break;
		case 0x22: case 0x62: case 0x66: want = floatx80_add(d, s, &fs); break;
		case 0x23: case 0x63: case 0x67: want = floatx80_mul(d, s, &fs); break;
		case 0x24: want = floatx80_sgldiv(d, s, &fs); break;
		case 0x25: want = floatx80_rem(d, s, &q, &qs, &fs); quo = true; break;
		case 0x26: want = floatx80_scale(d, s, &fs); break;
		case 0x27: want = floatx80_sglmul(d, s, &fs); break;
		case 0x28: case 0x68: case 0x6c: want = floatx80_sub(d, s, &fs); break;
		case 0x38: want = floatx80_cmp(d, s, &fs); cmp = true; break;
		case 0x3a: want = floatx80_tst(s, &fs); cmp = true; break;
		default: skipped++; continue;
		}
		char name[16]; snprintf(name, sizeof name, "op%02x", op); total[name]++;
		std::string why;
		auto odd = [](floatx80 x) { return ((x.high & 0x7fff) == 0 && x.low) || ((x.high & 0x7fff) && (x.high & 0x7fff) != 0x7fff && !(x.low >> 63)); };
		bool denorm = odd(s) || (op != 0x00 && op != 0x40 && op != 0x44 && op < 0x58 && odd(d)) || odd(got) || odd(want);
		if (!cmp && (got.high != want.high || got.low != want.low)) why += " result";
		if ((fpsr & 0x0f000000) != cc(want)) why += " cc";
		if (quo && (((fpsr >> 16) & 0x7f) != (q & 0x7f) || !!(fpsr & 0x00800000) != !!qs)) why += " quotient";
		if ((fpsr & 0x7e00) != (excbyte() & 0x7e00)) why += " exc";
		if (why.empty()) continue;
		if (denorm) { bad[std::string(name) + " (denormal)" + why]++; continue; }
		bad[std::string(name) + why]++;
		if ((only < 0 || (int)op == only) && shown++ < 80)
			printf("pc %08x %04x %04x fpcr %02x src %04x %016llx dst %04x %016llx got %04x %016llx want %04x %016llx fpsr %08x exc-want %04x q %llx%s\n",
				pc, opx >> 16, opx & 0xffff, fpcr, s.high, (unsigned long long)s.low, d.high, (unsigned long long)d.low,
				got.high, (unsigned long long)got.low, want.high, (unsigned long long)want.low, fpsr, excbyte(), (unsigned long long)q, why.c_str());
	}
	printf("%ld ops, %ld skipped (transcendental)\n", n, skipped);
	for (auto &t : total) printf("  %s: %ld\n", t.first.c_str(), t.second);
	printf("differences:\n");
	for (auto &b : bad) printf("  %s: %ld\n", b.first.c_str(), b.second);
}
