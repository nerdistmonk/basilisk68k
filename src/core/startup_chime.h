/*
 *  startup_chime.h - the startup chime of the loaded ROM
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

#ifndef STARTUP_CHIME_H
#define STARTUP_CHIME_H

#include <vector>

// Renders the startup chime of the loaded ROM as 16-bit mono samples at the
// returned rate. False for a ROM without a known chime.
extern bool StartupChimeRender(std::vector<int16> &samples, int &rate);

#endif
