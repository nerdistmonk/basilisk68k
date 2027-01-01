// fcmporacle <68882|68040>: fs-uae's SoftFloat FPSR (condition codes, quotient,
// exceptions) for each case of fcmptest.s, in the same order.
#include <cstdio>
#include <cstdint>
#include <cstring>
#include "softfloat.h"

static const uint32_t v[12][3] = {
	{0x00000000,0,0}, {0x80000000,0,0},
	{0x3fff0000,0x80000000,0}, {0xbfff0000,0x80000000,0},
	{0x40000000,0x80000000,0}, {0xc0000000,0x80000000,0},
	{0x7fff0000,0,0}, {0xffff0000,0,0},
	{0x7fff0000,0xffffffff,0xffffffff}, {0xffff0000,0xc0000000,0},
	{0x7ffe0000,0xffffffff,0xffffffff}, {0xfffe0000,0xffffffff,0xffffffff},
};

int main(int argc, char **argv)
{
	bool m040 = argc > 1 && !strcmp(argv[1], "68040");
	for (int op = 0; op < 3; op++)
		for (int i = 0; i < 12; i++)
			for (int j = 0; j < 12; j++) {
				float_status fs = float_status();
				set_special_flags(m040 ? cmp_signed_nan : addsub_swap_inf, &fs);
				set_float_detect_tininess(float_tininess_before_rounding, &fs);
				set_floatx80_rounding_precision(80, &fs);
				set_float_rounding_mode(float_round_nearest_even, &fs);
				floatx80 d, s, r;
				d.high = v[i][0] >> 16; d.low = (uint64_t)v[i][1] << 32 | v[i][2];
				s.high = v[j][0] >> 16; s.low = (uint64_t)v[j][1] << 32 | v[j][2];
				uint64_t q = 0;
				flag qs = 0;
				r = op == 0 ? floatx80_cmp(d, s, &fs)
				  : op == 1 ? floatx80_rem(d, s, &q, &qs, &fs)
				  : floatx80_mod(d, s, &q, &qs, &fs);
				bool special = (r.high & 0x7fff) == 0x7fff;
				uint32_t sr = (r.high & 0x8000) ? 0x08000000 : 0;
				if (special && (r.low << 1))
					sr |= 0x01000000;
				else if (!(r.high & 0x7fff) && !r.low)
					sr |= 0x04000000;
				else if (special)
					sr |= 0x02000000;
				if (op) {
					int f = fs.float_exception_flags;
					sr |= (uint32_t)(q & 0x7f) << 16 | (qs ? 0x00800000 : 0);
					if (f & float_flag_invalid) sr |= 0x2000;
					if (f & float_flag_underflow) sr |= 0x0800;
					if (f & float_flag_inexact) sr |= 0x0200;
				}
				printf("%08x\n", sr);
			}
}
