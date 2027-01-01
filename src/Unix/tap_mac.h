/*
 *  tap_mac.h - The Mac's Ethernet address on a tap ("tapmac" pref)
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

#ifndef TAP_MAC_H
#define TAP_MAC_H

#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/random.h>

// Parses "xx:xx:xx:xx:xx:xx". Multicast and all-zero addresses are refused,
// since neither can be a card's own address.
static inline bool parse_tap_mac(const char *s, uint8_t mac[6])
{
	if (s == NULL || strlen(s) != 17)
		return false;
	for (int i = 0; i < 6; i++) {
		const char *p = s + i * 3;
		if (!isxdigit((unsigned char)p[0]) || !isxdigit((unsigned char)p[1]))
			return false;
		if (i < 5 && p[2] != ':')
			return false;
		char hex[3] = { p[0], p[1], 0 };
		mac[i] = (uint8_t)strtoul(hex, NULL, 16);
	}
	if (mac[0] & 1)
		return false;
	for (int i = 0; i < 6; i++) {
		if (mac[i] != 0)
			return true;
	}
	return false;
}

// A random address starting fe:fd, a locally administered prefix that no
// real card uses. Returns false if no random bytes could be read.
static inline bool new_tap_mac(char out[18])
{
	uint8_t r[4];
	if (getrandom(r, sizeof(r), 0) != (ssize_t)sizeof(r))
		return false;
	snprintf(out, 18, "fe:fd:%02x:%02x:%02x:%02x", r[0], r[1], r[2], r[3]);
	return true;
}

#endif
