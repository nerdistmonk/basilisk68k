/*
 *  fpu/fpu_ieee.cpp
 *
 *  Basilisk II (C) 1997-2008 Christian Bauer
 *
 *  MC68881/68040 fpu emulation
 *
 *  Original UAE FPU, copyright 1996 Herman ten Brugge
 *  Rewrite for x86, copyright 1999-2000 Lauri Pesonen
 *  New framework, copyright 2000 Gwenole Beauchesne
 *  Adapted for JIT compilation (c) Bernd Meyer, 2000
 *  
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program; if not, write to the Free Software
 *  Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
 */

/*
 * Following fixes by Lauri Pesonen, July 1999:
 *
 * FMOVEM list handling:
 *  The lookup tables did not work correctly, rewritten.
 * FINT:
 *  (int) cast does not work, fixed.
 *  Further, now honors the FPU fpcr rounding modes.
 * FINTRZ:
 *  (int) cast cannot be used, fixed.
 * FGETEXP:
 *  Input argument value 0 returned erroneous value.
 * FMOD:
 *  (int) cast cannot be used. Replaced by proper rounding.
 *  Quotient byte handling was missing.
 * FREM:
 *  (int) cast cannot be used. Replaced by proper rounding.
 *  Quotient byte handling was missing.
 * FSCALE:
 *  Input argument value 0 was not handled correctly.
 * FMOVEM Control Registers to/from address FPU registers An:
 *  A bug caused the code never been called.
 * FMOVEM Control Registers pre-decrement:
 *  Moving of control regs from memory to FPP was not handled properly,
 *  if not all of the three FPU registers were moved.
 * Condition code "Not Greater Than or Equal":
 *  Returned erroneous value.
 * FSINCOS:
 *  Cosine must be loaded first if same register.
 * FMOVECR:
 *  Status register was not updated (yes, this affects it).
 * FMOVE <ea> -> reg:
 *  Status register was not updated (yes, this affects it).
 * FMOVE reg -> reg:
 *  Status register was not updated.
 * FDBcc:
 *  The loop termination condition was wrong.
 *  Possible leak from int16 to int32 fixed.
 * get_fp_value:
 *  Immediate addressing mode && Operation Length == Byte -> 
 *  Use the low-order byte of the extension word.
 * Now FPU fpcr high 16 bits are always read as zeroes, no matter what was
 * written to them.
 *
 * Other:
 * - Optimized single/double/extended to/from conversion functions.
 *   Huge speed boost, but not (necessarily) portable to other systems.
 *   Enabled/disabled by #define FPU_HAVE_IEEE_DOUBLE 1
 * - Optimized versions of FSCALE, FGETEXP, FGETMAN
 * - Conversion routines now handle NaN and infinity better.
 * - Some constants precalculated. Not all compilers can optimize the
 *   expressions previously used.
 *
 * TODO:
 * - Floating point exceptions.
 * - More Infinity/NaN/overflow/underflow checking.
 * - FPU instruction_address (only needed when exceptions are implemented)
 * - Should be written in assembly to support long doubles.
 * - Precision rounding single/double
 */

#include "sysdeps.h"
#include <stdio.h>
#include <stdlib.h>
#include <fenv.h>
#include <limits>
#include "memory.h"
#include "readcpu.h"
#include "newcpu.h"
#include "main.h"
#define FPU_IMPLEMENTATION
#include "fpu/fpu.h"
#include "fpu/fpu_ieee.h"

/* Global FPU context */
fpu_t fpu;

/* -------------------------------------------------------------------------- */
/* --- Scopes Definition                                                  --- */
/* -------------------------------------------------------------------------- */

#undef	PUBLIC
#define PUBLIC	/**/

#undef	PRIVATE
#define PRIVATE	static

#undef	FFPU
#define FFPU	/**/

#undef	FPU
#define	FPU		fpu.

/* -------------------------------------------------------------------------- */
/* --- Native Support                                                     --- */
/* -------------------------------------------------------------------------- */

#include "fpu/mathlib.h"
#include "fpu/flags.h"
#include "fpu/exceptions.h"
#include "fpu/rounding.h"
#include "fpu/impl.h"

#include "fpu/mathlib.cpp"
#include "fpu/exceptions.cpp"
#include "fpu/rounding.cpp"
#include "fpu/decimal.cpp"

/* -------------------------------------------------------------------------- */
/* --- Debugging                                                          --- */
/* -------------------------------------------------------------------------- */

PUBLIC void FFPU fpu_dump_registers(void)
{
	for (int i = 0; i < 8; i++){
		printf ("FP%d: %g ", i, fpu_get_register(i));
		if ((i & 3) == 3)
			printf ("\n");
	}
}

PUBLIC void FFPU fpu_dump_flags(void)
{
	printf ("N=%d Z=%d I=%d NAN=%d\n",
		(get_fpsr() & FPSR_CCB_NEGATIVE) != 0,
		(get_fpsr() & FPSR_CCB_ZERO)!= 0,
		(get_fpsr() & FPSR_CCB_INFINITY) != 0,
		(get_fpsr() & FPSR_CCB_NAN) != 0);
}

PRIVATE void FFPU dump_registers([[maybe_unused]] const char * str)
{
#if FPU_DEBUG && FPU_DUMP_REGISTERS
	char temp_str[512];

	sprintf(temp_str, "%s: %.04f, %.04f, %.04f, %.04f, %.04f, %.04f, %.04f, %.04f\n",
		str,
		fpu_get_register(0), fpu_get_register(1), fpu_get_register(2),
		fpu_get_register(3), fpu_get_register(4), fpu_get_register(5),
		fpu_get_register(6), fpu_get_register(7) );
	
	fpu_debug((temp_str));
#endif
}

PRIVATE void FFPU dump_first_bytes([[maybe_unused]] uae_u8 * buffer, [[maybe_unused]] uae_s32 actual)
{
#if FPU_DEBUG && FPU_DUMP_FIRST_BYTES
	char temp_buf1[256], temp_buf2[10];
	int bytes = sizeof(temp_buf1)/3-1-3;
	if (actual < bytes)
		bytes = actual;
	
	temp_buf1[0] = 0;
	for (int  i = 0; i < bytes; i++) {
		sprintf(temp_buf2, "%02x ", (uae_u32)buffer[i]);
		strcat(temp_buf1, temp_buf2);
	}
	
	strcat(temp_buf1, "\n");
	fpu_debug((temp_buf1));
#endif
}

// to_single
PRIVATE inline fpu_register FFPU make_single(uae_u32 value)
{
#if 1
	// Use a single, otherwise some checks for NaN, Inf, Zero would have to
	// be performed
	fpu_single result = 0; // = 0 to workaround a compiler bug on SPARC
	fp_declare_init_shape(srp, result, single);
	srp->ieee.negative	= (value >> 31) & 1;
	srp->ieee.exponent	= (value >> 23) & FP_SINGLE_EXP_MAX;
	srp->ieee.mantissa	= value & 0x007fffff;
	fpu_debug(("make_single (%X) = %.04f\n",value,(double)result));
	return result;
#elif 0 /* Original code */
	if ((value & 0x7fffffff) == 0)
		return (0.0);
	
	fpu_register result;
	uae_u32 * p = (uae_u32 *)&result;

	uae_u32 sign = (value & 0x80000000);
	uae_u32 exp  = ((value & 0x7F800000) >> 23) + 1023 - 127;

	p[FLO] = value << 29;
	p[FHI] = sign | (exp << 20) | ((value & 0x007FFFFF) >> 3);

	fpu_debug(("make_single (%X) = %.04f\n",value,(double)result));
	
	return(result);
#endif
}

// from_single
PRIVATE inline uae_u32 FFPU extract_single(fpu_register const & src)
{
#if 1
	fpu_single input = (fpu_single) src;
	fp_declare_init_shape(sip, input, single);
	uae_u32 result	= (sip->ieee.negative << 31)
					| (sip->ieee.exponent << 23)
					| sip->ieee.mantissa;
	fpu_debug(("extract_single (%.04f) = %X\n",(double)src,result));
	return result;
#elif 0 /* Original code */
	if (src == 0.0)
		return 0;
	
	uae_u32 result;
	uae_u32 *p = (uae_u32 *)&src;

	uae_u32 sign = (p[FHI] & 0x80000000);
	uae_u32 exp  = (p[FHI] & 0x7FF00000) >> 20;

	if(exp + 127 < 1023) {
		exp = 0;
	} else if(exp > 1023 + 127) {
		exp = 255;
	} else {
		exp = exp + 127 - 1023;
	}

	result = sign | (exp << 23) | ((p[FHI] & 0x000FFFFF) << 3) | (p[FLO] >> 29);

	fpu_debug(("extract_single (%.04f) = %X\n",(double)src,result));

	return (result);
#endif
}

#if USE_LONG_DOUBLE
// The 68881/68882 accepts unnormalized extended operands (non-zero exponent
// with the explicit integer bit clear) and normalizes them on use; the 68040
// does the same through its FPSP. It also ignores the integer bit of Inf/NaN.
// The x87 treats both encodings as invalid operands and turns them into NaN,
// so convert them to the equivalent normalized x87 encoding on load.
// A 68k exponent of 0 scales the mantissa by 2^-16446 but an x87 one by
// 2^-16445, so a 68k denormal loses its lowest bit here. A tie rounds away
// from zero, so the smallest 68k denormal does not become zero;
// extract_extended undoes the shift on the way out.
PRIVATE inline void FFPU normalize_extended_bits(uae_u32 & wrd1, uae_u32 & wrd2, uae_u32 & wrd3)
{
	uae_u32 exp = (wrd1 >> 16) & 0x7fff;
	if (exp == 0x7fff) {
		wrd2 |= 0x80000000;
		return;
	}
	if (exp == 0) {
		uae_u64 man = ((uae_u64)wrd2 << 32) | wrd3;
		uae_u64 half = (man >> 1) + (man & 1);
		// rounding up can carry into the integer bit: the smallest normal
		if (half & UVAL64(0x8000000000000000))
			wrd1 = (wrd1 & 0x8000ffff) | (1 << 16);
		wrd2 = (uae_u32)(half >> 32);
		wrd3 = (uae_u32)half;
		return;
	}
	if (wrd2 & 0x80000000)
		return;
	uae_u64 man = ((uae_u64)wrd2 << 32) | wrd3;
	if (man == 0)
		exp = 0;
	else {
		uae_u32 shift = __builtin_clzll(man);
		if (shift >= exp)
			shift = exp - 1;
		man <<= shift;
		exp -= shift;
		// exponents 0 and 1 have the same scale; integer bit clear means denormal
		if ((man & UVAL64(0x8000000000000000)) == 0)
			exp = 0;
	}
	wrd1 = (wrd1 & 0x8000ffff) | (exp << 16);
	wrd2 = (uae_u32)(man >> 32);
	wrd3 = (uae_u32)man;
}
#endif

// to_exten
PRIVATE inline fpu_register FFPU make_extended(uae_u32 wrd1, uae_u32 wrd2, uae_u32 wrd3)
{
	// is it zero?
	if ((wrd1 & 0x7fff0000) == 0 && wrd2 == 0 && wrd3 == 0)
		return (wrd1 & 0x80000000) ? -0.0 : 0.0;

	fpu_register result;
#if USE_QUAD_DOUBLE
	// is it NaN?
	if ((wrd1 & 0x7fff0000) == 0x7fff0000 && wrd2 != 0 && wrd3 != 0) {
		make_nan(result);
		return result;
	}
	// is it inf?
	if ((wrd1 & 0x7ffff000) == 0x7fff0000 && wrd2 == 0 && wrd3 == 0) {
		if ((wrd1 & 0x80000000) == 0)
			make_inf_positive(result);
		else
			make_inf_negative(result);
		return result;
	}
	fp_declare_init_shape(srp, result, extended);
	srp->ieee.negative  = (wrd1 >> 31) & 1;
	srp->ieee.exponent  = (wrd1 >> 16) & FP_EXTENDED_EXP_MAX;
	srp->ieee.mantissa0 = (wrd2 >> 16) & 0xffff;
	srp->ieee.mantissa1 = ((wrd2 & 0xffff) << 16) | ((wrd3 >> 16) & 0xffff);
	srp->ieee.mantissa2 = (wrd3 & 0xffff) << 16;
	srp->ieee.mantissa3 = 0;
#elif USE_LONG_DOUBLE
	normalize_extended_bits(wrd1, wrd2, wrd3);
	fp_declare_init_shape(srp, result, extended);
	srp->ieee.negative	= (wrd1 >> 31) & 1;
	srp->ieee.exponent	= (wrd1 >> 16) & FP_EXTENDED_EXP_MAX;
	srp->ieee.mantissa0	= wrd2;
	srp->ieee.mantissa1	= wrd3;
#else
	uae_u32 sgn = (wrd1 >> 31) & 1;
	uae_u32 exp = (wrd1 >> 16) & 0x7fff;

	// the explicit integer bit is not set, must normalize
	if ((wrd2 & 0x80000000) == 0) {
		fpu_debug(("make_extended denormalized mantissa (%X,%X,%X)\n",wrd1,wrd2,wrd3));
		if (wrd2 | wrd3) {
			// mantissa, not fraction.
			uae_u64 man = ((uae_u64)wrd2 << 32) | wrd3;
			while (exp > 0 && (man & UVAL64(0x8000000000000000)) == 0) {
				man <<= 1;
				exp--;
			}
			wrd2 = (uae_u32)(man >> 32);
			wrd3 = (uae_u32)(man & 0xFFFFFFFF);
		}
		else if (exp != 0x7fff) // zero
			exp = FP_EXTENDED_EXP_BIAS - FP_DOUBLE_EXP_BIAS;
	}

	if (exp < FP_EXTENDED_EXP_BIAS - FP_DOUBLE_EXP_BIAS)
		exp = 0;
	else if (exp > FP_EXTENDED_EXP_BIAS + FP_DOUBLE_EXP_BIAS)
		exp = FP_DOUBLE_EXP_MAX;
	else
		exp += FP_DOUBLE_EXP_BIAS - FP_EXTENDED_EXP_BIAS;
	
	fp_declare_init_shape(srp, result, double);
	srp->ieee.negative  = sgn;
	srp->ieee.exponent  = exp;
	// drop the explicit integer bit
	srp->ieee.mantissa0 = (wrd2 & 0x7fffffff) >> 11;
	srp->ieee.mantissa1 = (wrd2 << 21) | (wrd3 >> 11);
#endif
	fpu_debug(("make_extended (%X,%X,%X) = %.04f\n",wrd1,wrd2,wrd3,(double)result));
	return result;
}

