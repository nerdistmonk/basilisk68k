/*
 *  fpu/decimal.cpp - packed decimal <-> extended conversion
 *
 *  A port of fs-uae's softfloat/softfloat_decimal.cpp (from the Previous
 *  emulator), so packed decimal results match fs-uae bit for bit, including
 *  its rounded powers of ten. One change: the decimal exponent estimate for
 *  output rounds down, as in Motorola's bindec.S (see getDecimalExponent). It works on the 68k extended fields (sign,
 *  biased exponent, 64-bit significand) and needs no softfloat state.
 *
 *  This is a derivative work of the SoftFloat IEC/IEEE Floating-point
 *  Arithmetic Package, Release 2a, and keeps its notice:
 *
 *  Written by John R. Hauser.  This work was made possible in part by the
 *  International Computer Science Institute, located at Suite 600, 1947 Center
 *  Street, Berkeley, California 94704.  Funding was partially provided by the
 *  National Science Foundation under grant MIP-9311980.  The original version
 *  of this code was written as part of a project to build a fixed-point vector
 *  processor in collaboration with the University of California at Berkeley,
 *  overseen by Profs. Nelson Morgan and John Wawrzynek.  More information
 *  is available through the Web page `http://HTTP.CS.Berkeley.EDU/~jhauser/
 *  arithmetic/SoftFloat.html'.
 *
 *  THIS SOFTWARE IS DISTRIBUTED AS IS, FOR FREE.  Although reasonable effort
 *  has been made to avoid it, THIS SOFTWARE MAY CONTAIN FAULTS THAT WILL AT
 *  TIMES RESULT IN INCORRECT BEHAVIOR.  USE OF THIS SOFTWARE IS RESTRICTED TO
 *  PERSONS AND ORGANIZATIONS WHO CAN AND WILL TAKE FULL RESPONSIBILITY FOR ANY
 *  AND ALL LOSSES, COSTS, OR OTHER PROBLEMS ARISING FROM ITS USE.
 *
 *  Derivative works are acceptable, even for commercial purposes, so long as
 *  (1) they include prominent notice that the work is derivative, and (2) they
 *  include prominent notice akin to these four paragraphs for those parts of
 *  this code that are retained.
 */

#include <stdint.h>

