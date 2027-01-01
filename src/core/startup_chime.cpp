/*
 *  startup_chime.cpp - the startup chime of the loaded ROM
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
 *  The ROM plays the chime during the hardware startup that the reset patch
 *  skips, through a sound chip that is not emulated, so it is made here:
 *
 *  IIci ROM: the boot beep for the original ASC (beep 0 of the routine at ROM
 *  offset 0x706e; the Quadra 650 ROM sends ASC version 0 there too). Four ASC
 *  wavetable voices read one 512-byte table, filled with 64-byte runs of
 *  0x10, 0x3f, 0x01, 0x30, at phase increments 0x18000, 0x20000, 0x18179 and
 *  0x30000 (24-bit phase, table index = phase >> 15), entering 301 steps
 *  apart. Each of 30000 steps replaces one table byte with the average of it
 *  and the byte before (rounded down), going round the table, then waits 14
 *  VIA reads. The voices stop after the last step.
 *
 *  Quadra 650 ROM: a sampled 'snd ' resource at ROM offset 0xc67be (format 1,
 *  8-bit, 22254.5 Hz), played as is. It is read from the ROM, not copied here.
 */

#include "sysdeps.h"

#include <math.h>

#include "cpu_emulation.h"
#include "startup_chime.h"

static uint32 rom_long(uint32 offset)
{
	const uint8 *p = ROMBaseHost + offset;
	return (p[0] << 24) | (p[1] << 16) | (p[2] << 8) | p[3];
}

static uint16 rom_word(uint32 offset)
{
	const uint8 *p = ROMBaseHost + offset;
	return (p[0] << 8) | p[1];
}

// The ASC wavetable chime of the IIci ROM, at the ASC's output rate
static void render_asc_chime(std::vector<int16> &samples, int &rate)
{
	const double out_rate = 22254.5;
	// One step: 14 VIA reads (one VIA clock, 1/783360 s, each) plus about
	// 3 clocks for the six ASC accesses and the instructions
	const double step_time = 17 / 783360.0;
	const int steps = 30000, voice_gap = 300;
	static const uint8 runs[4] = {0x10, 0x3f, 0x01, 0x30};
	static const uint32 voice_inc[4] = {0x18000, 0x20000, 0x18179, 0x30000};

	uint8 table[512];
	for (int i = 0; i < 512; i++)
		table[i] = runs[(i / 64) % 4];
	uint32 phase[4] = {0, 0, 0, 0}, inc[4] = {0, 0, 0, 0};
	int voices = 0, until_voice = 0, pos = 0;

	std::vector<double> out;
	double next_sample = 0;
	for (int step = 0; step <= steps; step++) {
		if (until_voice-- == 0 && voices < 4) {
			inc[voices] = voice_inc[voices];
			voices++;
			until_voice = voice_gap;
		}
		if (step == steps)
			break;
		int prev = table[pos];
		pos = (pos + 1) & 0x1ff;
		table[pos] = uint8((prev + table[pos]) >> 1);
		// The chip plays on while the step waits
		double end = (step + 1) * step_time;
		for (; next_sample < end; next_sample += 1 / out_rate) {
			int sum = 0;
			for (int v = 0; v < 4; v++) {
				phase[v] = (phase[v] + inc[v]) & 0xffffff;
				sum += table[(phase[v] >> 15) & 0x1ff];
			}
			out.push_back(sum);
		}
	}

	// The chip's output is AC coupled: remove the level the samples sit at
	// (20 Hz high-pass, starting settled), then scale to 80% of full range
	const double a = 1 / (1 + 2 * M_PI * 20 / out_rate);
	double prev_in = out.empty() ? 0 : out[0], prev_out = 0, peak = 1;
	for (double &x : out) {
		double y = a * (prev_out + x - prev_in);
		prev_in = x;
		prev_out = x = y;
		peak = fmax(peak, fabs(y));
	}
	samples.clear();
	for (double x : out)
		samples.push_back(int16(lrint(x * 0.8 * 32767 / peak)));
	rate = int(lrint(out_rate));
}

// An 8-bit sampled 'snd ' resource (format 1, one buffer command) in the ROM
static bool render_rom_snd(uint32 offset, std::vector<int16> &samples, int &rate)
{
	if (offset + 64 > ROMSize || rom_word(offset) != 1 || rom_word(offset + 2) != 1)
		return false;
	uint32 cmd = offset + 4 + 6;
	if (rom_word(cmd) != 1 || rom_word(cmd + 2) != 0x8051)	// One bufferCmd, header at an offset
		return false;
	uint32 header = offset + rom_long(cmd + 6);
	if (header + 22 > ROMSize)
		return false;
	uint32 length = rom_long(header + 4);
	uint32 fixed_rate = rom_long(header + 8);
	if (ROMBaseHost[header + 20] != 0 || length == 0 || header + 22 + length > ROMSize || fixed_rate == 0)
		return false;	// Not uncompressed 8-bit
	samples.clear();
	for (uint32 i = 0; i < length; i++)
		samples.push_back(int16((ROMBaseHost[header + 22 + i] - 128) << 8));
	rate = int(lrint(fixed_rate / 65536.0));
	return true;
}

bool StartupChimeRender(std::vector<int16> &samples, int &rate)
{
	if (ROMBaseHost == NULL || ROMSize < 4)
		return false;
	switch (rom_long(0)) {	// ROM checksum
		case 0x368cadfe:	// IIci
			render_asc_chime(samples, rate);
			return true;
		case 0xf1a6f343:	// Quadra 650
			return render_rom_snd(0xc67be, samples, rate);
		default:
			return false;
	}
}
