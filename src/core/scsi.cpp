/*
 *  scsi.cpp - SCSI Manager
 *
 *  Basilisk II (C) 1997-2008 Christian Bauer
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
 *    Inside Macintosh: Devices, chapter 3 "SCSI Manager"
 *    Technote DV 24: "Fear No SCSI"
 *
 *  The bus has no disks: the emulator's disk and CD-ROM drivers don't use
 *  SCSI. Its one possible device is the emulated scanner (scanjet.cpp), at
 *  the ID scanjet_id() gives; every other ID has nothing there. SCSI
 *  pass-through to Linux devices was removed by the user's choice
 *  (2026-12-08).
 *
 *  A command runs as the Mac drives it: SCSICmd() hands the command to the
 *  scanner, which prepares any data it sends back; SCSIRead() and
 *  SCSIWrite() carry out the Mac's transfer instruction block (TIB), copying
 *  data as each instruction runs; SCSIComplete() finishes the command with
 *  the data the Mac wrote and returns the scanner's status byte.
 */

#include <stdio.h>
#include <string.h>
#include <vector>

#include "sysdeps.h"
#include "cpu_emulation.h"
#include "scsi.h"
#include "scanjet.h"

#define DEBUG 0
#include "debug.h"


// Error codes
enum {
	scCommErr = 2,
	scArbNBErr,
	scBadParmsErr,
	scPhaseErr,
	scCompareErr,
	scMgrBusyErr,
	scSequenceErr,
	scBusTOErr,
	scComplPhaseErr
};

// TIB opcodes
enum {
	scInc = 1,
	scNoInc,
	scAdd,
	scMove,
	scLoop,
	scNop,
	scStop,
	scComp
};

// Logical SCSI phases
enum {
	PH_FREE,		// Bus free
	PH_ARBITRATED,	// Bus arbitrated (after SCSIGet())
	PH_SELECTED,	// Target selected (after SCSISelect())
	PH_TRANSFER		// Command sent (after SCSICmd())
};

static int phase = PH_FREE;			// Logical SCSI phase
static std::vector<uint8> data_in;	// Command's data for the Mac
static size_t data_in_pos;			// Bytes of it the Mac has read
static std::vector<uint8> data_out;	// Data the Mac has written for the command

const uint32 MAX_TRANSFER = 64 << 20;	// Most a command can move, a guard against looping TIBs
const int MAX_TIB_STEPS = 1 << 20;		// Most TIB instructions per call, the same


// Whether n bytes at Mac address a are in the Mac's RAM
static bool ram_ok(uint32 a, uint32 n)
{
	return a >= RAMBaseMac && n <= RAMSize && a - RAMBaseMac <= RAMSize - n;
}

// Moves n bytes between the command and the Mac's memory at ptr
static bool transfer(bool reading, uint32 ptr, uint32 n)
{
	if (n == 0)
		return true;
	if (!ram_ok(ptr, n))
		return false;
	if (reading) {
		size_t avail = data_in.size() - data_in_pos;
		size_t k = n < avail ? n : avail;
		if (k > 0) {
			Host2Mac_memcpy(ptr, data_in.data() + data_in_pos, k);
			data_in_pos += k;
		}
		if (k < n)
			memset(Mac2HostAddr(ptr + (uint32)k), 0, n - k);	// The target sent less
	} else {
		if (data_out.size() + n > MAX_TRANSFER)
			return false;
		size_t old = data_out.size();
		data_out.resize(old + n);
		Mac2Host_memcpy(data_out.data() + old, ptr, n);
	}
	return true;
}


/*
 *  Execute a TIB, moving the data as it goes
 */