/*
	Would be so much easier with full size floats :(
	... this is so vague.
*/
// make_extended_no_normalize
PRIVATE inline void FFPU make_extended_no_normalize(
	uae_u32 wrd1, uae_u32 wrd2, uae_u32 wrd3, fpu_register & result
)
{
	// is it zero?
	if ((wrd1 & 0x7fff0000) == 0 && wrd2 == 0 && wrd3 == 0) {
		if (wrd1 & 0x80000000)
			make_zero_negative(result);
		else
			make_zero_positive(result);
		return;
	}
#if !USE_LONG_DOUBLE
	// is it NaN?
	if ((wrd1 & 0x7fff0000) == 0x7fff0000 && wrd2 != 0 && wrd3 != 0) {
		make_nan(result);
		return;
	}
#endif
#if USE_QUAD_DOUBLE
	// is it inf?
	if ((wrd1 & 0x7ffff000) == 0x7fff0000 && wrd2 == 0 && wrd3 == 0) {
		if ((wrd1 & 0x80000000) == 0)
			make_inf_positive(result);
		else
			make_inf_negative(result);
		return;
	}
	fp_declare_init_shape(srp, result, extended);
	srp->ieee.negative  = (wrd1 >> 31) & 1;
	srp->ieee.exponent  = (wrd1 >> 16) & FP_EXTENDED_EXP_MAX;
	srp->ieee.mantissa0 = (wrd2 >> 16) & 0xffff;
	srp->ieee.mantissa1 = ((wrd2 & 0xffff) << 16) | ((wrd3 >> 16) & 0xffff);
	srp->ieee.mantissa2 = (wrd3 & 0xffff) << 16;
	srp->ieee.mantissa3 = 0;
#elif USE_LONG_DOUBLE
	// NaNs pass through with their payload, as FMOVEM moves bits unchanged
	normalize_extended_bits(wrd1, wrd2, wrd3);
	fp_declare_init_shape(srp, result, extended);
	srp->ieee.negative	= (wrd1 >> 31) & 1;
	srp->ieee.exponent	= (wrd1 >> 16) & FP_EXTENDED_EXP_MAX;
	srp->ieee.mantissa0	= wrd2;
	srp->ieee.mantissa1	= wrd3;
#else
	uae_u32 exp = (wrd1 >> 16) & 0x7fff;
	if (exp < FP_EXTENDED_EXP_BIAS - FP_DOUBLE_EXP_BIAS)
		exp = 0;
	else if (exp > FP_EXTENDED_EXP_BIAS + FP_DOUBLE_EXP_BIAS)
		exp = FP_DOUBLE_EXP_MAX;
	else
		exp += FP_DOUBLE_EXP_BIAS - FP_EXTENDED_EXP_BIAS;
	
	fp_declare_init_shape(srp, result, double);
	srp->ieee.negative  = (wrd1 >> 31) & 1;
	srp->ieee.exponent  = exp;
	// drop the explicit integer bit
	srp->ieee.mantissa0 = (wrd2 & 0x7fffffff) >> 11;
	srp->ieee.mantissa1 = (wrd2 << 21) | (wrd3 >> 11);
#endif
	fpu_debug(("make_extended (%X,%X,%X) = %.04f\n",wrd1,wrd2,wrd3,(double)result));
}

// from_exten
PRIVATE inline void FFPU extract_extended(fpu_register const & src,
	uae_u32 * wrd1, uae_u32 * wrd2, uae_u32 * wrd3
)
{
	if (src == 0.0) {
		*wrd1 = isneg(src) ? 0x80000000 : 0;
		*wrd2 = *wrd3 = 0;
		return;
	}
#if USE_QUAD_DOUBLE
	// FIXME: deal with denormals?
	fp_declare_init_shape(srp, src, extended);
	*wrd1 = (srp->ieee.negative << 31) | (srp->ieee.exponent << 16);
	// always set the explicit integer bit.
	*wrd2 = 0x80000000 | (srp->ieee.mantissa0 << 15) | ((srp->ieee.mantissa1 & 0xfffe0000) >> 17);
	*wrd3 = (srp->ieee.mantissa1 << 15) | ((srp->ieee.mantissa2 & 0xfffe0000) >> 17);
#elif USE_LONG_DOUBLE
	uae_u32 *p = (uae_u32 *)&src;
#ifdef WORDS_BIGENDIAN
	*wrd1 = p[0];
	*wrd2 = p[1];
	*wrd3 = p[2];
#else
	*wrd3 = p[0];
	*wrd2 = p[1];
	*wrd1 = ( (uae_u32)*((uae_u16 *)&p[2]) ) << 16;
#endif
	// x87 denormal to 68k denormal (see normalize_extended_bits); exact
	if ((*wrd1 & 0x7fff0000) == 0) {
		*wrd2 = (*wrd2 << 1) | (*wrd3 >> 31);
		*wrd3 <<= 1;
	}
#else
	fp_declare_init_shape(srp, src, double);
	fpu_debug(("extract_extended (%d,%d,%X,%X)\n",
			   srp->ieee.negative , srp->ieee.exponent,
			   srp->ieee.mantissa0, srp->ieee.mantissa1));

	uae_u32 exp = srp->ieee.exponent;

	if (exp == FP_DOUBLE_EXP_MAX)
		exp = FP_EXTENDED_EXP_MAX;
	else
		exp += FP_EXTENDED_EXP_BIAS - FP_DOUBLE_EXP_BIAS;

	*wrd1 = (srp->ieee.negative << 31) | (exp << 16);
	// always set the explicit integer bit.
	*wrd2 = 0x80000000 | (srp->ieee.mantissa0 << 11) | ((srp->ieee.mantissa1 & 0xffe00000) >> 21);
	*wrd3 = srp->ieee.mantissa1 << 11;
#endif
	// the 68881 stores an infinity with an all-zero mantissa
	if (isinf(src))
		*wrd2 = *wrd3 = 0;
	fpu_debug(("extract_extended (%.04f) = %X,%X,%X\n",(double)src,*wrd1,*wrd2,*wrd3));
}

// to_double
PRIVATE inline fpu_register FFPU make_double(uae_u32 wrd1, uae_u32 wrd2)
{
	union {
		fpu_double value;
		uae_u32    parts[2];
	} dest;
#ifdef WORDS_BIGENDIAN
	dest.parts[0] = wrd1;
	dest.parts[1] = wrd2;
#else
	dest.parts[0] = wrd2;
	dest.parts[1] = wrd1;
#endif
	fpu_debug(("make_double (%X,%X) = %.04f\n",wrd1,wrd2,dest.value));
	return (fpu_register)(dest.value);
}

// from_double
PRIVATE inline void FFPU extract_double(fpu_register const & src, 
	uae_u32 * wrd1, uae_u32 * wrd2
)
{
	union {
		fpu_double value;
		uae_u32    parts[2];
	} dest;
	dest.value = (fpu_double)src;
#ifdef WORDS_BIGENDIAN
	*wrd1 = dest.parts[0];
	*wrd2 = dest.parts[1];
#else
	*wrd2 = dest.parts[0];
	*wrd1 = dest.parts[1];
#endif
	fpu_debug(("extract_double (%.04f) = %X,%X\n",(double)src,*wrd1,*wrd2));
}

// to_pack: packed decimal -> extended, ported from fs-uae (fpu/decimal.cpp).
// inexact is set if the decimal value is not exact in extended precision (INEX1).
PRIVATE inline fpu_register FFPU make_packed(uae_u32 wrd1, uae_u32 wrd2, uae_u32 wrd3, bool & inexact)
{
	fpu_register result;
	inexact = false;

	// SE, YY and the three exponent digits all ones: an extended Inf or NaN
	if ((wrd1 & 0x7fff0000) == 0x7fff0000) {
		if (wrd2 == 0 && wrd3 == 0)
			return make_extended(wrd1 & 0xffff0000, 0, 0);
		// signalling NaNs are made quiet, as with SNaN traps disabled
		return make_extended(wrd1 & 0xffff0000, wrd2 | 0x40000000, wrd3);
	}
	if ((wrd1 & 0xf) == 0 && wrd2 == 0 && wrd3 == 0) {
		if (wrd1 & 0x80000000)
			make_zero_negative(result);
		else
			make_zero_positive(result);
		return result;
	}

	// only three exponent digits are used on input; the fourth (bits 15-12) is ignored
	int32_t exp = 0;
	for (int i = 24; i >= 16; i -= 4)
		exp = exp * 10 + ((wrd1 >> i) & 0xf);
	if (wrd1 & 0x40000000)
		exp = -exp;
	// the 17 digits as an integer
	exp -= 16;
	uint64_t mant = wrd1 & 0xf;
	uint64_t frac = ((uint64_t)wrd2 << 32) | wrd3;
	for (int i = 60; i >= 0; i -= 4)
		mant = mant * 10 + ((frac >> i) & 0xf);

	int32_t zExp;
	uint64_t zSig;
	decimal::to_extended(wrd1 >> 31, exp < 0, exp < 0 ? -exp : exp, mant,
		(int)((get_rounding_mode() >> 4) & 3), &zExp, &zSig, inexact);
	result = make_extended((wrd1 & 0x80000000) | ((uae_u32)zExp << 16), (uae_u32)(zSig >> 32), (uae_u32)zSig);

	fpu_debug(("make_packed(%X,%X,%X) = %.04f\n",wrd1,wrd2,wrd3,(double)result));
	return result;
}

// from_pack: extended -> packed decimal, ported from fs-uae (fpu/decimal.cpp).
// k is the k-factor: k > 0 gives k significant digits, k <= 0 gives -k digits
// after the decimal point; either way 1 to 17 digits.
PRIVATE inline void FFPU extract_packed(fpu_register const & src, int k, uae_u32 * wrd1, uae_u32 * wrd2, uae_u32 * wrd3)
{
	*wrd1 = isneg(src) ? 0x80000000 : 0;
	*wrd2 = *wrd3 = 0;
	if (isnan(src) || isinf(src)) {
		uae_u32 w1;
		extract_extended(src, &w1, wrd2, wrd3);
		*wrd1 |= 0x7fff0000;
		if (isnan(src))
			*wrd2 |= 0x40000000;	// a signalling NaN is stored quiet
		return;
	}
	if (src == 0)
		return;

	uae_u32 w1, w2, w3;
	extract_extended(src, &w1, &w2, &w3);
	int32_t aExp = (w1 >> 16) & 0x7fff;
	uint64_t aSig = ((uint64_t)w2 << 32) | w3;
	if (aExp == 0) {
		// a 68k denormal: normalize
		int shift = __builtin_clzll(aSig);
		aSig <<= shift;
		aExp = -shift;
	}

	bool operr = false, inexact = false;
	uint64_t digits;
	int32_t ilog;
	decimal::from_extended(w1 >> 31, aExp, aSig, &k, (int)((get_rounding_mode() >> 4) & 3),
		&digits, &ilog, operr, inexact);

	// k is now the number of digits; the first is the integer digit
	uint64_t pack_frac = 0;
	for (int len = k; len > 0; ) {
		len--;
		uae_u32 digit = (uae_u32)(digits % 10);
		digits /= 10;
		if (len == 0)
			*wrd1 |= digit;
		else
			pack_frac |= (uint64_t)digit << (64 - len * 4);
	}
	*wrd2 = (uae_u32)(pack_frac >> 32);
	*wrd3 = (uae_u32)pack_frac;

	if (ilog < 0)
		*wrd1 |= 0x40000000;
	uae_u32 exp = (uae_u32)(ilog < 0 ? -ilog : ilog);
	// the fourth exponent digit goes in bits 15-12 (OPERR is set for it)
	*wrd1 |= (exp / 1000 % 10) << 12;
	*wrd1 |= (((exp / 100 % 10) << 8) | ((exp / 10 % 10) << 4) | (exp % 10)) << 16;

#if defined(FPU_USE_GENERIC_EXCEPTIONS) && defined(FPU_USE_GENERIC_ACCRUED_EXCEPTIONS)
	if (operr) {
		FPU fpsr.exception_status |= FPSR_EXCEPTION_OPERR;
		FPU fpsr.accrued_exception |= FPSR_ACCR_IOP;
	}
	if (inexact) {
		FPU fpsr.exception_status |= FPSR_EXCEPTION_INEX2;
		FPU fpsr.accrued_exception |= FPSR_ACCR_INEX;
	}
#endif
	fpu_debug(("extract_packed(%.04f) = %X,%X,%X\n",(double)src,*wrd1,*wrd2,*wrd3));
}

/* -------------------------- Exception status -------------------------- */

// The host's floating-point exception flags. The x87 status word bits are
// the FE_* values, as are the MXCSR's: glibc's libm raises some flags (the
// divide-by-zero of log(0), for one) with SSE instructions, so both are
// cleared and read. The asm operands keep the operations they guard on the
// right side of the clear and the read.
#if defined(USE_X87_ASSEMBLY)
#if defined(__SSE__)
#define SSE_CLEAR_FLAGS "\n\tstmxcsr %0\n\tandl $~" FE_ALL_EXCEPT_STR ",%0\n\tldmxcsr %0"
#define FE_ALL_EXCEPT_STR "0x3d"
static_assert(FE_ALL_EXCEPT == 0x3d, "FE_ALL_EXCEPT_STR is out of date");
#else
#define SSE_CLEAR_FLAGS ""
#endif

PRIVATE inline void host_clear_flags(fpu_register & a)
{
	uae_u32 mxcsr;
	__asm__ __volatile__("fnclex" SSE_CLEAR_FLAGS : "=m" (mxcsr), "+m" (a) : : "memory");
}

PRIVATE inline void host_clear_flags(fpu_register & a, fpu_register & b)
{
	uae_u32 mxcsr;
	__asm__ __volatile__("fnclex" SSE_CLEAR_FLAGS : "=m" (mxcsr), "+m" (a), "+m" (b) : : "memory");
}

PRIVATE inline int host_flags(fpu_register & r)
{
	uae_u16 sw;
#if defined(__SSE__)
	uae_u32 mxcsr;
	__asm__ __volatile__("fnstsw %0\n\tstmxcsr %1" : "=am" (sw), "=m" (mxcsr), "+m" (r) : : "memory");
	return (sw | mxcsr) & FE_ALL_EXCEPT;
#else
	__asm__ __volatile__("fnstsw %0" : "=am" (sw), "+m" (r) : : "memory");
	return sw & FE_ALL_EXCEPT;
#endif
}
#undef SSE_CLEAR_FLAGS
#undef FE_ALL_EXCEPT_STR
#else
PRIVATE inline void host_clear_flags(fpu_register & a)
{
	__asm__ __volatile__("" : "+m" (a) : : "memory");
	feclearexcept(FE_ALL_EXCEPT);
	__asm__ __volatile__("" : "+m" (a) : : "memory");
}

