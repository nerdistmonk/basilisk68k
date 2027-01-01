/*
 *  Copyright (C) 2002-2010  The DOSBox Team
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
 *  Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA 02111-1307, USA.
 */

/* Geoffrey Brown 2010
 * Includes ideas from dosbox src/dos/cdrom_image.cpp
 *
 * Disc layout and player rewritten for Basilisk68k (2026): every disc frame maps to
 * a sector of the bin file or to silence (PREGAP, POSTGAP); addresses follow real
 * discs (LBA 0 is MSF 00:02:00); a reader thread per image reads audio ahead, so the
 * audio callback only copies frames already read.
 *
 * The player also plays a real drive's audio (open_cdaudio): the drive's TOC and
 * raw frames come from callbacks, so its audio is read digitally, like an image's.
 *
 * Limitations:	1) FILEs all BINARY, or all MOTOROLA (big-endian audio); one bin for the
 *                 disc, or one per track as Redump rips have
 *              2) data tracks MODE1/2352, MODE1/2048 or MODE2/2352
 *              3) audio plays only with the Mac's sound on (it is mixed into it)
 *
 * Creating cue/bin files:
 * 	cdrdao read-cd --read-raw --paranoia 3 foo.toc
 *  toc2cue foo.toc
 */

#include "sysdeps.h"
#include <stdio.h>
#include <stdlib.h>
#include <libgen.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>

#include <algorithm>
#include <condition_variable>
#include <list>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "my_sdl.h"

#include "bincue.h"
#define DEBUG 0
#include "debug.h"

#define MAXTRACK 99			// Red Book maximum; toc[804] in cdrom.cpp holds 99 tracks plus the lead-out
#define MAX_CUE_SIZE (1 << 20)	// a larger file is not taken for a cue sheet
#define CD_FRAMES 75
#define RAW_FRAME 2352			// bytes in an audio frame (588 stereo 16-bit samples)
#define MSF_OFFSET 150			// LBA 0 is MSF 00:02:00
#define RING_FRAMES 150			// audio read ahead: 2 s
#define READ_FRAMES 8			// frames per read
#define SCAN_PLAY 6				// AudioScan plays 6 frames, then jumps (these values are from the
#define SCAN_FORWARD 190		// "ATA Packet Interface for CD-ROMs" SCAN command's "Request to
#define SCAN_REVERSE 150		// the implementer")

// Bits of Track Control Field -- These are standard for scsi cd players

#define PREMPHASIS 0x1
#define COPY	   0x2
#define DATA	   0x4
#define AUDIO	   0
#define FOURTRACK  0x8

// Audio status -- These are standard for scsi cd players

#define CDROM_AUDIO_INVALID    0x00
#define CDROM_AUDIO_PLAY       0x11
#define CDROM_AUDIO_PAUSED     0x12
#define CDROM_AUDIO_COMPLETED  0x13
#define CDROM_AUDIO_ERROR      0x14
#define CDROM_AUDIO_NO_STATUS  0x15

typedef struct {
	int number;
	int file;				// Index in CueSheet::files
	unsigned char tcf;		// Track control field
	int raw_size;			// Bytes per sector in the file
	int cooked_size;		// Data bytes per sector
	int header_size;		// Bytes before the data in each sector
	int index0, index1;		// INDEX 00 (-1: none) and INDEX 01, in sectors of the file
	unsigned pregap;		// Silence before the track that is not in the file, in frames
	unsigned postgap;		// Silence after the track that is not in the file, in frames
	// Layout, from the above
	loff_t file_byte;		// Offset of the track's first sector in its file
	unsigned file_frames;	// Sectors of the track in the file
	unsigned begin;			// First disc frame (LBA) of the track: its pregap or INDEX 00
	unsigned data_begin;	// Disc frame of the track's first sector from the file
	unsigned start;			// INDEX 01, the track's address in the TOC
	unsigned end;			// First disc frame after the track
} Track;

struct BinFile {
	std::string name;
	int fh = -1;
	loff_t size = 0;
};

typedef struct {
	std::vector<BinFile> files;	// Binary files, in cue sheet order
	bool big_endian_audio;	// Raw audio samples are big-endian (MOTOROLA)
	int tcnt;				// Number of tracks
	Track tracks[MAXTRACK];
	unsigned leadout;		// Disc frame of the lead-out
	// A real drive instead of a bin file (open_cdaudio)
	cdaudio_toc_func toc_func;
	cdaudio_read_func read_func;
	void *ctx;
} CueSheet;

