/*
 *  mac_model.h - CPU type for each selectable Mac model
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

#ifndef MAC_MODEL_H
#define MAC_MODEL_H

// CPU type fixed by a "modelid" pref value (3 = 68030, 4 = 68040), or -1 for
// a model not listed here. Both models always have an FPU: the IIci shipped
// with a 68882 and its ROM does not boot without one, and the full 68040 has
// the FPU built in.
inline int ModelCPUType(int modelid)
{
	switch (modelid) {
		case 5:  return 3;	// Mac IIci
		case 30: return 4;	// Quadra 650
		default: return -1;
	}
}

#endif