PRIVATE inline void host_clear_flags(fpu_register & a, fpu_register & b)
{
	__asm__ __volatile__("" : "+m" (a), "+m" (b) : : "memory");
	feclearexcept(FE_ALL_EXCEPT);
	__asm__ __volatile__("" : "+m" (a), "+m" (b) : : "memory");
}

PRIVATE inline int host_flags(fpu_register & r)
{
	__asm__ __volatile__("" : "+m" (r) : : "memory");
	return fetestexcept(FE_ALL_EXCEPT);
}
#endif

// A finite result below the 68k's smallest normal number, 2^-16383 (the
// x87's is 2^-16382), that is non-zero or was rounded to zero. The 68k
// raises UNFL for it whether or not it is exact.
PRIVATE inline bool is_tiny(fpu_register const & r, bool rounded_to_zero)
{
	return !isnan(r) && !isinf(r) && fp_fabs(r) < 0x1p-16383L && (r != 0 || rounded_to_zero);
}

// The 68k exceptions of a result computed on the host since host_clear_flags
PRIVATE inline uae_u32 FFPU host_exceptions(fpu_register & r)
{
	int flags = host_flags(r);
	uae_u32 exc = 0;
	if (flags & FE_INVALID)
		exc |= FPSR_EXCEPTION_OPERR;
	if (flags & FE_DIVBYZERO)
		exc |= FPSR_EXCEPTION_DZ;
	if (flags & FE_OVERFLOW)
		exc |= FPSR_EXCEPTION_OVFL;
	if (flags & FE_INEXACT)
		exc |= FPSR_EXCEPTION_INEX2;
	if (is_tiny(r, flags & FE_UNDERFLOW))
		exc |= FPSR_EXCEPTION_UNFL;
	return exc;
}

// Set exceptions in the exception byte, and the accrued exceptions that the
// whole byte implies: an underflow accrues only if it was also inexact.
PRIVATE inline void FFPU raise_exceptions(uae_u32 exc)
{
	uae_u32 e = FPU fpsr.exception_status |= exc;
	uae_u32 accrued = 0;
	if (e & (FPSR_EXCEPTION_BSUN | FPSR_EXCEPTION_SNAN | FPSR_EXCEPTION_OPERR))
		accrued |= FPSR_ACCR_IOP;
	if (e & FPSR_EXCEPTION_OVFL)
		accrued |= FPSR_ACCR_OVFL;
	if ((e & FPSR_EXCEPTION_UNFL) && (e & FPSR_EXCEPTION_INEX2))
		accrued |= FPSR_ACCR_UNFL;
	if (e & FPSR_EXCEPTION_DZ)
		accrued |= FPSR_ACCR_DZ;
	if (e & (FPSR_EXCEPTION_OVFL | FPSR_EXCEPTION_INEX2 | FPSR_EXCEPTION_INEX1))
		accrued |= FPSR_ACCR_INEX;
	FPU fpsr.accrued_exception |= accrued;
}

// A signalling NaN in 68k extended (or packed) format: the top fraction bit
// clear and some other fraction bit set
PRIVATE inline bool is_snan_extended(uae_u32 wrd1, uae_u32 wrd2, uae_u32 wrd3)
{
	return (wrd1 & 0x7fff0000) == 0x7fff0000 && ((wrd2 & 0x3fffffff) | wrd3) && !(wrd2 & 0x40000000);
}

PRIVATE inline bool is_snan_single(uae_u32 value)
{
	return (value & 0x7f800000) == 0x7f800000 && (value & 0x003fffff) && !(value & 0x00400000);
}

PRIVATE inline bool is_snan_double(uae_u32 wrd1, uae_u32 wrd2)
{
	return (wrd1 & 0x7ff00000) == 0x7ff00000 && ((wrd1 & 0x0007ffff) | wrd2) && !(wrd1 & 0x00080000);
}

PRIVATE inline bool FFPU is_snan(fpu_register const & r)
{
	if (!isnan(r))
		return false;
	uae_u32 wrd1, wrd2, wrd3;
	extract_extended(r, &wrd1, &wrd2, &wrd3);
	return is_snan_extended(wrd1, wrd2, wrd3);
}

// snan is set if the source is a signalling NaN; loading one quiets it.
// inex1 is set if a packed decimal source is not exact in extended precision.
PRIVATE inline int FFPU get_fp_value (uae_u32 opcode, uae_u16 extra, fpu_register & src, bool & snan, bool & inex1)
{
	uaecptr tmppc;
	uae_u16 tmp;
	int size;
	int mode;
	int reg;
	uae_u32 ad = 0;
	static int sz1[8] = {4, 4, 12, 12, 2, 8, 1, 0};
	static int sz2[8] = {4, 4, 12, 12, 2, 8, 2, 0};

	// fpu_debug(("get_fp_value(%X,%X)\n",(int)opcode,(int)extra));
	// dump_first_bytes( regs.pc_p-4, 16 );

	snan = false;
	inex1 = false;
	if ((extra & 0x4000) == 0) {
		src = FPU registers[(extra >> 10) & 7];
		snan = is_snan(src);
		return 1;
	}
	mode = (opcode >> 3) & 7;
	reg = opcode & 7;
	size = (extra >> 10) & 7;

	fpu_debug(("get_fp_value mode=%d, reg=%d, size=%d\n",(int)mode,(int)reg,(int)size));

	switch (mode) {
	case 0:
		switch (size) {
		case 6:
			src = (fpu_register) (uae_s8) m68k_dreg (regs, reg);
			break;
		case 4:
			src = (fpu_register) (uae_s16) m68k_dreg (regs, reg);
			break;
		case 0:
			src = (fpu_register) (uae_s32) m68k_dreg (regs, reg);
			break;
		case 1:
			src = make_single(m68k_dreg (regs, reg));
			snan = is_snan_single(m68k_dreg (regs, reg));
			break;
		default:
			return 0;
		}
		return 1;
	case 1:
		return 0;
	case 2:
		ad = m68k_areg (regs, reg);
		break;
	case 3:
		ad = m68k_areg (regs, reg);
		m68k_areg (regs, reg) += reg == 7 ? sz2[size] : sz1[size];
		break;
	case 4:
		m68k_areg (regs, reg) -= reg == 7 ? sz2[size] : sz1[size];
		ad = m68k_areg (regs, reg);
		break;
	case 5:
		ad = m68k_areg (regs, reg) + (uae_s32) (uae_s16) next_iword();
		break;
	case 6:
		ad = get_disp_ea_020 (m68k_areg (regs, reg), next_iword());
		break;
	case 7:
		switch (reg) {
		case 0:
			ad = (uae_s32) (uae_s16) next_iword();
			break;
		case 1:
			ad = next_ilong();
			break;
		case 2:
			ad = m68k_getpc ();
			ad += (uae_s32) (uae_s16) next_iword();
			fpu_debug(("get_fp_value next_iword()=%X\n",ad-m68k_getpc()-2));
			break;
		case 3:
			tmppc = m68k_getpc ();
			tmp = (uae_u16)next_iword();
			ad = get_disp_ea_020 (tmppc, tmp);
			break;
		case 4:
			ad = m68k_getpc ();
			m68k_setpc (ad + sz2[size]);
			// Immediate addressing mode && Operation Length == Byte -> 
			// Use the low-order byte of the extension word.
			if(size == 6) ad++;
				break;
		default:
			return 0;
		}
	}

	fpu_debug(("get_fp_value m68k_getpc()=%X\n",m68k_getpc()));
	fpu_debug(("get_fp_value ad=%X\n",ad));
	fpu_debug(("get_fp_value get_long (ad)=%X\n",get_long (ad)));
	dump_first_bytes( get_real_address(ad)-64, 64 );
	dump_first_bytes( get_real_address(ad), 64 );

	switch (size) {
	case 0:
		src = (fpu_register) (uae_s32) get_long (ad);
		break;
	case 1: {
		uae_u32 wrd1 = get_long (ad);
		src = make_single(wrd1);
		snan = is_snan_single(wrd1);
		break;
	}
	case 2: {
		uae_u32 wrd1, wrd2, wrd3;
		wrd1 = get_long (ad);
		ad += 4;
		wrd2 = get_long (ad);
		ad += 4;
		wrd3 = get_long (ad);
		src = make_extended(wrd1, wrd2, wrd3);
		snan = is_snan_extended(wrd1, wrd2, wrd3);
		break;
	}
	case 3: {
		uae_u32 wrd1, wrd2, wrd3;
		wrd1 = get_long (ad);
		ad += 4;
		wrd2 = get_long (ad);
		ad += 4;
		wrd3 = get_long (ad);
		src = make_packed(wrd1, wrd2, wrd3, inex1);
		snan = is_snan_extended(wrd1, wrd2, wrd3);
		break;
	}
	case 4:
		src = (fpu_register) (uae_s16) get_word(ad);
		break;
	case 5: {
		uae_u32 wrd1, wrd2;
		wrd1 = get_long (ad);
		ad += 4;
		wrd2 = get_long (ad);
		src = make_double(wrd1, wrd2);
		snan = is_snan_double(wrd1, wrd2);
		break;
	}
	case 6:
		src = (fpu_register) (uae_s8) get_byte(ad);
		break;
	default:
		return 0;
	}
	
	// fpu_debug(("get_fp_value result = %.04f\n",(float)src));
	return 1;
}

/* Round the FP value to an integer according to the current m68k rounding mode */
PRIVATE inline fpu_register FFPU round_to_int(fpu_register const & src)
{
	fpu_register result;
	switch (get_fpcr() & 0x30) {
	case FPCR_ROUND_ZERO:
		result = fp_round_to_zero(src);
		break;
	case FPCR_ROUND_MINF:
		result = fp_round_to_minus_infinity(src);
		break;
	case FPCR_ROUND_NEAR:
		result = fp_round_to_nearest(src);
		break;
	case FPCR_ROUND_PINF:
		result = fp_round_to_plus_infinity(src);
		break;
	default:
		result = src; /* should never be reached */
		break;
	}
	return result;
}

/* Note in the FPSR that rounding to an integer changed the value. The Mac's
   own code reads this: the ROM's x^y converts y to an integer and takes the
   integer path unless the conversion was inexact. */
PRIVATE inline void FFPU set_inexact(fpu_register const & src, fpu_register const & result)
{
#if defined(FPU_USE_GENERIC_EXCEPTIONS) && defined(FPU_USE_GENERIC_ACCRUED_EXCEPTIONS)
	if (result != src && !isnan(src)) {
		FPU fpsr.exception_status |= FPSR_EXCEPTION_INEX2;
		FPU fpsr.accrued_exception |= FPSR_ACCR_INEX;
	}
#endif
}

/* Convert the FP value to an integer of the given width according to the
   current m68k rounding mode. Out of range values and infinities saturate;
   a NaN gives the top bits of its (quiet) significand. Both raise OPERR
   and not INEX2. */
PRIVATE inline uae_s32 FFPU toint(fpu_register const & src, int bits)
{
	if (isnan(src)) {
		uae_u32 wrd1, wrd2, wrd3;
		extract_extended(src, &wrd1, &wrd2, &wrd3);
		raise_exceptions(FPSR_EXCEPTION_OPERR |
			(is_snan_extended(wrd1, wrd2, wrd3) ? FPSR_EXCEPTION_SNAN : 0));
		return (uae_s32)((wrd2 | 0x40000000) >> (32 - bits));
	}
	fpu_register result = round_to_int(src);
	const uae_s32 max = (uae_s32)(0xffffffffu >> (33 - bits));
	if (result > max) {
		raise_exceptions(FPSR_EXCEPTION_OPERR);
		return max;
	}
	if (result < -(fpu_register)max - 1) {
		raise_exceptions(FPSR_EXCEPTION_OPERR);
		return -max - 1;
	}
	set_inexact(src, result);
	return (uae_s32)result;
}

// Round x to an integer in an FPCR rounding mode
PRIVATE inline fpu_register round_integer(fpu_register const & x, uae_u32 mode)
{
	switch (mode) {
	case FPCR_ROUND_ZERO: return fp_round_to_zero(x);
	case FPCR_ROUND_MINF: return fp_round_to_minus_infinity(x);
	case FPCR_ROUND_PINF: return fp_round_to_plus_infinity(x);
	default:              return fp_round_to_nearest(x);
	}
}

// Round x to a significand of the given number of bits in an FPCR rounding
// mode, keeping the full exponent range
PRIVATE inline fpu_register FFPU round_significand(fpu_register const & x, int bits, uae_u32 mode)
{
	if (x == 0 || isinf(x) || isnan(x))
		return x;
	int e = fp_ilogb(x);
	return fp_scalbn(round_integer(fp_scalbn(x, bits - 1 - e), mode), e - (bits - 1));
}

// The significand width of the FPCR's rounding precision: 24 bits for
// single, 53 for double (and, as in fs-uae, for the undefined setting), or 0
// for extended
PRIVATE inline int FFPU fpcr_bits(void)
{
	switch (get_rounding_precision()) {
	case FPCR_PRECISION_EXTENDED: return 0;
	case FPCR_PRECISION_SINGLE:   return 24;
	default:                      return 53;
	}
}

// Set the host's rounding direction to an FPCR rounding mode
PRIVATE inline void set_host_rounding(uae_u32 mode)
{
	static const int direction[4] = { FE_TONEAREST, FE_TOWARDZERO, FE_DOWNWARD, FE_UPWARD };
	fesetround(direction[(mode >> 4) & 3]);
}

// The result of an overflow, x giving its sign and significand: OVFL, with
// INEX2 only if x has more than the given number of significand bits, and
// infinity, or max in the rounding modes toward zero
PRIVATE inline fpu_register FFPU overflow_result(fpu_register const & x, int bits, fpu_register max, uae_u32 & exc)
{
	uae_u32 mode = get_rounding_mode();
	exc |= FPSR_EXCEPTION_OVFL;
	if (round_significand(x, bits, FPCR_ROUND_ZERO) != x)
		exc |= FPSR_EXCEPTION_INEX2;
	bool neg = isneg(x);
	fpu_register r = mode == FPCR_ROUND_ZERO || mode == (neg ? FPCR_ROUND_PINF : FPCR_ROUND_MINF) ? max : std::numeric_limits<fpu_register>::infinity();
	return neg ? -r : r;
}

