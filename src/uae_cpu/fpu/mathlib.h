/*
 *  fpu/mathlib.h - Floating-point math support library
 *
 *  Basilisk II (C) 1997-2008 Christian Bauer
 *
 *  MC68881/68040 fpu emulation
 *  
 *  Original UAE FPU, copyright 1996 Herman ten Brugge
 *  Rewrite for x86, copyright 1999-2001 Lauri Pesonen
 *  New framework, copyright 2000-2001 Gwenole Beauchesne
 *  Adapted for JIT compilation (c) Bernd Meyer, 2000-2001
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

#ifndef FPU_MATHLIB_H
#define FPU_MATHLIB_H

/* NOTE: this file shall be included only from fpu/fpu_*.cpp */
#undef	PUBLIC
#define PUBLIC	extern

#undef	PRIVATE
#define PRIVATE	static

#undef	FFPU
#define FFPU	/**/

#undef	FPU
#define	FPU		fpu.

// Define the following macro if branches are expensive. If so,
// integer-based isnan() and isinf() functions are implemented.
// TODO: move to Makefile.in
#define BRANCHES_ARE_EXPENSIVE 1

// NOTE: no prior <math.h> shall be included at this point
#define __USE_ISOC99 1 // for glibc 2.2.X and newer
#define __USE_ISOC9X 1 // for glibc 2.1.X
#include <math.h>

/* -------------------------------------------------------------------------- */
/* --- Floating-point register types                                      --- */
/* -------------------------------------------------------------------------- */

// Single : S 8*E 23*F
#define FP_SINGLE_EXP_MAX		0xff
#define FP_SINGLE_EXP_BIAS		0x7f

// Double : S 11*E 52*F
#define FP_DOUBLE_EXP_MAX		0x7ff
#define FP_DOUBLE_EXP_BIAS		0x3ff

// Extended : S 15*E 64*F
#define FP_EXTENDED_EXP_MAX		0x7fff
#define FP_EXTENDED_EXP_BIAS	0x3fff

// Zeroes						: E = 0 & F = 0
// Infinities					: E = MAX & F = 0
// Not-A-Number					: E = MAX & F # 0

/* -------------------------------------------------------------------------- */
/* --- Floating-point type shapes (IEEE-compliant)                        --- */
/* -------------------------------------------------------------------------- */

// Taken from glibc 2.2.x: ieee754.h
// A shape is read and written through a pointer to the floating-point value
// it overlays (fp_declare_init_shape), so it must be allowed to alias it;
// otherwise the optimizer may reorder those accesses with stores of the value.

// IEEE-754 float format
union __attribute__((__may_alias__)) fpu_single_shape {
	
	fpu_single value;

	/* This is the IEEE 754 single-precision format.  */
	struct {
		unsigned int mantissa:23;
		unsigned int exponent:8;
		unsigned int negative:1;
	} ieee;

	/* This format makes it easier to see if a NaN is a signalling NaN.  */
	struct {
		unsigned int mantissa:22;
		unsigned int quiet_nan:1;
		unsigned int exponent:8;
		unsigned int negative:1;
	} ieee_nan;
};

// IEEE-754 double format
union __attribute__((__may_alias__)) fpu_double_shape {
	fpu_double value;
	
	/* This is the IEEE 754 double-precision format.  */
	struct {
		/* Together these comprise the mantissa.  */
		unsigned int mantissa1:32;
		unsigned int mantissa0:20;
		unsigned int exponent:11;
		unsigned int negative:1;
	} ieee;

	/* This format makes it easier to see if a NaN is a signalling NaN.  */
	struct {
		/* Together these comprise the mantissa.  */
		unsigned int mantissa1:32;
		unsigned int mantissa0:19;
		unsigned int quiet_nan:1;
		unsigned int exponent:11;
		unsigned int negative:1;
	} ieee_nan;

	/* This format is used to extract the sign_exponent and mantissa parts only */
	struct {
		unsigned int lsw:32;
		unsigned int msw:32;
	} parts;
};

// IEEE-854 long double format
union __attribute__((__may_alias__)) fpu_extended_shape {
	fpu_extended value;
	
	/* This is the IEEE 854 double-extended-precision format.  */
	struct {
		unsigned int mantissa1:32;
		unsigned int mantissa0:32;
		unsigned int exponent:15;
		unsigned int negative:1;
		unsigned int empty:16;
	} ieee;

