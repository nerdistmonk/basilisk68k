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

struct cpu_speed_preset_t {
	int mhz;				// Clock speed a real Mac shipped with
	uint32 ips;				// Emulated instructions per second at that speed
};

struct cpu_speed_t {
	const char *name;
	std::vector<cpu_speed_preset_t> presets;
};

/*
 *  Speed data for a CPU type (0 = 68000, 2 = 68020, 3 = 68030, 4 = 68040)
 *
 *  The 68030 and 68040 rates make the interpreter's MacBench 2.0 Processor score match
 *  a real Mac at each speed: 68030 16 MHz = IIci scaled to 16 MHz (no real 16 MHz result
 *  available), 25 = IIci, 33 = PowerBook 150, 40 = IIfx; 68040 25 = Quadra 700,
 *  33 = Quadra 950, 40 = Quadra 840AV. The 68000 and 68020 rates are uncalibrated estimates.
 */
inline const cpu_speed_t &CPUSpeedInfo(int cpu)
{
	static const cpu_speed_t speeds[] = {
		{ "68000", { { 8, 800000 }, { 16, 1600000 } } },
		{ "68020", { { 16, 2720000 } } },
		{ "68030", { { 16, 1590000 }, { 25, 2459000 }, { 33, 3565000 }, { 40, 5483000 } } },
		{ "68040", { { 25, 8493000 }, { 33, 11276000 }, { 40, 13483000 } } },
	};
	if (cpu < 2)
		return speeds[0];
	return speeds[cpu > 4 ? 3 : cpu - 1];
}

inline const std::vector<cpu_speed_preset_t> &CPUSpeedPresets(int cpu)
{
	return CPUSpeedInfo(cpu).presets;
}

// Nearest valid preset for a CPU type
inline const cpu_speed_preset_t &CPUSpeedNearest(int cpu, int mhz)
{
	const std::vector<cpu_speed_preset_t> &presets = CPUSpeedPresets(cpu);
	const cpu_speed_preset_t *best = &presets[0];
	for (const cpu_speed_preset_t &p : presets) {
		if (abs(p.mhz - mhz) < abs(best->mhz - mhz))
			best = &p;
	}
	return *best;
}

inline int CPUSpeedSnap(int cpu, int mhz)
{
	return CPUSpeedNearest(cpu, mhz).mhz;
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