// x rounded to single (24 bits) or double (53 bits) precision in the FPCR's
// mode, with that format's exponent range, as fs-uae's roundAndPackFloatx80
// does: below the smallest normal number the significand loses bits and UNFL
// is raised even if the result is exact; above the largest, the result is an
// overflow. overflow says x is beyond the extended range already.
PRIVATE inline fpu_register FFPU round_to_format(fpu_register const & x, int bits, uae_u32 & exc, bool overflow = false)
{
	int emin = bits == 24 ? -126 : -1022;
	int emax = bits == 24 ? 127 : 1023;
	fpu_register max = fp_scalbn(2 - fp_scalbn((fpu_register)1, 1 - bits), emax);
	if (overflow)
		return overflow_result(x, bits, max, exc);
	if (x == 0 || isinf(x) || isnan(x))
		return x;
	fpu_register r;
	if (fp_ilogb(x) < emin) {
		exc |= FPSR_EXCEPTION_UNFL;
		int shift = bits - 1 - emin;
		r = fp_scalbn(round_integer(fp_scalbn(x, shift), get_rounding_mode()), -shift);
	}
	else {
		r = round_significand(x, bits, get_rounding_mode());
		if (isinf(r) || fp_ilogb(r) > emax)
			return overflow_result(x, bits, max, exc);
	}
	if (r != x)
		exc |= FPSR_EXCEPTION_INEX2;
	return r;
}

// op(a, b) to be rounded to fewer bits: computed toward zero, with the last
// bit set if it is inexact (rounding to odd), which keeps it on the same side
// of every rounding boundary of a narrower format, so that rounding it again
// rounds the exact result. A result beyond the extended range sets overflow
// and is computed from operands scaled toward 1 instead, each to [1, 2) for a
// multiply or divide, both halved for an add or subtract. Adds the OPERR and
// DZ exceptions to exc.
template <typename Op>
PRIVATE inline fpu_register FFPU odd_rounded(fpu_register a, fpu_register b, Op op, bool scale_each, uae_u32 & exc, bool & overflow)
{
	overflow = false;
	set_host_rounding(FPCR_ROUND_ZERO);
	host_clear_flags(a, b);
	fpu_register x = op(a, b);
	int flags = host_flags(x);
	if (flags & FE_OVERFLOW) {
		overflow = true;
		bool lost = false;
		if (scale_each) {
			a = fp_scalbn(a, -fp_ilogb(a));
			b = fp_scalbn(b, -fp_ilogb(b));
		}
		else {
			fpu_register half_a = fp_scalbn(a, -1);
			fpu_register half_b = fp_scalbn(b, -1);
			// an operand too small to halve is far below the other's last bit
			lost = (a != 0 && half_a == 0) || (b != 0 && half_b == 0);
			a = half_a;
			b = half_b;
		}
		host_clear_flags(a, b);
		x = op(a, b);
		flags = host_flags(x) | (lost ? FE_INEXACT : 0);
	}
	set_host_rounding(FPCR_ROUND_NEAR);
	if (flags & FE_INVALID)
		exc |= FPSR_EXCEPTION_OPERR;
	if (flags & FE_DIVBYZERO)
		exc |= FPSR_EXCEPTION_DZ;
	if (flags & FE_INEXACT) {
		if (x == 0)
			x = isneg(x) ? -std::numeric_limits<fpu_register>::denorm_min() : std::numeric_limits<fpu_register>::denorm_min();
		else {
#if defined(USE_LONG_DOUBLE) && !defined(USE_QUAD_DOUBLE)
			fp_declare_init_shape(sxp, x, extended);
#else
			fp_declare_init_shape(sxp, x, double);
#endif
			sxp->ieee.mantissa1 |= 1;
		}
	}
	else if (x == 0 && get_rounding_mode() == FPCR_ROUND_MINF) {
		// an exact zero sum of operands of opposite signs is -0 rounding
		// toward minus infinity
		set_host_rounding(FPCR_ROUND_MINF);
		host_clear_flags(a, b);
		x = op(a, b);
		host_flags(x);
		set_host_rounding(FPCR_ROUND_NEAR);
	}
	return x;
}

// op(a, b) rounded once to single (24 bits) or double (53 bits) precision in
// the FPCR's mode, with that format's exponent range; adds its exceptions to
// exc
template <typename Op>
PRIVATE inline fpu_register FFPU format_rounded(fpu_register a, fpu_register b, Op op, bool scale_each, int bits, uae_u32 & exc)
{
	bool overflow;
	fpu_register x = odd_rounded(a, b, op, scale_each, exc, overflow);
	return round_to_format(x, bits, exc, overflow);
}

// x from odd_rounded rounded to 24 bits in the FPCR's mode, keeping the
// extended exponent range, as FSGLDIV and FSGLMUL do; adds its exceptions to
// exc. Below the 68k's smallest normal number, 2^-16383, the significand
// loses bits and UNFL is raised even if the result is exact. In the modes
// toward zero an overflow gives the largest extended number, as in fs-uae.
PRIVATE inline fpu_register FFPU sgl_rounded(fpu_register const & x, uae_u32 & exc, bool overflow)
{
	fpu_register max = std::numeric_limits<fpu_register>::max();
	if (overflow)
		return overflow_result(x, 24, max, exc);
	fpu_register r;
	if (is_tiny(x, false)) {
		exc |= FPSR_EXCEPTION_UNFL;
		r = fp_scalbn(round_integer(fp_scalbn(x, 23 + 16383), get_rounding_mode()), -(23 + 16383));
	}
	else {
		r = round_significand(x, 24, get_rounding_mode());
		if (isinf(r) && !isinf(x))
			return overflow_result(x, 24, max, exc);
	}
	if (!isnan(x) && r != x)
		exc |= FPSR_EXCEPTION_INEX2;
	return r;
}

// A result from the host's math library rounded to the FPCR's precision of
// bits: OPERR, DZ and INEX2 come from the host's flags for it, OVFL and UNFL
// from the rounding
PRIVATE inline fpu_register FFPU library_rounded(fpu_register const & x, int bits, int flags, uae_u32 & exc)
{
	if (flags & FE_INVALID)
		exc |= FPSR_EXCEPTION_OPERR;
	if (flags & FE_DIVBYZERO)
		exc |= FPSR_EXCEPTION_DZ;
	if (flags & FE_INEXACT)
		exc |= FPSR_EXCEPTION_INEX2;
	return round_to_format(x, bits, exc, (flags & FE_OVERFLOW) && isinf(x));
}

// The exceptions of storing x in a format with the given significand width
// and smallest normal number, from the host's flags for the conversion. An
// overflow is inexact only if significand bits are lost; an underflow is
// raised whether or not it is exact.
PRIVATE inline uae_u32 FFPU store_exceptions(fpu_register const & x, int flags, int bits, fpu_register min_normal)
{
	if (isnan(x))
		return is_snan(x) ? FPSR_EXCEPTION_SNAN : 0;
	uae_u32 exc = 0;
	if (flags & FE_OVERFLOW) {
		exc |= FPSR_EXCEPTION_OVFL;
		if (round_significand(x, bits, FPCR_ROUND_NEAR) != x)
			exc |= FPSR_EXCEPTION_INEX2;
	}
	else if (flags & FE_INEXACT)
		exc |= FPSR_EXCEPTION_INEX2;
	if (x != 0 && !isinf(x) && fp_fabs(x) < min_normal)
		exc |= FPSR_EXCEPTION_UNFL;
	return exc;
}

// extract_single and extract_double, rounding in the FPCR's mode and raising
// the exceptions of the conversion
PRIVATE inline uae_u32 FFPU store_single(fpu_register const & value)
{
	fpu_register x = value;
	set_host_rounding(get_rounding_mode());
	host_clear_flags(x);
	uae_u32 result = extract_single(x);
	__asm__ __volatile__("" : "+m" (result) : : "memory");
	int flags = host_flags(x);
	set_host_rounding(FPCR_ROUND_NEAR);
	raise_exceptions(store_exceptions(x, flags, 24, 0x1p-126L));
	return result;
}

PRIVATE inline void FFPU store_double(fpu_register const & value, uae_u32 * wrd1, uae_u32 * wrd2)
{
	fpu_register x = value;
	set_host_rounding(get_rounding_mode());
	host_clear_flags(x);
	extract_double(x, wrd1, wrd2);
	__asm__ __volatile__("" : "+m" (*wrd1), "+m" (*wrd2) : : "memory");
	int flags = host_flags(x);
	set_host_rounding(FPCR_ROUND_NEAR);
	raise_exceptions(store_exceptions(x, flags, 53, 0x1p-1022L));
}

PRIVATE inline int FFPU put_fp_value (uae_u32 opcode, uae_u16 extra, fpu_register const & value)
{
	uae_u16 tmp;
	uaecptr tmppc;
	int size;
	int mode;
	int reg;
	uae_u32 ad;
	static int sz1[8] = {4, 4, 12, 12, 2, 8, 1, 12};
	static int sz2[8] = {4, 4, 12, 12, 2, 8, 2, 12};

	// fpu_debug(("put_fp_value(%.04f,%X,%X)\n",(float)value,(int)opcode,(int)extra));

	if ((extra & 0x4000) == 0) {
		int dest_reg = (extra >> 10) & 7;
		FPU registers[dest_reg] = value;
		make_fpsr(FPU registers[dest_reg]);
		return 1;
	}
	mode = (opcode >> 3) & 7;
	reg = opcode & 7;
	size = (extra >> 10) & 7;
	ad = 0xffffffff;
	switch (mode) {
	case 0:
		switch (size) {
		case 6:
			m68k_dreg (regs, reg) = ((toint(value, 8) & 0xff)
									 | (m68k_dreg (regs, reg) & ~0xff));
			break;
		case 4:
			m68k_dreg (regs, reg) = ((toint(value, 16) & 0xffff)
									 | (m68k_dreg (regs, reg) & ~0xffff));
			break;
		case 0:
			m68k_dreg (regs, reg) = toint(value, 32);
			break;
		case 1:
			m68k_dreg (regs, reg) = store_single(value);
			break;
		default:
			return 0;
		}
		return 1;
	case 1:
		return 0;
	case 2:
		ad = m68k_areg (regs, reg);
		break;
	case 3:
		ad = m68k_areg (regs, reg);
		m68k_areg (regs, reg) += reg == 7 ? sz2[size] : sz1[size];
		break;
	case 4:
		m68k_areg (regs, reg) -= reg == 7 ? sz2[size] : sz1[size];
		ad = m68k_areg (regs, reg);
		break;
	case 5:
		ad = m68k_areg (regs, reg) + (uae_s32) (uae_s16) next_iword();
		break;
	case 6:
		ad = get_disp_ea_020 (m68k_areg (regs, reg), next_iword());
		break;
	case 7:
		switch (reg) {
		case 0:
			ad = (uae_s32) (uae_s16) next_iword();
			break;
		case 1:
			ad = next_ilong();
			break;
		case 2:
			ad = m68k_getpc ();
			ad += (uae_s32) (uae_s16) next_iword();
			break;
		case 3:
			tmppc = m68k_getpc ();
			tmp = (uae_u16)next_iword();
			ad = get_disp_ea_020 (tmppc, tmp);
			break;
		case 4:
			ad = m68k_getpc ();
			m68k_setpc (ad + sz2[size]);
			break;
		default:
			return 0;
		}
	}
	switch (size) {
	case 0:
		put_long (ad, toint(value, 32));
		break;
	case 1:
		put_long (ad, store_single(value));
		break;
	case 2: {
		uae_u32 wrd1, wrd2, wrd3;
		extract_extended(value, &wrd1, &wrd2, &wrd3);
		if (is_snan_extended(wrd1, wrd2, wrd3)) {
			raise_exceptions(FPSR_EXCEPTION_SNAN);
			wrd2 |= 0x40000000;	// stored quiet
		}
		put_long (ad, wrd1);
		ad += 4;
		put_long (ad, wrd2);
		ad += 4;
		put_long (ad, wrd3);
		break;
	}
	case 3:
	case 7: {
		// static k-factor in the extension word, or dynamic in Dn; 7 bits, signed
		int k = size == 3 ? (extra & 0x7f) : (m68k_dreg (regs, (extra >> 4) & 7) & 0x7f);
		if (k & 0x40)
			k -= 0x80;
		uae_u32 wrd1, wrd2, wrd3;
		if (is_snan(value))
			raise_exceptions(FPSR_EXCEPTION_SNAN);
		extract_packed(value, k, &wrd1, &wrd2, &wrd3);
		put_long (ad, wrd1);
		ad += 4;
		put_long (ad, wrd2);
		ad += 4;
		put_long (ad, wrd3);
		break;
	}
	case 4:
		put_word(ad, (uae_s16) toint(value, 16));
		break;
	case 5: {
		uae_u32 wrd1, wrd2;
		store_double(value, &wrd1, &wrd2);
		put_long (ad, wrd1);
		ad += 4;
		put_long (ad, wrd2);
		break;
	}
	case 6:
		put_byte(ad, (uae_s8) toint(value, 8));
		break;
	default:
		return 0;
	}
	return 1;
}

PRIVATE inline int FFPU get_fp_ad(uae_u32 opcode, uae_u32 * ad)
{
	uae_u16 tmp;
	uaecptr tmppc;
	int mode;
	int reg;

	mode = (opcode >> 3) & 7;
	reg = opcode & 7;
	switch (mode) {
	case 0:
	case 1:
		return 0;
	case 2:
		*ad = m68k_areg (regs, reg);
		break;
	case 3:
		*ad = m68k_areg (regs, reg);
		break;
	case 4:
		*ad = m68k_areg (regs, reg);
		break;
	case 5:
		*ad = m68k_areg (regs, reg) + (uae_s32) (uae_s16) next_iword();
		break;
	case 6:
		*ad = get_disp_ea_020 (m68k_areg (regs, reg), next_iword());
		break;
	case 7:
		switch (reg) {
		case 0:
			*ad = (uae_s32) (uae_s16) next_iword();
			break;
		case 1:
			*ad = next_ilong();
			break;
		case 2:
			*ad = m68k_getpc ();
			*ad += (uae_s32) (uae_s16) next_iword();
			break;
		case 3:
			tmppc = m68k_getpc ();
			tmp = (uae_u16)next_iword();
			*ad = get_disp_ea_020 (tmppc, tmp);
			break;
		default:
			return 0;
		}
	}
	return 1;
}

#if FPU_DEBUG
# define CONDRET(s,x) fpu_debug(("fpp_cond %s = %d\n",s,(uint32)(x))); return (x)
#else
# define CONDRET(s,x) return (x)
#endif