static int16 exec_tib(uint32 tib, bool reading)
{
	uint32 moved = 0;
	for (int step = 0; step < MAX_TIB_STEPS; step++) {
		if (!ram_ok(tib, 10))
			return scBadParmsErr;
		uint16 cmd = ReadMacInt16(tib);
		uint32 ptr = ReadMacInt32(tib + 2);
		uint32 len = ReadMacInt32(tib + 6);
		tib += 10;
		D(bug(" TIB %d %08x %d\n", cmd, ptr, len));

		switch (cmd) {
			case scInc:
			case scNoInc:
				if (len > MAX_TRANSFER - moved || !transfer(reading, ptr, len))
					return scBadParmsErr;
				moved += len;
				if (cmd == scInc)
					WriteMacInt32(tib - 8, ptr + len);
				break;

			case scAdd:
				if (!ram_ok(ptr, 4))
					return scBadParmsErr;
				WriteMacInt32(ptr, ReadMacInt32(ptr) + len);
				break;

			case scMove:
				if (!ram_ok(ptr, 4) || !ram_ok(len, 4))
					return scBadParmsErr;
				WriteMacInt32(len, ReadMacInt32(ptr));
				break;

			case scLoop:
				// Count down in the TIB itself; while it is above 0, jump by the
				// relative offset (in bytes, from this instruction)
				WriteMacInt32(tib - 4, len - 1);
				if ((int32)(len - 1) > 0)
					tib += (int32)ptr - 10;
				break;

			case scNop:
				break;

			case scStop:
				return 0;

			case scComp:	// Compare with the device's data: not supported
				return scCompareErr;

			default:
				return scBadParmsErr;
		}
	}
	return scBadParmsErr;
}


/*
 *  Reset SCSI bus
 */

int16 SCSIReset(void)
{
	D(bug("SCSIReset\n"));
	phase = PH_FREE;
	return 0;
}


/*
 *  Arbitrate bus
 */

int16 SCSIGet(void)
{
	D(bug("SCSIGet\n"));
	if (phase != PH_FREE)
		return scMgrBusyErr;
	phase = PH_ARBITRATED;
	return 0;
}


/*
 *  Select SCSI device
 */

int16 SCSISelect(int id)
{
	D(bug("SCSISelect %d\n", id));
	if (phase != PH_ARBITRATED)
		return scSequenceErr;
	if (id < 0 || id > 7)
		return scBadParmsErr;
	if (id != scanjet_id()) {
		phase = PH_FREE;
		return scCommErr;
	}
	phase = PH_SELECTED;
	return 0;
}


/*
 *  Send command: the scanner prepares the data it will send back, if any
 */

int16 SCSICmd(uint32 cdb, int len)
{
	if (phase != PH_SELECTED)
		return scPhaseErr;
	if ((len != 6 && len != 10 && len != 12) || !ram_ok(cdb, len))
		return scBadParmsErr;
	uint8 cmd[12];
	Mac2Host_memcpy(cmd, cdb, len);
	data_in.clear();
	data_in_pos = 0;
	data_out.clear();
	scanjet_command(cmd, len, data_in);
	phase = PH_TRANSFER;
	return 0;
}


/*
 *  Read and write data
 */

int16 SCSIRead(uint32 tib)
{
	D(bug("SCSIRead TIB %08x\n", tib));
	if (phase != PH_TRANSFER)
		return scPhaseErr;
	return exec_tib(tib, true);
}

int16 SCSIWrite(uint32 tib)
{
	D(bug("SCSIWrite TIB %08x\n", tib));
	if (phase != PH_TRANSFER)
		return scPhaseErr;
	return exec_tib(tib, false);
}


/*
 *  Complete the command: status and message for the Mac
 */

int16 SCSIComplete(uint32 stat, uint32 message)
{
	D(bug("SCSIComplete\n"));
	if (ram_ok(message, 2))
		WriteMacInt16(message, 0);
	if (phase != PH_TRANSFER)
		return scPhaseErr;
	uint8 status = scanjet_complete(data_out);
	if (ram_ok(stat, 2))
		WriteMacInt16(stat, status);
	data_out.clear();
	phase = PH_FREE;
	return 0;
}


/*
 *  Get bus status (faked 5380 status word)
 */

uint16 SCSIStat(void)
{
	switch (phase) {
		case PH_FREE: return 0x0000;		// Bus free
		case PH_ARBITRATED: return 0x0040;	// Busy
		case PH_SELECTED: return 0x006a;	// Target selected, command phase
		default: return 0x006e;			// Target selected, data phase
	}
}


/*
 *  SCSI Manager busy?
 */

int16 SCSIMgrBusy(void)
{
	return phase != PH_FREE;
}


/*
 *  Unknown SCSIDispatch selector: an error, not a reason to quit
 */

int16 SCSIUnknown(int selector)
{
	static bool warned = false;
	if (!warned) {
		printf("WARNING: SCSIDispatch(%d): unknown selector\n", selector);
		warned = true;
	}
	return scBadParmsErr;
}
