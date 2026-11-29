/*
 *  dyngen defines for micro operation code
 *
 *  Copyright (c) 2003-2004-2004 Fabrice Bellard
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
 */

#ifndef DYNGEN_EXEC_H
#define DYNGEN_EXEC_H

#include "cpu/jit/jit-config.hpp"

#define _JIT_HEADER dyngen-target-exec.h
#include "cpu/jit/jit-target-dispatch.h"

/* define virtual register set */
#define REG_CPU			AREG0
#define REG_CPU_ID		AREG0_ID
#define REG_T0			AREG1
#define REG_T0_ID		AREG1_ID
#define REG_T1			AREG2
#define REG_T1_ID		AREG2_ID
#define REG_T2			AREG3
#define REG_T2_ID		AREG3_ID
#ifdef  AREG4
#define REG_T3			AREG4
#define REG_T3_ID		AREG4_ID
#endif
#ifdef  FREG3
#define REG_F0			FREG0
#define REG_F0_ID		FREG0_ID
#define REG_F1			FREG1
#define REG_F1_ID		FREG1_ID
#define REG_F2			FREG2
#define REG_F2_ID		FREG2_ID
#define REG_F3			FREG3
#define REG_F3_ID		FREG3_ID
#endif
#ifdef  VREG3
#define REG_V0			VREG0
#define REG_V0_ID		VREG0_ID
#define REG_V1			VREG1
#define REG_V1_ID		VREG1_ID
#define REG_V2			VREG2
#define REG_V2_ID		VREG2_ID
#define REG_V3			VREG3
#define REG_V3_ID		VREG3_ID
#endif

// Force only one return point
#define dyngen_barrier() asm volatile ("")

#ifndef OPPROTO
#define OPPROTO
#endif

extern int __op_PARAM1, __op_PARAM2, __op_PARAM3;
#define PARAM1 ((long)(&__op_PARAM1))
#define PARAM2 ((long)(&__op_PARAM2))
#define PARAM3 ((long)(&__op_PARAM3))

// Direct block chaining support
#if defined(__powerpc__) || defined(__ppc__)
#define DYNGEN_FAST_DISPATCH(TARGET) asm volatile ("b " ASM_NAME(TARGET))
#endif
#if defined(__i386__) || defined(__x86_64__)
#define DYNGEN_FAST_DISPATCH(TARGET) asm volatile ("jmp " ASM_NAME(TARGET))
#endif

#define DYNGEN_SLOW_DISPATCH(TARGET) do {								\
	static const void __attribute__((unused)) *label1 = &&dummy_label1;	\
	static const void __attribute__((unused)) *label2 = &&dummy_label2;	\
	goto *((void *)TARGET);												\
  dummy_label1:															\
  dummy_label2:															\
	dyngen_barrier();													\
} while (0)

extern int __op_jmp0, __op_jmp1;

// Sections handling
#define ASM_DATA_SECTION		".section \".data\"\n"
#define ASM_PREVIOUS_SECTION	".previous\n"
#define ASM_GLOBAL				".global"
#define ASM_NAME(NAME)			#NAME
#define ASM_SIZE(NAME)			".size " ASM_NAME(NAME) ",.-" ASM_NAME(NAME)
#ifndef ASM_LONG
#define ASM_LONG				".long"
#endif

// Helper macros to annotate likely branch directions
#if __GNUC__ >= 3 || (__GNUC__ == 2 && __GNUC_MINOR__ >= 96)
#ifndef likely
#define likely(x)		__builtin_expect((x),1)
#endif
#ifndef unlikely
#define unlikely(x)		__builtin_expect((x),0)
#endif
#endif
#ifndef likely
#define likely(x)		(x)
#endif
#ifndef unlikely
#define unlikely(x)		(x)
#endif

#endif /* DYNGEN_EXEC_H */
