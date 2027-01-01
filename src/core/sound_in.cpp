/*
 *  sound_in.cpp - Sound input driver: the host's microphone as the Mac's
 *  "Built-in" sound input device
 *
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
 *  SEE ALSO
 *    Inside Macintosh: Sound, chapter 3 "Sound Input Manager"
 *    ("Writing a Sound Input Device Driver", "Sound Input Device
 *    Information Selectors")
 *
 *  The driver (rom_patches.cpp) is installed at boot when the "soundinput"
 *  pref is on and signs in to the Sound Input Manager after startup. The
 *  Sound Input Manager talks to it with Status and Control calls (csCode 2,
 *  the selector in the first 4 bytes of csParam) and records with Read
 *  calls: ioBuffer and ioReqCount give the buffer, ioMisc the SPB. A Read
 *  stays in progress; at each 60 Hz tick SoundInInterrupt() takes what the
 *  host has captured, gives it to the interrupt routine the Sound Input
 *  Manager set (siUserInterruptProc), copies it to the buffer and, once the
 *  buffer is full, completes the Read with IODone from a deferred task.
 *
 *  The host's default recording device is open from siInitializeDriver to
 *  siCloseDriver, that is, while a program has the device open. Without
 *  one, recordings get silence at the recording's pace.
 */

#include <string.h>

#include "sysdeps.h"
#include "cpu_emulation.h"
#include "macos_util.h"
#include "main.h"
#include "audio.h"

#define DEBUG 0
#include "debug.h"

enum {
	siInvalidCompression = -223,
	siInvalidSampleRate = -225,
	siInvalidSampleSize = -226,
	siUnknownInfoType = -231,
	siUnknownQuality = -232
};

// Deferred task that completes a Read: IODone(dce) with the result
enum {
	sidtCode = 20,		// DT code
	sidtResult = 30,	// result, then the DCE
	SIZEOF_sidt = 38
};

// The device's internal buffer: each piece of recording is put here for the
// interrupt routine before it is copied to the program's buffer
const int SI_BUF_SIZE = 4096;

// Sample rates offered (Fixed, unsigned): 11025, 11127.27, 22050, 22254.55, 44100 Hz
static const uint32 si_rates[] = { 0x2b110000, 0x2b7745d1, 0x56220000, 0x56ee8ba3, 0xac440000 };
const int SI_NUM_RATES = sizeof(si_rates) / sizeof(si_rates[0]);
const uint32 SI_DEFAULT_RATE = 0x56ee8ba3;

// The device's name and icon ('ICN#': a microphone and its mask)
static const uint8 si_name[] = { 8, 'B', 'u', 'i', 'l', 't', '-', 'i', 'n' };
static const uint8 si_icon[256] = {
	0x00, 0x00, 0x00, 0x00, 0x00, 0x0f, 0xf0, 0x00, 0x00, 0x18, 0x18, 0x00, 0x00, 0x10, 0x08, 0x00,
	0x00, 0x17, 0xe8, 0x00, 0x00, 0x10, 0x08, 0x00, 0x00, 0x17, 0xe8, 0x00, 0x00, 0x10, 0x08, 0x00,
	0x00, 0x17, 0xe8, 0x00, 0x00, 0x10, 0x08, 0x00, 0x00, 0x17, 0xe8, 0x00, 0x00, 0x10, 0x08, 0x00,
	0x00, 0x90, 0x09, 0x00, 0x00, 0x90, 0x09, 0x00, 0x00, 0x90, 0x09, 0x00, 0x00, 0x90, 0x09, 0x00,
	0x00, 0x90, 0x09, 0x00, 0x00, 0x98, 0x19, 0x00, 0x00, 0x8f, 0xf1, 0x00, 0x00, 0x80, 0x01, 0x00,
	0x00, 0x80, 0x01, 0x00, 0x00, 0x80, 0x01, 0x00, 0x00, 0x7f, 0xfe, 0x00, 0x00, 0x3f, 0xfc, 0x00,
	0x00, 0x01, 0x80, 0x00, 0x00, 0x01, 0x80, 0x00, 0x00, 0x01, 0x80, 0x00, 0x00, 0x01, 0x80, 0x00,
	0x00, 0x3f, 0xfc, 0x00, 0x00, 0x3f, 0xfc, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x0f, 0xf0, 0x00, 0x00, 0x1f, 0xf8, 0x00, 0x00, 0x1f, 0xf8, 0x00,
	0x00, 0x1f, 0xf8, 0x00, 0x00, 0x1f, 0xf8, 0x00, 0x00, 0x1f, 0xf8, 0x00, 0x00, 0x1f, 0xf8, 0x00,
	0x00, 0x1f, 0xf8, 0x00, 0x00, 0x1f, 0xf8, 0x00, 0x00, 0x1f, 0xf8, 0x00, 0x00, 0x1f, 0xf8, 0x00,
	0x00, 0xff, 0xff, 0x00, 0x00, 0xff, 0xff, 0x00, 0x00, 0xff, 0xff, 0x00, 0x00, 0xff, 0xff, 0x00,
	0x00, 0xff, 0xff, 0x00, 0x00, 0xff, 0xff, 0x00, 0x00, 0xff, 0xff, 0x00, 0x00, 0xff, 0xff, 0x00,
	0x00, 0xff, 0xff, 0x00, 0x00, 0xff, 0xff, 0x00, 0x00, 0x7f, 0xfe, 0x00, 0x00, 0x3f, 0xfc, 0x00,
	0x00, 0x01, 0x80, 0x00, 0x00, 0x01, 0x80, 0x00, 0x00, 0x01, 0x80, 0x00, 0x00, 0x01, 0x80, 0x00,
	0x00, 0x3f, 0xfc, 0x00, 0x00, 0x3f, 0xfc, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
};

