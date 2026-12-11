/*
 *  scsi.h - SCSI Manager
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

#ifndef SCSI_H
#define SCSI_H

// SCSIDispatch() selectors (see scsi.cpp)
extern int16 SCSIReset(void);
extern int16 SCSIGet(void);
extern int16 SCSISelect(int id);
extern int16 SCSICmd(uint32 cdb, int len);
extern int16 SCSIRead(uint32 tib);
extern int16 SCSIWrite(uint32 tib);
extern int16 SCSIComplete(uint32 stat, uint32 message);
extern uint16 SCSIStat(void);
extern int16 SCSIMgrBusy(void);
extern int16 SCSIUnknown(int selector);

#endif
