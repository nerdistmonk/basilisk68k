/*
 *  gdb_stub.h - GDB remote serial protocol stub (TCP, localhost)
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

#ifndef GDB_STUB_H
#define GDB_STUB_H

// Active only when the gdb-port preference (or --gdb-port) is non-zero
void gdb_stub_start(void);			// Wait for gdb after m68k_reset(), CPU halted
void gdb_stub_check(void);			// Called from m68k_do_specialties() when SPCFLAG_GDB is set
void gdb_stub_poll_interrupt(void);	// Called from the STOP loop when SPCFLAG_GDB is set
void gdb_stub_shutdown(void);		// Called from Exit680x0(), any thread, safe if never started

#endif