static struct {
	uint32 dt;			// Mac address of the deferred task, 0 before the driver is opened
	uint32 buf;			// Mac address of the internal buffer

	// Settings
	uint32 rate;		// Fixed (unsigned)
	int16 sample_size;	// 8 or 16
	int16 channels;		// 1 or 2
	uint32 active;		// siActiveChannels bitmap
	uint32 quality;
	uint32 gain;		// Fixed, 0.5 to 1.5
	uint32 user_proc;	// siUserInterruptProc
	int16 twos;			// 8-bit samples in two's complement
	int16 agc;
	int16 meter;		// level meter on
	int16 continuous;
	int16 paused;
	int16 level;		// last peak, 0-255

	// The host's recording device
	bool host_open;
	int host_rate, host_channels;

	// Read in progress
	bool pending;
	uint32 pb, dce;
	double silence_frames;	// frames of silence owed when there is no host device
} si;

static void si_defaults(void)
{
	si.rate = SI_DEFAULT_RATE;
	si.sample_size = 8;
	si.channels = 1;
	si.active = 3;
	si.quality = FOURCC('b','e','s','t');
	si.gain = 0x10000;
	si.user_proc = 0;
	si.twos = 0;
	si.agc = 1;
	si.meter = 0;
	si.continuous = 0;
	si.paused = 0;
	si.level = 0;
}

static int si_rate_hz(void)
{
	return (int)((si.rate + 0x8000) >> 16);
}

// Opens the host's recording device in the current rate and channels, if
// it isn't open in them already
static void si_host_start(void)
{
	if (si.host_open && si.host_rate == si_rate_hz() && si.host_channels == si.channels)
		return;
	si.host_rate = si_rate_hz();
	si.host_channels = si.channels;
	si.host_open = audio_in_open(si.host_rate, si.host_channels);
	si.silence_frames = 0;
}

static void si_host_stop(void)
{
	audio_in_close();
	si.host_open = false;
}

// A handle holding size bytes of data, in the current heap zone; 0 if out of memory
static uint32 si_new_handle(const uint8 *data, uint32 size)
{
	M68kRegisters r;
	r.d[0] = size;
	Execute68kTrap(0xa122, &r);	// NewHandle()
	uint32 h = r.a[0];
	if (h != 0)
		Host2Mac_memcpy(ReadMacInt32(h), data, size);
	return h;
}

// Ends the Read in progress through the deferred task, which calls IODone
static void si_complete(int16 result)
{
	WriteMacInt32(si.dt + sidtResult, (uint32)(int32)result);
	WriteMacInt32(si.dt + sidtResult + 4, si.dce);
	EnqueueMac(si.dt, 0xd92);
	si.pending = false;
}