PRIVATE inline int FFPU fpp_cond(int condition)
{
	int N	= (FPU result < 0.0);
	int Z	= (FPU result == 0.0);
	int NaN	= isnan(FPU result);
	
	if (NaN) {
		N = Z = 0;
		// the IEEE-nonaware conditions signal an unordered comparison
		if ((condition & 0x30) == 0x10) {
			FPU fpsr.exception_status |= FPSR_EXCEPTION_BSUN;
			FPU fpsr.accrued_exception |= FPSR_ACCR_IOP;
		}
	}

	switch (condition) {
	case 0x00:	CONDRET("False",0);
	case 0x01:	CONDRET("Equal",Z);
	case 0x02:	CONDRET("Ordered Greater Than",!(NaN || Z || N));
	case 0x03:	CONDRET("Ordered Greater Than or Equal",Z || !(NaN || N));
	case 0x04:	CONDRET("Ordered Less Than",N && !(NaN || Z));
	case 0x05:	CONDRET("Ordered Less Than or Equal",Z || (N && !NaN));
	case 0x06:	CONDRET("Ordered Greater or Less Than",!(NaN || Z));
	case 0x07:	CONDRET("Ordered",!NaN);
	case 0x08:	CONDRET("Unordered",NaN);
	case 0x09:	CONDRET("Unordered or Equal",NaN || Z);
	case 0x0a:	CONDRET("Unordered or Greater Than",NaN || !(N || Z));
	case 0x0b:	CONDRET("Unordered or Greater or Equal",NaN || Z || !N);
	case 0x0c:	CONDRET("Unordered or Less Than",NaN || (N && !Z));
	case 0x0d:	CONDRET("Unordered or Less or Equal",NaN || Z || N);
	case 0x0e:	CONDRET("Not Equal",!Z);
	case 0x0f:	CONDRET("True",1);
	case 0x10:	CONDRET("Signaling False",0);
	case 0x11:	CONDRET("Signaling Equal",Z);
	case 0x12:	CONDRET("Greater Than",!(NaN || Z || N));
	case 0x13:	CONDRET("Greater Than or Equal",Z || !(NaN || N));
	case 0x14:	CONDRET("Less Than",N && !(NaN || Z));
	case 0x15:	CONDRET("Less Than or Equal",Z || (N && !NaN));
	case 0x16:	CONDRET("Greater or Less Than",!(NaN || Z));
	case 0x17:	CONDRET("Greater, Less or Equal",!NaN);
	case 0x18:	CONDRET("Not Greater, Less or Equal",NaN);
	case 0x19:	CONDRET("Not Greater or Less Than",NaN || Z);
	case 0x1a:	CONDRET("Not Less Than or Equal",NaN || !(N || Z));
	case 0x1b:	CONDRET("Not Less Than",NaN || Z || !N);
	case 0x1c:	CONDRET("Not Greater Than or Equal", NaN || (N && !Z));
	case 0x1d:	CONDRET("Not Greater Than",NaN || Z || N);
	case 0x1e:	CONDRET("Signaling Not Equal",!Z);
	case 0x1f:	CONDRET("Signaling True",1);
	default:	CONDRET("",-1);
	}
}

void FFPU fpuop_dbcc(uae_u32 opcode, uae_u32 extra)
{
	fpu_debug(("fdbcc_opp %X, %X at %08lx\n", (uae_u32)opcode, (uae_u32)extra, m68k_getpc ()));

	uaecptr pc = (uae_u32) m68k_getpc ();
	uae_s32 disp = (uae_s32) (uae_s16) next_iword();
	int cc = fpp_cond(extra & 0x3f);
	if (cc == -1) {
		m68k_setpc (pc - 4);
		op_illg (opcode);
	} else if (!cc) {
		int reg = opcode & 0x7;

		// this may have leaked.
		/*
		m68k_dreg (regs, reg) = ((m68k_dreg (regs, reg) & ~0xffff)
				| ((m68k_dreg (regs, reg) - 1) & 0xffff));
		*/
		m68k_dreg (regs, reg) = ((m68k_dreg (regs, reg) & 0xffff0000)
				| (((m68k_dreg (regs, reg) & 0xffff) - 1) & 0xffff));


		// condition reversed.
		// if ((m68k_dreg (regs, reg) & 0xffff) == 0xffff)
		if ((m68k_dreg (regs, reg) & 0xffff) != 0xffff) {
			m68k_setpc (pc + disp);
			check_t0_trace ();
		}
	}
}

void FFPU fpuop_scc(uae_u32 opcode, uae_u32 extra)
{
	fpu_debug(("fscc_opp %X, %X at %08lx\n", (uae_u32)opcode, (uae_u32)extra, m68k_getpc ()));
	
	uae_u32 ad;
	int cc = fpp_cond(extra & 0x3f);
	if (cc == -1) {
		m68k_setpc (m68k_getpc () - 4);
		op_illg (opcode);
	}
	else if ((opcode & 0x38) == 0) {
		m68k_dreg (regs, opcode & 7) = (m68k_dreg (regs, opcode & 7) & ~0xff) |
		(cc ? 0xff : 0x00);
	}
	else if (get_fp_ad(opcode, &ad) == 0) {
		m68k_setpc (m68k_getpc () - 4);
		op_illg (opcode);
	}
	else
		put_byte(ad, cc ? 0xff : 0x00);
}

void FFPU fpuop_trapcc(uae_u32 opcode, uaecptr oldpc)
{
	fpu_debug(("ftrapcc_opp %X at %08lx\n", (uae_u32)opcode, m68k_getpc ()));
	
	int cc = fpp_cond(opcode & 0x3f);
	if (cc == -1) {
		m68k_setpc (oldpc);
		op_illg (opcode);
	}
	if (cc)
		Exception(7, oldpc - 2);
}

// NOTE that we get here also when there is a FNOP (nontrapping false, displ 0)
void FFPU fpuop_bcc(uae_u32 opcode, uaecptr pc, uae_u32 extra)
{
	fpu_debug(("fbcc_opp %X, %X at %08lx, jumpto=%X\n", (uae_u32)opcode, (uae_u32)extra, m68k_getpc (), extra ));

	int cc = fpp_cond(opcode & 0x3f);
	if (cc == -1) {
		m68k_setpc (pc);
		op_illg (opcode);
	}
	else if (cc) {
		if ((opcode & 0x40) == 0)
			extra = (uae_s32) (uae_s16) extra;
		m68k_setpc (pc + extra);
		check_t0_trace ();
	}
}

// FSAVE has no post-increment
// 0x1f180000 == IDLE state frame, coprocessor version number 1F
void FFPU fpuop_save(uae_u32 opcode)
{
	fpu_debug(("fsave_opp at %08lx\n", m68k_getpc ()));

	uae_u32 ad;
	int incr = (opcode & 0x38) == 0x20 ? -1 : 1;
	int i;

	if (get_fp_ad(opcode, &ad) == 0) {
		m68k_setpc (m68k_getpc () - 2);
		op_illg (opcode);
		return;
	}

	if (CPUType == 4) {
		// Put 4 byte 68040 IDLE frame.
		if (incr < 0) {
			ad -= 4;
			put_long (ad, 0x41000000);
		}
		else {
			put_long (ad, 0x41000000);
			ad += 4;
		}
	} else {
		// Put 28 byte 68881 IDLE frame.
		if (incr < 0) {
			fpu_debug(("fsave_opp pre-decrement\n"));
			ad -= 4;
			// What's this? Some BIU flags, or (incorrectly placed) command/condition?
			put_long (ad, 0x70000000);
			for (i = 0; i < 5; i++) {
				ad -= 4;
				put_long (ad, 0x00000000);
			}
			ad -= 4;
			put_long (ad, 0x1f180000); // IDLE, vers 1f
		}
		else {
			put_long (ad, 0x1f180000); // IDLE, vers 1f
			ad += 4;
			for (i = 0; i < 5; i++) {
				put_long (ad, 0x00000000);
				ad += 4;
			}
			// What's this? Some BIU flags, or (incorrectly placed) command/condition?
			put_long (ad, 0x70000000);
			ad += 4;
		}
	}
	if ((opcode & 0x38) == 0x18) {
		m68k_areg (regs, opcode & 7) = ad; // Never executed on a 68881
		fpu_debug(("PROBLEM: fsave_opp post-increment\n"));
	}
	if ((opcode & 0x38) == 0x20) {
		m68k_areg (regs, opcode & 7) = ad;
		fpu_debug(("fsave_opp pre-decrement %X -> A%d\n",ad,opcode & 7));
	}
}

// FRESTORE has no pre-decrement
void FFPU fpuop_restore(uae_u32 opcode)
{
	fpu_debug(("frestore_opp at %08lx\n", m68k_getpc ()));

	uae_u32 ad;
	uae_u32 d;
	int incr = (opcode & 0x38) == 0x20 ? -1 : 1;

	if (get_fp_ad(opcode, &ad) == 0) {
		m68k_setpc (m68k_getpc () - 2);
		op_illg (opcode);
		return;
	}

	if (CPUType == 4) {
		// 68040
		if (incr < 0) {
			fpu_debug(("PROBLEM: frestore_opp incr < 0\n"));
			// this may be wrong, but it's never called.
			ad -= 4;
			d = get_long (ad);
			if ((d & 0xff000000) != 0) { // Not a NULL frame?
				if ((d & 0x00ff0000) == 0) { // IDLE
					fpu_debug(("frestore_opp found IDLE frame at %X\n",ad-4));
				}
				else if ((d & 0x00ff0000) == 0x00300000) { // UNIMP
					fpu_debug(("PROBLEM: frestore_opp found UNIMP frame at %X\n",ad-4));
					ad -= 44;
				}
				else if ((d & 0x00ff0000) == 0x00600000) { // BUSY
					fpu_debug(("PROBLEM: frestore_opp found BUSY frame at %X\n",ad-4));
					ad -= 92;
				}
			}
		}
		else {
			d = get_long (ad);
			fpu_debug(("frestore_opp frame at %X = %X\n",ad,d));
			ad += 4;
			if ((d & 0xff000000) != 0) { // Not a NULL frame?
				if ((d & 0x00ff0000) == 0) { // IDLE
					fpu_debug(("frestore_opp found IDLE frame at %X\n",ad-4));
				}
				else if ((d & 0x00ff0000) == 0x00300000) { // UNIMP
					fpu_debug(("PROBLEM: frestore_opp found UNIMP frame at %X\n",ad-4));
					ad += 44;
				}
				else if ((d & 0x00ff0000) == 0x00600000) { // BUSY
					fpu_debug(("PROBLEM: frestore_opp found BUSY frame at %X\n",ad-4));
					ad += 92;
				}
			}
		}
	}
	else {
		// 68881
		if (incr < 0) {
			fpu_debug(("PROBLEM: frestore_opp incr < 0\n"));
			// this may be wrong, but it's never called.
			ad -= 4;
			d = get_long (ad);
			if ((d & 0xff000000) != 0) {
				if ((d & 0x00ff0000) == 0x00180000)
					ad -= 6 * 4;
				else if ((d & 0x00ff0000) == 0x00380000)
					ad -= 14 * 4;
				else if ((d & 0x00ff0000) == 0x00b40000)
					ad -= 45 * 4;
			}
		}
		else {
			d = get_long (ad);
			fpu_debug(("frestore_opp frame at %X = %X\n",ad,d));
			ad += 4;
			if ((d & 0xff000000) != 0) { // Not a NULL frame?
				if ((d & 0x00ff0000) == 0x00180000) { // IDLE
					fpu_debug(("frestore_opp found IDLE frame at %X\n",ad-4));
					ad += 6 * 4;
				}
				else if ((d & 0x00ff0000) == 0x00380000) {// UNIMP? shouldn't it be 3C?
					ad += 14 * 4;
					fpu_debug(("PROBLEM: frestore_opp found UNIMP? frame at %X\n",ad-4));
				}
				else if ((d & 0x00ff0000) == 0x00b40000) {// BUSY
					fpu_debug(("PROBLEM: frestore_opp found BUSY frame at %X\n",ad-4));
					ad += 45 * 4;
				}
			}
		}
	}
	// A NULL frame resets the FPU, as on the real chip.
	if ((d & 0xff000000) == 0)
		fpu_reset();
	if ((opcode & 0x38) == 0x18) {
		m68k_areg (regs, opcode & 7) = ad;
		fpu_debug(("frestore_opp post-increment %X -> A%d\n",ad,opcode & 7));
	}
	if ((opcode & 0x38) == 0x20) {
		m68k_areg (regs, opcode & 7) = ad; // Never executed on a 68881
		fpu_debug(("PROBLEM: frestore_opp pre-decrement\n"));
	}
}

// Number of operands of an arithmetic opmode that writes FPn (or sets the
// condition codes, for FCMP and FTST): 1, 2, or 0 if it is not one
PRIVATE inline int FFPU arithmetic_operands(uae_u32 op)
{
	switch (op) {
	case 0x00: case 0x01: case 0x02: case 0x03: case 0x04: case 0x06:
	case 0x08: case 0x09: case 0x0a: case 0x0c: case 0x0d: case 0x0e:
	case 0x0f: case 0x10: case 0x11: case 0x12: case 0x14: case 0x15:
	case 0x16: case 0x18: case 0x19: case 0x1a: case 0x1c: case 0x1d:
	case 0x1e: case 0x1f: case 0x30: case 0x31: case 0x32: case 0x33:
	case 0x34: case 0x35: case 0x36: case 0x37: case 0x3a:
		return 1;
	case 0x20: case 0x21: case 0x22: case 0x23: case 0x24: case 0x25:
	case 0x26: case 0x27: case 0x28: case 0x38:
		return 2;
	case 0x40: case 0x41: case 0x44: case 0x45: case 0x58: case 0x5a:
	case 0x5c: case 0x5e:
		return FPU is_integral ? 1 : 0;
	case 0x60: case 0x62: case 0x63: case 0x64: case 0x66: case 0x67:
	case 0x68: case 0x6c:
		return FPU is_integral ? 2 : 0;
	}
	return 0;
}

// op(a, b) rounded to the FPCR's precision and mode. The x87 does both for
// the basic operations, keeping the extended exponent range as the 68881
// does; the empty asm statements keep the operation between the fldcw's.
template <typename Op>
PRIVATE inline fpu_register FFPU fpcr_rounded(fpu_register a, fpu_register b, Op op)
{
#if defined(USE_X87_ASSEMBLY)
	if (FPU x87_cw_fpcr != 0) {
		__asm__ __volatile__("fldcw %0" : : "m" (FPU x87_cw_fpcr));
		__asm__ __volatile__("" : "+t" (a));
		__asm__ __volatile__("" : "+t" (b));
		fpu_register r = op(a, b);
		__asm__ __volatile__("" : "+t" (r));
		__asm__ __volatile__("fldcw %0" : : "m" (FPU x87_cw_default));
		return r;
	}
#endif
	return op(a, b);
}

PRIVATE inline fpu_register fpcr_add(fpu_register a, fpu_register b) { return a + b; }
PRIVATE inline fpu_register fpcr_sub(fpu_register a, fpu_register b) { return a - b; }
PRIVATE inline fpu_register fpcr_mul(fpu_register a, fpu_register b) { return a * b; }
PRIVATE inline fpu_register fpcr_div(fpu_register a, fpu_register b) { return a / b; }
PRIVATE inline fpu_register fpcr_sqrt(fpu_register a, fpu_register) { return fp_sqrt(a); }