	/* This is for NaNs in the IEEE 854 double-extended-precision format.  */
	struct {
		unsigned int mantissa1:32;
		unsigned int mantissa0:30;
		unsigned int quiet_nan:1;
		unsigned int one:1;
		unsigned int exponent:15;
		unsigned int negative:1;
		unsigned int empty:16;
	} ieee_nan;
	
	/* This format is used to extract the sign_exponent and mantissa parts only */
	struct {
		unsigned int lsw:32;
		unsigned int msw:32;
		unsigned int sign_exponent:16;
		unsigned int empty:16;
	} parts;
};


// Declare and initialize a pointer to a shape of the requested FP type
#define fp_declare_init_shape(psvar, rfvar, ftype) \
	fpu_ ## ftype ## _shape * psvar = (fpu_ ## ftype ## _shape *)( &rfvar )

/* -------------------------------------------------------------------------- */
/* --- Extra Math Functions                                               --- */
/* --- (most of them had to be defined before including <fpu/flags.h>)    --- */
/* -------------------------------------------------------------------------- */

#undef isnan
#if 0 && defined(HAVE_ISNANL)
# define isnan(x) isnanl((x))
#else
# define isnan(x) fp_do_isnan((x))
#endif

PRIVATE inline bool FFPU fp_do_isnan(fpu_register const & r)
{
#ifdef BRANCHES_ARE_EXPENSIVE
	fp_declare_init_shape(sxp, r, extended);
	uae_s32 se = sxp->parts.sign_exponent;
	uae_s32 hx = sxp->parts.msw;
	uae_s32 lx = sxp->parts.lsw;
	se = (se & 0x7fff) << 1;
	lx |= hx & 0x7fffffff;
	se |= (uae_u32)(lx | (-lx)) >> 31;
	se = 0xfffe - se;
	// TODO: check whether rshift count is 16 or 31
	return (((uae_u32)(se)) >> 16) != 0;
#else
	fp_declare_init_shape(sxp, r, extended);
	return	(sxp->ieee_nan.exponent == FP_EXTENDED_EXP_MAX)
		&&	(sxp->ieee_nan.mantissa0 != 0)
		&&	(sxp->ieee_nan.mantissa1 != 0)
		;
#endif
}

#undef isinf
#if 0 && defined(HAVE_ISINFL)
# define isinf(x) isinfl((x))
#else
# define isinf(x) fp_do_isinf((x))
#endif

PRIVATE inline bool FFPU fp_do_isinf(fpu_register const & r)
{
#ifdef BRANCHES_ARE_EXPENSIVE
	fp_declare_init_shape(sxp, r, extended);
	uae_s32 se = sxp->parts.sign_exponent;
	uae_s32 hx = sxp->parts.msw;
	uae_s32 lx = sxp->parts.lsw;
	/* This additional ^ 0x80000000 is necessary because in Intel's
	   internal representation of the implicit one is explicit.
	   NOTE: anyway, this is equivalent to & 0x7fffffff in that case.  */
	lx |= (hx & 0x7fffffff) | ((se & 0x7fff) ^ 0x7fff);
	lx |= -lx;
	se &= 0x8000;
	return (~(lx >> 31) & (1 - (se >> 14))) != 0;
#else
	fp_declare_init_shape(sxp, r, extended);
	return	(sxp->ieee_nan.exponent == FP_EXTENDED_EXP_MAX)
		&&	(sxp->ieee_nan.mantissa0 == 0)
		&&	(sxp->ieee_nan.mantissa1 == 0)
		;
#endif
}

#undef isneg
#define isneg(x) fp_do_isneg((x))

PRIVATE inline bool FFPU fp_do_isneg(fpu_register const & r)
{
	fp_declare_init_shape(sxp, r, extended);
	return sxp->ieee.negative;
}

#undef iszero
#define iszero(x) fp_do_iszero((x))

PRIVATE inline bool FFPU fp_do_iszero(fpu_register const & r)
{
	// TODO: BRANCHES_ARE_EXPENSIVE
	fp_declare_init_shape(sxp, r, extended);
	return	(sxp->ieee.exponent == 0)
		&&	(sxp->ieee.mantissa0 == 0)
		&&	(sxp->ieee.mantissa1 == 0)
		;
}

PRIVATE inline void FFPU get_dest_flags(fpu_register const & r)
{
	fl_dest.negative	= isneg(r);
	fl_dest.zero		= iszero(r);
	fl_dest.infinity	= isinf(r);
	fl_dest.nan			= isnan(r);
	fl_dest.in_range	= !fl_dest.zero && !fl_dest.infinity && !fl_dest.nan;
}