/*
 *  MacOS reset: the Mac's memory starts again, so the deferred task and the
 *  buffer are gone; the driver is installed and opened again at boot
 */

void SoundInReset(void)
{
	si_host_stop();
	memset(&si, 0, sizeof(si));
}


/*
 *  Driver Open() routine
 */

int16 SoundInOpen([[maybe_unused]] uint32 pb, [[maybe_unused]] uint32 dce)
{
	D(bug("SoundInOpen\n"));
	if (si.dt != 0)
		return noErr;
	si_defaults();

	M68kRegisters r;
	r.d[0] = SIZEOF_sidt + SI_BUF_SIZE;
	Execute68kTrap(0xa71e, &r);		// NewPtrSysClear()
	if (r.a[0] == 0)
		return openErr;
	si.dt = r.a[0];
	si.buf = r.a[0] + SIZEOF_sidt;
	WriteMacInt16(si.dt + qType, dtQType);
	WriteMacInt32(si.dt + dtAddr, si.dt + sidtCode);
	WriteMacInt32(si.dt + dtParam, si.dt + sidtResult);
	WriteMacInt16(si.dt + sidtCode, 0x2019);			// move.l	(a1)+,d0	(result)
	WriteMacInt16(si.dt + sidtCode + 2, 0x2251);		// move.l	(a1),a1		(dce)
	WriteMacInt32(si.dt + sidtCode + 4, 0x207808fc);	// move.l	JIODone,a0
	WriteMacInt16(si.dt + sidtCode + 8, 0x4ed0);		// jmp		(a0)
	return noErr;
}


/*
 *  Driver Prime() routine: start recording into ioBuffer
 */

int16 SoundInPrime(uint32 pb, uint32 dce)
{
	D(bug("SoundInPrime ioBuffer %08x, ioReqCount %d\n", ReadMacInt32(pb + ioBuffer), ReadMacInt32(pb + ioReqCount)));
	if (si.dt == 0)
		return notOpenErr;
	if (si.pending)
		return readErr;
	WriteMacInt32(pb + ioActCount, 0);
	if (ReadMacInt32(pb + ioBuffer) != 0 && ReadMacInt32(pb + ioReqCount) == 0)
		return noErr;
	if (ReadMacInt32(pb + ioBuffer) != 0 && !MacBufferOK(ReadMacInt32(pb + ioBuffer), ReadMacInt32(pb + ioReqCount)))
		return paramErr;

	si_host_start();
	if (!si.continuous)
		audio_in_clear();
	si.pb = pb;
	si.dce = dce;
	si.pending = true;
	si.silence_frames = 0;
	return 1;		// In progress, completed by SoundInInterrupt()
}


/*
 *  60 Hz interrupt: move what the host has captured into the Read in progress
 */