namespace decimal {

// 68k FPCR rounding mode order
enum { round_nearest = 0, round_zero = 1, round_down = 2, round_up = 3 };

static inline int clz64(uint64_t a)
{
	return a ? __builtin_clzll(a) : 64;
}

static inline void shift128Right(uint64_t a0, uint64_t a1, int count, uint64_t *z0Ptr, uint64_t *z1Ptr)
{
	uint64_t z0, z1;
	int negCount = (-count) & 63;

	if (count == 0) {
		z1 = a1;
		z0 = a0;
	} else if (count < 64) {
		z1 = (a0 << negCount) | (a1 >> count);
		z0 = a0 >> count;
	} else {
		z1 = (count < 128) ? (a0 >> (count & 63)) : 0;
		z0 = 0;
	}
	*z1Ptr = z1;
	*z0Ptr = z0;
}

static inline void shift128RightJamming(uint64_t a0, uint64_t a1, int count, uint64_t *z0Ptr, uint64_t *z1Ptr)
{
	uint64_t z0, z1;
	int negCount = (-count) & 63;

	if (count == 0) {
		z1 = a1;
		z0 = a0;
	} else if (count < 64) {
		z1 = (a0 << negCount) | (a1 >> count) | ((a1 << negCount) != 0);
		z0 = a0 >> count;
	} else {
		if (count == 64)
			z1 = a0 | (a1 != 0);
		else if (count < 128)
			z1 = (a0 >> (count & 63)) | (((a0 << negCount) | a1) != 0);
		else
			z1 = ((a0 | a1) != 0);
		z0 = 0;
	}
	*z1Ptr = z1;
	*z0Ptr = z0;
}

static inline void shortShift128Left(uint64_t a0, uint64_t a1, int count, uint64_t *z0Ptr, uint64_t *z1Ptr)
{
	*z1Ptr = a1 << count;
	*z0Ptr = (count == 0) ? a0 : (a0 << count) | (a1 >> ((-count) & 63));
}

static inline void add128(uint64_t a0, uint64_t a1, uint64_t b0, uint64_t b1, uint64_t *z0Ptr, uint64_t *z1Ptr)
{
	uint64_t z1 = a1 + b1;
	*z1Ptr = z1;
	*z0Ptr = a0 + b0 + (z1 < a1);
}

static inline void sub128(uint64_t a0, uint64_t a1, uint64_t b0, uint64_t b1, uint64_t *z0Ptr, uint64_t *z1Ptr)
{
	*z1Ptr = a1 - b1;
	*z0Ptr = a0 - b0 - (a1 < b1);
}

static inline void add192(uint64_t a0, uint64_t a1, uint64_t a2, uint64_t b0, uint64_t b1, uint64_t b2,
	uint64_t *z0Ptr, uint64_t *z1Ptr, uint64_t *z2Ptr)
{
	uint64_t z0, z1, z2;
	uint64_t carry0, carry1;

	z2 = a2 + b2;
	carry1 = (z2 < a2);
	z1 = a1 + b1;
	carry0 = (z1 < a1);
	z0 = a0 + b0;
	z1 += carry1;
	z0 += (z1 < carry1);
	z0 += carry0;
	*z2Ptr = z2;
	*z1Ptr = z1;
	*z0Ptr = z0;
}

static inline void sub192(uint64_t a0, uint64_t a1, uint64_t a2, uint64_t b0, uint64_t b1, uint64_t b2,
	uint64_t *z0Ptr, uint64_t *z1Ptr, uint64_t *z2Ptr)
{
	uint64_t z0, z1, z2;
	uint64_t borrow0, borrow1;

	z2 = a2 - b2;
	borrow1 = (a2 < b2);
	z1 = a1 - b1;
	borrow0 = (a1 < b1);
	z0 = a0 - b0;
	z0 -= (z1 < borrow1);
	z1 -= borrow1;
	z0 -= borrow0;
	*z2Ptr = z2;
	*z1Ptr = z1;
	*z0Ptr = z0;
}

static inline void mul64To128(uint64_t a, uint64_t b, uint64_t *z0Ptr, uint64_t *z1Ptr)
{
	uint32_t aHigh, aLow, bHigh, bLow;
	uint64_t z0, zMiddleA, zMiddleB, z1;

	aLow = (uint32_t)a;
	aHigh = (uint32_t)(a >> 32);
	bLow = (uint32_t)b;
	bHigh = (uint32_t)(b >> 32);
	z1 = ((uint64_t)aLow) * bLow;
	zMiddleA = ((uint64_t)aLow) * bHigh;
	zMiddleB = ((uint64_t)aHigh) * bLow;
	z0 = ((uint64_t)aHigh) * bHigh;
	zMiddleA += zMiddleB;
	z0 += (((uint64_t)(zMiddleA < zMiddleB)) << 32) + (zMiddleA >> 32);
	zMiddleA <<= 32;
	z1 += zMiddleA;
	z0 += (z1 < zMiddleA);
	*z1Ptr = z1;
	*z0Ptr = z0;
}

static inline void mul128By64To192(uint64_t a0, uint64_t a1, uint64_t b,
	uint64_t *z0Ptr, uint64_t *z1Ptr, uint64_t *z2Ptr)
{
	uint64_t z0, z1, z2, more1;

	mul64To128(a1, b, &z1, &z2);
	mul64To128(a0, b, &z0, &more1);
	add128(z0, more1, 0, z1, &z0, &z1);
	*z2Ptr = z2;
	*z1Ptr = z1;
	*z0Ptr = z0;
}

static inline void mul128To256(uint64_t a0, uint64_t a1, uint64_t b0, uint64_t b1,
	uint64_t *z0Ptr, uint64_t *z1Ptr, uint64_t *z2Ptr, uint64_t *z3Ptr)
{
	uint64_t z0, z1, z2, z3;
	uint64_t more1, more2;

	mul64To128(a1, b1, &z2, &z3);
	mul64To128(a1, b0, &z1, &more2);
	add128(z1, more2, 0, z2, &z1, &z2);
	mul64To128(a0, b0, &z0, &more1);
	add128(z0, more1, 0, z1, &z0, &z1);
	mul64To128(a0, b1, &more1, &more2);
	add128(more1, more2, 0, z2, &more1, &z2);
	add128(z0, z1, 0, more1, &z0, &z1);
	*z3Ptr = z3;
	*z2Ptr = z2;
	*z1Ptr = z1;
	*z0Ptr = z0;
}

static uint64_t estimateDiv128To64(uint64_t a0, uint64_t a1, uint64_t b)
{
	uint64_t b0, b1;
	uint64_t rem0, rem1, term0, term1;
	uint64_t z;

	if (b <= a0)
		return UINT64_C(0xFFFFFFFFFFFFFFFF);
	b0 = b >> 32;
	z = (b0 << 32 <= a0) ? UINT64_C(0xFFFFFFFF00000000) : (a0 / b0) << 32;
	mul64To128(b, z, &term0, &term1);
	sub128(a0, a1, term0, term1, &rem0, &rem1);
	while (((int64_t)rem0) < 0) {
		z -= UINT64_C(0x100000000);
		b1 = b << 32;
		add128(rem0, rem1, b0, b1, &rem0, &rem1);
	}
	rem0 = (rem0 << 32) | (rem1 >> 32);
	z |= (b0 << 32 <= rem0) ? 0xFFFFFFFF : rem0 / b0;
	return z;
}

static inline bool le128(uint64_t a0, uint64_t a1, uint64_t b0, uint64_t b1)
{
	return (a0 < b0) || ((a0 == b0) && (a1 <= b1));
}

static void round128to64(bool aSign, int32_t *aExp, uint64_t *aSig0, uint64_t *aSig1, int mode)
{
	bool increment;
	int32_t zExp = *aExp;
	uint64_t zSig0 = *aSig0;
	uint64_t zSig1 = *aSig1;

	increment = ((int64_t)zSig1 < 0);
	if (mode != round_nearest) {
		if (mode == round_zero)
			increment = false;
		else if (aSign)
			increment = (mode == round_down) && zSig1;
		else
			increment = (mode == round_up) && zSig1;
	}

	if (increment) {
		++zSig0;
		if (zSig0 == 0) {
			++zExp;
			zSig0 = UINT64_C(0x8000000000000000);
		} else if ((zSig1 << 1) == 0 && mode == round_nearest) {
			zSig0 &= ~UINT64_C(1);
		}
	} else if (zSig0 == 0) {
		zExp = 0;
	}

	*aExp = zExp;
	*aSig0 = zSig0;
	*aSig1 = 0;
}

static void mul128by128(int32_t *aExp, uint64_t *aSig0, uint64_t *aSig1, int32_t bExp, uint64_t bSig0, uint64_t bSig1)
{
	int32_t zExp = *aExp;
	uint64_t zSig0 = *aSig0, zSig1 = *aSig1, zSig2, zSig3;

	zExp += bExp - 0x3FFE;
	mul128To256(zSig0, zSig1, bSig0, bSig1, &zSig0, &zSig1, &zSig2, &zSig3);
	zSig1 |= (zSig2 | zSig3) != 0;
	if (0 < (int64_t)zSig0) {
		shortShift128Left(zSig0, zSig1, 1, &zSig0, &zSig1);
		--zExp;
	}
	*aExp = zExp;
	*aSig0 = zSig0;
	*aSig1 = zSig1;
}

static void mul128by128round(int32_t *aExp, uint64_t *aSig0, uint64_t *aSig1, int32_t bExp, uint64_t bSig0, uint64_t bSig1, int mode)
{
	round128to64(false, &bExp, &bSig0, &bSig1, mode);
	mul128by128(aExp, aSig0, aSig1, bExp, bSig0, bSig1);
	round128to64(false, aExp, aSig0, aSig1, mode);
}

static void div128by128(int32_t *paExp, uint64_t *paSig0, uint64_t *paSig1, int32_t bExp, uint64_t bSig0, uint64_t bSig1)
{
	int32_t zExp, aExp = *paExp;
	uint64_t zSig0, zSig1, aSig0 = *paSig0, aSig1 = *paSig1;
	uint64_t rem0, rem1, rem2, rem3, term0, term1, term2, term3;

	zExp = aExp - bExp + 0x3FFE;
	if (le128(bSig0, bSig1, aSig0, aSig1)) {
		shift128Right(aSig0, aSig1, 1, &aSig0, &aSig1);
		++zExp;
	}
	zSig0 = estimateDiv128To64(aSig0, aSig1, bSig0);
	mul128By64To192(bSig0, bSig1, zSig0, &term0, &term1, &term2);
	sub192(aSig0, aSig1, 0, term0, term1, term2, &rem0, &rem1, &rem2);
	while ((int64_t)rem0 < 0) {
		--zSig0;
		add192(rem0, rem1, rem2, 0, bSig0, bSig1, &rem0, &rem1, &rem2);
	}
	zSig1 = estimateDiv128To64(rem1, rem2, bSig0);
	if ((zSig1 & 0x3FFF) <= 4) {
		mul128By64To192(bSig0, bSig1, zSig1, &term1, &term2, &term3);
		sub192(rem1, rem2, 0, term1, term2, term3, &rem1, &rem2, &rem3);
		while ((int64_t)rem1 < 0) {
			--zSig1;
			add192(rem1, rem2, rem3, 0, bSig0, bSig1, &rem1, &rem2, &rem3);
		}
		zSig1 |= ((rem1 | rem2 | rem3) != 0);
	}

	*paExp = zExp;
	*paSig0 = zSig0;
	*paSig1 = zSig1;
}

// 10^scale, built from repeated squares rounded in a mode chosen from the
// FPCR mode and the signs of the mantissa and exponent
static void tentoint128(bool mSign, bool eSign, int32_t *aExp, uint64_t *aSig0, uint64_t *aSig1, int32_t scale, int mode)
{
	int32_t mExp;
	uint64_t mSig0, mSig1;

	switch (mode) {
	case round_down:
		if (mSign != eSign)
			mode = round_up;
		break;
	case round_up:
		if (mSign != eSign)
			mode = round_down;
		break;
	case round_zero:
		mode = eSign ? round_up : round_down;
		break;
	default:
		break;
	}

	*aExp = 0x3FFF;
	*aSig0 = UINT64_C(0x8000000000000000);
	*aSig1 = 0;

	mExp = 0x4002;
	mSig0 = UINT64_C(0xA000000000000000);
	mSig1 = 0;

	while (scale) {
		if (scale & 1)
			mul128by128round(aExp, aSig0, aSig1, mExp, mSig0, mSig1, mode);
		mul128by128(&mExp, &mSig0, &mSig1, mExp, mSig0, mSig1);
		scale >>= 1;
	}
}

static uint64_t tentointdec(int32_t scale)
{
	uint64_t decM = 10, decX = 1;

	while (scale) {
		if (scale & 1)
			decX *= decM;
		decM *= decM;
		scale >>= 1;
	}
	return decX;
}

static uint64_t float128toint64(bool zSign, int32_t zExp, uint64_t zSig0, uint64_t zSig1, int mode, bool &inexact)
{
	bool roundNearestEven, increment;

	shift128RightJamming(zSig0, zSig1, 0x403E - zExp, &zSig0, &zSig1);

	roundNearestEven = (mode == round_nearest);
	increment = ((int64_t)zSig1 < 0);
	if (!roundNearestEven) {
		if (mode == round_zero)
			increment = false;
		else if (zSign)
			increment = (mode == round_down) && zSig1;
		else
			increment = (mode == round_up) && zSig1;
	}
	if (increment) {
		++zSig0;
		zSig0 &= ~(uint64_t)(((zSig1 << 1) == 0) & roundNearestEven);
	}
	if (zSig1)
		inexact = true;
	return zSig0;
}

// ILOG, an estimate of floor(log10(x)) for a normalized x = aSig * 2^(aExp - 0x3FFF - 63),
// as in bindec.S A3: (e + 0.f) * log10(2), rounded down, with log10(2) rounded
// down for a positive product and up for a negative one. It is never too high,
// and at most one too low; A13 in from_extended corrects that. (fs-uae rounds
// to nearest here, which can be one too high, and one digit can't detect it.)
static int32_t getDecimalExponent(int32_t aExp, uint64_t aSig)
{
	bool zSign;
	int32_t zExp, shiftCount;
	uint64_t zSig0, zSig1;

	if (aSig == 0 || aExp == 0x3FFF)
		return 0;
	if (aExp < 0)
		return -4932;

	aSig ^= UINT64_C(0x8000000000000000);
	aExp -= 0x3FFF;
	zSign = (aExp < 0);
	aExp = zSign ? -aExp : aExp;
	shiftCount = 31 - __builtin_clz((uint32_t)aExp);
	zExp = 0x3FFF + shiftCount;

	// |e + 0.f|
	shift128Right(aSig, 0, shiftCount, &zSig0, &zSig1);
	aSig = (uint64_t)aExp << (63 - shiftCount);
	if (zSign)
		sub128(aSig, 0, zSig0, zSig1, &zSig0, &zSig1);
	else
		add128(aSig, 0, zSig0, zSig1, &zSig0, &zSig1);

	shiftCount = clz64(zSig0);
	shortShift128Left(zSig0, zSig1, shiftCount, &zSig0, &zSig1);
	zExp -= shiftCount;
	// LOG2 or LOG2UP1
	mul128by128(&zExp, &zSig0, &zSig1, 0x3FFD, zSign ? UINT64_C(0x9A209A84FBCFF799) : UINT64_C(0x9A209A84FBCFF798), 0);

	shiftCount = 0x403E - zExp;
	shift128RightJamming(zSig0, zSig1, shiftCount, &zSig0, &zSig1);

	// toward minus infinity
	if (zSign)
		return -(int32_t)(zSig0 + (zSig1 != 0));
	return (int32_t)zSig0;
}

// Decimal to binary. decSig is the 17-digit integer mantissa and decExp the
// power of ten it is scaled by. The result is normalized (the top bit of
// *zSig set); inexact is the 68k INEX1.
static void to_extended(bool decSign, bool decExpSign, int32_t decExp, uint64_t decSig, int mode,
	int32_t *zExpPtr, uint64_t *zSigPtr, bool &inexact)
{
	int32_t zExp, xExp, shiftCount;
	uint64_t zSig0, zSig1, xSig0, xSig1;

	shiftCount = clz64(decSig);
	zExp = 0x403E - shiftCount;
	zSig0 = decSig << shiftCount;
	zSig1 = 0;

	tentoint128(decSign, decExpSign, &xExp, &xSig0, &xSig1, decExp, mode);

	if (decExpSign)
		div128by128(&zExp, &zSig0, &zSig1, xExp, xSig0, xSig1);
	else
		mul128by128(&zExp, &zSig0, &zSig1, xExp, xSig0, xSig1);

	inexact = zSig1 != 0;
	round128to64(decSign, &zExp, &zSig0, &zSig1, mode);

	*zExpPtr = zExp;
	*zSigPtr = zSig0;
}

// Binary to decimal, as in bindec.S: aExp/aSig is a normalized nonzero finite
// value. On return *k is the number of digits (LEN), *decSig the digits as an
// integer and *ilog the decimal exponent of the first digit. operr is set for
// k > 17 or an exponent above 999; inexact is the 68k INEX2.
static void from_extended(bool aSign, int32_t aExp, uint64_t aSig, int32_t *k, int mode,
	uint64_t *decSigPtr, int32_t *ilogPtr, bool &operr, bool &inexact)
{
	int32_t zExp, xExp;
	uint64_t decSig, decX, zSig0, zSig1, xSig0, xSig1;
	bool ictr, lambda;
	int32_t kfactor, ilog, iscale, len;

	kfactor = *k;
	ilog = getDecimalExponent(aExp, aSig);
	ictr = false;

	for (;;) {
		if (kfactor > 0) {
			if (kfactor > 17) {
				kfactor = 17;
				operr = true;
			}
			len = kfactor;
		} else {
			len = ilog + 1 - kfactor;
			if (len > 17)
				len = 17;
			if (len < 1)
				len = 1;
			if (kfactor > ilog)
				ilog = kfactor;
		}

		lambda = false;
		iscale = ilog + 1 - len;
		if (iscale < 0) {
			lambda = true;
			iscale = -iscale;
		}

		tentoint128(lambda, false, &xExp, &xSig0, &xSig1, iscale, mode);

		zExp = aExp;
		zSig0 = aSig;
		zSig1 = 0;
		if (lambda)
			mul128by128(&zExp, &zSig0, &zSig1, xExp, xSig0, xSig1);
		else
			div128by128(&zExp, &zSig0, &zSig1, xExp, xSig0, xSig1);

		// each try starts with INEX clear (bindec.S A8); fs-uae keeps a discarded try's
		inexact = false;
		decSig = float128toint64(aSign, zExp, zSig0, zSig1, mode, inexact);

		if (ictr)
			break;
		decX = tentointdec(len - 1);
		if (decSig < decX) {
			ilog -= 1;
			ictr = true;
			continue;
		}
		decX *= 10;
		if (decSig > decX) {
			ilog += 1;
			ictr = true;
			continue;
		}
		// rounded up to exactly 10^LEN: one digit fewer (bindec.S A13; fs-uae lacks this,
		// as its estimate is never too low)
		if (decSig == decX) {
			decSig /= 10;
			ilog += 1;
		}
		break;
	}

	if ((ilog < 0 ? -ilog : ilog) > 999)
		operr = true;

	*k = len;
	*decSigPtr = decSig;
	*ilogPtr = ilog;
}

} // namespace decimal