// The exceptions of op(a, b) when it overflows at extended precision: OVFL,
// with INEX2 only if significand bits are lost. Scaling the operands toward 1 keeps the result's significand: each
// to [1, 2) for a multiply or divide, both halved for an add or subtract.
template <typename Op>
PRIVATE inline uae_u32 FFPU overflow_exceptions(fpu_register a, fpu_register b, Op op, bool scale_each)
{
	if (scale_each) {
		a = fp_scalbn(a, -fp_ilogb(a));
		b = fp_scalbn(b, -fp_ilogb(b));
	}
	else {
		fpu_register half_a = fp_scalbn(a, -1);
		fpu_register half_b = fp_scalbn(b, -1);
		// an operand too small to halve is far below the other's last bit
		if ((a != 0 && half_a == 0) || (b != 0 && half_b == 0))
			return FPSR_EXCEPTION_OVFL | FPSR_EXCEPTION_INEX2;
		a = half_a;
		b = half_b;
	}
	host_clear_flags(a, b);
	fpu_register r = fpcr_rounded(a, b, op);
	bool inexact = host_flags(r) & FE_INEXACT;
	return FPSR_EXCEPTION_OVFL | (inexact ? FPSR_EXCEPTION_INEX2 : 0);
}

// op(a, b) rounded to the given number of significand bits, 24 or 53, in the
// FPCR's mode with that format's exponent range, or to the FPCR's precision
// and mode if bits is 0; adds its exceptions to exc
template <typename Op>
PRIVATE inline fpu_register FFPU rounded_op(fpu_register a, fpu_register b, Op op, bool scale_each, int bits, uae_u32 & exc)
{
	if (bits)
		return format_rounded(a, b, op, scale_each, bits, exc);
	host_clear_flags(a, b);
	fpu_register r = fpcr_rounded(a, b, op);
	uae_u32 e = host_exceptions(r);
	if (e & FPSR_EXCEPTION_OVFL)
		e = overflow_exceptions(a, b, op, scale_each);
	exc |= e;
	return r;
}

// FMOD and FREM: dest becomes the remainder of dest / src with the quotient
// rounded toward zero (FMOD) or to nearest (FREM), and the quotient byte gets
// the low 7 bits of that quotient. NaN operands are handled by the caller.
// Returns the exceptions: the remainder is exact, but may be tiny.
PRIVATE inline uae_u32 FFPU fmod_frem(fpu_register & dest, fpu_register const & src, bool rem)
{
	uae_u32 sign = get_quotient_sign(dest, src);
	uae_u32 q = 0;
	if (isinf(dest) || src == 0) {
		make_nan(dest);
		FPU fpsr.quotient = 0;
		return FPSR_EXCEPTION_OPERR;
	}
	else if (!isinf(src) && dest != 0) {
		fpu_register a = fp_fabs(src);
		fpu_register mod = fp_fmod(dest, src);
		// what is left over 128*|src| holds the low 7 quotient bits; when that
		// would overflow, |dest| is already smaller. Every subtraction is exact.
		fpu_register a128 = a * 128;
		fpu_register t = isinf(a128) ? fp_fabs(dest) : fp_fabs(fp_fmod(dest, a128));
		for (int bit = 6; bit >= 0; bit--) {
			fpu_register step = fp_scalbn(a, bit);
			if (t >= step) {
				t -= step;
				q |= 1 << bit;
			}
		}
		if (rem) {
			fpu_register r = fp_remainder(dest, src);
			if (r != mod)
				q = (q + 1) & 0x7f;
			mod = r;
		}
		dest = mod;
	}
	FPU fpsr.quotient = sign | (q << 16);
	return is_tiny(dest, false) ? FPSR_EXCEPTION_UNFL : 0;
}

// The MC68881/68882 constant ROM. The values are the exact 68k bit patterns;
// inexact marks the constants that raise INEX2, and rndoff adjusts their last
// bit in each rounding mode (RN, RZ, RM, RP), as measured on real hardware by
// WinUAE/fs-uae.
struct fmovecr_entry {
	uae_u32 wrd1, wrd2, wrd3;
	uae_u8 inexact;
	uae_s8 rndoff[4];
};

static const fmovecr_entry fmovecr_table[22] = {
	{ 0x40000000, 0xc90fdaa2, 0x2168c235, 1, {0,-1,-1, 0} }, // 0x00 pi
	{ 0x3ffd0000, 0x9a209a84, 0xfbcff798, 1, {0, 0, 0, 1} }, // 0x0b log10(2)
	{ 0x40000000, 0xadf85458, 0xa2bb4a9a, 1, {0, 0, 0, 1} }, // 0x0c e
	{ 0x3fff0000, 0xb8aa3b29, 0x5c17f0bc, 1, {0,-1,-1, 0} }, // 0x0d log2(e)
	{ 0x3ffd0000, 0xde5bd8a9, 0x37287195, 0, {0, 0, 0, 0} }, // 0x0e log10(e)
	{ 0x00000000, 0x00000000, 0x00000000, 0, {0, 0, 0, 0} }, // 0x0f 0.0
	{ 0x3ffe0000, 0xb17217f7, 0xd1cf79ac, 1, {0,-1,-1, 0} }, // 0x30 ln(2)
	{ 0x40000000, 0x935d8ddd, 0xaaa8ac17, 1, {0,-1,-1, 0} }, // 0x31 ln(10)
	{ 0x3fff0000, 0x80000000, 0x00000000, 0, {0, 0, 0, 0} }, // 0x32 1e0
	{ 0x40020000, 0xa0000000, 0x00000000, 0, {0, 0, 0, 0} }, // 0x33 1e1
	{ 0x40050000, 0xc8000000, 0x00000000, 0, {0, 0, 0, 0} }, // 0x34 1e2
	{ 0x400c0000, 0x9c400000, 0x00000000, 0, {0, 0, 0, 0} }, // 0x35 1e4
	{ 0x40190000, 0xbebc2000, 0x00000000, 0, {0, 0, 0, 0} }, // 0x36 1e8
	{ 0x40340000, 0x8e1bc9bf, 0x04000000, 0, {0, 0, 0, 0} }, // 0x37 1e16
	{ 0x40690000, 0x9dc5ada8, 0x2b70b59e, 1, {0,-1,-1, 0} }, // 0x38 1e32
	{ 0x40d30000, 0xc2781f49, 0xffcfa6d5, 1, {0, 0, 0, 1} }, // 0x39 1e64
	{ 0x41a80000, 0x93ba47c9, 0x80e98ce0, 1, {0,-1,-1, 0} }, // 0x3a 1e128
	{ 0x43510000, 0xaa7eebfb, 0x9df9de8e, 1, {0,-1,-1, 0} }, // 0x3b 1e256
	{ 0x46a30000, 0xe319a0ae, 0xa60e91c7, 1, {0,-1,-1, 0} }, // 0x3c 1e512
	{ 0x4d480000, 0xc9767586, 0x81750c17, 1, {0, 0, 0, 1} }, // 0x3d 1e1024
	{ 0x5a920000, 0x9e8b3b5d, 0xc53d5de5, 1, {0,-1,-1, 0} }, // 0x3e 1e2048
	{ 0x75250000, 0xc4605202, 0x8a20979b, 1, {0,-1,-1, 0} }  // 0x3f 1e4096
};

// Index into fmovecr_table of a ROM offset, or -1 if there is no constant
PRIVATE inline int fmovecr_index(uae_u32 offset)
{
	if (offset == 0x00)
		return 0;
	if (offset >= 0x0b && offset <= 0x0f)
		return offset - 0x0b + 1;
	if (offset >= 0x30 && offset <= 0x3f)
		return offset - 0x30 + 6;
	return -1;
}

