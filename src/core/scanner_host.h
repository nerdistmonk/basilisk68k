/*
 *  scanner_host.h - Scanning on the host for the emulated scanner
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

#ifndef SCANNER_HOST_H
#define SCANNER_HOST_H

#include <string>
#include <vector>

// An area of the glass, in inches from its top-left corner, at a resolution
struct host_scan_area {
	double left, top, width, height;
	int dpi;
	bool color;		// RGB, else grey
};

// Scans the area with the host scanner (device, empty = the first one).
// The image is 8 bits per sample, RGB or grey, w x h pixels, top row first.
// Returns false with a message in error if the scanner can't be used.
extern bool host_scan(const std::string &device, const host_scan_area &area,
                      std::vector<uint8> &image, int &w, int &h, std::string &error);

// The scanners the host has, as SANE device names, with descriptions
struct host_scanner {
	std::string name, label;
};
extern std::vector<host_scanner> host_list_scanners(void);

#endif