PRIVATE inline void FFPU get_source_flags(fpu_register const & r)
{
	fl_source.negative	= isneg(r);
	fl_source.zero		= iszero(r);
	fl_source.infinity	= isinf(r);
	fl_source.nan		= isnan(r);
	fl_source.in_range	= !fl_source.zero && !fl_source.infinity && !fl_source.nan;
}

// The 68k default NaN: positive, all mantissa bits set
PRIVATE inline void FFPU make_nan(fpu_register & r)
{
	fp_declare_init_shape(sxp, r, extended);
	sxp->ieee.negative	= 0;
	sxp->ieee.exponent	= FP_EXTENDED_EXP_MAX;
	sxp->ieee.mantissa0	= 0xffffffff;
	sxp->ieee.mantissa1	= 0xffffffff;
}

// Set the quiet bit of a NaN, as the 68k does when an SNaN is used
PRIVATE inline void FFPU make_nan_quiet(fpu_register & r)
{
	fp_declare_init_shape(sxp, r, extended);
	sxp->ieee.mantissa0 |= 0x40000000;
}

PRIVATE inline void FFPU make_zero_positive(fpu_register & r)
{
#if 1
	r = +0.0;
#else
	fp_declare_init_shape(sxp, r, extended);
	sxp->ieee.negative	= 0;
	sxp->ieee.exponent	= 0;
	sxp->ieee.mantissa0	= 0;
	sxp->ieee.mantissa1	= 0;
#endif
}

PRIVATE inline void FFPU make_zero_negative(fpu_register & r)
{
#if 1
	r = -0.0;
#else
	fp_declare_init_shape(sxp, r, extended);
	sxp->ieee.negative	= 1;
	sxp->ieee.exponent	= 0;
	sxp->ieee.mantissa0	= 0;
	sxp->ieee.mantissa1	= 0;
#endif
}

PRIVATE inline void FFPU make_inf_positive(fpu_register & r)
{
	// assign a constant: setting the bit fields left the x87 integer bit as it was
	r = HUGE_VALL;
}

PRIVATE inline void FFPU make_inf_negative(fpu_register & r)
{
	// assign a constant: setting the bit fields left the x87 integer bit as it was
	r = -HUGE_VALL;
}

// The sign of the quotient is the exclusive-OR of the sign bits
// of the source and destination operands.
PRIVATE inline uae_u32 FFPU get_quotient_sign(fpu_register const & ra, fpu_register const & rb)
{
	fp_declare_init_shape(sap, ra, extended);
	fp_declare_init_shape(sbp, rb, extended);
	return ((sap->ieee.negative ^ sbp->ieee.negative) ? FPSR_QUOTIENT_SIGN : 0);
}

/* -------------------------------------------------------------------------- */
/* --- Math functions                                                     --- */
/* -------------------------------------------------------------------------- */

# define fp_log	logl
# define fp_log10	log10l
# define fp_exp	expl
# define fp_pow	powl
# define fp_fabs	fabsl
# define fp_sqrt	sqrtl
# define fp_sin	sinl
# define fp_cos	cosl
# define fp_tan	tanl
# define fp_sinh	sinhl
# define fp_cosh	coshl
# define fp_tanh	tanhl
# define fp_asin	asinl
# define fp_acos	acosl
# define fp_atan	atanl
# define fp_asinh	asinhl
# define fp_acosh	acoshl
# define fp_atanh	atanhl
# define fp_floor	floorl
# define fp_ceil	ceill

#define fp_round_to_minus_infinity(x) fp_floor(x)
#define fp_round_to_plus_infinity(x) fp_ceil(x)

#define fp_round_to_zero fp_do_round_to_zero

PRIVATE inline fpu_extended fp_do_round_to_zero(fpu_extended x)
{
	return x < 0.0 ? fp_ceil(x) : fp_floor(x);
}

#define fp_round_to_nearest fp_do_round_to_nearest

// A tie goes to the even integer, as on the 68881. A negative value that
// rounds up to zero gives -0.
PRIVATE inline fpu_extended fp_do_round_to_nearest(fpu_extended x)
{
	fpu_extended r = fp_floor(x);
	fpu_extended d = x - r;
	if (d > 0.5 || (d == 0.5 && fp_floor(r / 2.0) * 2.0 != r))
		r += 1.0;
	if (r == 0 && x < 0)
		r = -r;
	return r;
}

// Exact scaling, exponent and remainder functions
# define fp_scalbn		scalbnl
# define fp_logb		logbl
# define fp_ilogb		ilogbl
# define fp_fmod		fmodl
# define fp_remainder	remainderl

#endif /* FPU_MATHLIB_H */
