/*
 *  cpu_speed.cpp - Emulated CPU speed limit
 *
 *  Basilisk II (C) Christian Bauer
 *  Basilisk68k (C) nerdistmonk (R.Shaklfrd) and Claude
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
 *  The interpreter and JIT-compiled blocks decrement emulated_ticks by the number of
 *  68k instructions executed and call cpu_do_check_ticks() when it runs out. With a
 *  limit set, the CPU thread sleeps in slices of about 2 ms so that, on average, no more
 *  instructions run than the real CPU would have executed. Sleeping in slices of that
 *  size (rather than very finely) keeps software that times short code sequences with
 *  millisecond resolution working: the time spent sleeping lands inside its measurements.
 */

#include "sysdeps.h"

#include <atomic>
#include <errno.h>
#include <time.h>

#include "main.h"
#include "prefs.h"
#include "cpu_speed.h"

static int limit_mhz;						// Configured limit for the running CPU type
static uint32 limit_ips;					// Instruction rate for that limit
static std::atomic<uint32> target_ips(0);	// 0 = unlimited

void CPUSpeedInit(void)
{
	const cpu_speed_preset_t &preset = CPUSpeedNearest(CPUType, PrefsFindInt32("cpuspeed"));
	limit_mhz = preset.mhz;
	limit_ips = preset.ips;
	target_ips = PrefsFindBool("cpulimit") ? limit_ips : 0;
}

void CPUSpeedToggle(void)
{
	target_ips = target_ips ? 0 : limit_ips;
}

bool CPUSpeedLimited(void)
{
	return target_ips != 0;
}

std::string CPUSpeedDescription(void)
{
	return std::string(CPUSpeedInfo(CPUType).name) + " " + std::to_string(limit_mhz) + " MHz";
}


static const int32 FREE_QUANTUM = 1 << 20;		// Instructions between checks when unlimited
static const uint64 SLICE_NS = 2000000;			// Run/sleep slice when limited
static const uint64 MAX_LAG_NS = 20000000;		// Don't catch up after falling further behind than this

int32 emulated_ticks = FREE_QUANTUM;
static int32 quantum = FREE_QUANTUM;
static uint32 active_ips = 0;
static uint64 base_ns;		// Time at which the instructions counted in insns started
static uint64 insns;

static uint64 now_ns(void)
{
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (uint64)ts.tv_sec * 1000000000 + ts.tv_nsec;
}

// Called from the CPU thread when emulated_ticks has run out, and after every JIT compile
void cpu_do_check_ticks(void)
{
	// The JIT also calls in after every compile. Only act once the countdown has expired,
	// otherwise frequent recompilation would turn the slices into many tiny sleeps.
	if (emulated_ticks > 0)
		return;

	int32 executed = quantum - emulated_ticks;	// Can exceed quantum: JIT blocks are counted as a whole
	uint32 ips = target_ips.load(std::memory_order_relaxed);

	if (ips != active_ips) {
		// Limit switched on, off or changed: start counting afresh
		active_ips = ips;
		base_ns = now_ns();
		insns = 0;
	} else if (ips) {
		insns += executed;
		uint64 due = base_ns + insns * 1000000000 / ips;
		uint64 now = now_ns();
		if (due > now) {
			struct timespec ts;
			ts.tv_sec = due / 1000000000;
			ts.tv_nsec = due % 1000000000;
			while (clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &ts, NULL) == EINTR) ;
			base_ns = due;
		} else
			base_ns = now - due > MAX_LAG_NS ? now : due;	// Host was busy or the Mac was idle
		insns = 0;
	}

	if (ips)
		quantum = ips * (SLICE_NS / 1000) / 1000000;
	else
		quantum = FREE_QUANTUM;
	emulated_ticks = quantum;
}