typedef struct CDPlayer {
	CueSheet *cs;				// cue sheet to play from
	unsigned char audiostatus;	// See defines above for status
	bool audio_enabled;			// audio initialized for this player?
	bool volume_set;			// has the Mac set the volume?
	uint8 volume_left;			// CD player volume as the Mac sets it, 0-255
	uint8 volume_right;
	unsigned cur;				// disc frame being heard (or last heard)
	unsigned next;				// next disc frame for the reader
	unsigned end;				// play stops before this frame
	bool scanning;				// is there currently scanning in progress
	bool reverse;				// for scanning: backwards
	unsigned scan_begin;		// for scanning: first frame of the audio tracks being scanned
	int scan_count;				// for scanning: frames read since the last jump
	bool scan_done;				// for scanning: a reverse scan reached scan_begin
	std::vector<uint8> ring;	// frames read ahead
	std::vector<unsigned> ring_lba;	// their disc frames
	int ring_head, ring_count;	// first frame held, frames held
	int ring_off;				// bytes of the first frame already played
	unsigned generation;		// changed when a command moves the play position
	bool quit;					// for the reader thread
	std::condition_variable wake;	// for the reader thread
	std::thread reader;
	std::vector<uint8> mixbuf;	// for MixAudio_bincue
	std::vector<uint8> converted;
	SDL_AudioStream *stream;
} CDPlayer;

// Current audio output settings

struct OutputSettings {
	int freq;
	int format; // SDL format
	int channels;
	int default_cd_player_volume;	// 0-128
};

static bool have_current_output_settings = false;
static OutputSettings current_output_settings;

// CD Player state; multiple players supported through list. player_lock guards
// all of it, the players' fields and the settings above.

static std::mutex player_lock;
static std::list<CDPlayer*> players;
static CDPlayer* currently_playing = NULL;

static CDPlayer* CSToPlayer(CueSheet* cs)
{
	for (std::list<CDPlayer*>::iterator it = players.begin(); it != players.end(); ++it)
		if (cs == (*it)->cs) // look for cuesheet matching existing player
			return *it;
	return NULL; // if no player with the cuesheet found, return null player
}

// MSF address to disc frame (LBA); addresses in the 2 s before LBA 0 give 0
static unsigned MSFToLBA(uint8 m, uint8 s, uint8 f)
{
	int frames = (m * 60 + s) * CD_FRAMES + f - MSF_OFFSET;
	return frames < 0 ? 0 : frames;
}

static void FramesToMSF(unsigned frames, uint8 *msf)
{
	msf[0] = frames / (60 * CD_FRAMES);
	msf[1] = (frames / CD_FRAMES) % 60;
	msf[2] = frames % CD_FRAMES;
}

// Track holding a disc frame (its pregap included), -1 for the lead-out and beyond
static int LBAToTrack(const CueSheet *cs, unsigned lba)
{
	for (int i = 0; i < cs->tcnt; i++)
		if (lba >= cs->tracks[i].begin && lba < cs->tracks[i].end)
			return i;
	return -1;
}


/*
 *  Cue sheet parsing
 */

// Next word of a line, or a "quoted string"; NULL at the end
static char *next_token(char **p)
{
	char *s = *p;
	while (*s == ' ' || *s == '\t')
		s++;
	if (!*s) {
		*p = s;
		return NULL;
	}
	char *tok;
	if (*s == '"') {
		tok = ++s;
		while (*s && *s != '"')
			s++;
	} else {
		tok = s;
		while (*s && *s != ' ' && *s != '\t')
			s++;
	}
	if (*s)
		*s++ = 0;
	*p = s;
	return tok;
}

// mm:ss:ff in frames
static bool parse_msf(const char *s, int *frames)
{
	int m, sec, f;
	char extra;
	if (!s || sscanf(s, "%4d:%4d:%4d%c", &m, &sec, &f, &extra) != 3 || m < 0 || m > 99 || sec < 0 || sec > 59 || f < 0 || f >= CD_FRAMES)
		return false;
	*frames = (m * 60 + sec) * CD_FRAMES + f;
	return true;
}

// Keywords that say nothing about the layout. Rippers put them anywhere, FILE lines included.
static bool ignored_keyword(const char *k)
{
	static const char *const ignored[] = { "REM", "TITLE", "PERFORMER", "SONGWRITER", "CATALOG", "CDTEXTFILE", "ISRC" };
	for (size_t i = 0; i < sizeof(ignored) / sizeof(ignored[0]); i++)
		if (!strcmp(k, ignored[i]))
			return true;
	return false;
}

