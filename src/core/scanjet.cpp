/*
 *  scanjet.cpp - Emulated HP ScanJet IIc on the Mac's SCSI bus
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
 *  SEE ALSO
 *    SANE's HP backend (backend/hp-scl.c, hp-scl.h, hp-device.c), for HP's
 *    Scanner Control Language (SCL) as ScanJets speak it
 *
 *  Mac scanning software (HP DeskScan II) drives a ScanJet with SCL: escape
 *  sequences sent with SCSI WRITE (0x0A) set the scan (resolution, area,
 *  data type) and ask questions; SCSI READ (0x08) returns the answers, and
 *  after "start scan" the image. The scan itself is done by a host scanner
 *  through SANE (scanner_host.h), at the resolution and area asked for, and
 *  turned into the ScanJet's data format.
 *
 *  SCL in brief: ESC E resets. ESC * <group> <number> <letter> sets a
 *  parameter; a lower-case letter carries on in the same group with another
 *  number and letter, an upper-case letter ends the sequence. Group 's'
 *  asks: R present value, L minimum, H maximum, E device parameter, U
 *  binary data; the answer is ESC * s <id> <p|k|g|d|t> <number> V (or
 *  <length> W <bytes>), or ...N for "not supported". Positions and
 *  extents count 300ths of an inch.
 *
 *  The image is darkness by default (0 is white): "inverse image" (a I)
 *  makes it brightness. Setting the output type also sets its data width
 *  (1, 8 or 24 bits). DeskScan downloads a tone map (256 bytes, download
 *  type 1) and selects it with u K -1; it is applied to every output
 *  sample. Its colour matrix (download type 2) is ignored: the host
 *  scanner's colour is used as is.
 *
 *  Line art and halftone make the grey sample as above and give a 1 bit
 *  where it is above a threshold: 127 for line art, a pattern cell for
 *  halftone. Halftone pattern (a J) -1 is a downloaded one (download type 0,
 *  8 x 8 bytes, or type 5, 16 x 16, by rows); DeskScan's "Black and White
 *  Drawing" is a halftone scan with a flat downloaded pattern. The other
 *  patterns are all a 4 x 4 Bayer matrix here.
 */

#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <string>

#include "sysdeps.h"
#include "prefs.h"
#include "scanjet.h"
#include "scanner_host.h"

#define DEBUG 0
#include "debug.h"

#define SJ_DPI		300		// Device pixels per inch: positions and extents
#define SJ_GLASS_W	2550	// 8.5 inches
#define SJ_GLASS_H	4200	// 14 inches (legal size)
#define SJ_MAX_IMAGE	(256u << 20)	// Largest scan, in bytes: the Mac sets the size, so it is capped

// SCSI
enum {
	STATUS_GOOD = 0,
	STATUS_CHECK = 2,
	SENSE_NONE = 0,
	SENSE_ILLEGAL_REQUEST = 5,
	SENSE_HARDWARE = 4
};

// SCL output data types (a T)
enum {
	TYPE_THRESHOLD = 0,		// Line art
	TYPE_HALFTONE = 3,		// Dithered
	TYPE_GREY = 4,
	TYPE_COLOR = 5
};

// A settable parameter: its inquiry ID, escape group and letter, default and range
struct scl_param {
	int id;
	char group, letter;
	int def, min, max;
};

