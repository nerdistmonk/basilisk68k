// Replays traced FPU register ops through fs-uae's 68k SoftFloat.
// stdin: opmode fpcr srcH srcL dstH dstL (hex); stdout: resH resL flags
#include <cstdio>
#include <cstdint>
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
int main() {
	unsigned op, c, ah, bh; unsigned long long al, bl;
	while (scanf("%x %x %x %llx %x %llx", &op, &c, &ah, &al, &bh, &bl) == 6) {
		floatx80 s, d, r; s.high = ah; s.low = al; d.high = bh; d.low = bl;
		mode(c);
		switch (op) {
		case 0x00: r = floatx80_move(s, &fs); break;
		case 0x01: r = floatx80_round_to_int(s, &fs); break;
		case 0x03: r = floatx80_round_to_int_toward_zero(s, &fs); break;
		case 0x18: r = floatx80_abs(s, &fs); break;
		case 0x1a: r = floatx80_neg(s, &fs); break;
		case 0x1e: r = floatx80_getexp(s, &fs); break;
		case 0x1f: r = floatx80_getman(s, &fs); break;
		case 0x20: r = floatx80_div(d, s, &fs); break;
		case 0x22: r = floatx80_add(d, s, &fs); break;
		case 0x23: r = floatx80_mul(d, s, &fs); break;
		case 0x26: r = floatx80_scale(d, s, &fs); break;
		case 0x28: r = floatx80_sub(d, s, &fs); break;
		default: printf("? ? ?\n"); continue;
		}
		printf("%04x %016llx %02x\n", r.high, (unsigned long long)r.low, fs.float_exception_flags);
	}
}