void FFPU fpuop_arithmetic(uae_u32 opcode, uae_u32 extra)
{
	int reg;
	fpu_register src;

	fpu_debug(("FPP %04lx %04x at %08lx\n", opcode & 0xffff, extra & 0xffff,
			   m68k_getpc () - 4));

	dump_registers( "START");

	switch ((extra >> 13) & 0x7) {
	case 3: {
		fpu_debug(("FMOVE -> <ea>\n"));
		// the store sets the exceptions afresh; an illegal one leaves them
		uae_u32 exception_status = FPU fpsr.exception_status;
		FPU fpsr.exception_status = 0;
		if (put_fp_value (opcode, extra, FPU registers[(extra >> 7) & 7]) == 0) {
			FPU fpsr.exception_status = exception_status;
			m68k_setpc (m68k_getpc () - 4);
			op_illg (opcode);
		}
		dump_registers( "END  ");
		return;
	}
	case 4:
	case 5:
		if ((opcode & 0x38) == 0) {
			if (extra & 0x2000) { // dr bit
				if (extra & 0x1000) {
					// according to the manual, the msb bits are always zero.
					m68k_dreg (regs, opcode & 7) = get_fpcr() & 0xFFFF;
					fpu_debug(("FMOVEM FPU fpcr (%X) -> D%d\n", get_fpcr(), opcode & 7));
				}
				if (extra & 0x0800) {
					m68k_dreg (regs, opcode & 7) = get_fpsr();
					fpu_debug(("FMOVEM FPU fpsr (%X) -> D%d\n", get_fpsr(), opcode & 7));
				}
				if (extra & 0x0400) {
					m68k_dreg (regs, opcode & 7) = FPU instruction_address;
					fpu_debug(("FMOVEM FPU instruction_address (%X) -> D%d\n", FPU instruction_address, opcode & 7));
				}
			}
			else {
				if (extra & 0x1000) {
					set_fpcr( m68k_dreg (regs, opcode & 7) );
					fpu_debug(("FMOVEM D%d (%X) -> FPU fpcr\n", opcode & 7, get_fpcr()));
				}
				if (extra & 0x0800) {
					set_fpsr( m68k_dreg (regs, opcode & 7) );
					fpu_debug(("FMOVEM D%d (%X) -> FPU fpsr\n", opcode & 7, get_fpsr()));
				}
				if (extra & 0x0400) {
					FPU instruction_address = m68k_dreg (regs, opcode & 7);
					fpu_debug(("FMOVEM D%d (%X) -> FPU instruction_address\n", opcode & 7, FPU instruction_address));
				}
			}
//		} else if ((opcode & 0x38) == 1) {
		}
		else if ((opcode & 0x38) == 8) { 
			if (extra & 0x2000) { // dr bit
				if (extra & 0x1000) {
					// according to the manual, the msb bits are always zero.
					m68k_areg (regs, opcode & 7) = get_fpcr() & 0xFFFF;
					fpu_debug(("FMOVEM FPU fpcr (%X) -> A%d\n", get_fpcr(), opcode & 7));
				}
				if (extra & 0x0800) {
					m68k_areg (regs, opcode & 7) = get_fpsr();
					fpu_debug(("FMOVEM FPU fpsr (%X) -> A%d\n", get_fpsr(), opcode & 7));
				}
				if (extra & 0x0400) {
					m68k_areg (regs, opcode & 7) = FPU instruction_address;
					fpu_debug(("FMOVEM FPU instruction_address (%X) -> A%d\n", FPU instruction_address, opcode & 7));
				}
			} else {
				if (extra & 0x1000) {
					set_fpcr( m68k_areg (regs, opcode & 7) );
					fpu_debug(("FMOVEM A%d (%X) -> FPU fpcr\n", opcode & 7, get_fpcr()));
				}
				if (extra & 0x0800) {
					set_fpsr( m68k_areg (regs, opcode & 7) );
					fpu_debug(("FMOVEM A%d (%X) -> FPU fpsr\n", opcode & 7, get_fpsr()));
				}
				if (extra & 0x0400) {
					FPU instruction_address = m68k_areg (regs, opcode & 7);
					fpu_debug(("FMOVEM A%d (%X) -> FPU instruction_address\n", opcode & 7, FPU instruction_address));
				}
			}
		}
		else if ((opcode & 0x3f) == 0x3c) {
			if ((extra & 0x2000) == 0) {
				if (extra & 0x1000) {
					set_fpcr( next_ilong() );
					fpu_debug(("FMOVEM #<%X> -> FPU fpcr\n", get_fpcr()));
				}
				if (extra & 0x0800) {
					set_fpsr( next_ilong() );
					fpu_debug(("FMOVEM #<%X> -> FPU fpsr\n", get_fpsr()));
				}
				if (extra & 0x0400) {
					FPU instruction_address = next_ilong();
					fpu_debug(("FMOVEM #<%X> -> FPU instruction_address\n", FPU instruction_address));
				}
			}
		}
		else if (extra & 0x2000) {
			/* FMOVEM FPP->memory */
			uae_u32 ad;
			int incr = 0;

			if (get_fp_ad(opcode, &ad) == 0) {
				m68k_setpc (m68k_getpc () - 4);
				op_illg (opcode);
				dump_registers( "END  ");
				return;
			}
			if ((opcode & 0x38) == 0x20) {
				if (extra & 0x1000)
					incr += 4;
				if (extra & 0x0800)
					incr += 4;
				if (extra & 0x0400)
					incr += 4;
			}
			ad -= incr;
			if (extra & 0x1000) {
				// according to the manual, the msb bits are always zero.
				put_long (ad, get_fpcr() & 0xFFFF);
				fpu_debug(("FMOVEM FPU fpcr (%X) -> mem %X\n", get_fpcr(), ad ));
				ad += 4;
			}
			if (extra & 0x0800) {
				put_long (ad, get_fpsr());
				fpu_debug(("FMOVEM FPU fpsr (%X) -> mem %X\n", get_fpsr(), ad ));
				ad += 4;
			}
			if (extra & 0x0400) {
				put_long (ad, FPU instruction_address);
				fpu_debug(("FMOVEM FPU instruction_address (%X) -> mem %X\n", FPU instruction_address, ad ));
				ad += 4;
			}
			ad -= incr;
			if ((opcode & 0x38) == 0x18) // post-increment?
				m68k_areg (regs, opcode & 7) = ad;
			if ((opcode & 0x38) == 0x20) // pre-decrement?
				m68k_areg (regs, opcode & 7) = ad;
		}
		else {
			/* FMOVEM memory->FPP */
			uae_u32 ad;

			if (get_fp_ad(opcode, &ad) == 0) {
				m68k_setpc (m68k_getpc () - 4);
				op_illg (opcode);
				dump_registers( "END  ");
				return;
			}

			// ad = (opcode & 0x38) == 0x20 ? ad - 12 : ad;
			int incr = 0;
			if((opcode & 0x38) == 0x20) {
				if (extra & 0x1000)
					incr += 4;
				if (extra & 0x0800)
					incr += 4;
				if (extra & 0x0400)
					incr += 4;
				ad = ad - incr;
			}

			if (extra & 0x1000) {
				set_fpcr( get_long (ad) );
				fpu_debug(("FMOVEM mem %X (%X) -> FPU fpcr\n", ad, get_fpcr() ));
				ad += 4;
			}
			if (extra & 0x0800) {
				set_fpsr( get_long (ad) );
				fpu_debug(("FMOVEM mem %X (%X) -> FPU fpsr\n", ad, get_fpsr() ));
				ad += 4;
			}
			if (extra & 0x0400) {
				FPU instruction_address = get_long (ad);
				fpu_debug(("FMOVEM mem %X (%X) -> FPU instruction_address\n", ad, FPU instruction_address ));
				ad += 4;
			}
			if ((opcode & 0x38) == 0x18) // post-increment?
				m68k_areg (regs, opcode & 7) = ad;
			if ((opcode & 0x38) == 0x20) // pre-decrement?
//				m68k_areg (regs, opcode & 7) = ad - 12;
				m68k_areg (regs, opcode & 7) = ad - incr;
		}
		dump_registers( "END  ");
		return;
	case 6:
	case 7: {
		uae_u32 ad, list = 0;
		int incr = 0;
		if (extra & 0x2000) {
			/* FMOVEM FPP->memory */
			fpu_debug(("FMOVEM FPP->memory\n"));

			if (get_fp_ad(opcode, &ad) == 0) {
				m68k_setpc (m68k_getpc () - 4);
				op_illg (opcode);
				dump_registers( "END  ");
				return;
			}
			switch ((extra >> 11) & 3) {
			case 0:	/* static pred */
				list = extra & 0xff;
				incr = -1;
				break;
			case 1:	/* dynamic pred */
				list = m68k_dreg (regs, (extra >> 4) & 3) & 0xff;
				incr = -1;
				break;
			case 2:	/* static postinc */
				list = extra & 0xff;
				incr = 1;
				break;
			case 3:	/* dynamic postinc */
				list = m68k_dreg (regs, (extra >> 4) & 3) & 0xff;
				incr = 1;
				break;
			}

			if (incr < 0) {
				for(reg=7; reg>=0; reg--) {
					uae_u32 wrd1, wrd2, wrd3;
					if( list & 0x80 ) {
						extract_extended(FPU registers[reg],&wrd1, &wrd2, &wrd3);
						ad -= 4;
						put_long (ad, wrd3);
						ad -= 4;
						put_long (ad, wrd2);
						ad -= 4;
						put_long (ad, wrd1);
					}
					list <<= 1;
				}
			}
			else {
				for(reg=0; reg<8; reg++) {
					uae_u32 wrd1, wrd2, wrd3;
					if( list & 0x80 ) {
						extract_extended(FPU registers[reg],&wrd1, &wrd2, &wrd3);
						put_long (ad, wrd1);
						ad += 4;
						put_long (ad, wrd2);
						ad += 4;
						put_long (ad, wrd3);
						ad += 4;
					}
					list <<= 1;
				}
			}
			if ((opcode & 0x38) == 0x18) // post-increment?
				m68k_areg (regs, opcode & 7) = ad;
			if ((opcode & 0x38) == 0x20) // pre-decrement?
				m68k_areg (regs, opcode & 7) = ad;
		}
		else {
			/* FMOVEM memory->FPP */
			fpu_debug(("FMOVEM memory->FPP\n"));

			if (get_fp_ad(opcode, &ad) == 0) {
				m68k_setpc (m68k_getpc () - 4);
				op_illg (opcode);
				dump_registers( "END  ");
				return;
			}
			switch ((extra >> 11) & 3) {
			case 0:	/* static pred */
				fpu_debug(("memory->FMOVEM FPP not legal mode.\n"));
				list = extra & 0xff;
				incr = -1;
				break;
			case 1:	/* dynamic pred */
				fpu_debug(("memory->FMOVEM FPP not legal mode.\n"));
				list = m68k_dreg (regs, (extra >> 4) & 3) & 0xff;
				incr = -1;
				break;
			case 2:	/* static postinc */
				list = extra & 0xff;
				incr = 1;
				break;
			case 3:	/* dynamic postinc */
				list = m68k_dreg (regs, (extra >> 4) & 3) & 0xff;
				incr = 1;
				break;
			}

			/**/
			if (incr < 0) {
				// not reached
				for(reg=7; reg>=0; reg--) {
					uae_u32 wrd1, wrd2, wrd3;
					if( list & 0x80 ) {
						ad -= 4;
						wrd3 = get_long (ad);
						ad -= 4;
						wrd2 = get_long (ad);
						ad -= 4;
						wrd1 = get_long (ad);
						// FPU registers[reg] = make_extended(wrd1, wrd2, wrd3);
						make_extended_no_normalize (wrd1, wrd2, wrd3, FPU registers[reg]);
					}
					list <<= 1;
				}
			}
			else {
				for(reg=0; reg<8; reg++) {
					uae_u32 wrd1, wrd2, wrd3;
					if( list & 0x80 ) {
						wrd1 = get_long (ad);
						ad += 4;
						wrd2 = get_long (ad);
						ad += 4;
						wrd3 = get_long (ad);
						ad += 4;
						// FPU registers[reg] = make_extended(wrd1, wrd2, wrd3);
						make_extended_no_normalize (wrd1, wrd2, wrd3, FPU registers[reg]);
					}
					list <<= 1;
				}
			}
			if ((opcode & 0x38) == 0x18) // post-increment?
				m68k_areg (regs, opcode & 7) = ad;
			if ((opcode & 0x38) == 0x20) // pre-decrement?
				m68k_areg (regs, opcode & 7) = ad;
		}
		dump_registers( "END  ");
		return;
	}
	case 0:
	case 2:
		reg = (extra >> 7) & 7;
		if ((extra & 0xfc00) == 0x5c00) {
			fpu_debug(("FMOVECR memory->FPP\n"));
			int i = fmovecr_index(extra & 0x7f);
			if (i < 0) {
				m68k_setpc (m68k_getpc () - 4);
				op_illg (opcode);
			}
			else {
				const fmovecr_entry & c = fmovecr_table[i];
				uae_u32 mode = get_rounding_mode();
				// the adjustment never carries out of the last word
				fpu_register constant = make_extended(c.wrd1, c.wrd2, c.wrd3 + (uae_u32)(uae_s32)c.rndoff[mode >> 4]);
				FPU registers[reg] = constant;
				switch (get_rounding_precision()) {
				case FPCR_PRECISION_EXTENDED:
					break;
				case FPCR_PRECISION_SINGLE:
					FPU registers[reg] = round_significand(FPU registers[reg], 24, mode);
					break;
				default:
					FPU registers[reg] = round_significand(FPU registers[reg], 53, mode);
					break;
				}
				FPU fpsr.exception_status = 0;
				raise_exceptions(c.inexact || FPU registers[reg] != constant ? FPSR_EXCEPTION_INEX2 : 0);
				fpu_debug(("FP const %02X\n", extra & 0x7f));
			}
			// these *do* affect the status reg
			make_fpsr(FPU registers[reg]);
			dump_registers( "END  ");
			return;
		}
		
		bool snan, inex1;
		if (get_fp_value (opcode, extra, src, snan, inex1) == 0) {
			m68k_setpc (m68k_getpc () - 4);
			op_illg (opcode);
			dump_registers( "END  ");
			return;
		}
		fpu_debug(("returned from get_fp_value m68k_getpc()=%X\n",m68k_getpc()));

		// each operation sets the exceptions afresh; an illegal one leaves them
		uae_u32 exception_status = FPU fpsr.exception_status;
		FPU fpsr.exception_status = inex1 ? FPSR_EXCEPTION_INEX1 : 0;

		// A NaN operand is the result, made quiet: the destination's if both
		// are NaNs. Every opmode passes it through unchanged otherwise. Only
		// a signalling NaN raises an exception.
		{
			uae_u32 op = extra & 0x7f;
			int operands = arithmetic_operands(op);
			bool dest_nan = operands == 2 && isnan(FPU registers[reg]);
			if (dest_nan || (operands && isnan(src))) {
				fpu_register nan = dest_nan ? FPU registers[reg] : src;
				bool signalling = snan || (dest_nan && is_snan(FPU registers[reg]));
				make_nan_quiet(nan);
				if (op != 0x38 && op != 0x3a) {
					if ((op & 0x78) == 0x30)
						FPU registers[extra & 7] = nan;
					FPU registers[reg] = nan;
					if (op == 0x21 || op == 0x25)
						FPU fpsr.quotient = 0;
				}
				make_fpsr(nan);
				raise_exceptions(signalling ? FPSR_EXCEPTION_SNAN : 0);
				dump_registers( "END  ");
				return;
			}
		}

		// The exceptions come from the host's flags for the operation unless
		// it sets exc itself and clears use_host. A NaN result is an OPERR.
		uae_u32 exc = 0;
		bool use_host = true;
		host_clear_flags(src, FPU registers[reg]);

		// the significand bits of the FPCR's precision, 0 for extended
		int bits = fpcr_bits();

		if (FPU is_integral) {
			// 68040-specific operations: single (FSxxx) or double (FDxxx)
			// precision in the FPCR's rounding mode
			int sd_bits = (extra & 4) ? 53 : 24;
			switch (extra & 0x7f) {
			case 0x40:		/* FSMOVE */
			case 0x44:		/* FDMOVE */
				fpu_debug(("FSMOVE/FDMOVE %.04f\n",(double)src));
				FPU registers[reg] = round_to_format(src, sd_bits, exc);
				break;
			case 0x41:		/* FSSQRT */
			case 0x45:		/* FDSQRT */
				fpu_debug(("FSSQRT/FDSQRT %.04f\n",(double)src));
				FPU registers[reg] = format_rounded(src, 0, fpcr_sqrt, true, sd_bits, exc);
				break;
			case 0x58:		/* FSABS */
			case 0x5c:		/* FDABS */
				fpu_debug(("FSABS/FDABS %.04f\n",(double)src));
				FPU registers[reg] = round_to_format(fp_fabs(src), sd_bits, exc);
				break;
			case 0x5a:		/* FSNEG */
			case 0x5e:		/* FDNEG */
				fpu_debug(("FSNEG/FDNEG %.04f\n",(double)src));
				FPU registers[reg] = round_to_format(-src, sd_bits, exc);
				break;
			case 0x60:		/* FSDIV */
			case 0x64:		/* FDDIV */
				fpu_debug(("FSDIV/FDDIV %.04f\n",(double)src));
				FPU registers[reg] = format_rounded(FPU registers[reg], src, fpcr_div, true, sd_bits, exc);
				break;
			case 0x62:		/* FSADD */
			case 0x66:		/* FDADD */
				fpu_debug(("FSADD/FDADD %.04f\n",(double)src));
				FPU registers[reg] = format_rounded(FPU registers[reg], src, fpcr_add, false, sd_bits, exc);
				break;
			case 0x68:		/* FSSUB */
			case 0x6c:		/* FDSUB */
				fpu_debug(("FSSUB/FDSUB %.04f\n",(double)src));
				FPU registers[reg] = format_rounded(FPU registers[reg], src, fpcr_sub, false, sd_bits, exc);
				break;
			case 0x63:		/* FSMUL */
			case 0x67:		/* FDMUL */
				fpu_debug(("FSMUL/FDMUL %.04f\n",(double)src));
				get_dest_flags(FPU registers[reg]);
				get_source_flags(src);
				if(fl_dest.in_range && fl_source.in_range) {
					FPU registers[reg] = format_rounded(FPU registers[reg], src, fpcr_mul, true, sd_bits, exc);
				}
				else if (fl_dest.nan || fl_source.nan || 
						 (fl_dest.zero && fl_source.infinity) ||
						 (fl_dest.infinity && fl_source.zero)) {
					make_nan( FPU registers[reg] );
				}
				else if (fl_dest.zero || fl_source.zero ) {
					if ((fl_dest.negative && !fl_source.negative) ||
						(!fl_dest.negative && fl_source.negative)) {
						make_zero_negative(FPU registers[reg]);
					}
					else {
						make_zero_positive(FPU registers[reg]);
					}
				}
				else {
					if ((fl_dest.negative && !fl_source.negative) ||
						(!fl_dest.negative && fl_source.negative)) {
						make_inf_negative(FPU registers[reg]);
					}
					else {
						make_inf_positive(FPU registers[reg]);
					}
				}
				break;
			default:
				// Continue decode-execute 6888x instructions below
				goto process_6888x_instructions;
			}
			use_host = false;
			make_fpsr(FPU registers[reg]);
			goto arithmetic_done;
		}

	process_6888x_instructions:		
		switch (extra & 0x7f) {
		case 0x00:		/* FMOVE */
			fpu_debug(("FMOVE %.04f\n",(double)src));
			if (bits) {
				FPU registers[reg] = round_to_format(src, bits, exc);
				use_host = false;
			}
			else
				FPU registers[reg] = fpcr_rounded(src, 1, fpcr_mul);
			make_fpsr(FPU registers[reg]);
			break;
		case 0x01:		/* FINT */
			fpu_debug(("FINT %.04f\n",(double)src));
			FPU registers[reg] = round_to_int(src);
			set_inexact(src, FPU registers[reg]);
			use_host = false;
			make_fpsr(FPU registers[reg]);
			break;
		case 0x02:		/* FSINH */
			fpu_debug(("FSINH %.04f\n",(double)src));
			FPU registers[reg] = fp_sinh (src);
			make_fpsr(FPU registers[reg]);
			break;
		case 0x03:		/* FINTRZ */
			fpu_debug(("FINTRZ %.04f\n",(double)src));
			FPU registers[reg] = fp_round_to_zero(src);
			set_inexact(src, FPU registers[reg]);
			use_host = false;
			make_fpsr(FPU registers[reg]);
			break;
		case 0x04:		/* FSQRT */
			fpu_debug(("FSQRT %.04f\n",(double)src));
			FPU registers[reg] = rounded_op(src, 0, fpcr_sqrt, true, bits, exc);
			use_host = false;
			make_fpsr(FPU registers[reg]);
			break;
		case 0x06:		/* FLOGNP1 */
			fpu_debug(("FLOGNP1 %.04f\n",(double)src));
			FPU registers[reg] = fp_log (src + 1.0);
			make_fpsr(FPU registers[reg]);
			break;
		case 0x08:		/* FETOXM1 */
			fpu_debug(("FETOXM1 %.04f\n",(double)src));
			FPU registers[reg] = fp_exp (src) - 1.0;
			make_fpsr(FPU registers[reg]);
			break;
		case 0x09:		/* FTANH */
			fpu_debug(("FTANH %.04f\n",(double)src));
			FPU registers[reg] = fp_tanh (src);
			make_fpsr(FPU registers[reg]);
			break;
		case 0x0a:		/* FATAN */
			fpu_debug(("FATAN %.04f\n",(double)src));
			FPU registers[reg] = fp_atan (src);
			make_fpsr(FPU registers[reg]);
			break;
		case 0x0c:		/* FASIN */
			fpu_debug(("FASIN %.04f\n",(double)src));
			FPU registers[reg] = fp_asin (src);
			make_fpsr(FPU registers[reg]);
			break;
		case 0x0d:		/* FATANH */
			fpu_debug(("FATANH %.04f\n",(double)src));
			FPU registers[reg] = fp_atanh (src);
			make_fpsr(FPU registers[reg]);
			break;
		case 0x0e:		/* FSIN */
			fpu_debug(("FSIN %.04f\n",(double)src));
			FPU registers[reg] = fp_sin (src);
			make_fpsr(FPU registers[reg]);
			break;
		case 0x0f:		/* FTAN */
			fpu_debug(("FTAN %.04f\n",(double)src));
			FPU registers[reg] = fp_tan (src);
			make_fpsr(FPU registers[reg]);
			break;
		case 0x10:		/* FETOX */
			fpu_debug(("FETOX %.04f\n",(double)src));
			FPU registers[reg] = fp_exp (src);
			make_fpsr(FPU registers[reg]);
			break;
		case 0x11:		/* FTWOTOX */
			fpu_debug(("FTWOTOX %.04f\n",(double)src));
			FPU registers[reg] = fp_pow(2.0, src);
			make_fpsr(FPU registers[reg]);
			break;
		case 0x12:		/* FTENTOX */
			fpu_debug(("FTENTOX %.04f\n",(double)src));
			FPU registers[reg] = fp_pow(10.0, src);
			make_fpsr(FPU registers[reg]);
			break;
		case 0x14:		/* FLOGN */
			fpu_debug(("FLOGN %.04f\n",(double)src));
			FPU registers[reg] = fp_log (src);
			make_fpsr(FPU registers[reg]);
			break;
		case 0x15:		/* FLOG10 */
			fpu_debug(("FLOG10 %.04f\n",(double)src));
			FPU registers[reg] = fp_log10 (src);
			make_fpsr(FPU registers[reg]);
			break;
		case 0x16:		/* FLOG2 */
			fpu_debug(("FLOG2 %.04f\n",(double)src));
			FPU registers[reg] = fp_log (src) / fp_log (2.0);
			make_fpsr(FPU registers[reg]);
			break;
		case 0x18:		/* FABS */
			fpu_debug(("FABS %.04f\n",(double)src));
			if (bits) {
				FPU registers[reg] = round_to_format(fp_fabs(src), bits, exc);
				use_host = false;
			}
			else
				FPU registers[reg] = fpcr_rounded(fp_fabs(src), 1, fpcr_mul);
			make_fpsr(FPU registers[reg]);
			break;
		case 0x19:		/* FCOSH */
			fpu_debug(("FCOSH %.04f\n",(double)src));
			FPU registers[reg] = fp_cosh(src);
			make_fpsr(FPU registers[reg]);
			break;
		case 0x1a:		/* FNEG */
			fpu_debug(("FNEG %.04f\n",(double)src));
			if (bits) {
				FPU registers[reg] = round_to_format(-src, bits, exc);
				use_host = false;
			}
			else
				FPU registers[reg] = fpcr_rounded(-src, 1, fpcr_mul);
			make_fpsr(FPU registers[reg]);
			break;
		case 0x1c:		/* FACOS */
			fpu_debug(("FACOS %.04f\n",(double)src));
			FPU registers[reg] = fp_acos(src);
			make_fpsr(FPU registers[reg]);
			break;
		case 0x1d:		/* FCOS */
			fpu_debug(("FCOS %.04f\n",(double)src));
			FPU registers[reg] = fp_cos(src);
			make_fpsr(FPU registers[reg]);
			break;
		case 0x1e:		/* FGETEXP */
			fpu_debug(("FGETEXP %.04f\n",(double)src));
			if( isinf(src) ) {
				make_nan( FPU registers[reg] );
			}
			else if( src == 0 ) {
				FPU registers[reg] = src;
			}
			else {
				FPU registers[reg] = fp_logb( src );
			}
			make_fpsr(FPU registers[reg]);
			break;
		case 0x1f:		/* FGETMAN */
			fpu_debug(("FGETMAN %.04f\n",(double)src));
			if( isinf(src) ) {
				make_nan( FPU registers[reg] );
			}
			else if( src == 0 ) {
				FPU registers[reg] = src;
			}
			else {
				FPU registers[reg] = fp_scalbn( src, -fp_ilogb(src) );
			}
			make_fpsr(FPU registers[reg]);
			break;
		case 0x20: {	/* FDIV */
			fpu_debug(("FDIV %.04f\n",(double)src));
			FPU registers[reg] = rounded_op(FPU registers[reg], src, fpcr_div, true, bits, exc);
			use_host = false;
			make_fpsr(FPU registers[reg]);
			break;
		}
		case 0x21:		/* FMOD */
			fpu_debug(("FMOD %.04f\n",(double)src));
			exc = fmod_frem(FPU registers[reg], src, false);
			if (bits)
				FPU registers[reg] = round_to_format(FPU registers[reg], bits, exc);
			use_host = false;
			make_fpsr(FPU registers[reg]);
			break;
		case 0x23: {	/* FMUL */
			fpu_debug(("FMUL %.04f\n",(double)src));
			get_dest_flags(FPU registers[reg]);
			get_source_flags(src);
			if(fl_dest.in_range && fl_source.in_range) {
				FPU registers[reg] = rounded_op(FPU registers[reg], src, fpcr_mul, true, bits, exc);
			}
			else if (fl_dest.nan || fl_source.nan || 
					 (fl_dest.zero && fl_source.infinity) ||
					 (fl_dest.infinity && fl_source.zero)) {
				make_nan( FPU registers[reg] );
			}
			else if (fl_dest.zero || fl_source.zero ) {
				if ((fl_dest.negative && !fl_source.negative) ||
					(!fl_dest.negative && fl_source.negative)) {
					make_zero_negative(FPU registers[reg]);
				}
				else {
					make_zero_positive(FPU registers[reg]);
				}
			}
			else {
				if ((fl_dest.negative && !fl_source.negative) ||
					(!fl_dest.negative && fl_source.negative))  {
					make_inf_negative(FPU registers[reg]);
				}
				else {
					make_inf_positive(FPU registers[reg]);
				}
			}
			use_host = false;
			make_fpsr(FPU registers[reg]);
			break;
		}
		case 0x24: {	/* FSGLDIV */
			fpu_debug(("FSGLDIV %.04f\n",(double)src));
			// single-precision significand, extended exponent range
			bool overflow;
			fpu_register q = odd_rounded(FPU registers[reg], src, fpcr_div, true, exc, overflow);
			FPU registers[reg] = sgl_rounded(q, exc, overflow);
			use_host = false;
			make_fpsr(FPU registers[reg]);
			break;
		}
		case 0x25:		/* FREM */
			fpu_debug(("FREM %.04f\n",(double)src));
			exc = fmod_frem(FPU registers[reg], src, true);
			if (bits)
				FPU registers[reg] = round_to_format(FPU registers[reg], bits, exc);
			use_host = false;
			make_fpsr(FPU registers[reg]);
			break;

		case 0x26:		/* FSCALE */
			fpu_debug(("FSCALE %.04f\n",(double)src));
			if (isinf(src)) {
				// Returns NaN for any Infinity source
				make_nan( FPU registers[reg] );
			}
			else if (FPU registers[reg] != 0 && !isinf(FPU registers[reg])) {
				// the integer part of the source; beyond +/-2^15 the result
				// overflows or underflows anyway
				fpu_register n = fp_round_to_zero(src);
				if (bits) {
					// keep the result's exponent within the extended range but
					// beyond single and double's, then round it to the format
					int e = fp_ilogb(FPU registers[reg]);
					fpu_register t = e + n;
					int target = t > 2048 ? 2048 : t < -2048 ? -2048 : (int)t;
					FPU registers[reg] = round_to_format(fp_scalbn(FPU registers[reg], target - e), bits, exc);
				}
				else {
					int scale_factor = n > 32768 ? 32768 : n < -32768 ? -32768 : (int)n;
					host_clear_flags(FPU registers[reg]);
					FPU registers[reg] = fp_scalbn(FPU registers[reg], scale_factor);
				}
			}
			// the significand is unchanged, so an overflow is exact
			if (!bits) {
				exc = host_exceptions(FPU registers[reg]);
				if (exc & FPSR_EXCEPTION_OVFL)
					exc &= ~FPSR_EXCEPTION_INEX2;
			}
			use_host = false;
			make_fpsr(FPU registers[reg]);
			break;
		case 0x27:		/* FSGLMUL */
			fpu_debug(("FSGLMUL %.04f\n",(double)src));
			{
				// the product of the operands' top 24 significand bits, rounded
				// to 24 bits keeping the extended exponent range; the bits
				// dropped from the operands do not make it inexact
				fpu_register a = round_significand(FPU registers[reg], 24, FPCR_ROUND_ZERO);
				fpu_register b = round_significand(src, 24, FPCR_ROUND_ZERO);
				bool overflow;
				fpu_register p = odd_rounded(a, b, fpcr_mul, true, exc, overflow);
				FPU registers[reg] = sgl_rounded(p, exc, overflow);
			}
			use_host = false;
			make_fpsr(FPU registers[reg]);
			break;
		case 0x28: {	/* FSUB */
			fpu_debug(("FSUB %.04f\n",(double)src));
			FPU registers[reg] = rounded_op(FPU registers[reg], src, fpcr_sub, false, bits, exc);
			use_host = false;
			make_fpsr(FPU registers[reg]);
			break;
		}
		case 0x22: {	/* FADD */
			fpu_debug(("FADD %.04f\n",(double)src));
			FPU registers[reg] = rounded_op(FPU registers[reg], src, fpcr_add, false, bits, exc);
			use_host = false;
			make_fpsr(FPU registers[reg]);
			break;
		}
		case 0x30:		/* FSINCOS */
		case 0x31:
		case 0x32:
		case 0x33:
		case 0x34:
		case 0x35:
		case 0x36:
		case 0x37:
			fpu_debug(("FSINCOS %.04f\n",(double)src));
			// Cosine must be calculated first if same register
			FPU registers[extra & 7] = fp_cos(src);
			FPU registers[reg] = fp_sin (src);
			// Set FPU fpsr according to the sine result
			make_fpsr(FPU registers[reg]);
			break;
		case 0x38:		/* FCMP */
			fpu_debug(("FCMP %.04f\n",(double)src));
			// sets only the condition codes; no exceptions
			use_host = false;
			// equal infinities compare equal; their difference would be a NaN
			if (isinf(FPU registers[reg]) && isinf(src) && !isneg(FPU registers[reg]) == !isneg(src))
				make_fpsr(isneg(src) ? -0.0 : 0.0);
			else
				make_fpsr(FPU registers[reg] - src);
			break;
		case 0x3a:		/* FTST */
			fpu_debug(("FTST %.04f\n",(double)src));
			use_host = false;
			make_fpsr(src);
			break;
		default:
			fpu_debug(("ILLEGAL F OP %X\n",opcode));
			FPU fpsr.exception_status = exception_status;
			m68k_setpc (m68k_getpc () - 4);
			op_illg (opcode);
			dump_registers( "END  ");
			return;
		}

	arithmetic_done:
		// a NaN made from non-NaN operands (0/0, inf-inf, ...) is the 68k
		// default NaN, not the host's
		if ((extra & 0x7f) != 0x38 && (extra & 0x7f) != 0x3a) {
			uae_u32 op = extra & 0x7f;
			if (use_host && bits && op != 0x1e && op != 0x1f) {
				// a math library result (FGETEXP and FGETMAN are exact)
				int flags = host_flags(FPU registers[reg]);
				FPU registers[reg] = library_rounded(FPU registers[reg], bits, flags, exc);
				if ((op & 0x78) == 0x30)
					FPU registers[extra & 7] = library_rounded(FPU registers[extra & 7], bits, flags, exc);
				make_fpsr(FPU registers[reg]);
			}
			else if (use_host)
				exc |= host_exceptions(FPU registers[reg]);
			if (isnan(FPU registers[reg])) {
				make_nan(FPU registers[reg]);
				make_fpsr(FPU registers[reg]);
				exc |= FPSR_EXCEPTION_OPERR;
			}
			if ((extra & 0x78) == 0x30 && isnan(FPU registers[extra & 7])) {
				make_nan(FPU registers[extra & 7]);
				exc |= FPSR_EXCEPTION_OPERR;
			}
		}
		raise_exceptions(exc);
		fpu_debug(("END m68k_getpc()=%X\n",m68k_getpc()));
		dump_registers( "END  ");
		return;
	}
	
	fpu_debug(("ILLEGAL F OP 2 %X\n",opcode));
	m68k_setpc (m68k_getpc () - 4);
	op_illg (opcode);
	dump_registers( "END  ");
}

