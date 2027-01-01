/*
 *  serial_termios2.cpp - Exact serial port speeds through Linux's termios2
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

#include <string.h>
#include <sys/ioctl.h>
#include <asm/termbits.h>

#include "serial_termios2.h"

uint32_t serial_set_termios2(int fd, bool flush, uint32_t iflag, uint32_t oflag, uint32_t cflag, uint32_t lflag,
                             const uint8_t *cc, size_t ncc, uint32_t speed)
{
	struct termios2 t;
	if (ioctl(fd, TCGETS2, &t) < 0)
		return 0;
	t.c_iflag = iflag;
	t.c_oflag = oflag;
	// BOTHER takes the speed from c_ospeed; no input speed bits means "same as output"
	t.c_cflag = (cflag & ~(CBAUD | CIBAUD)) | BOTHER;
	t.c_lflag = lflag;
	memcpy(t.c_cc, cc, ncc < sizeof t.c_cc ? ncc : sizeof t.c_cc);
	t.c_ispeed = t.c_ospeed = speed;
	if (ioctl(fd, flush ? TCSETSF2 : TCSETS2, &t) < 0)
		return 0;
	if (ioctl(fd, TCGETS2, &t) < 0)
		return 0;
	return t.c_ospeed;
}

uint32_t serial_get_speed(int fd)
{
	struct termios2 t;
	if (ioctl(fd, TCGETS2, &t) < 0)
		return 0;
	return t.c_ospeed;
}