static const scl_param params[] = {
	{ 10307, 'a', 'B',   0,    0,    1 },	// Automatic background
	{ 10308, 'a', 'C',   0,    0,    0 },	// Compression: none
	{ 10309, 'a', 'D',   0,    0,   14 },	// Download type
	{ 10310, 'a', 'E', 100,    3,  400 },	// X scale, percent
	{ 10311, 'a', 'F', 100,    3,  400 },	// Y scale
	{ 10312, 'a', 'G',   8,    1,   24 },	// Data width, bits per pixel
	{ 10314, 'a', 'I',   0,    0,    1 },	// Inverse image
	{ 10315, 'a', 'J',   0,   -1,    4 },	// Halftone pattern, -1 downloaded
	{ 10316, 'a', 'K',   0, -127,  127 },	// Contrast
	{ 10317, 'a', 'L',   0, -127,  127 },	// Brightness
	{ 10318, 'a', 'M',   0,    0,    1 },	// Mirror image
	{ 10319, 'a', 'N',   0, -127,  127 },	// Sharpening
	{ 10323, 'a', 'R', 300,   12, 1600 },	// X resolution, dpi
	{ 10324, 'a', 'S', 300,   12, 1600 },	// Y resolution
	{ 10325, 'a', 'T', TYPE_GREY, 0, 5 },	// Output data type
	{ 10328, 'a', 'W',   0,    0, 0x7fffffff },	// Download length
	{ 10477, 'f', 'L',   0,    0,    1 },	// Lamp test
	{ 10481, 'f', 'P', SJ_GLASS_W, 1, SJ_GLASS_W },	// X extent
	{ 10482, 'f', 'Q', SJ_GLASS_H, 1, SJ_GLASS_H },	// Y extent
	{ 10489, 'f', 'X',   0,    0, SJ_GLASS_W - 1 },	// X position
	{ 10490, 'f', 'Y',   0,    0, SJ_GLASS_H - 1 },	// Y position
	{ 10950, 'u', 'E',   0,    0,    3 },	// Speed
	{ 10951, 'u', 'F',   0,    0,    3 },	// Filter (colour channel for grey)
	{ 10956, 'u', 'K',   0,   -1,    6 },	// Tone map
	{ 10965, 'u', 'T',   0,   -1,    6 },	// Colour matrix
};
const int NUM_PARAMS = sizeof(params) / sizeof(params[0]);
enum {
	P_XSCALE = 3, P_YSCALE = 4, P_WIDTH = 5, P_INVERSE = 6, P_PATTERN = 7, P_CONTRAST = 8,
	P_BRIGHTNESS = 9, P_MIRROR = 10, P_XRES = 12, P_YRES = 13, P_TYPE = 14, P_DLEN = 15,
	P_XEXT = 17, P_YEXT = 18, P_XPOS = 19, P_YPOS = 20, P_DTYPE = 2, P_TONEMAP = 23
};

static struct {
	int id;					// SCSI ID, -1 = no scanner
	std::string device;		// SANE device, empty = the first one

	int value[NUM_PARAMS];

	// Escape sequence parser
	int state;				// 0 text, 1 after ESC, 2 after ESC *, 3 in a group
	char group;
	std::string number;
	uint32 binary_left;		// Bytes of downloaded data still to come
	std::vector<uint8> download;	// Downloaded data so far
	uint8 tone_map[256];	// Downloaded tone map (download type 1)
	bool have_tone_map;
	uint8 pattern[256];		// Downloaded halftone pattern (download type 0 or 5), by rows
	int pattern_size;		// Its width and height, 0 = none

	std::string reply;		// Answers waiting for a READ
	std::vector<uint8> image;	// Scanned data waiting for READs
	size_t image_pos;

	int errors;				// SCL error stack depth
	uint8 sense_key;		// For REQUEST SENSE
	uint8 last_cmd;			// Command in progress
	uint32 last_len;
} sj;


/*
 *  Parameters and inquiries
 */

static int find_param(char group, char letter)
{
	for (int i = 0; i < NUM_PARAMS; i++)
		if (params[i].group == group && params[i].letter == letter)
			return i;
	return -1;
}

static int find_param_id(int id)
{
	for (int i = 0; i < NUM_PARAMS; i++)
		if (params[i].id == id)
			return i;
	return -1;
}

static void reset_params(void)
{
	for (int i = 0; i < NUM_PARAMS; i++)
		sj.value[i] = params[i].def;
	sj.errors = 0;
	sj.have_tone_map = false;
	sj.pattern_size = 0;
}

// A download has arrived (its type was set with a D, its length with a W)
static void download_done(void)
{
	D(bug("SCL download type %d, %zu bytes:", sj.value[P_DTYPE], sj.download.size()));
	for (size_t i = 0; i < sj.download.size() && i < 16; i++)
		D(bug(" %02x", sj.download[i]));
	D(bug("\n"));
	if (sj.value[P_DTYPE] == 1 && sj.download.size() == 256) {
		memcpy(sj.tone_map, sj.download.data(), 256);
		sj.have_tone_map = true;
	} else if ((sj.value[P_DTYPE] == 0 && sj.download.size() == 64) || (sj.value[P_DTYPE] == 5 && sj.download.size() == 256)) {
		memcpy(sj.pattern, sj.download.data(), sj.download.size());
		sj.pattern_size = sj.value[P_DTYPE] == 0 ? 8 : 16;
	}
	sj.download.clear();
}

// The scan's size in pixels and bytes, from the settings
static void scan_size(int &px, int &lines, int &bytes_per_line)
{
	int xres = sj.value[P_XRES] * sj.value[P_XSCALE] / 100;
	int yres = sj.value[P_YRES] * sj.value[P_YSCALE] / 100;
	px = (int)((long)sj.value[P_XEXT] * xres / SJ_DPI);
	lines = (int)((long)sj.value[P_YEXT] * yres / SJ_DPI);
	int w = sj.value[P_WIDTH];
	if (w <= 1)
		bytes_per_line = (px + 7) / 8;
	else if (w >= 24)
		bytes_per_line = px * 3;
	else
		bytes_per_line = px;
}