void SoundInInterrupt(void)
{
	if (!si.pending) {
		// Continuous recording keeps the latest second waiting for the next Read
		if (si.host_open)
			audio_in_trim(si.continuous ? si.host_rate : 0);
		return;
	}

	uint32 pb = si.pb;
	uint32 app_buf = ReadMacInt32(pb + ioBuffer);
	uint32 req = ReadMacInt32(pb + ioReqCount);
	uint32 act = ReadMacInt32(pb + ioActCount);
	int frame_bytes = si.sample_size / 8 * si.channels;
	int max_frames = SI_BUF_SIZE / frame_bytes;
	int16 samples[SI_BUF_SIZE];

	// Without a host device, silence at the recording's pace
	si.silence_frames += si_rate_hz() / 60.0;

	for (;;) {
		int frames = max_frames;
		if (app_buf != 0) {
			uint32 left = (req - act) / frame_bytes;
			if (left == 0)
				break;
			if ((uint32)frames > left)
				frames = (int)left;
		}
		int got;
		if (si.host_open)
			got = audio_in_read(samples, frames);
		else {
			got = frames < (int)si.silence_frames ? frames : (int)si.silence_frames;
			memset(samples, 0, (size_t)got * si.channels * sizeof(int16));
			si.silence_frames -= got;
		}
		if (got <= 0)
			break;
		if (si.paused)
			continue;	// Recording goes on, but nothing is kept

		// Into the internal buffer in the Mac's format, with the gain
		int n = got * si.channels;
		int peak = 0;
		uint8 *p = Mac2HostAddr(si.buf);
		for (int i = 0; i < n; i++) {
			int v = (int)(((int64)samples[i] * (int32)si.gain) >> 16);
			if (v > 32767)
				v = 32767;
			else if (v < -32768)
				v = -32768;
			int a = v < 0 ? -v : v;
			if (a > peak)
				peak = a;
			if (si.sample_size == 16) {
				*p++ = (uint8)(v >> 8);
				*p++ = (uint8)v;
			} else
				*p++ = (uint8)((v >> 8) + (si.twos ? 0 : 0x80));
		}
		si.level = (int16)(peak >> 7);
		uint32 bytes = (uint32)got * frame_bytes;

		if (si.user_proc) {
			M68kRegisters r;
			memset(&r, 0, sizeof(r));
			r.a[0] = ReadMacInt32(pb + ioMisc);	// the SPB
			r.a[1] = si.buf;
			r.d[0] = si.meter ? (uint32)si.level : 0;
			r.d[1] = bytes;
			Execute68k(si.user_proc, &r);
		}
		if (app_buf != 0)
			Mac2Mac_memcpy(app_buf + act, si.buf, bytes);
		act += bytes;
		WriteMacInt32(pb + ioActCount, act);
	}

	if (app_buf != 0 && act + frame_bytes > req)
		si_complete(noErr);
}


/*
 *  Driver Control() routine
 */

int16 SoundInControl(uint32 pb, [[maybe_unused]] uint32 dce)
{
	uint16 code = ReadMacInt16(pb + csCode);
	D(bug("SoundInControl %d\n", code));

	if (code == 1) {	// KillIO: stop; the Device Manager ends the Read with abortErr
		if (si.pending) {
			si.pending = false;
			M68kRegisters r;
			r.a[0] = si.dt;
			r.a[1] = 0xd92;
			Execute68kTrap(0xa96e, &r);	// Dequeue(), in case its completion is already queued
		}
		return noErr;
	}
	if (code != 2)
		return controlErr;

	uint32 selector = ReadMacInt32(pb + csParam);
	uint32 data = pb + csParam + 4;
	D(bug(" selector %c%c%c%c\n", selector >> 24, (selector >> 16) & 0xff, (selector >> 8) & 0xff, selector & 0xff));

	switch (selector) {
		case FOURCC('i','n','i','t'):	// siInitializeDriver
			si_defaults();
			si_host_start();
			return noErr;

		case FOURCC('c','l','o','s'):	// siCloseDriver
			si.pending = false;
			si_host_stop();
			si_defaults();
			return noErr;

		case FOURCC('u','s','e','r'):	// siUserInterruptProc
			si.user_proc = ReadMacInt32(data);
			return noErr;

		case FOURCC('p','a','u','s'):	// siPauseRecording
			si.paused = ReadMacInt16(data);
			return noErr;

		case FOURCC('s','r','a','t'): {	// siSampleRate
			uint32 rate = ReadMacInt32(data);
			if (rate < (4000u << 16))
				return siInvalidSampleRate;
			si.rate = rate;
			if (si.host_open)
				si_host_start();
			return noErr;
		}

		case FOURCC('s','s','i','z'): {	// siSampleSize
			int16 size = ReadMacInt16(data);
			if (size != 8 && size != 16)
				return siInvalidSampleSize;
			si.sample_size = size;
			return noErr;
		}

		case FOURCC('c','h','a','n'): {	// siNumberChannels
			int16 n = ReadMacInt16(data);
			if (n != 1 && n != 2)
				return paramErr;
			si.channels = n;
			if (si.host_open)
				si_host_start();
			return noErr;
		}

		case FOURCC('c','h','a','c'):	// siActiveChannels
			si.active = ReadMacInt32(data);
			return noErr;

		case FOURCC('c','o','m','p'):	// siCompressionType
			if (ReadMacInt32(data) != FOURCC('N','O','N','E'))
				return siInvalidCompression;
			return noErr;

		case FOURCC('q','u','a','l'): {	// siRecordingQuality; every quality records uncompressed
			uint32 q = ReadMacInt32(data);
			if (q != FOURCC('b','e','s','t') && q != FOURCC('b','e','t','r') && q != FOURCC('g','o','o','d'))
				return siUnknownQuality;
			si.quality = q;
			return noErr;
		}

		case FOURCC('t','w','o','s'):	// siTwosComplementOnOff
			si.twos = ReadMacInt16(data) ? 1 : 0;
			return noErr;

		case FOURCC('c','o','n','t'):	// siContinuous
			si.continuous = ReadMacInt16(data) ? 1 : 0;
			return noErr;

		case FOURCC('l','m','e','t'):	// siLevelMeterOnOff
			si.meter = ReadMacInt16(data) ? 1 : 0;
			return noErr;

		case FOURCC('a','g','c',' '):	// siAGCOnOff (the host's own gain control applies)
			si.agc = ReadMacInt16(data) ? 1 : 0;
			return noErr;

		case FOURCC('g','a','i','n'): {	// siInputGain
			uint32 g = ReadMacInt32(data);
			if (g < 0x8000 || g > 0x18000)
				return paramErr;
			si.gain = g;
			return noErr;
		}

		default:
			return siUnknownInfoType;
	}
}


