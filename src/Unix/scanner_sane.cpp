/*
 *  scanner_sane.cpp - Scanning on the host with SANE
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

/*
 *  Each scan opens SANE, sets mode, resolution and area, reads the image
 *  and closes it again, so the scanner is free for other programs between
 *  scans. The image covers exactly the area asked for: a resolution the
 *  scanner doesn't have is replaced by the nearest it has (the caller
 *  resizes), and any part of the area off the scanner's glass is white.
 */

#include <math.h>
#include <stdint.h>
#include <string.h>

#include "sysdeps.h"
#include "scanner_host.h"

#ifdef HAVE_SANE

#include <sane/sane.h>
#include <sane/saneopts.h>

namespace {

struct sane_session {
	bool inited = false;
	SANE_Handle h = NULL;
	~sane_session()
	{
		if (h) {
			sane_cancel(h);
			sane_close(h);
		}
		if (inited)
			sane_exit();
	}
};

int find_option(SANE_Handle h, const char *name, const SANE_Option_Descriptor **desc)
{
	for (int i = 1; ; i++) {
		const SANE_Option_Descriptor *d = sane_get_option_descriptor(h, i);
		if (d == NULL)
			return -1;
		if (d->name && strcmp(d->name, name) == 0 && SANE_OPTION_IS_ACTIVE(d->cap) && SANE_OPTION_IS_SETTABLE(d->cap)) {
			*desc = d;
			return i;
		}
	}
}

// Sets a numeric option to the allowed value nearest v (in the option's unit)
bool set_number(SANE_Handle h, const char *name, double v, double *got = NULL)
{
	const SANE_Option_Descriptor *d;
	int i = find_option(h, name, &d);
	if (i < 0 || (d->type != SANE_TYPE_INT && d->type != SANE_TYPE_FIXED) || d->size != sizeof(SANE_Word))
		return false;
	bool fixed = d->type == SANE_TYPE_FIXED;
	auto to_double = [fixed](SANE_Word w) { return fixed ? SANE_UNFIX(w) : (double)w; };
	if (d->constraint_type == SANE_CONSTRAINT_RANGE) {
		double lo = to_double(d->constraint.range->min), hi = to_double(d->constraint.range->max);
		v = v < lo ? lo : v > hi ? hi : v;
	} else if (d->constraint_type == SANE_CONSTRAINT_WORD_LIST) {
		const SANE_Word *list = d->constraint.word_list;
		double best = v, dist = -1;
		for (int k = 1; k <= list[0]; k++) {
			double c = to_double(list[k]);
			if (dist < 0 || fabs(c - v) < dist) {
				dist = fabs(c - v);
				best = c;
			}
		}
		v = best;
	}
	SANE_Word w = fixed ? SANE_FIX(v) : (SANE_Word)lround(v);
	SANE_Int info = 0;
	if (sane_control_option(h, i, SANE_ACTION_SET_VALUE, &w, &info) != SANE_STATUS_GOOD)
		return false;
	if (got)
		*got = to_double(w);
	return true;
}

// The numeric option's range, in its unit
bool number_range(SANE_Handle h, const char *name, double &lo, double &hi, bool &mm)
{
	const SANE_Option_Descriptor *d;
	if (find_option(h, name, &d) < 0 || d->constraint_type != SANE_CONSTRAINT_RANGE)
		return false;
	bool fixed = d->type == SANE_TYPE_FIXED;
	lo = fixed ? SANE_UNFIX(d->constraint.range->min) : d->constraint.range->min;
	hi = fixed ? SANE_UNFIX(d->constraint.range->max) : d->constraint.range->max;
	mm = d->unit == SANE_UNIT_MM;
	return true;
}

bool set_mode(SANE_Handle h, bool color)
{
	const SANE_Option_Descriptor *d;
	int i = find_option(h, SANE_NAME_SCAN_MODE, &d);
	if (i < 0 || d->type != SANE_TYPE_STRING || d->constraint_type != SANE_CONSTRAINT_STRING_LIST)
		return false;
	const char *want[] = { color ? SANE_VALUE_SCAN_MODE_COLOR : SANE_VALUE_SCAN_MODE_GRAY, color ? "Colour" : "Grey" };
	for (const char *w : want)
		for (const SANE_String_Const *s = d->constraint.string_list; *s; s++)
			if (strcmp(*s, w) == 0) {
				std::vector<char> v(d->size > (SANE_Int)strlen(*s) ? d->size : strlen(*s) + 1, 0);
				strcpy(v.data(), *s);
				SANE_Int info = 0;
				return sane_control_option(h, i, SANE_ACTION_SET_VALUE, v.data(), &info) == SANE_STATUS_GOOD;
			}
	return false;
}

} // namespace