static void reply_number(int id, char kind, int value)
{
	char buf[48];
	snprintf(buf, sizeof buf, "\033*s%d%c%dV", id, kind, value);
	sj.reply += buf;
}

static void reply_null(int id, char kind)
{
	char buf[32];
	snprintf(buf, sizeof buf, "\033*s%d%cN", id, kind);
	sj.reply += buf;
}

static void reply_data(int id, char kind, const char *data, int len)
{
	char buf[48];
	snprintf(buf, sizeof buf, "\033*s%d%c%dW", id, kind, len);
	sj.reply += buf;
	sj.reply.append(data, len);
}

// A device parameter (ESC * s <id> E), or -1 if there is no such parameter
static bool device_param(int id, int &value)
{
	int px, lines, bpl;
	scan_size(px, lines, bpl);
	switch (id) {
		case 1024: value = px; return true;			// Pixels per line
		case 1025: value = bpl; return true;		// Bytes per line
		case 1026: value = lines; return true;		// Number of lines
		case 1028: value = SJ_DPI; return true;		// Device pixel resolution
		case 257: value = sj.errors; return true;	// Error stack depth
		case 259: case 261: value = 0; return true;	// Current and oldest error: none
		case 24: value = 0; return true;			// ADF capability: none
		default: return false;
	}
}

static void inquire(char what, int id)
{
	D(bug("SCL inquire %c %d\n", what, id));
	int i = find_param_id(id);
	int v;
	switch (what) {
		case 'R':	// Present value
			if (i >= 0)
				reply_number(id, 'p', sj.value[i]);
			else if (device_param(id, v))
				reply_number(id, 'p', v);
			else
				reply_null(id, 'p');
			break;
		case 'L':	// Minimum
			if (i >= 0)
				reply_number(id, 'k', params[i].min);
			else
				reply_null(id, 'k');
			break;
		case 'H':	// Maximum
			if (i >= 0)
				reply_number(id, 'g', params[i].max);
			else
				reply_null(id, 'g');
			break;
		case 'E':	// Device parameter
			if (id == 10)	// Model 2: a ScanJet IIc answers with its model number
				reply_data(id, 'd', "1750A", 5);
			else if (device_param(id, v))
				reply_number(id, 'd', v);
			else
				reply_null(id, 'd');
			break;
		case 'U':	// Binary data: none to upload
			reply_null(id, 't');
			break;
		default:
			reply_null(id, (char)(what + 'a' - 'A' - 1));
			break;
	}
}


/*
 *  Scanning: the host scan, turned into the ScanJet's data
 */