/*
 *  Driver Status() routine
 *
 *  Data of up to 18 bytes goes after the selector in csParam, its length in
 *  the selector's place; longer data goes straight to the caller's buffer,
 *  whose address follows the selector, with 0 in the selector's place.
 */

int16 SoundInStatus(uint32 pb, [[maybe_unused]] uint32 dce)
{
	uint16 code = ReadMacInt16(pb + csCode);
	D(bug("SoundInStatus %d\n", code));
	if (code != 2)
		return statusErr;

	uint32 selector = ReadMacInt32(pb + csParam);
	uint32 data = pb + csParam + 4;
	D(bug(" selector %c%c%c%c\n", selector >> 24, (selector >> 16) & 0xff, (selector >> 8) & 0xff, selector & 0xff));

	switch (selector) {
		case FOURCC('n','a','m','e'):	// siDeviceName
			WriteMacInt32(pb + csParam, 0);
			Host2Mac_memcpy(ReadMacInt32(data), si_name, sizeof(si_name));
			return noErr;

		case FOURCC('i','c','o','n'): {	// siDeviceIcon
			uint32 h = si_new_handle(si_icon, sizeof(si_icon));
			if (h == 0)
				return memFullErr;
			WriteMacInt32(pb + csParam, 0);
			WriteMacInt32(ReadMacInt32(data), h);
			return noErr;
		}

		case FOURCC('a','s','y','n'):	// siAsync
			WriteMacInt32(pb + csParam, 2);
			WriteMacInt16(data, 1);
			return noErr;

		case FOURCC('d','c','o','n'):	// siDeviceConnected
			WriteMacInt32(pb + csParam, 2);
			WriteMacInt16(data, 1);
			return noErr;

		case FOURCC('d','b','i','n'):	// siDeviceBufferInfo
			WriteMacInt32(pb + csParam, 4);
			WriteMacInt32(data, SI_BUF_SIZE);
			return noErr;

		case FOURCC('s','r','a','t'):	// siSampleRate
			WriteMacInt32(pb + csParam, 4);
			WriteMacInt32(data, si.rate);
			return noErr;

		case FOURCC('s','r','a','v'): {	// siSampleRateAvailable: count, then a handle to the list
			uint8 list[SI_NUM_RATES * 4];
			for (int i = 0; i < SI_NUM_RATES; i++) {
				list[i * 4] = (uint8)(si_rates[i] >> 24);
				list[i * 4 + 1] = (uint8)(si_rates[i] >> 16);
				list[i * 4 + 2] = (uint8)(si_rates[i] >> 8);
				list[i * 4 + 3] = (uint8)si_rates[i];
			}
			uint32 h = si_new_handle(list, sizeof(list));
			if (h == 0)
				return memFullErr;
			WriteMacInt32(pb + csParam, 6);
			WriteMacInt16(data, SI_NUM_RATES);
			WriteMacInt32(data + 2, h);
			return noErr;
		}

		case FOURCC('s','s','i','z'):	// siSampleSize
			WriteMacInt32(pb + csParam, 2);
			WriteMacInt16(data, si.sample_size);
			return noErr;

		case FOURCC('s','s','a','v'): {	// siSampleSizeAvailable
			static const uint8 sizes[] = { 0, 8, 0, 16 };
			uint32 h = si_new_handle(sizes, sizeof(sizes));
			if (h == 0)
				return memFullErr;
			WriteMacInt32(pb + csParam, 6);
			WriteMacInt16(data, 2);
			WriteMacInt32(data + 2, h);
			return noErr;
		}

		case FOURCC('c','h','a','v'):	// siChannelAvailable
			WriteMacInt32(pb + csParam, 2);
			WriteMacInt16(data, 2);
			return noErr;

		case FOURCC('c','h','a','n'):	// siNumberChannels
			WriteMacInt32(pb + csParam, 2);
			WriteMacInt16(data, si.channels);
			return noErr;

		case FOURCC('c','h','a','c'):	// siActiveChannels
			WriteMacInt32(pb + csParam, 4);
			WriteMacInt32(data, si.active);
			return noErr;

		case FOURCC('c','o','m','p'):	// siCompressionType
			WriteMacInt32(pb + csParam, 4);
			WriteMacInt32(data, FOURCC('N','O','N','E'));
			return noErr;

		case FOURCC('c','m','a','v'): {	// siCompressionAvailable
			static const uint8 types[] = { 'N', 'O', 'N', 'E' };
			uint32 h = si_new_handle(types, sizeof(types));
			if (h == 0)
				return memFullErr;
			WriteMacInt32(pb + csParam, 6);
			WriteMacInt16(data, 1);
			WriteMacInt32(data + 2, h);
			return noErr;
		}

		case FOURCC('c','m','f','a'):	// siCompressionFactor
			WriteMacInt32(pb + csParam, 2);
			WriteMacInt16(data, 1);
			return noErr;

		case FOURCC('q','u','a','l'):	// siRecordingQuality
			WriteMacInt32(pb + csParam, 4);
			WriteMacInt32(data, si.quality);
			return noErr;

		case FOURCC('t','w','o','s'):	// siTwosComplementOnOff
			WriteMacInt32(pb + csParam, 2);
			WriteMacInt16(data, si.twos);
			return noErr;

		case FOURCC('c','o','n','t'):	// siContinuous
			WriteMacInt32(pb + csParam, 2);
			WriteMacInt16(data, si.continuous);
			return noErr;

		case FOURCC('l','m','e','t'):	// siLevelMeterOnOff: state, then level
			WriteMacInt32(pb + csParam, 4);
			WriteMacInt16(data, si.meter);
			WriteMacInt16(data + 2, si.level);
			return noErr;

		case FOURCC('l','m','a','c'):	// siActiveLevels: one per channel
			WriteMacInt32(pb + csParam, 2 * si.channels);
			for (int i = 0; i < si.channels; i++)
				WriteMacInt16(data + 2 * i, si.level);
			return noErr;

		case FOURCC('a','g','c',' '):	// siAGCOnOff
			WriteMacInt32(pb + csParam, 2);
			WriteMacInt16(data, si.agc);
			return noErr;

		case FOURCC('g','a','i','n'):	// siInputGain
			WriteMacInt32(pb + csParam, 4);
			WriteMacInt32(data, si.gain);
			return noErr;

		case FOURCC('p','a','u','s'):	// siPauseRecording
			WriteMacInt32(pb + csParam, 2);
			WriteMacInt16(data, si.paused);
			return noErr;

		case FOURCC('o','p','t','d'):	// siOptionsDialog: none
			WriteMacInt32(pb + csParam, 2);
			WriteMacInt16(data, 0);
			return noErr;

		default:
			return siUnknownInfoType;
	}
}


/*
 *  Driver Close() routine
 */

int16 SoundInClose([[maybe_unused]] uint32 pb, [[maybe_unused]] uint32 dce)
{
	D(bug("SoundInClose\n"));
	si.pending = false;
	si_host_stop();
	return noErr;
}
