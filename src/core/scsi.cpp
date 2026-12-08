/*
 *  scsi.cpp - SCSI Manager
 *
 *  Basilisk II (C) 1997-2008 Christian Bauer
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
 *  The emulator has no SCSI devices: this SCSI Manager answers as one with an
 *  empty bus, so programs that look for devices (disk utilities, scanner and
 *  CD burner software) find none. SCSI pass-through to Linux devices was
 *  removed by the user's choice (2026-12-08): it had never been run and could
 *  not be tested.
 */

#include <stdio.h>

#include "sysdeps.h"
#include "cpu_emulation.h"
#include "scsi.h"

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

// Logical SCSI phases
enum {
	PH_FREE,		// Bus free
	PH_ARBITRATED	// Bus arbitrated (after SCSIGet())
};

static int phase = PH_FREE;		// Logical SCSI phase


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
 *  Select SCSI device: there is none, so the bus is free again
 */

int16 SCSISelect(int id)
{
	D(bug("SCSISelect %d\n", id));
	if (phase != PH_ARBITRATED)
		return scSequenceErr;
	if (id < 0 || id > 7)
		return scBadParmsErr;
	phase = PH_FREE;
	return scCommErr;
}


/*
 *  Send command, read and write data, complete: no target can be selected,
 *  so these are always out of phase
 */

int16 SCSICmd(void)
{
	return scPhaseErr;
}

int16 SCSIRead(void)
{
	return scPhaseErr;
}

int16 SCSIWrite(void)
{
	return scPhaseErr;
}

int16 SCSIComplete(uint32 message)
{
	WriteMacInt16(message, 0);
	return scPhaseErr;
}


/*
 *  Get bus status (faked 5380 status word)
 */

uint16 SCSIStat(void)
{
	return phase == PH_FREE ? 0x0000 : 0x0040;	// Bus free, or busy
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