static void start_scan(void)
{
	int px, lines, bpl;
	scan_size(px, lines, bpl);
	sj.image.clear();
	sj.image_pos = 0;
	if (px <= 0 || lines <= 0)
		return;

	if ((uint64_t)bpl * lines > SJ_MAX_IMAGE) {
		fprintf(stderr, "WARNING: Scanner: a %d x %d pixel scan is too big\n", px, lines);
		sj.errors++;
		return;
	}

	int type = sj.value[P_TYPE];
	int width = sj.value[P_WIDTH];
	bool color = type == TYPE_COLOR && width >= 24;
	host_scan_area area;
	area.left = sj.value[P_XPOS] / (double)SJ_DPI;
	area.top = sj.value[P_YPOS] / (double)SJ_DPI;
	area.width = sj.value[P_XEXT] / (double)SJ_DPI;
	area.height = sj.value[P_YEXT] / (double)SJ_DPI;
	area.dpi = sj.value[P_XRES] * sj.value[P_XSCALE] / 100;
	int ydpi = sj.value[P_YRES] * sj.value[P_YSCALE] / 100;
	if (ydpi > area.dpi)
		area.dpi = ydpi;
	area.color = color;

	std::vector<uint8> host;
	int hw = 0, hh = 0;
	std::string error;
	if (!host_scan(sj.device, area, host, hw, hh, error) || hw <= 0 || hh <= 0) {
		fprintf(stderr, "WARNING: Scanner: %s\n", error.c_str());
		sj.errors++;
		return;
	}
	int ch = color ? 3 : 1;
	D(bug("ScanJet: %d x %d pixels (type %d, width %d), host %d x %d\n", px, lines, type, width, hw, hh));

	// Brightness and contrast on 0-255 brightness values, then the ScanJet's polarity
	int contrast = sj.value[P_CONTRAST], brightness = sj.value[P_BRIGHTNESS];
	bool inverse = sj.value[P_INVERSE] != 0, mirror = sj.value[P_MIRROR] != 0;
	auto level = [&](int v) {
		v = (v - 128) * (contrast + 128) / 128 + 128 + brightness;
		return v < 0 ? 0 : v > 255 ? 255 : v;
	};
	// An output sample: the ScanJet's polarity, then the tone map if one is selected
	bool tone = sj.have_tone_map && sj.value[P_TONEMAP] == -1;
	auto out = [&](int v) {
		uint8 o = (uint8)(inverse ? v : 255 - v);
		return tone ? sj.tone_map[o] : o;
	};
	static const uint8 bayer[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };

	sj.image.assign((size_t)bpl * lines, 0);
	for (int y = 0; y < lines; y++) {
		int sy = (int)((long)y * hh / lines);
		const uint8 *src = host.data() + (size_t)sy * hw * ch;
		uint8 *dst = sj.image.data() + (size_t)y * bpl;
		for (int x = 0; x < px; x++) {
			int sx = (int)((long)(mirror ? px - 1 - x : x) * hw / px);
			const uint8 *p = src + (size_t)sx * ch;
			if (color) {
				for (int c = 0; c < 3; c++) {
					dst[x * 3 + c] = out(level(p[c]));
				}
				continue;
			}
			int v = level(p[0]);
			if (width <= 1) {
				int t = 127;
				if (type == TYPE_HALFTONE) {
					int n = sj.pattern_size;
					if (sj.value[P_PATTERN] == -1 && n)
						t = sj.pattern[(y % n) * n + x % n];
					else
						t = bayer[y & 3][x & 3] * 16 + 8;
				}
				if (out(v) > t)
					dst[x >> 3] |= (uint8)(0x80 >> (x & 7));
			} else if (width >= 24) {	// Colour data width with a grey type: grey in all three
				uint8 g = out(v);
				dst[x * 3] = dst[x * 3 + 1] = dst[x * 3 + 2] = g;
			} else
				dst[x] = out(v);
		}
	}
}


/*
 *  SCL commands from SCSI WRITEs
 */

static void scl_command(char group, char letter, int value)
{
	D(bug("SCL %c %d %c\n", group, value, letter));
	if (group == 's') {
		inquire(letter, value);
		return;
	}
	if (group == 'f' && letter == 'S') {	// Start scan
		start_scan();
		return;
	}
	if (group == 'o' && letter == 'E') {	// Clear errors
		sj.errors = 0;
		return;
	}
	if (group == 'u' && (letter == 'R' || letter == 'H' || letter == 'U' || letter == 'X'))
		return;		// Calibrate, XPA off, unload, change document: nothing to do
	int i = find_param(group, letter);
	if (i < 0) {
		D(bug("SCL: unknown %c %c\n", group, letter));
		sj.errors++;
		return;
	}
	if (value < params[i].min)
		value = params[i].min;
	else if (value > params[i].max)
		value = params[i].max;
	sj.value[i] = value;
	if (i == P_TYPE)		// The type's data width
		sj.value[P_WIDTH] = value == TYPE_COLOR ? 24 : value == TYPE_GREY ? 8 : 1;
	if (i == P_DLEN) {		// Downloaded data follows
		sj.download.clear();
		sj.binary_left = (uint32)value;
		if (value == 0)
			download_done();
	}
}

static void scl_write(const uint8 *p, size_t n)
{
	for (size_t k = 0; k < n; k++) {
		uint8 c = p[k];
		if (sj.binary_left > 0) {
			if (sj.download.size() < 65536)
				sj.download.push_back(c);
			if (--sj.binary_left == 0)
				download_done();
			continue;
		}
		switch (sj.state) {
			case 0:
				if (c == 0x1b)
					sj.state = 1;
				break;
			case 1:
				if (c == 'E') {		// Reset
					reset_params();
					sj.reply.clear();
					sj.image.clear();
					sj.state = 0;
				} else
					sj.state = c == '*' ? 2 : 0;
				break;
			case 2:
				sj.group = (char)c;
				sj.number.clear();
				sj.state = 3;
				break;
			case 3:
				if ((c >= '0' && c <= '9') || ((c == '-' || c == '+') && sj.number.empty())) {
					bool sign = !sj.number.empty() && (sj.number[0] == '-' || sj.number[0] == '+');
					if (sj.number.size() < (sign ? 10u : 9u) || !(c >= '0' && c <= '9'))	// At most 9 digits: an int
						sj.number += (char)c;
				}
				else if (c >= 'a' && c <= 'z') {
					scl_command(sj.group, (char)(c - 'a' + 'A'), atoi(sj.number.c_str()));
					sj.number.clear();
				} else if (c >= 'A' && c <= 'Z') {
					scl_command(sj.group, (char)c, atoi(sj.number.c_str()));
					sj.state = 0;
				} else
					sj.state = 0;
				break;
		}
	}
}


