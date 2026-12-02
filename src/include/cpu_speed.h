/*
 *  cpu_speed.h - Emulated CPU speed limit
 *
 *  Basilisk II (C) Christian Bauer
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

#ifndef CPU_SPEED_H
#define CPU_SPEED_H

#include <stdlib.h>
#include <string>
#include <vector>

struct cpu_speed_t {
	const char *name;
	uint32 ips_per_mhz;		// Average instructions per second per MHz of clock
	std::vector<int> mhz;	// Clock speeds real Macs shipped with
};

// Speed data for a CPU type (0 = 68000, 2 = 68020, 3 = 68030, 4 = 68040)
inline const cpu_speed_t &CPUSpeedInfo(int cpu)
{
	static const cpu_speed_t speeds[] = {
		{ "68000", 100000, { 8, 16 } },
		{ "68020", 170000, { 16 } },
		{ "68030", 250000, { 16, 25, 33, 40 } },
		{ "68040", 800000, { 25, 33, 40 } },
	};
	if (cpu < 2)
		return speeds[0];
	return speeds[cpu > 4 ? 3 : cpu - 1];
}

inline const std::vector<int> &CPUSpeedPresets(int cpu)
{
	return CPUSpeedInfo(cpu).mhz;
}

// Nearest valid preset for a CPU type
inline int CPUSpeedSnap(int cpu, int mhz)
{
	const std::vector<int> &presets = CPUSpeedPresets(cpu);
	int best = presets[0];
	for (int p : presets) {
		if (abs(p - mhz) < abs(best - mhz))
			best = p;
	}
	return best;
}

// Read "cpulimit"/"cpuspeed" prefs; call once CPUType is known
extern void CPUSpeedInit(void);

// Switch between the configured limit and unlimited speed (session only, prefs are unchanged)
extern void CPUSpeedToggle(void);

// True while the limit is active
extern bool CPUSpeedLimited(void);

// Configured limit, e.g. "68040 25 MHz"
extern std::string CPUSpeedDescription(void);

#endif