bool host_scan(const std::string &device, const host_scan_area &area,
               std::vector<uint8> &image, int &w, int &h, std::string &error)
{
	sane_session s;
	SANE_Int version;
	if (sane_init(&version, NULL) != SANE_STATUS_GOOD) {
		error = "SANE could not start";
		return false;
	}
	s.inited = true;
	std::string name = device;
	if (name.empty()) {
		const SANE_Device **list;
		if (sane_get_devices(&list, SANE_TRUE) != SANE_STATUS_GOOD || list[0] == NULL) {
			error = "no scanner found";
			return false;
		}
		name = list[0]->name;
	}
	SANE_Status st = sane_open(name.c_str(), &s.h);
	if (st != SANE_STATUS_GOOD) {
		s.h = NULL;
		error = "cannot open " + name + ": " + sane_strstatus(st);
		return false;
	}

	bool color = area.color;
	if (!set_mode(s.h, color) && color) {
		error = name + " has no colour mode";
		return false;
	}
	double dpi = area.dpi;
	if (!set_number(s.h, SANE_NAME_SCAN_RESOLUTION, area.dpi, &dpi) || dpi <= 0)
		dpi = area.dpi;

	// The area, clamped to the glass; the image is placed in a white canvas of the full area
	const double MM = 25.4;
	double left = area.left, top = area.top, right = area.left + area.width, bottom = area.top + area.height;
	double lo, hi;
	bool mm;
	if (number_range(s.h, SANE_NAME_SCAN_BR_X, lo, hi, mm)) {
		double unit = mm ? MM : 1;
		double r = right * unit > hi ? hi / unit : right;
		set_number(s.h, SANE_NAME_SCAN_TL_X, left * unit);
		set_number(s.h, SANE_NAME_SCAN_BR_X, r * unit);
		right = r;
	}
	if (number_range(s.h, SANE_NAME_SCAN_BR_Y, lo, hi, mm)) {
		double unit = mm ? MM : 1;
		double b = bottom * unit > hi ? hi / unit : bottom;
		set_number(s.h, SANE_NAME_SCAN_TL_Y, top * unit);
		set_number(s.h, SANE_NAME_SCAN_BR_Y, b * unit);
		bottom = b;
	}

	st = sane_start(s.h);
	SANE_Parameters p;
	if (st == SANE_STATUS_GOOD)
		st = sane_get_parameters(s.h, &p);
	if (st != SANE_STATUS_GOOD) {
		error = "scan failed: " + std::string(sane_strstatus(st));
		return false;
	}
	if ((p.format != SANE_FRAME_GRAY && p.format != SANE_FRAME_RGB) || (p.depth != 1 && p.depth != 8 && p.depth != 16)) {
		error = "the scanner's image format is not supported";
		return false;
	}
	std::vector<uint8> raw;
	uint8 buf[65536];
	for (;;) {
		SANE_Int n = 0;
		st = sane_read(s.h, buf, sizeof buf, &n);
		if (n > 0)
			raw.insert(raw.end(), buf, buf + n);
		if (st == SANE_STATUS_EOF)
			break;
		if (st != SANE_STATUS_GOOD) {
			error = "scan failed: " + std::string(sane_strstatus(st));
			return false;
		}
	}
	int sch = p.format == SANE_FRAME_RGB ? 3 : 1;
	int sw = p.pixels_per_line, bpl = p.bytes_per_line;
	int sh = bpl > 0 ? (int)(raw.size() / bpl) : 0;
	if (sw <= 0 || sh <= 0) {
		error = "the scanner returned no image";
		return false;
	}

	// Into the canvas, 8 bits per sample, in the mode asked for
	int ch = color ? 3 : 1;
	w = (int)lround(area.width * dpi);
	h = (int)lround(area.height * dpi);
	if (w < 1) w = 1;
	if (h < 1) h = 1;
	if ((uint64_t)w * h * ch > (512u << 20)) {
		error = "the scan is too big";
		return false;
	}
	image.assign((size_t)w * h * ch, 255);
	int ox = (int)lround((left - area.left) * dpi), oy = (int)lround((top - area.top) * dpi);
	int cw = (int)lround((right - left) * dpi), chh = (int)lround((bottom - top) * dpi);
	for (int y = 0; y < chh && oy + y < h; y++) {
		int sy = (int)((long)y * sh / (chh > 0 ? chh : 1));
		const uint8 *row = raw.data() + (size_t)sy * bpl;
		uint8 *dst = image.data() + ((size_t)(oy + y) * w + ox) * ch;
		for (int x = 0; x < cw && ox + x < w; x++) {
			int sx = (int)((long)x * sw / (cw > 0 ? cw : 1));
			uint8 v[3];
			for (int c = 0; c < sch; c++) {
				int k = sx * sch + c;
				if (p.depth == 8)
					v[c] = row[k];
				else if (p.depth == 16)
					v[c] = row[k * 2 + 1];	// Native (little-endian) samples: the high byte
				else
					v[c] = (row[k >> 3] & (0x80 >> (k & 7))) ? 0 : 255;	// 1 is black
			}
			if (sch == 1)
				v[1] = v[2] = v[0];
			if (ch == 3) {
				dst[x * 3] = v[0];
				dst[x * 3 + 1] = v[1];
				dst[x * 3 + 2] = v[2];
			} else
				dst[x] = sch == 3 ? (uint8)((v[0] * 30 + v[1] * 59 + v[2] * 11) / 100) : v[0];
		}
	}
	return true;
}

std::vector<host_scanner> host_list_scanners(void)
{
	std::vector<host_scanner> result;
	SANE_Int version;
	if (sane_init(&version, NULL) != SANE_STATUS_GOOD)
		return result;
	const SANE_Device **list;
	if (sane_get_devices(&list, SANE_TRUE) == SANE_STATUS_GOOD)
		for (int i = 0; list[i]; i++) {
			host_scanner s;
			s.name = list[i]->name;
			s.label = std::string(list[i]->vendor) + " " + list[i]->model + " (" + list[i]->name + ")";
			result.push_back(s);
		}
	sane_exit();
	return result;
}

#else

bool host_scan(const std::string &, const host_scan_area &, std::vector<uint8> &, int &, int &, std::string &error)
{
	error = "this build has no SANE support";
	return false;
}

std::vector<host_scanner> host_list_scanners(void)
{
	return std::vector<host_scanner>();
}

#endif