static bool ParseCueSheet(char *text, CueSheet *cs, const char *cuefile)
{
	bool seen_file = false;
	Track *curr = NULL;

	if (text == NULL)
		return false;
	if ((uint8)text[0] == 0xef && (uint8)text[1] == 0xbb && (uint8)text[2] == 0xbf)
		text += 3;	// UTF-8 byte order mark

	char *next;
	for (char *line = text; line; line = next) {
		next = strchr(line, '\n');
		if (next)
			*next++ = 0;
		char *p = line;
		char *e = line + strlen(line);
		while (e > line && (e[-1] == '\r' || e[-1] == ' ' || e[-1] == '\t'))
			*--e = 0;

		char *keyword = next_token(&p);
		if (!keyword || ignored_keyword(keyword))
			continue;

		// Anything else before FILE: not a cue sheet
		if (!seen_file && strcmp("FILE", keyword)) {
			D(bug("Not a cue sheet: %s before FILE\n", keyword));
			return false;
		}

		if (!strcmp("FILE", keyword)) {
			char *filename = next_token(&p);
			char *filetype = next_token(&p);
			if (!filename || !*filename || !filetype) {
				D(bug("Truncated FILE line\n"));
				return false;
			}
			if (strcmp("BINARY", filetype) && strcmp("MOTOROLA", filetype)) {
				D(bug("Not binary file %s\n", filetype));
				return false;
			}
			bool big_endian = !strcmp("MOTOROLA", filetype);
			if (seen_file && big_endian != cs->big_endian_audio) {
				D(bug("BINARY and MOTOROLA files mixed\n"));
				return false;
			}
			cs->big_endian_audio = big_endian;
			BinFile f;
			if (filename[0] == '/')
				f.name = filename;
			else {
				char *tmp = strdup(cuefile);
				f.name = std::string(dirname(tmp)) + "/" + filename;
				free(tmp);
			}
			cs->files.push_back(f);
			seen_file = true;

		} else if (!strcmp("TRACK", keyword)) {
			int number;
			char *field = next_token(&p);
			if (!field || 1 != sscanf(field, "%d", &number) || number < 1 || number > MAXTRACK) {
				D(bug("Expected track number\n"));
				return false;
			}
			if (cs->tcnt >= MAXTRACK || (cs->tcnt > 0 && number != cs->tracks[cs->tcnt - 1].number + 1)) {
				D(bug("Bad track number %d\n", number));
				return false;
			}
			curr = &cs->tracks[cs->tcnt++];
			curr->number = number;
			curr->file = int(cs->files.size()) - 1;
			curr->index0 = curr->index1 = -1;

			// track type and sector sizes
			field = next_token(&p);
			if (!field) {
				D(bug("Expected track type\n"));
				return false;
			}
			if (!strcmp("AUDIO", field)) {
				curr->tcf = AUDIO;
				curr->raw_size = curr->cooked_size = RAW_FRAME;
				curr->header_size = 0;
			} else if (!strcmp("MODE1/2352", field)) { // red-book CD-ROM standard
				curr->tcf = DATA;
				curr->raw_size = 2352;
				curr->cooked_size = 2048;
				curr->header_size = 16; // remaining 288 bytes for error detection
			} else if (!strcmp("MODE2/2352", field)) { // yellow-book CD-ROM standard
				curr->tcf = DATA;
				curr->raw_size = 2352;
				curr->cooked_size = 2336; // no error bytes at end
				curr->header_size = 16;
			} else if (!strcmp("MODE1/2048", field)) { // pure data CD-ROM
				curr->tcf = DATA;
				curr->raw_size = 2048;
				curr->cooked_size = 2048;
				curr->header_size = 0; // no header or error bytes
			} else {
				D(bug("Unexpected track type %s\n", field));
				return false;
			}

		} else if (!strcmp("INDEX", keyword)) {
			int index, frames;
			char *field = next_token(&p);
			if (!curr || !field || 1 != sscanf(field, "%d", &index) || !parse_msf(next_token(&p), &frames)) {
				D(bug("Bad INDEX line\n"));
				return false;
			}
			if (curr->file != int(cs->files.size()) - 1) {
				// The track's INDEX lines go on in the next FILE. An INDEX 00 left in
				// the file before (gaps appended to the previous track) is dropped: the
				// gap stays with that file's last track, and this one starts at INDEX 01.
				curr->file = int(cs->files.size()) - 1;
				curr->index0 = -1;
			}
			if (index == 0)
				curr->index0 = frames;
			else if (index == 1)
				curr->index1 = frames;

		} else if (!strcmp("PREGAP", keyword) || !strcmp("POSTGAP", keyword)) {
			int frames;
			if (!curr || !parse_msf(next_token(&p), &frames)) {
				D(bug("Bad %s line\n", keyword));
				return false;
			}
			if (keyword[1] == 'R')
				curr->pregap = frames;
			else
				curr->postgap = frames;

		} else if (!strcmp("FLAGS", keyword)) {
			if (!curr) {
				D(bug("FLAGS before TRACK\n"));
				return false;
			}
			for (char *flag; (flag = next_token(&p)) != NULL; ) {
				if (!strcmp("DCP", flag))
					curr->tcf |= COPY;
				else if (!strcmp("PRE", flag))
					curr->tcf |= PREMPHASIS;
				else if (!strcmp("4CH", flag))
					curr->tcf |= FOURTRACK;
			}

		} else {
			D(bug("Ignoring keyword %s\n", keyword));
		}
	}

	if (!seen_file || cs->tcnt == 0) {
		D(bug("No FILE or no TRACK\n"));
		return false;
	}
	for (int i = 0; i < cs->tcnt; i++) {
		const Track &t = cs->tracks[i];
		if (t.index1 < 0 || (t.index0 >= 0 && t.index0 > t.index1)) {
			D(bug("Track %d: no INDEX 01, or INDEX 00 after it\n", t.number));
			return false;
		}
	}
	return true;
}

