/*
 *  serial_termios2.h - Exact serial port speeds through Linux's termios2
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

#ifndef SERIAL_TERMIOS2_H
#define SERIAL_TERMIOS2_H

#include <stddef.h>
#include <stdint.h>

// glibc's struct termios and the kernel's struct termios2 cannot share a
// source file, so the termios2 calls live in their own file and take the
// flag words one by one (the bit values are the same in both).

// Sets the flags and the exact speed in one call, so the line never runs at
// a wrong speed in between. Returns the speed the driver reports, or 0.
uint32_t serial_set_termios2(int fd, bool flush, uint32_t iflag, uint32_t oflag, uint32_t cflag, uint32_t lflag,
                             const uint8_t *cc, size_t ncc, uint32_t speed);

// The port's current output speed, or 0
uint32_t serial_get_speed(int fd);

#endif