/*
 *  SCSI
 */

static void put_string(std::vector<uint8> &v, size_t at, const char *s, size_t n)
{
	size_t len = strlen(s);
	for (size_t i = 0; i < n; i++)
		v[at + i] = i < len ? (uint8)s[i] : ' ';
}

int scanjet_id(void)
{
	return sj.id;
}

void scanjet_command(const uint8 *cdb, int len, std::vector<uint8> &data_in)
{
	sj.last_cmd = cdb[0];
	sj.last_len = len == 6 ? (uint32)cdb[2] << 16 | cdb[3] << 8 | cdb[4] : 0;
	D(bug("ScanJet SCSI %02x len %u\n", cdb[0], sj.last_len));
	switch (cdb[0]) {
		case 0x00:	// TEST UNIT READY
			sj.sense_key = SENSE_NONE;
			break;
		case 0x03: {	// REQUEST SENSE
			std::vector<uint8> s(18, 0);
			s[0] = 0x70;
			s[2] = sj.sense_key;
			s[7] = 10;
			data_in.assign(s.begin(), s.begin() + (cdb[4] && cdb[4] < 18 ? cdb[4] : 18));
			sj.sense_key = SENSE_NONE;
			break;
		}
		case 0x12: {	// INQUIRY
			std::vector<uint8> q(36, 0);
			q[0] = 0x03;	// Processor device, as ScanJets are
			q[2] = 0x02;
			q[3] = 0x02;
			q[4] = 31;
			put_string(q, 8, "HP", 8);
			put_string(q, 16, "C1750A", 16);
			put_string(q, 32, "3503", 4);
			data_in.assign(q.begin(), q.begin() + (cdb[4] && cdb[4] < 36 ? cdb[4] : 36));
			break;
		}
		case 0x08: {	// READ: answers first, then image data
			uint32 n = sj.last_len;
			if (!sj.reply.empty()) {
				if (n > sj.reply.size())
					n = (uint32)sj.reply.size();
				data_in.assign(sj.reply.begin(), sj.reply.begin() + n);
				sj.reply.erase(0, n);
			} else if (sj.image_pos < sj.image.size()) {
				size_t left = sj.image.size() - sj.image_pos;
				if (n > left)
					n = (uint32)left;
				data_in.assign(sj.image.begin() + sj.image_pos, sj.image.begin() + sj.image_pos + n);
				sj.image_pos += n;
			}
			break;
		}
		case 0x0a:		// WRITE: SCL, handled when the Mac has sent it
		case 0x1d:		// SEND DIAGNOSTIC: passes
		case 0x1c:		// RECEIVE DIAGNOSTIC
			break;
		default:
			D(bug("ScanJet: unsupported command %02x\n", cdb[0]));
			break;
	}
}

uint8 scanjet_complete(const std::vector<uint8> &data_out)
{
	switch (sj.last_cmd) {
		case 0x00: case 0x03: case 0x12: case 0x08: case 0x1d:
			return STATUS_GOOD;
		case 0x1c:
			return STATUS_GOOD;
		case 0x0a:
			scl_write(data_out.data(), data_out.size());
			return STATUS_GOOD;
		default:
			sj.sense_key = SENSE_ILLEGAL_REQUEST;
			return STATUS_CHECK;
	}
}


/*
 *  Start and stop
 */

void ScanJetInit(void)
{
	sj.id = -1;
	sj.state = 0;
	sj.binary_left = 0;
	reset_params();
	const char *dev = PrefsFindString("scanner");
	if (dev == NULL || dev[0] == 0)
		return;
	sj.device = strcmp(dev, "auto") == 0 ? "" : dev;
	int id = PrefsFindInt32("scannerid");
	if (id < 0 || id > 6) {
		fprintf(stderr, "WARNING: Scanner: SCSI ID %d is not 0-6, the scanner is off\n", id);
		return;
	}
	sj.id = id;
}

void ScanJetExit(void)
{
	sj.id = -1;
	sj.reply.clear();
	sj.image.clear();
	sj.image.shrink_to_fit();
}