// The sectors of the last track in a file run to the end of the file
static bool run_to_end_of_file(const CueSheet *cs, Track &t)
{
	loff_t size = cs->files[t.file].size;
	if (size < t.file_byte) {
		D(bug("Binary file too short for track %d\n", t.number));
		return false;
	}
	t.file_frames = (size - t.file_byte) / t.raw_size;
	return true;
}

// Places the tracks on the disc. A track's sectors in its file run from its
// first index to the next track's in the same file, or to the end of the file.
static bool LayOutTracks(CueSheet *cs)
{
	for (int i = 0; i < cs->tcnt; i++) {
		Track &t = cs->tracks[i];
		int first = t.index0 >= 0 ? t.index0 : t.index1;
		t.file_byte = (loff_t)first * t.raw_size;
		if (i == 0)
			continue;
		Track &p = cs->tracks[i - 1];
		if (p.file != t.file) {
			if (!run_to_end_of_file(cs, p))
				return false;
			continue;
		}
		int pfirst = p.index0 >= 0 ? p.index0 : p.index1;
		if (first <= p.index1) {
			D(bug("Track %d starts before track %d's INDEX 01\n", t.number, p.number));
			return false;
		}
		p.file_frames = first - pfirst;
		t.file_byte = p.file_byte + (loff_t)p.file_frames * p.raw_size;
	}
	if (!run_to_end_of_file(cs, cs->tracks[cs->tcnt - 1]))
		return false;

	unsigned lba = 0;
	for (int i = 0; i < cs->tcnt; i++) {
		Track &t = cs->tracks[i];
		int first = t.index0 >= 0 ? t.index0 : t.index1;
		if ((unsigned)(t.index1 - first) >= t.file_frames) {
			D(bug("Track %d has no sectors after INDEX 01\n", t.number));
			return false;
		}
		t.begin = lba;
		lba += t.pregap;
		t.data_begin = lba;
		t.start = lba + (t.index1 - first);
		lba += t.file_frames + t.postgap;
		t.end = lba;
	}
	cs->leadout = lba;
	return true;
}

static void close_files(CueSheet *cs)
{
	for (BinFile &f : cs->files)
		if (f.fh >= 0)
			close(f.fh);
	cs->files.clear();
}