/* -------------------------- Initialization -------------------------- */

PRIVATE uae_u8 m_fpu_state_original[108]; // 90/94/108

PUBLIC void FFPU fpu_init (bool integral_68040)
{
	fpu_debug(("fpu_init\n"));
	
	static bool initialized_lookup_tables = false;
	if (!initialized_lookup_tables) {
		fpu_init_native_fflags();
		fpu_init_native_exceptions();
		fpu_init_native_accrued_exceptions();
		initialized_lookup_tables = true;
	}

	FPU is_integral = integral_68040;
	FPU instruction_address = 0;
	FPU fpsr.quotient = 0;
	set_fpcr(0);
	set_fpsr(0);

#if defined(USE_X87_ASSEMBLY)
	volatile unsigned short int cw;
	__asm__ __volatile__("fnstcw %0" : "=m" (cw));
	cw &= ~0x0300; cw |= 0x0300; // CW_PC_EXTENDED
	cw &= ~0x0C00; cw |= 0x0000; // CW_RC_NEAR
	__asm__ __volatile__("fldcw %0" : : "m" (cw));
	FPU x87_cw_default = cw;
#endif

	FPU result = 1;
	
	for (int i = 0; i < 8; i++)
		make_nan(FPU registers[i]);
}

PUBLIC void FFPU fpu_exit (void)
{
	fpu_debug(("fpu_exit\n"));
}

PUBLIC void FFPU fpu_reset (void)
{
	fpu_debug(("fpu_reset\n"));
	fpu_exit();
	fpu_init(FPU is_integral);
}
