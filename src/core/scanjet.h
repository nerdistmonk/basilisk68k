/*
 *  scanjet.h - Emulated HP ScanJet IIc on the Mac's SCSI bus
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

#ifndef SCANJET_H
#define SCANJET_H

#include <vector>

// Starts and stops the scanner (prefs "scanner" and "scannerid")
extern void ScanJetInit(void);
extern void ScanJetExit(void);

// The scanner's SCSI ID, or -1 when there is none
extern int scanjet_id(void);

// A command from the Mac: data the scanner sends back goes in data_in
extern void scanjet_command(const uint8 *cdb, int len, std::vector<uint8> &data_in);

// The command is done; data_out is what the Mac wrote. Returns the SCSI status byte.
extern uint8 scanjet_complete(const std::vector<uint8> &data_out);

#endif