static bool LoadCueSheet(const char *cuefile, CueSheet *cs)
{
	// Only small regular files are looked at, so disk images and devices are not read
	struct stat st;
	if (stat(cuefile, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size < 0 || st.st_size > MAX_CUE_SIZE)
		return false;
	FILE *fh = fopen(cuefile, "rb");
	if (!fh)
		return false;
	std::vector<char> text(st.st_size + 1);
	size_t n = fread(text.data(), 1, st.st_size, fh);
	fclose(fh);
	text[n] = 0;
	if (memchr(text.data(), 0, n))
		return false;	// binary

	if (!ParseCueSheet(text.data(), cs, cuefile))
		return false;
	for (BinFile &f : cs->files) {
		f.fh = open(f.name.c_str(), O_RDONLY | O_CLOEXEC);
		if (f.fh < 0 || fstat(f.fh, &st)) {
			D(bug("Can't read bin file %s\n", f.name.c_str()));
			close_files(cs);
			return false;
		}
		f.size = st.st_size;
	}
	if (!LayOutTracks(cs)) {
		close_files(cs);
		return false;
	}
	return true;
}


/*
 *  Reading
 */

// Audio frames from the disc; silence for gaps, data tracks and frames past the end
static void read_audio(CueSheet *cs, unsigned lba, int n, uint8 *buf)
{
	for (int i = 0; i < n; i++, lba++, buf += RAW_FRAME) {
		int k = LBAToTrack(cs, lba);
		const Track *t = k >= 0 ? &cs->tracks[k] : NULL;
		ssize_t got = 0;
		if (t && !(t->tcf & DATA) && lba >= t->data_begin && lba < t->data_begin + t->file_frames)
			got = pread(cs->files[t->file].fh, buf, RAW_FRAME, t->file_byte + (loff_t)(lba - t->data_begin) * RAW_FRAME);
		if (got < 0)
			got = 0;
		if (got < RAW_FRAME)
			memset(buf + got, 0, RAW_FRAME - got);
	}
}

/*
 * File read (cooked)
 * Data are stored in raw sectors of which only cooked_size bytes are valid --
 * the remaining include header bytes at the beginning of each raw sector and
 * error correction bytes at the end. The sizes depend on the track's mode.
 * Offsets count in blocks of the first track's cooked size.
 *
 * A read request can land in the middle of a sector, so each sector is read
 * whole and the bytes wanted copied out of it.
 */

size_t read_bincue(void *fh, void *b, loff_t offset, size_t len)
{
	CueSheet *cs = (CueSheet *) fh;
	if (cs == NULL)
		return 0;

	size_t bytes_read = 0;						// bytes read so far
	unsigned char *buf = (unsigned char *) b;	// target buffer
	unsigned char secbuf[RAW_FRAME];			// one raw sector
	const int block = cs->tracks[0].cooked_size;

	while (len) {
		unsigned lba = offset / block;
		size_t secoff = offset % block;
		int k = LBAToTrack(cs, lba);
		if (k < 0)
			break;
		const Track &t = cs->tracks[k];
		if (lba < t.data_begin || lba >= t.data_begin + t.file_frames)
			break;	// in a gap: no sector in the file

		size_t available = std::min(block - secoff, len);
		if (t.header_size + secoff + available > (size_t)t.raw_size)
			break;
		if (pread(cs->files[t.file].fh, secbuf, t.raw_size, t.file_byte + (loff_t)(lba - t.data_begin) * t.raw_size) != t.raw_size)
			break;
		memcpy(&buf[bytes_read], &secbuf[t.header_size + secoff], available);

		bytes_read += available;
		offset += available;
		len -= available;
	}
	return bytes_read;
}

loff_t size_bincue(void *fh)
{
	if (fh) {
		CueSheet *cs = (CueSheet *) fh;
		return (loff_t)cs->leadout * cs->tracks[0].cooked_size;
	}
	return 0;
}

bool readtoc_bincue(void *fh, unsigned char *toc)
{
	CueSheet *cs = (CueSheet *) fh;
	if (cs) {
		unsigned char *p = toc + 2;
		*p++ = cs->tracks[0].number;
		*p++ = cs->tracks[cs->tcnt - 1].number;
		for (int i = 0; i < cs->tcnt; i++) {
			*p++ = 0;
			*p++ = 0x10 | cs->tracks[i].tcf;
			*p++ = cs->tracks[i].number;
			*p++ = 0;
			*p++ = 0;
			FramesToMSF(cs->tracks[i].start + MSF_OFFSET, p);
			p += 3;
		}
		*p++ = 0;
		*p++ = 0x10 | cs->tracks[cs->tcnt - 1].tcf;
		*p++ = 0xAA;
		*p++ = 0;
		*p++ = 0;
		FramesToMSF(cs->leadout + MSF_OFFSET, p);
		p += 3;

		int toc_size = p - toc;
		*toc++ = toc_size >> 8;
		*toc++ = toc_size & 0xff;
		return true;
	}
	return false;
}


// A drive's tracks from its TOC (SysCDReadTOC format). Read unlocked, since the
// drive may have to spin up; put in place under the lock.
static bool LoadDriveTOC(CueSheet *cs)
{
	uint8 toc[804];
	if (!cs->toc_func(cs->ctx, toc))
		return false;
	Track tracks[MAXTRACK];
	int n = 0;
	unsigned leadout = 0;
	int len = std::min(toc[0] << 8 | toc[1], (int)sizeof(toc));
	for (int i = 4; i + 8 <= len; i += 8) {
		unsigned lba = MSFToLBA(toc[i + 5], toc[i + 6], toc[i + 7]);
		if (toc[i + 2] == 0xaa) {
			leadout = lba;
			break;
		}
		if (n == MAXTRACK || (n > 0 && lba <= tracks[n - 1].start))
			return false;
		Track &t = tracks[n++];
		t = Track();
		t.number = toc[i + 2];
		t.tcf = toc[i + 1] & 0x0f;
		t.raw_size = t.cooked_size = RAW_FRAME;
		t.index0 = -1;
		t.begin = t.data_begin = t.start = lba;
	}
	if (n == 0 || leadout <= tracks[n - 1].start)
		return false;
	for (int i = 0; i < n; i++) {
		tracks[i].end = i + 1 < n ? tracks[i + 1].start : leadout;
		tracks[i].file_frames = tracks[i].end - tracks[i].begin;
	}
	std::lock_guard<std::mutex> lock(player_lock);
	memcpy(cs->tracks, tracks, sizeof(Track) * n);
	cs->tcnt = n;
	cs->leadout = leadout;
	return true;
}


/*
 *  Player
 */

// Reader thread: keeps the ring filled while the player plays
static void reader_main(CDPlayer *player)
{
	std::vector<uint8> tmp(READ_FRAMES * RAW_FRAME);
	std::unique_lock<std::mutex> lock(player_lock);
	while (!player->quit) {
		int room = RING_FRAMES - player->ring_count;
		if (player->audiostatus != CDROM_AUDIO_PLAY || room == 0 || player->next >= player->end || player->scan_done) {
			player->wake.wait(lock);
			continue;
		}
		CueSheet *cs = player->cs;
		unsigned lba = player->next, generation = player->generation;
		int n = std::min({READ_FRAMES, room, (int)(player->end - lba)});
		if (player->scanning)
			n = std::min(n, SCAN_PLAY - player->scan_count);
		// One track at a time, decided here: a drive's TOC can change while unlocked
		int k = LBAToTrack(cs, lba);
		bool audio = k >= 0 && !(cs->tracks[k].tcf & DATA);
		if (k >= 0)
			n = std::min(n, (int)(cs->tracks[k].end - lba));

		lock.unlock();
		if (!cs->read_func)
			read_audio(cs, lba, n, tmp.data());
		else if (!audio || !cs->read_func(cs->ctx, lba, n, tmp.data()))
			memset(tmp.data(), 0, n * RAW_FRAME);
		lock.lock();
		if (generation != player->generation)
			continue;	// a command moved the position meanwhile

		for (int i = 0; i < n; i++) {
			int slot = (player->ring_head + player->ring_count) % RING_FRAMES;
			memcpy(&player->ring[slot * RAW_FRAME], &tmp[i * RAW_FRAME], RAW_FRAME);
			player->ring_lba[slot] = lba + i;
			player->ring_count++;
		}
		player->next = lba + n;

		// In a scan we alternate playing frames and jumping frames
		if (player->scanning && (player->scan_count += n) >= SCAN_PLAY) {
			player->scan_count = 0;
			if (!player->reverse)
				player->next += SCAN_FORWARD;	// past the end ends the scan
			else if (player->next >= player->scan_begin + SCAN_REVERSE)
				player->next -= SCAN_REVERSE;
			else
				player->scan_done = true;
		}
	}
}

// Moves the play position: drops the frames read ahead
static void seek_player(CDPlayer *player, unsigned start, unsigned end)
{
	player->generation++;
	player->ring_head = player->ring_count = player->ring_off = 0;
	player->cur = player->next = start;
	player->end = end;
	player->scan_count = 0;
	player->scan_done = false;
}

// Takes len bytes from the ring; silence where nothing has been read yet or play has ended
static void take_audio(CDPlayer *player, uint8 *out, int len)
{
	int done = 0;
	while (done < len) {
		if (player->ring_count == 0) {
			if (player->next >= player->end || player->scan_done)
				player->audiostatus = CDROM_AUDIO_COMPLETED;
			break;
		}
		int slot = player->ring_head;
		player->cur = player->ring_lba[slot];
		int n = std::min(len - done, RAW_FRAME - player->ring_off);
		memcpy(out + done, &player->ring[slot * RAW_FRAME + player->ring_off], n);
		done += n;
		player->ring_off += n;
		if (player->ring_off == RAW_FRAME) {
			player->ring_off = 0;
			player->ring_head = (slot + 1) % RING_FRAMES;
			player->ring_count--;
		}
	}
	memset(out + done, 0, len - done);
	player->wake.notify_one();
}

// The Mac's left and right volume, on 16-bit stereo samples
static void apply_volume(CDPlayer *player, uint8 *buf, int len)
{
	int vol[2] = { player->volume_left, player->volume_right };
	if (vol[0] == 255 && vol[1] == 255)
		return;
	bool be = player->cs->big_endian_audio;
	for (int i = 0; i + 2 <= len; i += 2) {
		uint8 *s = buf + i;
		int16 v = be ? (int16)(s[0] << 8 | s[1]) : (int16)(s[1] << 8 | s[0]);
		v = v * vol[(i >> 1) & 1] / 255;
		if (be) {
			s[0] = v >> 8;
			s[1] = v;
		} else {
			s[0] = v;
			s[1] = v >> 8;
		}
	}
}

// Pauses another player if needed
static void CDPause_playing(CDPlayer* player)
{
	if (currently_playing && currently_playing != player) {
		currently_playing->audiostatus = CDROM_AUDIO_PAUSED;
		currently_playing = NULL;
	}
}

static void start_playing(CDPlayer *player)
{
	CDPause_playing(player);
	player->audiostatus = CDROM_AUDIO_PLAY;
	currently_playing = player;
	player->wake.notify_one();
}

bool GetPosition_bincue(void *fh, uint8 *pos)
{
	CueSheet *cs = (CueSheet *) fh;
	if (cs && cs->read_func && cs->tcnt == 0)
		LoadDriveTOC(cs);
	std::lock_guard<std::mutex> lock(player_lock);
	CDPlayer *player = CSToPlayer(cs);
	if (!cs || !player || !player->audio_enabled || cs->tcnt == 0)
		return false;

	unsigned lba = player->cur;
	int k = LBAToTrack(cs, lba);
	const Track &t = cs->tracks[k >= 0 ? k : cs->tcnt - 1];
	unsigned rel = k < 0 ? lba - cs->leadout : lba >= t.start ? lba - t.start : t.start - lba;

	*pos++ = 0;
	*pos++ = player->audiostatus;
	*pos++ = 0;
	*pos++ = 12; // Sub-Q data length
	*pos++ = 0;
	*pos++ = 0x10 | t.tcf;
	*pos++ = k >= 0 ? t.number : 0xAA;
	*pos++ = (k >= 0 && lba < t.start) ? 0 : 1;  // track index: 0 in the pregap
	*pos++ = 0;
	FramesToMSF(lba + MSF_OFFSET, pos);
	pos += 3;
	*pos++ = 0;
	FramesToMSF(rel, pos);	// in the pregap, the time left to INDEX 01
	return true;
}

bool CDPause_bincue(void *fh)
{
	CueSheet *cs = (CueSheet *) fh;
	std::lock_guard<std::mutex> lock(player_lock);
	CDPlayer *player = CSToPlayer(cs);
	if (cs && player) {
		CDPause_playing(player);
		player->scanning = false;
		// doesn't matter if it was playing, just ensure it's now paused
		player->audiostatus = CDROM_AUDIO_PAUSED;
		if (currently_playing == player)
			currently_playing = NULL;
		return true;
	}
	return false;
}

bool CDStop_bincue(void *fh)
{
	CueSheet *cs = (CueSheet *) fh;
	std::lock_guard<std::mutex> lock(player_lock);
	CDPlayer *player = CSToPlayer(cs);
	if (cs && player) {
		CDPause_playing(player);
		player->scanning = false;
		if (player->audiostatus != CDROM_AUDIO_INVALID)
			player->audiostatus = CDROM_AUDIO_NO_STATUS;
		if (currently_playing == player)
			currently_playing = NULL;
		// A later resume carries on from what was heard last
		seek_player(player, player->cur, player->end);
		return true;
	}
	return false;
}

bool CDResume_bincue(void *fh)
{
	CueSheet *cs = (CueSheet *) fh;
	std::lock_guard<std::mutex> lock(player_lock);
	CDPlayer *player = CSToPlayer(cs);
	if (cs && player) {
		player->scanning = false;
		// doesn't matter if it was paused, just ensure this one plays now
		start_playing(player);
		return true;
	}
	return false;
}

bool CDPlay_bincue(void *fh, uint8 start_m, uint8 start_s, uint8 start_f,
				   uint8 end_m, uint8 end_s, uint8 end_f)
{
	CueSheet *cs = (CueSheet *) fh;
	if (cs && cs->read_func && !LoadDriveTOC(cs))
		return false;
	std::lock_guard<std::mutex> lock(player_lock);
	CDPlayer *player = CSToPlayer(cs);
	if (!cs || !player)
		return false;

	unsigned start = MSFToLBA(start_m, start_s, start_f);
	unsigned end = std::min(MSFToLBA(end_m, end_s, end_f), cs->leadout);
	int track = LBAToTrack(cs, start);
	D(bug("CDPlay_bincue %u-%u, track %d\n", start, end, track));
	player->scanning = false;

	if (track < 0 || (cs->tracks[track].tcf & DATA) || !player->audio_enabled) {
		D(bug("CDPlay_bincue: past the end, a data track or no audio\n"));
		if (player->audio_enabled)
			player->audiostatus = CDROM_AUDIO_NO_STATUS;
		if (currently_playing == player)
			currently_playing = NULL;
		return false;
	}
	// A start at or after the end completes at once, as before
	seek_player(player, start, end);
	start_playing(player);
	return true;
}

bool CDScan_bincue(void *fh, uint8 start_m, uint8 start_s, uint8 start_f, bool reverse)
{
	CueSheet *cs = (CueSheet *) fh;
	if (cs && cs->read_func && !LoadDriveTOC(cs))
		return false;
	std::lock_guard<std::mutex> lock(player_lock);
	CDPlayer *player = CSToPlayer(cs);
	if (!cs || !player || !player->audio_enabled)
		return false;

	unsigned start = MSFToLBA(start_m, start_s, start_f);
	int track = LBAToTrack(cs, start);
	if (track < 0 || (cs->tracks[track].tcf & DATA)) {
		D(bug(" scan starting from non-audio track\n"));
		return false;
	}

	/* Figure out the bounds of this audio region */
	int first = track, last = track;
	while (first > 0 && !(cs->tracks[first - 1].tcf & DATA))
		first--;
	while (last + 1 < cs->tcnt && !(cs->tracks[last + 1].tcf & DATA))
		last++;

	seek_player(player, start, cs->tracks[last].end);
	player->scan_begin = cs->tracks[first].begin;
	player->scanning = true;
	player->reverse = reverse;
	start_playing(player);
	return true;
}

void CDSetVol_bincue(void* fh, uint8 left, uint8 right)
{
	CueSheet *cs = (CueSheet *) fh;
	std::lock_guard<std::mutex> lock(player_lock);
	CDPlayer *player = CSToPlayer(cs);
	if (cs && player) {
		player->volume_left = left;
		player->volume_right = right;
		player->volume_set = true;
	}
}

void CDGetVol_bincue(void* fh, uint8* left, uint8* right)
{
	CueSheet *cs = (CueSheet *) fh;
	std::lock_guard<std::mutex> lock(player_lock);
	CDPlayer *player = CSToPlayer(cs);
	if (cs && player) {
		*left = player->volume_left;
		*right = player->volume_right;
	}
}

bool HaveAudioToMix_bincue()
{
	std::lock_guard<std::mutex> lock(player_lock);
	return currently_playing != NULL;
}

void MixAudio_bincue(uint8 *stream, int dest_stream_len)
{
	if (!dest_stream_len)
		return;
	std::lock_guard<std::mutex> lock(player_lock);
	CDPlayer *player = currently_playing;
	if (!player || player->audiostatus != CDROM_AUDIO_PLAY || !player->stream)
		return;

	OutputSettings & o = current_output_settings;

	/** How many bytes do we need in terms of source data (CD audio)? Whole sample frames. */
	int source_channels_sample = 44100 * 2 * 2;
	int dest_format_bytes = SDL_AUDIO_BYTESIZE((SDL_AudioFormat) o.format);
	int dest_channels_sample = o.freq * o.channels * dest_format_bytes;
	int src_stream_len = (int)((uint64) dest_stream_len * source_channels_sample / dest_channels_sample) & ~3;

	if (player->mixbuf.size() < (size_t)src_stream_len)
		player->mixbuf.resize(src_stream_len);
	take_audio(player, player->mixbuf.data(), src_stream_len);
	apply_volume(player, player->mixbuf.data(), src_stream_len);
	SDL_PutAudioStreamData(player->stream, player->mixbuf.data(), src_stream_len);

	if (SDL_GetAudioStreamAvailable(player->stream) >= dest_stream_len) {
		if (player->converted.size() < (size_t)dest_stream_len)
			player->converted.resize(dest_stream_len);
		SDL_GetAudioStreamData(player->stream, player->converted.data(), dest_stream_len);
		// Apply 60% volume while scanning (ff/reverse)
		SDL_MixAudio(stream, player->converted.data(), (SDL_AudioFormat) o.format, dest_stream_len, player->scanning ? 0.6f : 1.0f);
	}
}

static void OpenPlayerStream(CDPlayer * player)
{
	if (!have_current_output_settings) {
		player->stream = NULL;
		return;
	}
	OutputSettings & o = current_output_settings;

	// Until the Mac sets one, the volume follows the emulator's
	if (!player->volume_set)
		player->volume_left = player->volume_right = std::min(o.default_cd_player_volume * 255 / 128, 255);
	// audio stream handles converting cd audio to destination output
	D(bug("Opening player stream\n"));
	SDL_AudioSpec src = { player->cs->big_endian_audio? SDL_AUDIO_S16BE : SDL_AUDIO_S16LE, 2, 44100 };
	SDL_AudioSpec dst = { (SDL_AudioFormat)o.format, o.channels, o.freq };
	player->stream = SDL_CreateAudioStream(&src, &dst);
	if (player->stream == NULL) {
		D(bug("Failed to open CD player audio stream using SDL!\n"));
	} else {
		player->audio_enabled = true;
		if (player->audiostatus == CDROM_AUDIO_INVALID)
			player->audiostatus = CDROM_AUDIO_NO_STATUS;
	}
}

static void ClosePlayerStream(CDPlayer * player)
{
	if (player->stream) // if audiostream has been opened, free it as well
		SDL_DestroyAudioStream(player->stream);
	player->stream = NULL;
	player->audio_enabled = false;
}

static void *new_player(CueSheet *cs)
{
	CDPlayer *player = new CDPlayer();
	player->cs = cs;
	player->audiostatus = CDROM_AUDIO_INVALID;
	player->ring.resize(RING_FRAMES * RAW_FRAME);
	player->ring_lba.resize(RING_FRAMES);
	{
		std::lock_guard<std::mutex> lock(player_lock);
		OpenPlayerStream(player);
		players.push_back(player);
	}
	player->reader = std::thread(reader_main, player);
	return cs;
}

void *open_bincue(const char *name)
{
	CueSheet *cs = new CueSheet();
	if (!LoadCueSheet(name, cs)) {
		delete cs;
		return NULL;
	}
	return new_player(cs);
}

void *open_cdaudio(cdaudio_toc_func toc, cdaudio_read_func read, void *ctx)
{
	CueSheet *cs = new CueSheet();
	cs->toc_func = toc;
	cs->read_func = read;
	cs->ctx = ctx;
	return new_player(cs);	// the TOC is read when play starts
}

void close_bincue(void *fh)
{
	CueSheet *cs = (CueSheet *) fh;
	CDPlayer *player;
	{
		std::lock_guard<std::mutex> lock(player_lock);
		player = CSToPlayer(cs);
		if (!cs || !player)
			return;
		if (currently_playing == player)
			currently_playing = NULL;
		players.remove(player);
		player->quit = true;
		player->wake.notify_one();
	}
	player->reader.join();
	ClosePlayerStream(player);
	delete player;
	close_files(cs);
	delete cs;
}

void OpenAudio_bincue(int freq, int format, int channels, [[maybe_unused]] uint8 silence, int volume)
{
	std::lock_guard<std::mutex> lock(player_lock);
	// save output audio params
	current_output_settings = (OutputSettings){freq, format, channels, volume};
	have_current_output_settings = true;
	D(bug("OpenAudio_bincue freq %d format %s channels %d volume %d\n",
		current_output_settings.freq, SDL_GetAudioFormatName((SDL_AudioFormat)current_output_settings.format),
		current_output_settings.channels, current_output_settings.default_cd_player_volume));

	// init players for these settings
	for (std::list<CDPlayer*>::iterator it = players.begin(); it != players.end(); ++it) {
		ClosePlayerStream(*it);
		OpenPlayerStream(*it);
	}
}

void CloseAudio_bincue()
{
	std::lock_guard<std::mutex> lock(player_lock);
	have_current_output_settings = false;
	for (std::list<CDPlayer*>::iterator it = players.begin(); it != players.end(); ++it)
		ClosePlayerStream(*it);
}
