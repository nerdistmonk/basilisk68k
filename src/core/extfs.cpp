/*
 *  extfs.cpp - MacOS file system for native file system access
 *
 *  Basilisk II (C) 1997-2008 Christian Bauer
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
 *    Guide to the File System Manager (from FSM 1.2 SDK)
 *
 *  TODO
 *    LockRng
 *    UnlockRng
 *    (CatSearch)
 *    (MakeFSSpec)
 *    (GetVolMountInfoSize)
 *    (GetVolMountInfo)
 *    (GetForeignPrivs)
 *    (SetForeignPrivs)
 */

#include "sysdeps.h"

#include <sys/types.h>
#include <sys/stat.h>
#include <string.h>
#include <strings.h>
#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <errno.h>

#include <unistd.h>
#include <dirent.h>
#include <algorithm>
#include <utility>

#include "cpu_emulation.h"
#include "emul_op.h"
#include "main.h"
#include "disk.h"
#include "prefs.h"
#include "user_strings.h"
#include "extfs.h"
#include "macos_util.h"
#include "extfs_defs.h"
#include "extfs_desktop.h"

#define DEBUG 0
#include "debug.h"


// File system global data and 68k routines
enum {
	fsCommProcStub = 0,
	fsHFSProcStub = 6,
	fsDrvStatus = 12,				// Drive Status record
	fsFSD = 42,						// File system descriptor
	fsPB = 238,						// IOParam (for mounting and renaming), also used for temporary storage
	fsVMI = 288,					// VoumeMountInfoHeader (for mounting)
	fsParseRec = 296,				// ParsePathRec struct
	fsReturn = 306,					// Area for return data of 68k routines
	fsAllocateVCB = 562,			// UTAllocateVCB(uint16 *sysVCBLength{a0}, uint32 *vcb{a1})
	fsAddNewVCB = 578,				// UTAddNewVCB(int drive_number{d0}, int16 *vRefNum{a1}, uint32 vcb{a1})
	fsDetermineVol = 594,			// UTDetermineVol(uint32 pb{a0}, int16 *status{a1}, int16 *more_matches{a2}, int16 *vRefNum{a3}, uint32 *vcb{a4})
	fsResolveWDCB = 614,			// UTResolveWDCB(uint32 procID{d0}, int16 index{d1}, int16 vRefNum{d0}, uint32 *wdcb{a0})
	fsGetDefaultVol = 632,			// UTGetDefaultVol(uint32 wdpb{a0})
	fsGetPathComponentName = 644,	// UTGetPathComponentName(uint32 rec{a0})
	fsParsePathname = 656,			// UTParsePathname(uint32 *start{a0}, uint32 name{a1})
	fsDisposeVCB = 670,				// UTDisposeVCB(uint32 vcb{a0})
	fsCheckWDRefNum = 682,			// UTCheckWDRefNum(int16 refNum{d0})
	fsSetDefaultVol = 694,			// UTSetDefaultVol(uint32 dummy{d0}, int32 dirID{d1}, int16 refNum{d2})
	fsAllocateFCB = 710,			// UTAllocateFCB(int16 *refNum{a0}, uint32 *fcb{a1})
	fsReleaseFCB = 724,				// UTReleaseFCB(int16 refNum{d0})
	fsIndexFCB = 736,				// UTIndexFCB(uint32 vcb{a0}, int16 *refNum{a1}, uint32 *fcb{a2})
	fsResolveFCB = 752,				// UTResolveFCB(int16 refNum{d0}, uint32 *fcb{a0})
	fsAdjustEOF = 766,				// UTAdjustEOF(int16 refNum{d0})
	fsAllocateWDCB = 778,			// UTAllocateWDCB(uint32 pb{a0})
	fsReleaseWDCB = 790,			// UTReleaseWDCB(int16 vRefNum{d0})
	SIZEOF_fsdat = 802
};

static uint32 fs_data = 0;		// Mac address of global data


// File system name
static char FS_NAME[32];

// File system ID/media type
const int16 MY_FSID = EMULATOR_ID_2;
const uint32 MY_MEDIA_TYPE = EMULATOR_ID_4;

// CNID of root and root's parent
const uint32 ROOT_ID = 2;
const uint32 ROOT_PARENT_ID = 1;

// CNID in the FCB of the open desktop database, no file ever gets it
const uint32 DESKTOP_ID = 0xfffffffe;

// Desktop Manager result codes
const int16 afpItemNotFound = -5012;
const int16 afpIconTypeError = -5030;

// File system stack size
const int STACK_SIZE = 0x10000;

// Allocation block and clump size as reported to MacOS (these are of course
// not the real values and have no meaning on the host OS)
const int AL_BLK_SIZE = 0x8000;		// must be a power of two
const int CLUMP_SIZE = 0x8000;

// Size and free space of a shared volume as reported to MacOS: 1.8 GiB. The
// Finder refuses to copy more than that at once. A Mac volume has at most
// 65535 allocation blocks, and sizes must stay below 2 GiB for old programs.
const uint16 NUM_AL_BLKS = 58983;

// Mac file sizes are signed 32-bit numbers, also when rounded up to allocation blocks.
// Bigger host files are shown at this size and cannot be opened.
const uint32 MAX_FILE_SIZE = 0x7fffffff - AL_BLK_SIZE;

static uint32 mac_file_size(uint64_t size)
{
	return size > MAX_FILE_SIZE ? MAX_FILE_SIZE : (uint32)size;
}

// Longest name MacOS allows for a volume
const size_t MAX_VOLUME_NAME = 27;

const int SIZEOF_DrvStatus = fsFSD - fsDrvStatus;


// Disk/drive icon
const uint8 ExtFSIcon[256] = {
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x7f, 0xff, 0xff, 0xfe,
	0x80, 0x00, 0x00, 0x91, 0x80, 0x00, 0x00, 0x91, 0x80, 0x00, 0x01, 0x21, 0x80, 0x00, 0x01, 0x21,
	0x80, 0x00, 0x02, 0x41, 0x8c, 0x00, 0x02, 0x41, 0x80, 0x00, 0x04, 0x81, 0x80, 0x00, 0x04, 0x81,
	0x7f, 0xff, 0xff, 0xfe, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,

	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x7f, 0xff, 0xff, 0xfe,
	0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
	0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
	0x7f, 0xff, 0xff, 0xfe, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
};


// These objects are used to map CNIDs to path names
struct FSItem {
	FSItem *next;			// Pointer to next FSItem in list
	uint32 id;				// CNID of this file/dir
	uint32 parent_id;		// CNID of parent file/dir
	FSItem *parent;			// Pointer to parent
	char *name;				// Object name (C string) - Host OS
	char guest_name[32];	// Object name (C string) - Guest OS
	time_t mtime = 0;		// Modification time for get_cat_info caching
	int cache_dircount;		// Cached number of files in directory
	bool watched = false;	// Folder the Mac has seen, see ExtFSInterrupt()
	struct timespec seen = {};	// Its modification time when last looked at
};

// A shared folder (read from prefs), seen by the Mac as a disk of its own
struct SharedVolume {
	char root[MAX_PATH_LENGTH];		// Host path
	char guest_name[32];			// Volume name (C string)
	char name[32];					// Volume name (Pascal string)
	uint32 date;					// Volume creation date, tells the volumes apart
	int drive_number;				// Drive number of its pseudo-drive
	uint32 drv_status;				// Mac address of its Drive Status record
	uint32 vcb;						// Mac address of its VCB, 0 while not mounted
	time_t mod_time;				// Volume modification date, see ExtFSInterrupt()
	time_t root_changed;			// When ExtFSInterrupt() last saw the root folder change
	FSItem *first_item, *last_item;
	DesktopDB desktop;				// See open_desktop()
	bool desktop_loaded;
	int16 desktop_refnum;			// File reference number the Mac was given for it, 0 if none
};

static SharedVolume volumes[EXTFS_MAX_FOLDERS];
static int num_volumes = 0;
static SharedVolume *vol = volumes;		// The volume the current call is about

static uint32 next_cnid = fsUsrCNID;	// Next available CNID (unique over all volumes)


/*
 *  Find a volume, NULL if there is none
 */

static SharedVolume *find_volume_by_vcb(uint32 vcb)
{
	for (int i = 0; i < num_volumes; i++)
		if (vcb != 0 && volumes[i].vcb == vcb)
			return &volumes[i];
	return NULL;
}

static SharedVolume *find_volume_by_drive(int drive)
{
	for (int i = 0; i < num_volumes; i++)
		if (volumes[i].drive_number == drive)
			return &volumes[i];
	return NULL;
}


/*
 *  Find FSItem for given CNID
 */

static FSItem *find_fsitem_by_id(uint32 cnid)
{
	FSItem *p = vol->first_item;
	while (p) {
		if (p->id == cnid)
			return p;
		p = p->next;
	}
	return NULL;
}

/*
 *  Create FSItem with the given parameters
 */

static FSItem *create_fsitem(const char *name, const char *guest_name, FSItem *parent)
{
	FSItem *p = new FSItem;
	vol->last_item->next = p;
	p->next = NULL;
	vol->last_item = p;
	p->id = next_cnid++;
	p->parent_id = parent->id;
	p->parent = parent;
	p->name = new char[strlen(name) + 1];
	strcpy(p->name, name);
	strncpy(p->guest_name, guest_name, 31);
	p->guest_name[31] = 0;
	p->mtime = 0;
	return p;
}

/*
 *  Find FSItem for given name and parent, construct new FSItem if not found
 */

static FSItem *find_fsitem(const char *name, FSItem *parent)
{
	FSItem *p = vol->first_item;
	while (p) {
		if (p->parent == parent && !strcmp(p->name, name))
			return p;
		p = p->next;
	}

	// Not found, construct new FSItem
	return create_fsitem(name, host_encoding_to_macroman(name), parent);
}

/*
 *  Find FSItem for given guest_name and parent, construct new FSItem if not found
 */

static FSItem *find_fsitem_guest(const char *guest_name, FSItem *parent)
{
	FSItem *p = vol->first_item;
	while (p) {
		if (p->parent == parent && !strcmp(p->guest_name, guest_name))
			return p;
		p = p->next;
	}

	// Not found, construct new FSItem
	return create_fsitem(macroman_to_host_encoding(guest_name), guest_name, parent);
}

static void delete_fsitem(FSItem *p)
{
	if (p->parent)
		p->parent->mtime = 0;
	for (FSItem *prev = vol->first_item; prev->next != NULL; prev = prev->next) {
		if (prev->next == p) {
			prev->next = p->next;
			if (vol->last_item == p)
				vol->last_item = prev;
			delete[] p->name;
			delete p;
			break;
		}
	}
}

// Deletes p and everything below it
static void retire_fsitem(FSItem *p)
{
	if (p == NULL || p->id <= ROOT_ID)
		return;
	int saved_errno = errno;
	FSItem *leaf;
	do {
		// Walk down from p to an item with no children
		leaf = p;
		for (FSItem *c = vol->first_item; c != NULL; ) {
			if (c->parent == leaf) {
				leaf = c;
				c = vol->first_item;
			} else {
				c = c->next;
			}
		}
		delete_fsitem(leaf);
	} while (leaf != p);
	errno = saved_errno;
}

/*
 *  Get full path (->full_path) for given FSItem
 */

static char full_path[MAX_PATH_LENGTH];

const char *extfs_root_path(void)
{
	return vol->root;
}

static bool add_path_comp(const char *s)
{
	return add_path_component(full_path, s);
}

/*
 *  The Finder's own files at the top of the volume are kept in the hidden
 *  folder <root>/.macos, so they do not clutter the shared folder on the
 *  host. The Mac still sees them at the top of the volume. An item with
 *  one of these names that already exists in the root (from an older
 *  version, or the user's own) is used where it is.
 */

static bool is_finder_name(const char *name)
{
	static const char *const names[] = {
		"Desktop", "Desktop DB", "Desktop DF", "Desktop Folder", "DesktopPrinters DB",
		"Trash", "Temporary Items", "Network Trash Folder",
		"TheVolumeSettingsFolder", "TheFindByContentFolder",
		"OpenFolderListDF\r", "Icon\r"
	};
	for (const char *n : names)
		if (!strcmp(name, n))
			return true;
	return false;
}

// Builds <root>/<sub>/<name> (sub may be NULL) in dest
static bool make_root_path(char *dest, const char *sub, const char *name)
{
	if (strlen(vol->root) >= (size_t)MAX_PATH_LENGTH) {
		errno = ENAMETOOLONG;
		return false;
	}
	strcpy(dest, vol->root);
	if (sub && !add_path_component(dest, sub))
		return false;
	return add_path_component(dest, name);
}

// Returns false (errno ENAMETOOLONG) if the host path does not fit full_path
static bool get_path_for_fsitem(FSItem *p)
{
	if (p->id == ROOT_PARENT_ID) {
		full_path[0] = 0;
		return true;
	} else if (p->id == ROOT_ID) {
		if (strlen(vol->root) >= (size_t)MAX_PATH_LENGTH) {
			errno = ENAMETOOLONG;
			return false;
		}
		strcpy(full_path, vol->root);
		return true;
	} else if (p->parent->id == ROOT_ID && is_finder_name(p->name)) {
		struct stat st;
		if (!make_root_path(full_path, NULL, p->name))
			return false;
		if (lstat(full_path, &st) == 0)
			return true;
		if (!make_root_path(full_path, NULL, EXTFS_MACOS_DIR))
			return false;
		mkdir(full_path, 0777);
		return add_path_comp(p->name);
	} else {
		return get_path_for_fsitem(p->parent) && add_path_comp(p->name);
	}
}

/*
 *  Calls f(name) for each entry of a host directory that the Mac sees, until
 *  f returns false. Names beginning with '.' are hidden (MacOS could take them
 *  for driver names). The root also lists the Finder files kept in .macos.
 *  Returns false if the directory cannot be opened.
 */

template <typename F>
static bool for_each_mac_entry(const char *dir_path, bool is_root, F f)
{
	DIR *d = opendir(dir_path);
	if (d == NULL)
		return false;
	struct dirent *de;
	while ((de = readdir(d)) != NULL) {
		if (de->d_name[0] == '.')
			continue;
		if (!f((const char *)de->d_name)) {
			closedir(d);
			return true;
		}
	}
	closedir(d);
	if (!is_root)
		return true;

	char path[MAX_PATH_LENGTH];
	if (!make_root_path(path, NULL, EXTFS_MACOS_DIR))
		return true;
	d = opendir(path);
	if (d == NULL)
		return true;
	while ((de = readdir(d)) != NULL) {
		struct stat st;
		if (de->d_name[0] == '.' || !is_finder_name(de->d_name))
			continue;
		// An item of the same name in the root is the one the Mac uses
		if (make_root_path(path, NULL, de->d_name) && lstat(path, &st) == 0)
			continue;
		if (!f((const char *)de->d_name))
			break;
	}
	closedir(d);
	return true;
}

// Finds the n'th (from 1) entry the Mac sees in a directory, see for_each_mac_entry()
static int16 find_nth_mac_entry(const char *dir_path, bool is_root, int n, char *name, size_t name_size)
{
	int i = 0;
	bool found = false;
	if (!for_each_mac_entry(dir_path, is_root, [&](const char *entry) {
		if (++i < n)
			return true;
		snprintf(name, name_size, "%s", entry);
		found = true;
		return false;
	}))
		return dirNFErr;
	return found ? (int16)noErr : (int16)fnfErr;
}


/*
 *  After a rename or move, the item at the new path takes over the CNID and
 *  the children of the item at the old path (and vice versa). The children's
 *  parent_id stays the same, but their parent pointer has to follow the CNID,
 *  as their host path is built from it.
 */

static void swap_identities(FSItem *a, FSItem *b)
{
	for (FSItem *p = vol->first_item; p != NULL; p = p->next) {
		if (p->parent == a)
			p->parent = b;
		else if (p->parent == b)
			p->parent = a;
	}
	uint32 t = a->id;
	a->id = b->id;
	b->id = t;
	std::swap(a->watched, b->watched);
	std::swap(a->seen, b->seen);
}


/*
 *  String handling functions
 */

// "." and ".." are legal Mac names, but on the host they are this directory and its parent
static bool is_host_dot_name(const char *name)
{
	return !strcmp(name, ".") || !strcmp(name, "..");
}

// Copy pascal string
static void pstrcpy(char *dst, const char *src)
{
	int size = *dst++ = *src++;
	while (size--)
		*dst++ = *src++;
}

// Convert C string to pascal string
static void cstr2pstr(char *dst, const char *src)
{
	*dst++ = char(strlen(src));
	char c;
	while ((c = *src++) != 0) {
		// Note: we are converting host ':' characters to Mac '/' characters here
		// '/' is not a path separator as this function is only used on object names
		if (c == ':')
			c = '/';
		*dst++ = c;
	}
}

// Convert string (no length byte) to C string, length given separately
static void strn2cstr(char *dst, const char *src, int size)
{
	while (size--) {
		char c = *src++;
		// Note: we are converting Mac '/' characters to host ':' characters here
		// '/' is not a path separator as this function is only used on object names
		if (c == '/')
			c = ':';
		*dst++ = c;
	}
	*dst = 0;
}


/*
 *  Convert errno to MacOS error code
 */

static int16 errno2oserr(void)
{
	D(bug(" errno %08x\n", errno));
	switch (errno) {
		case ENOTDIR:
			return dirNFErr;
		case ENOENT:
		case EISDIR:
			return fnfErr;
		case ENAMETOOLONG:
			return bdNamErr;
		case EINVAL:
			return paramErr;
		case EACCES:
		case EPERM:
			return permErr;
		case EEXIST:
			return dupFNErr;
		case EBUSY:
		case ENOTEMPTY:
			return fBsyErr;
		case ENOSPC:
			return dskFulErr;
		case EROFS:
			return wPrErr;
		case EMFILE:
		case ENFILE:
			return tmfoErr;
		case ENOMEM:
			return memFullErr;
		case EIO:
		default:
			return ioErr;
	}
}


/*
 *  Initialization
 */

// Names a volume after its folder. MacOS names are at most 27 characters, and a
// leading '.' marks a driver; volumes of the same name get a number appended.
static void set_volume_name(SharedVolume &v)
{
	char path[MAX_PATH_LENGTH];
	strcpy(path, v.root);
	size_t len = strlen(path);
	while (len > 1 && path[len - 1] == '/')
		path[--len] = 0;
	const char *base = strrchr(path, '/');
	base = base ? base + 1 : path;

	char resolved[MAX_PATH_LENGTH];
	if (is_host_dot_name(base) && realpath(path, resolved) != NULL)
		base = strrchr(resolved, '/') + 1;
	while (*base == '.')
		base++;
	if (*base == 0)
		base = GetString(STR_EXTFS_VOLUME_NAME);
	const char *mac = host_encoding_to_macroman(base);

	for (int n = 1; ; n++) {
		char number[16] = "";
		if (n > 1)
			snprintf(number, sizeof(number), " %d", n);

		// Shorten without cutting a UTF-8 character in two
		size_t keep = strlen(mac), max = MAX_VOLUME_NAME - strlen(number);
		if (keep > max) {
			keep = max;
			while (keep > 0 && ((uint8)mac[keep] & 0xc0) == 0x80)
				keep--;
		}
		snprintf(v.guest_name, sizeof(v.guest_name), "%.*s%s", (int)keep, mac, number);

		bool taken = false;
		for (int i = 0; i < num_volumes; i++)
			if (&volumes[i] != &v && strcasecmp(volumes[i].guest_name, v.guest_name) == 0)
				taken = true;
		if (!taken)
			break;
	}
	cstr2pstr(v.name, v.guest_name);
}

// Adds a volume for a host folder
static void add_shared_folder(const char *path)
{
	struct stat st;
	if (strlen(path) >= (size_t)MAX_PATH_LENGTH || stat(path, &st) != 0 || !S_ISDIR(st.st_mode)) {
		fprintf(stderr, "WARNING: Cannot share %s, not a folder\n", path);
		return;
	}
	for (int i = 0; i < num_volumes; i++) {
		struct stat other;
		if (stat(volumes[i].root, &other) == 0 && other.st_dev == st.st_dev && other.st_ino == st.st_ino) {
			fprintf(stderr, "WARNING: %s is already shared\n", path);
			return;
		}
	}
	if (num_volumes == EXTFS_MAX_FOLDERS) {
		fprintf(stderr, "WARNING: Cannot share %s, only %d folders can be shared\n", path, EXTFS_MAX_FOLDERS);
		return;
	}

	SharedVolume &v = volumes[num_volumes];
	v = SharedVolume();
	strcpy(v.root, path);
	set_volume_name(v);
	v.mod_time = st.st_mtime;

	uint32 hash = 2166136261u;		// FNV-1a
	for (const char *s = path; *s; s++)
		hash = (hash ^ (uint8)*s) * 16777619u;
	v.date = 0x80000000u + (hash & 0x0fffffffu);

	// Create root's parent FSItem
	FSItem *p = new FSItem;
	v.first_item = v.last_item = p;
	p->next = NULL;
	p->id = ROOT_PARENT_ID;
	p->parent_id = 0;
	p->parent = NULL;
	p->name = new char[1];
	p->name[0] = 0;
	p->guest_name[0] = 0;

	// Create root FSItem
	p = new FSItem;
	v.last_item->next = p;
	p->next = NULL;
	v.last_item = p;
	p->id = ROOT_ID;
	p->parent_id = ROOT_PARENT_ID;
	p->parent = v.first_item;
	p->name = new char[strlen(v.guest_name) + 1];
	strcpy(p->name, v.guest_name);
	strcpy(p->guest_name, v.guest_name);
	p->watched = true;
	p->seen = st.st_mtim;

	num_volumes++;
}

void ExtFSInit(void)
{
	// System specific initialization
	extfs_init();

	// Get file system name
	cstr2pstr(FS_NAME, GetString(STR_EXTFS_NAME));

	num_volumes = 0;
	vol = volumes;
	const char *path;
	for (int i = 0; (path = PrefsFindString("extfs", i)) != NULL; i++)
		if (*path && !PrefsIsVolumeOff(path))
			add_shared_folder(path);
}


/*
 *  Called once a second. Host programs can change a shared folder at any
 *  time, and the Finder only looks for changes on a volume whose modification
 *  date has moved, so move it when a folder the Mac has seen changes. Any
 *  change of a folder's date counts, as host programs can also set old or
 *  future dates.
 */

static void check_for_changes(void)
{
	bool changed = false, root_has_changed = false;
	for (FSItem *p = vol->first_item; p != NULL; p = p->next) {
		struct stat st;
		if (p->watched && get_path_for_fsitem(p) && stat(full_path, &st) == 0
		 && (st.st_mtim.tv_sec != p->seen.tv_sec || st.st_mtim.tv_nsec != p->seen.tv_nsec)) {
			p->seen = st.st_mtim;
			p->mtime = 0;	// count its entries again
			changed = true;
			if (p->id == ROOT_ID)
				root_has_changed = true;
		}
	}
	if (changed) {
		vol->mod_time = std::max(time(NULL), vol->mod_time + 1);
		if (root_has_changed)
			vol->root_changed = vol->mod_time;
		WriteMacInt32(vol->vcb + vcbLsMod, TimeToMacTime(vol->mod_time));
	}
}

void ExtFSInterrupt(void)
{
	// This may run while a File Manager call is calling into the Mac
	SharedVolume *const saved_vol = vol;
	const int saved_errno = errno;
	char saved_path[MAX_PATH_LENGTH];
	memcpy(saved_path, full_path, sizeof(full_path));

	for (int i = 0; i < num_volumes; i++) {
		if (volumes[i].vcb == 0)
			continue;
		vol = &volumes[i];
		check_for_changes();
	}

	vol = saved_vol;
	memcpy(full_path, saved_path, sizeof(full_path));
	errno = saved_errno;
}


/*
 *  Deinitialization
 */

static void save_desktop(SharedVolume &v);

void ExtFSExit(void)
{
	// Delete all FSItems
	for (int i = 0; i < num_volumes; i++) {
		save_desktop(volumes[i]);
		volumes[i].desktop_loaded = false;
		volumes[i].desktop_refnum = 0;
		FSItem *p = volumes[i].first_item, *next;
		while (p) {
			next = p->next;
			delete[] p->name;
			delete p;
			p = next;
		}
		volumes[i].first_item = volumes[i].last_item = NULL;
	}
	num_volumes = 0;

	// System specific deinitialization
	extfs_exit();
}


/*
 *  Install file system
 */

void InstallExtFS(void)
{
	int num_blocks = 0xffff;	// Fake number of blocks of our drive
	M68kRegisters r;

	D(bug("InstallExtFS\n"));
	for (int i = 0; i < num_volumes; i++) {
		save_desktop(volumes[i]);
		volumes[i].desktop_refnum = 0;
		volumes[i].vcb = 0;		// a restarted Mac has no VCB of ours yet
	}
	if (num_volumes == 0)
		return;

	// FSM present?
	r.d[0] = gestaltFSAttr;
	Execute68kTrap(0xa1ad, &r);	// Gestalt()
	D(bug("FSAttr %d, %08x\n", r.d[0], r.a[0]));
	if ((r.d[0] & 0xffff) || !(r.a[0] & (1 << gestaltHasFileSystemManager))) {
		printf("WARNING: No FSM present, disabling ExtFS\n");
		return;
	}

	// Yes, version >=1.2?
	r.d[0] = gestaltFSMVersion;
	Execute68kTrap(0xa1ad, &r);	// Gestalt()
	D(bug("FSMVersion %d, %08x\n", r.d[0], r.a[0]));
	if ((r.d[0] & 0xffff) || (r.a[0] < 0x0120)) {
		printf("WARNING: FSM <1.2 found, disabling ExtFS\n");
		return;
	}

	D(bug("FSM present\n"));

	// Yes, allocate file system stack
	r.d[0] = STACK_SIZE;
	Execute68kTrap(0xa71e, &r);		// NewPtrSysClear()
	if (r.a[0] == 0)
		return;
	uint32 fs_stack = r.a[0];

	// Allocate memory for our data structures and 68k code
	r.d[0] = SIZEOF_fsdat;
	Execute68kTrap(0xa71e, &r);		// NewPtrSysClear()
	if (r.a[0] == 0)
		return;
	fs_data = r.a[0];

	// Set up 68k code fragments
	int p = fs_data + fsCommProcStub;
	WriteMacInt16(p, M68K_EMUL_OP_EXTFS_COMM); p += 2;
	WriteMacInt16(p, M68K_RTD); p += 2;
	WriteMacInt16(p, 10); p += 2;
	if (p - fs_data != fsHFSProcStub)
		goto fsdat_error;
	WriteMacInt16(p, M68K_EMUL_OP_EXTFS_HFS); p += 2;
	WriteMacInt16(p, M68K_RTD); p += 2;
	WriteMacInt16(p, 16);
	p = fs_data + fsAllocateVCB;
	WriteMacInt16(p, 0x4267); p+= 2;	// clr.w -(sp)
	WriteMacInt16(p, 0x2f08); p+= 2;	// move.l a0,-(sp)
	WriteMacInt16(p, 0x2f09); p+= 2;	// move.l a1,-(sp)
	WriteMacInt16(p, 0x4267); p+= 2;	// clr.w -(sp)
	WriteMacInt16(p, 0x7006); p+= 2;	// UTAllocateVCB
	WriteMacInt16(p, 0xa824); p+= 2;	// FSMgr
	WriteMacInt16(p, 0x301f); p+= 2;	// move.w (sp)+,d0
	WriteMacInt16(p, M68K_RTS); p+= 2;
	if (p - fs_data != fsAddNewVCB)
		goto fsdat_error;
	WriteMacInt16(p, 0x4267); p+= 2;	// clr.w -(sp)
	WriteMacInt16(p, 0x3f00); p+= 2;	// move.w d0,-(sp)
	WriteMacInt16(p, 0x2f08); p+= 2;	// move.l a0,-(a7)
	WriteMacInt16(p, 0x2f09); p+= 2;	// move.l a1,-(a7)
	WriteMacInt16(p, 0x7007); p+= 2;	// UTAddNewVCB
	WriteMacInt16(p, 0xa824); p+= 2;	// FSMgr
	WriteMacInt16(p, 0x301f); p+= 2;	// move.w (sp)+,d0
	WriteMacInt16(p, M68K_RTS); p+= 2;
	if (p - fs_data != fsDetermineVol)
		goto fsdat_error;
	WriteMacInt16(p, 0x4267); p+= 2;	// clr.w -(sp)
	WriteMacInt16(p, 0x2f08); p+= 2;	// move.l a0,-(sp)
	WriteMacInt16(p, 0x2f09); p+= 2;	// move.l a1,-(sp)
	WriteMacInt16(p, 0x2f0a); p+= 2;	// move.l a2,-(sp)
	WriteMacInt16(p, 0x2f0b); p+= 2;	// move.l a3,-(sp)
	WriteMacInt16(p, 0x2f0c); p+= 2;	// move.l a4,-(sp)
	WriteMacInt16(p, 0x701d); p+= 2;	// UTDetermineVol
	WriteMacInt16(p, 0xa824); p+= 2;	// FSMgr
	WriteMacInt16(p, 0x301f); p+= 2;	// move.w (sp)+,d0
	WriteMacInt16(p, M68K_RTS); p+= 2;
	if (p - fs_data != fsResolveWDCB)
		goto fsdat_error;
	WriteMacInt16(p, 0x4267); p+= 2;	// clr.w -(sp)
	WriteMacInt16(p, 0x2f00); p+= 2;	// move.l d0,-(sp)
	WriteMacInt16(p, 0x3f01); p+= 2;	// move.w d1,-(sp)
	WriteMacInt16(p, 0x3f02); p+= 2;	// move.w d2,-(sp)
	WriteMacInt16(p, 0x2f08); p+= 2;	// move.l a0,-(sp)
	WriteMacInt16(p, 0x700e); p+= 2;	// UTResolveWDCB
	WriteMacInt16(p, 0xa824); p+= 2;	// FSMgr
	WriteMacInt16(p, 0x301f); p+= 2;	// move.w (sp)+,d0
	WriteMacInt16(p, M68K_RTS); p+= 2;
	if (p - fs_data != fsGetDefaultVol)
		goto fsdat_error;
	WriteMacInt16(p, 0x4267); p+= 2;	// clr.w -(sp)
	WriteMacInt16(p, 0x2f08); p+= 2;	// move.l a0,-(sp)
	WriteMacInt16(p, 0x7012); p+= 2;	// UTGetDefaultVol
	WriteMacInt16(p, 0xa824); p+= 2;	// FSMgr
	WriteMacInt16(p, 0x301f); p+= 2;	// move.w (sp)+,d0
	WriteMacInt16(p, M68K_RTS); p+= 2;
	if (p - fs_data != fsGetPathComponentName)
		goto fsdat_error;
	WriteMacInt16(p, 0x4267); p+= 2;	// clr.w -(sp)
	WriteMacInt16(p, 0x2f08); p+= 2;	// move.l a0,-(sp)
	WriteMacInt16(p, 0x701c); p+= 2;	// UTGetPathComponentName
	WriteMacInt16(p, 0xa824); p+= 2;	// FSMgr
	WriteMacInt16(p, 0x301f); p+= 2;	// move.w (sp)+,d0
	WriteMacInt16(p, M68K_RTS); p+= 2;
	if (p - fs_data != fsParsePathname)
		goto fsdat_error;
	WriteMacInt16(p, 0x4267); p+= 2;	// clr.w -(sp)
	WriteMacInt16(p, 0x2f08); p+= 2;	// move.l a0,-(sp)
	WriteMacInt16(p, 0x2f09); p+= 2;	// move.l a1,-(sp)
	WriteMacInt16(p, 0x701b); p+= 2;	// UTParsePathname
	WriteMacInt16(p, 0xa824); p+= 2;	// FSMgr
	WriteMacInt16(p, 0x301f); p+= 2;	// move.w (sp)+,d0
	WriteMacInt16(p, M68K_RTS); p+= 2;
	if (p - fs_data != fsDisposeVCB)
		goto fsdat_error;
	WriteMacInt16(p, 0x4267); p+= 2;	// clr.w -(sp)
	WriteMacInt16(p, 0x2f08); p+= 2;	// move.l a0,-(sp)
	WriteMacInt16(p, 0x7008); p+= 2;	// UTDisposeVCB
	WriteMacInt16(p, 0xa824); p+= 2;	// FSMgr
	WriteMacInt16(p, 0x301f); p+= 2;	// move.w (sp)+,d0
	WriteMacInt16(p, M68K_RTS); p+= 2;
	if (p - fs_data != fsCheckWDRefNum)
		goto fsdat_error;
	WriteMacInt16(p, 0x4267); p+= 2;	// clr.w -(sp)
	WriteMacInt16(p, 0x3f00); p+= 2;	// move.w d0,-(sp)
	WriteMacInt16(p, 0x7013); p+= 2;	// UTCheckWDRefNum
	WriteMacInt16(p, 0xa824); p+= 2;	// FSMgr
	WriteMacInt16(p, 0x301f); p+= 2;	// move.w (sp)+,d0
	WriteMacInt16(p, M68K_RTS); p+= 2;
	if (p - fs_data != fsSetDefaultVol)
		goto fsdat_error;
	WriteMacInt16(p, 0x4267); p+= 2;	// clr.w -(sp)
	WriteMacInt16(p, 0x2f00); p+= 2;	// move.l d0,-(sp)
	WriteMacInt16(p, 0x2f01); p+= 2;	// move.l d1,-(sp)
	WriteMacInt16(p, 0x3f02); p+= 2;	// move.w d2,-(sp)
	WriteMacInt16(p, 0x7011); p+= 2;	// UTSetDefaultVol
	WriteMacInt16(p, 0xa824); p+= 2;	// FSMgr
	WriteMacInt16(p, 0x301f); p+= 2;	// move.w (sp)+,d0
	WriteMacInt16(p, M68K_RTS); p+= 2;
	if (p - fs_data != fsAllocateFCB)
		goto fsdat_error;
	WriteMacInt16(p, 0x4267); p+= 2;	// clr.w -(sp)
	WriteMacInt16(p, 0x2f08); p+= 2;	// move.l a0,-(sp)
	WriteMacInt16(p, 0x2f09); p+= 2;	// move.l a1,-(sp)
	WriteMacInt16(p, 0x7000); p+= 2;	// UTAllocateFCB
	WriteMacInt16(p, 0xa824); p+= 2;	// FSMgr
	WriteMacInt16(p, 0x301f); p+= 2;	// move.w (sp)+,d0
	WriteMacInt16(p, M68K_RTS); p+= 2;
	if (p - fs_data != fsReleaseFCB)
		goto fsdat_error;
	WriteMacInt16(p, 0x4267); p+= 2;	// clr.w -(sp)
	WriteMacInt16(p, 0x3f00); p+= 2;	// move.w d0,-(sp)
	WriteMacInt16(p, 0x7001); p+= 2;	// UTReleaseFCB
	WriteMacInt16(p, 0xa824); p+= 2;	// FSMgr
	WriteMacInt16(p, 0x301f); p+= 2;	// move.w (sp)+,d0
	WriteMacInt16(p, M68K_RTS); p+= 2;
	if (p - fs_data != fsIndexFCB)
		goto fsdat_error;
	WriteMacInt16(p, 0x4267); p+= 2;	// clr.w -(sp)
	WriteMacInt16(p, 0x2f08); p+= 2;	// move.l a0,-(sp)
	WriteMacInt16(p, 0x2f09); p+= 2;	// move.l a1,-(sp)
	WriteMacInt16(p, 0x2f0a); p+= 2;	// move.l a2,-(sp)
	WriteMacInt16(p, 0x7004); p+= 2;	// UTIndexFCB
	WriteMacInt16(p, 0xa824); p+= 2;	// FSMgr
	WriteMacInt16(p, 0x301f); p+= 2;	// move.w (sp)+,d0
	WriteMacInt16(p, M68K_RTS); p+= 2;
	if (p - fs_data != fsResolveFCB)
		goto fsdat_error;
	WriteMacInt16(p, 0x4267); p+= 2;	// clr.w -(sp)
	WriteMacInt16(p, 0x3f00); p+= 2;	// move.w d0,-(sp)
	WriteMacInt16(p, 0x2f08); p+= 2;	// move.l a0,-(sp)
	WriteMacInt16(p, 0x7005); p+= 2;	// UTResolveFCB
	WriteMacInt16(p, 0xa824); p+= 2;	// FSMgr
	WriteMacInt16(p, 0x301f); p+= 2;	// move.w (sp)+,d0
	WriteMacInt16(p, M68K_RTS); p+= 2;
	if (p - fs_data != fsAdjustEOF)
		goto fsdat_error;
	WriteMacInt16(p, 0x4267); p+= 2;	// clr.w -(sp)
	WriteMacInt16(p, 0x3f00); p+= 2;	// move.w d0,-(sp)
	WriteMacInt16(p, 0x7010); p+= 2;	// UTAdjustEOF
	WriteMacInt16(p, 0xa824); p+= 2;	// FSMgr
	WriteMacInt16(p, 0x301f); p+= 2;	// move.w (sp)+,d0
	WriteMacInt16(p, M68K_RTS); p+= 2;
	if (p - fs_data != fsAllocateWDCB)
		goto fsdat_error;
	WriteMacInt16(p, 0x4267); p+= 2;	// clr.w -(sp)
	WriteMacInt16(p, 0x2f08); p+= 2;	// move.l a0,-(sp)
	WriteMacInt16(p, 0x700c); p+= 2;	// UTAllocateWDCB
	WriteMacInt16(p, 0xa824); p+= 2;	// FSMgr
	WriteMacInt16(p, 0x301f); p+= 2;	// move.w (sp)+,d0
	WriteMacInt16(p, M68K_RTS); p+= 2;
	if (p - fs_data != fsReleaseWDCB)
		goto fsdat_error;
	WriteMacInt16(p, 0x4267); p+= 2;	// clr.w -(sp)
	WriteMacInt16(p, 0x3f00); p+= 2;	// move.w d0,-(sp)
	WriteMacInt16(p, 0x700d); p+= 2;	// UTReleaseWDCB
	WriteMacInt16(p, 0xa824); p+= 2;	// FSMgr
	WriteMacInt16(p, 0x301f); p+= 2;	// move.w (sp)+,d0
	WriteMacInt16(p, M68K_RTS); p+= 2;
	if (p - fs_data != SIZEOF_fsdat)
		goto fsdat_error;

	// Set up a drive status and add a drive to the drive queue for each volume
	for (int i = 0; i < num_volumes; i++) {
		SharedVolume &v = volumes[i];
		v.drv_status = fs_data + fsDrvStatus;
		if (i > 0) {
			r.d[0] = SIZEOF_DrvStatus;
			Execute68kTrap(0xa71e, &r);		// NewPtrSysClear()
			if (r.a[0] == 0)
				return;
			v.drv_status = r.a[0];
		}
		WriteMacInt8(v.drv_status + dsDiskInPlace, 8);	// Fixed disk
		WriteMacInt8(v.drv_status + dsInstalled, 1);
		WriteMacInt16(v.drv_status + dsQType, hard20);
		WriteMacInt16(v.drv_status + dsDriveSize, num_blocks & 0xffff);
		WriteMacInt16(v.drv_status + dsDriveS1, num_blocks >> 16);
		WriteMacInt16(v.drv_status + dsQFSID, MY_FSID);

		v.drive_number = FindFreeDriveNumber(1);
		D(bug(" adding drive %d\n", v.drive_number));
		r.d[0] = (v.drive_number << 16) | (DiskRefNum & 0xffff);
		r.a[0] = v.drv_status + dsQLink;
		Execute68kTrap(0xa04e, &r);	// AddDrive()
	}

	// Init FSDRec and install file system
	D(bug(" installing file system\n"));
	WriteMacInt16(fs_data + fsFSD + fsdLength, SIZEOF_FSDRec);
	WriteMacInt16(fs_data + fsFSD + fsdVersion, fsdVersion1);
	WriteMacInt16(fs_data + fsFSD + fileSystemFSID, MY_FSID);
	Host2Mac_memcpy(fs_data + fsFSD + fileSystemName, FS_NAME, 32);
	WriteMacInt32(fs_data + fsFSD + fileSystemCommProc, fs_data + fsCommProcStub);
	WriteMacInt32(fs_data + fsFSD + fsdHFSCI + compInterfProc, fs_data + fsHFSProcStub);
	WriteMacInt32(fs_data + fsFSD + fsdHFSCI + stackTop, fs_stack + STACK_SIZE);
	WriteMacInt32(fs_data + fsFSD + fsdHFSCI + stackSize, STACK_SIZE);
	WriteMacInt32(fs_data + fsFSD + fsdHFSCI + idSector, (uint32)-1);
	r.a[0] = fs_data + fsFSD;
	r.d[0] = 0;					// InstallFS
	Execute68kTrap(0xa0ac, &r);	// FSMDispatch()
	D(bug(" InstallFS() returned %d\n", r.d[0]));

	// Enable HFS component
	D(bug(" enabling HFS component\n"));
	WriteMacInt32(fs_data + fsFSD + fsdHFSCI + compInterfMask, ReadMacInt32(fs_data + fsFSD + fsdHFSCI + compInterfMask) | ((uint32)fsmComponentEnableMask | (uint32)hfsCIResourceLoadedMask | (uint32)hfsCIDoesHFSMask));
	r.a[0] = fs_data + fsFSD;
	r.d[3] = SIZEOF_FSDRec;
	r.d[4] = MY_FSID;
	r.d[0] = 5;					// SetFSInfo
	Execute68kTrap(0xa0ac, &r);	// FSMDispatch()
	D(bug(" SetFSInfo() returned %d\n", r.d[0]));

	// Mount the volumes; the mount info says which one
	for (int i = 0; i < num_volumes; i++) {
		D(bug(" mounting volume %d\n", i));
		WriteMacInt32(fs_data + fsPB + ioBuffer, fs_data + fsVMI);
		WriteMacInt16(fs_data + fsVMI + vmiLength, SIZEOF_VolumeMountInfoHeader + 2);
		WriteMacInt32(fs_data + fsVMI + vmiMedia, MY_MEDIA_TYPE);
		WriteMacInt16(fs_data + fsVMI + SIZEOF_VolumeMountInfoHeader, i);
		r.a[0] = fs_data + fsPB;
		r.d[0] = 0x41;				// PBVolumeMount
		Execute68kTrap(0xa260, &r);	// HFSDispatch()
		D(bug(" PBVolumeMount() returned %d\n", r.d[0]));
	}
	return;

fsdat_error:
	printf("FATAL: ExtFS data block initialization error\n");
	QuitEmulator();
}


/*
 *  FS communications function
 */

int16 ExtFSComm(uint16 message, uint32 paramBlock, [[maybe_unused]] uint32 globalsPtr)
{
	D(bug("ExtFSComm(%d, %08x, %08x)\n", message, paramBlock, globalsPtr));

	switch (message) {
		case ffsNopMessage:
		case ffsLoadMessage:
		case ffsUnloadMessage:
			return noErr;

		case ffsGetIconMessage: {		// Get disk/drive icon
			if (ReadMacInt8(paramBlock + iconType) == kLargeIcon && ReadMacInt32(paramBlock + requestSize) >= sizeof(ExtFSIcon)) {
				Host2Mac_memcpy(ReadMacInt32(paramBlock + iconBufferPtr), ExtFSIcon, sizeof(ExtFSIcon));
				WriteMacInt32(paramBlock + actualSize, sizeof(ExtFSIcon));
				return noErr;
			} else
				return -5012;	// afpItemNotFound
		}

		case ffsIDDiskMessage: {		// Check if volume is handled by our FS
			if (find_volume_by_drive((int16)ReadMacInt16(paramBlock + ioVRefNum)) != NULL)
				return noErr;
			else
				return extFSErr;
		}

		case ffsIDVolMountMessage: {	// Check if volume can be mounted by our FS
			if (ReadMacInt32(ReadMacInt32(paramBlock + ioBuffer) + vmiMedia) == MY_MEDIA_TYPE)
				return noErr;
			else
				return extFSErr;
		}

		default:
			return fsmUnknownFSMMessageErr;
	}
}


/*
 *  Get current directory specified by given ParamBlock/dirID
 */

static int16 get_current_dir(uint32 pb, uint32 dirID, uint32 &current_dir, bool no_vol_name = false)
{
	M68kRegisters r;
	int16 result;

	// Determine volume
	D(bug("  determining volume, dirID %d\n", dirID));
	r.a[0] = pb;
	r.a[1] = fs_data + fsReturn;
	r.a[2] = fs_data + fsReturn + 2;
	r.a[3] = fs_data + fsReturn + 4;
	r.a[4] = fs_data + fsReturn + 6;
	uint32 name_ptr = 0;
	if (no_vol_name) {
		name_ptr = ReadMacInt32(pb + ioNamePtr);
		WriteMacInt32(pb + ioNamePtr, 0);
	}
	Execute68k(fs_data + fsDetermineVol, &r);
	if (no_vol_name)
		WriteMacInt32(pb + ioNamePtr, name_ptr);
	int16 status = ReadMacInt16(fs_data + fsReturn);
	D(bug("  UTDetermineVol() returned %d, status %d\n", r.d[0], status));
	result = (int16)(r.d[0] & 0xffff);

	// A call for one volume must never work on a path that names another
	if (result == noErr && ReadMacInt32(fs_data + fsReturn + 6) != vol->vcb)
		return extFSErr;

	if (result == noErr) {
		switch (status) {
			case dtmvFullPathname:	// Determined by full pathname
				current_dir = ROOT_ID;
				break;

			case dtmvVRefNum:		// Determined by refNum or by drive number
			case dtmvDriveNum:
				current_dir = dirID ? dirID : ROOT_ID;
				break;

			case dtmvWDRefNum:		// Determined by working directory refNum
				if (dirID) {
					current_dir = dirID;
				} else {
					D(bug("  resolving WDCB\n"));
					r.d[0] = 0;
					r.d[1] = 0;
					r.d[2] = ReadMacInt16(pb + ioVRefNum);
					r.a[0] = fs_data + fsReturn;
					Execute68k(fs_data + fsResolveWDCB, &r);
					uint32 wdcb = ReadMacInt32(fs_data + fsReturn);
					D(bug("  UTResolveWDCB() returned %d, dirID %d\n", r.d[0], ReadMacInt32(wdcb + wdDirID)));
					result = (int16)(r.d[0] & 0xffff);
					if (result == noErr)
						current_dir = ReadMacInt32(wdcb + wdDirID);
				}
				break;

			case dtmvDefault:		// Determined by default volume
				if (dirID) {
					current_dir = dirID;
				} else {
					uint32 wdpb = fs_data + fsReturn;
					WriteMacInt32(wdpb + ioNamePtr, 0);
					D(bug("  getting default volume\n"));
					r.a[0] = wdpb;
					Execute68k(fs_data + fsGetDefaultVol, &r);
					D(bug("  UTGetDefaultVol() returned %d, dirID %d\n", r.d[0], ReadMacInt32(wdpb + ioWDDirID)));
					result = (int16)(r.d[0] & 0xffff);
					if (result == noErr)
						current_dir = ReadMacInt32(wdpb + ioWDDirID);
				}
				break;

			default:
				result = paramErr;
				break;
		}
	}
	return result;
}


/*
 *  Get path component name
 */

static int16 get_path_component_name(uint32 rec)
{
//	D(bug("  getting path component\n"));
	M68kRegisters r;
	r.a[0] = rec;
	Execute68k(fs_data + fsGetPathComponentName, &r);
//	D(bug("  UTGetPathComponentName returned %d\n", r.d[0]));
	return (int16)(r.d[0] & 0xffff);
}


/*
 *  Get FSItem and full path (->full_path) for file/dir specified in ParamBlock
 */

static int16 get_item_and_path(uint32 pb, uint32 dirID, FSItem *&item, bool no_vol_name = false)
{
	M68kRegisters r;

	// Find FSItem for parent directory
	int16 result;
	uint32 current_dir;
	if ((result = get_current_dir(pb, dirID, current_dir, no_vol_name)) != noErr)
		return result;
	D(bug("  current dir %08x\n", current_dir));
	FSItem *p = find_fsitem_by_id(current_dir);
	if (p == NULL)
		return dirNFErr;

	// Start parsing
	uint32 parseRec = fs_data + fsParseRec;
	WriteMacInt32(parseRec + ppNamePtr, ReadMacInt32(pb + ioNamePtr));
	WriteMacInt16(parseRec + ppStartOffset, 0);
	WriteMacInt16(parseRec + ppComponentLength, 0);
	WriteMacInt8(parseRec + ppMoreName, false);
	WriteMacInt8(parseRec + ppFoundDelimiter, false);

	// Get length of volume name
	D(bug("  parsing pathname\n"));
	r.a[0] = parseRec + ppStartOffset;
	r.a[1] = ReadMacInt32(parseRec + ppNamePtr);
	Execute68k(fs_data + fsParsePathname, &r);
	D(bug("  UTParsePathname() returned %d, startOffset %d\n", r.d[0], ReadMacInt16(parseRec + ppStartOffset)));
	result = (int16)(r.d[0] & 0xffff);
	if (result == noErr) {

		// Check for leading delimiter of the partial pathname
		result = get_path_component_name(parseRec);
		if (result == noErr) {
			if (ReadMacInt16(parseRec + ppComponentLength) == 0 && ReadMacInt8(parseRec + ppFoundDelimiter)) {
				// Get past initial delimiter
				WriteMacInt16(parseRec + ppStartOffset, ReadMacInt16(parseRec + ppStartOffset) + 1);
			}

			// Parse until there is no more pathname to parse
			while ((result == noErr) && ReadMacInt8(parseRec + ppMoreName)) {

				// Search for the next delimiter from startOffset
				result = get_path_component_name(parseRec);
				if (result == noErr) {
					if (ReadMacInt16(parseRec + ppComponentLength) == 0) {

						// Delimiter immediately following another delimiter, get parent
						if (current_dir != ROOT_ID) {
							p = p->parent;
							current_dir = p->id;
						} else
							result = bdNamErr;

						// startOffset = start of next component
						WriteMacInt16(parseRec + ppStartOffset, ReadMacInt16(parseRec + ppStartOffset) + 1);

					} else if (ReadMacInt8(parseRec + ppMoreName)) {

						// Component found and isn't the last, so it must be a directory, enter it
						char name[32];
						strn2cstr(name, (char *)Mac2HostAddr(ReadMacInt32(parseRec + ppNamePtr)) + ReadMacInt16(parseRec + ppStartOffset) + 1, ReadMacInt16(parseRec + ppComponentLength));
						D(bug("  entering %s\n", name));
						if (is_host_dot_name(name)) {
							result = bdNamErr;
						} else {
							p = find_fsitem_guest(name, p);
							current_dir = p->id;
						}

						// startOffset = start of next component
						WriteMacInt16(parseRec + ppStartOffset, ReadMacInt16(parseRec + ppStartOffset) + ReadMacInt16(parseRec + ppComponentLength) + 1);
					}
				}
			}

			if (result == noErr) {

				// There is no more pathname to parse
				if (ReadMacInt16(parseRec + ppComponentLength) == 0) {

					// Pathname ended with '::' or was simply a volume name, so current directory is the object
					item = p;

				} else {

					// Pathname ended with 'name:' or 'name', so name is the object
					char name[32];
					strn2cstr(name, (char *)Mac2HostAddr(ReadMacInt32(parseRec + ppNamePtr)) + ReadMacInt16(parseRec + ppStartOffset) + 1, ReadMacInt16(parseRec + ppComponentLength));
					D(bug("  object is %s\n", name));
					if (is_host_dot_name(name))
						result = bdNamErr;
					else
						item = find_fsitem_guest(name, p);
				}
			}
		}

	} else {

		// Default to bad name
		result = bdNamErr;

		if (ReadMacInt32(pb + ioNamePtr) == 0 || ReadMacInt8(ReadMacInt32(pb + ioNamePtr)) == 0) {

			// Pathname was NULL or a zero length string, so we found a directory at the end of the string
			item = p;
			result = noErr;
		}
	}

	// Eat the path
	if (result == noErr) {
		if (!get_path_for_fsitem(item))
			result = bdNamErr;
		D(bug("  path %s\n", full_path));
	}
	return result;
}


/*
 *  Find FCB for given file RefNum
 */

static uint32 find_fcb(int16 refNum)
{
	D(bug("  finding FCB\n"));
	M68kRegisters r;
	r.d[0] = refNum;
	r.a[0] = fs_data + fsReturn;
	Execute68k(fs_data + fsResolveFCB, &r);
	uint32 fcb = ReadMacInt32(fs_data + fsReturn);
	D(bug("  UTResolveFCB() returned %d, fcb %08x\n", r.d[0], fcb));
	if (r.d[0] & 0xffff)
		return 0;
	else
		return fcb;
}


/*
 *  Desktop database
 */

static void open_desktop(void)
{
	if (vol->desktop_loaded)
		return;
	char path[MAX_PATH_LENGTH];
	if (!make_root_path(path, NULL, EXTFS_MACOS_DIR))
		return;
	mkdir(path, 0777);
	if (!add_path_component(path, "DesktopDB"))
		return;
	vol->desktop.load(path);
	vol->desktop_loaded = true;
}

static void save_desktop(SharedVolume &v)
{
	if (v.desktop_loaded && !v.desktop.save())
		fprintf(stderr, "WARNING: Cannot save the desktop database of %s\n", v.root);
}

// The part of a host path below the shared folder
static const char *relative_path(const char *path)
{
	path += strlen(vol->root);
	while (*path == '/')
		path++;
	return path;
}

// FSItem of an existing file or folder given by relative_path(), NULL if it is gone
static FSItem *find_fsitem_by_path(const std::string &path)
{
	char host[MAX_PATH_LENGTH];
	struct stat st;
	if (!make_root_path(host, NULL, path.c_str()) || lstat(host, &st) != 0)
		return NULL;

	FSItem *p = find_fsitem_by_id(ROOT_ID);
	size_t start = 0;
	const std::string hidden = std::string(EXTFS_MACOS_DIR) + "/";
	if (path.compare(0, hidden.size(), hidden) == 0)
		start = hidden.size();	// the Mac sees these at the top of the volume
	while (start < path.size()) {
		size_t end = path.find('/', start);
		if (end == std::string::npos)
			end = path.size();
		p = find_fsitem(path.substr(start, end - start).c_str(), p);
		start = end + 1;
	}
	return p;
}

// Makes vol the volume of the desktop database a call names
static bool select_desktop(uint32 pb)
{
	uint32 fcb = find_fcb(ReadMacInt16(pb + ioDTRefNum));
	if (fcb == 0 || ReadMacInt32(fcb + fcbFlNm) != DESKTOP_ID)
		return false;
	SharedVolume *v = find_volume_by_vcb(ReadMacInt32(fcb + fcbVPtr));
	if (v == NULL)
		return false;
	vol = v;
	open_desktop();
	return vol->desktop_loaded;
}

static void release_desktop(void)
{
	if (vol->desktop_refnum == 0)
		return;
	uint32 fcb = find_fcb(vol->desktop_refnum);
	if (fcb != 0 && ReadMacInt32(fcb + fcbFlNm) == DESKTOP_ID && ReadMacInt32(fcb + fcbVPtr) == vol->vcb) {
		M68kRegisters r;
		r.d[0] = (uint16)vol->desktop_refnum;
		Execute68k(fs_data + fsReleaseFCB, &r);
	}
	vol->desktop_refnum = 0;
}

// PBDTGetPath and PBDTOpenInform
static int16 fs_dt_open(uint32 pb, bool inform)
{
	open_desktop();
	if (!vol->desktop_loaded)
		return ioErr;
	if (inform)
		WriteMacInt32(pb + ioTagInfo, vol->desktop.existed() ? 1 : 0);

	if (vol->desktop_refnum != 0) {
		uint32 fcb = find_fcb(vol->desktop_refnum);
		if (fcb != 0 && ReadMacInt32(fcb + fcbFlNm) == DESKTOP_ID && ReadMacInt32(fcb + fcbVPtr) == vol->vcb) {
			WriteMacInt16(pb + ioDTRefNum, vol->desktop_refnum);
			return noErr;
		}
		vol->desktop_refnum = 0;
	}

	// The FSM finds our volume again through the FCB of this reference number
	M68kRegisters r;
	r.a[0] = pb + ioDTRefNum;
	r.a[1] = fs_data + fsReturn;
	Execute68k(fs_data + fsAllocateFCB, &r);
	if (r.d[0] & 0xffff) {
		WriteMacInt16(pb + ioDTRefNum, 0);
		return (int16)r.d[0];
	}
	uint32 fcb = ReadMacInt32(fs_data + fsReturn);
	WriteMacInt32(fcb + fcbFlNm, DESKTOP_ID);
	WriteMacInt8(fcb + fcbFlags, 0);
	WriteMacInt32(fcb + fcbEOF, 0);
	WriteMacInt32(fcb + fcbPLen, 0);
	WriteMacInt32(fcb + fcbCrPs, 0);
	WriteMacInt32(fcb + fcbVPtr, vol->vcb);
	WriteMacInt32(fcb + fcbClmpSize, CLUMP_SIZE);
	WriteMacInt32(fcb + fcbFType, 0);
	WriteMacInt32(fcb + fcbCatPos, (uint32)-1);
	WriteMacInt32(fcb + fcbDirID, ROOT_ID);
	cstr2pstr((char *)Mac2HostAddr(fcb + fcbCName), "Desktop DB");
	vol->desktop_refnum = ReadMacInt16(pb + ioDTRefNum);
	return noErr;
}

static int16 fs_dt_add_icon(uint32 pb)
{
	uint32 size = ReadMacInt32(pb + ioDTReqCount);
	uint32 buffer = ReadMacInt32(pb + ioDTBuffer);
	if (buffer == 0 || size == 0 || size > DesktopDB::MAX_ICON_SIZE)
		return paramErr;
	uint8 data[DesktopDB::MAX_ICON_SIZE];
	Mac2Host_memcpy(data, buffer, size);
	const DesktopDB::IconKey key = {ReadMacInt32(pb + ioFileCreator), ReadMacInt32(pb + ioFileType), (uint8)ReadMacInt8(pb + ioIconType)};
	return vol->desktop.add_icon(key, data, size) ? (int16)noErr : afpIconTypeError;
}

static int16 fs_dt_get_icon(uint32 pb)
{
	const DesktopDB::IconKey key = {ReadMacInt32(pb + ioFileCreator), ReadMacInt32(pb + ioFileType), (uint8)ReadMacInt8(pb + ioIconType)};
	const std::vector<uint8_t> *data = vol->desktop.find_icon(key);
	if (data == NULL) {
		WriteMacInt32(pb + ioDTActCount, 0);
		return afpItemNotFound;
	}
	WriteMacInt32(pb + ioDTActCount, data->size());
	uint32 buffer = ReadMacInt32(pb + ioDTBuffer);
	int32 wanted = ReadMacInt32(pb + ioDTReqCount);
	if (buffer != 0 && wanted > 0)
		Host2Mac_memcpy(buffer, data->data(), std::min((size_t)wanted, data->size()));
	return noErr;
}

static int16 fs_dt_get_icon_info(uint32 pb)
{
	DesktopDB::IconKey key;
	size_t size;
	if (!vol->desktop.nth_icon(ReadMacInt32(pb + ioFileCreator), (int16)ReadMacInt16(pb + ioDTIndex), key, size))
		return afpItemNotFound;
	WriteMacInt32(pb + ioDTActCount, size);
	WriteMacInt8(pb + ioIconType, key.icon_type);
	WriteMacInt32(pb + ioFileType, key.type);
	return noErr;
}

/*
 *  Path of the file or folder named by ioNamePtr and ioDirID of a desktop call.
 *  Its ioVRefNum is not an input, so ask with a parameter block of our own.
 */

static int16 get_desktop_item(uint32 pb)
{
	Mac_memset(fs_data + fsPB, 0, SIZEOF_IOParam);
	WriteMacInt32(fs_data + fsPB + ioNamePtr, ReadMacInt32(pb + ioNamePtr));
	WriteMacInt16(fs_data + fsPB + ioVRefNum, ReadMacInt16(vol->vcb + vcbVRefNum));
	FSItem *item;
	return get_item_and_path(fs_data + fsPB, ReadMacInt32(pb + ioDirID), item);
}

static int16 fs_dt_add_appl(uint32 pb)
{
	int16 result = get_desktop_item(pb);
	if (result != noErr)
		return result;
	if (access(full_path, F_OK) != 0)
		return fnfErr;
	vol->desktop.add_appl(ReadMacInt32(pb + ioFileCreator), relative_path(full_path));
	return noErr;
}

static int16 fs_dt_remove_appl(uint32 pb)
{
	int16 result = get_desktop_item(pb);
	if (result != noErr)
		return result;
	return vol->desktop.remove_appl(ReadMacInt32(pb + ioFileCreator), relative_path(full_path)) ? (int16)noErr : afpItemNotFound;
}

// Index 0 asks for the newest application, 1 and up for all of them
static int16 fs_dt_get_appl(uint32 pb)
{
	if (ReadMacInt32(pb + ioNamePtr) == 0)
		return paramErr;
	const int index = (int16)ReadMacInt16(pb + ioDTIndex);
	FSItem *found = NULL;
	time_t found_date = 0;
	int n = 0;
	for (const std::string &path : vol->desktop.appls(ReadMacInt32(pb + ioFileCreator))) {
		FSItem *item = find_fsitem_by_path(path);	// NULL if deleted on the host
		struct stat st;
		if (item == NULL || !get_path_for_fsitem(item) || stat(full_path, &st) != 0)
			continue;
		if (index == 0 ? (found == NULL || st.st_mtime > found_date) : ++n == index) {
			found = item;
			found_date = st.st_mtime;
			if (index != 0)
				break;
		}
	}
	if (found == NULL)
		return afpItemNotFound;
	cstr2pstr((char *)Mac2HostAddr(ReadMacInt32(pb + ioNamePtr)), found->guest_name);
	WriteMacInt32(pb + ioAPPLParID, found->parent_id);
	WriteMacInt32(pb + ioTagInfo, TimeToMacTime(found_date));
	return noErr;
}

static int16 fs_dt_comment(uint32 pb, uint16 trapWord)
{
	int16 result = get_desktop_item(pb);
	if (result != noErr)
		return result;
	if (access(full_path, F_OK) != 0)
		return fnfErr;
	const char *path = relative_path(full_path);
	uint32 buffer = ReadMacInt32(pb + ioDTBuffer);

	if (trapWord == kFSMDTSetComment) {
		uint32 size = std::min(ReadMacInt32(pb + ioDTReqCount), (uint32)DesktopDB::MAX_COMMENT_SIZE);
		if (buffer == 0 && size > 0)
			return paramErr;
		if (size == 0)
			vol->desktop.remove_comment(path);
		else
			vol->desktop.set_comment(path, std::string((const char *)Mac2HostAddr(buffer), size));
		return noErr;
	}

	if (trapWord == kFSMDTRemoveComment)
		return vol->desktop.remove_comment(path) ? (int16)noErr : afpItemNotFound;

	const std::string *comment = vol->desktop.find_comment(path);
	if (comment == NULL || buffer == 0) {
		WriteMacInt32(pb + ioDTActCount, 0);
		return comment == NULL ? afpItemNotFound : (int16)paramErr;
	}
	Host2Mac_memcpy(buffer, comment->data(), comment->size());
	WriteMacInt32(pb + ioDTActCount, comment->size());
	return noErr;
}

static int16 fs_dt_get_info(uint32 pb)
{
	uint32 size = vol->desktop.file_size();
	WriteMacInt16(pb + ioVRefNum, ReadMacInt16(vol->vcb + vcbVRefNum));
	WriteMacInt16(pb + ioDTIndex, 1);		// one file
	WriteMacInt32(pb + ioDirID, ROOT_ID);
	WriteMacInt32(pb + ioDTLgLen, size);
	WriteMacInt32(pb + ioDTPyLen, (size + AL_BLK_SIZE - 1) / AL_BLK_SIZE * AL_BLK_SIZE);
	return noErr;
}

// All Desktop Manager calls but PBDTGetPath, PBDTOpenInform and PBDTDelete
static int16 fs_dt_call(uint32 pb, uint16 trapWord)
{
	if (!select_desktop(pb))
		return rfNumErr;

	switch (trapWord) {
		case kFSMDTCloseDown:
			save_desktop(*vol);
			release_desktop();
			return noErr;
		case kFSMDTAddIcon:
			return fs_dt_add_icon(pb);
		case kFSMDTGetIcon:
			return fs_dt_get_icon(pb);
		case kFSMDTGetIconInfo:
			return fs_dt_get_icon_info(pb);
		case kFSMDTAddAPPL:
			return fs_dt_add_appl(pb);
		case kFSMDTRemoveAPPL:
			return fs_dt_remove_appl(pb);
		case kFSMDTGetAPPL:
			return fs_dt_get_appl(pb);
		case kFSMDTSetComment:
		case kFSMDTRemoveComment:
		case kFSMDTGetComment:
			return fs_dt_comment(pb, trapWord);
		case kFSMDTReset:
			vol->desktop.clear();
			return vol->desktop.save() ? (int16)noErr : (int16)ioErr;
		case kFSMDTFlush:
			return vol->desktop.save() ? (int16)noErr : (int16)ioErr;
		case kFSMDTGetInfo:
			return fs_dt_get_info(pb);
		default:
			return paramErr;
	}
}


/*
 *  HFS interface functions
 */

// Check if volume belongs to our FS
static int16 fs_mount_vol(uint32 pb)
{
	D(bug(" fs_mount_vol(%08x), vRefNum %d\n", pb, ReadMacInt16(pb + ioVRefNum)));
	if (find_volume_by_drive((int16)ReadMacInt16(pb + ioVRefNum)) != NULL)
		return noErr;
	else
		return extFSErr;
}

// Mount volume
static int16 fs_volume_mount(uint32 pb)
{
	D(bug(" fs_volume_mount(%08x)\n", pb));
	M68kRegisters r;

	// Which volume? InstallExtFS() puts its number after the mount info header
	uint32 vmi = ReadMacInt32(pb + ioBuffer);
	int index = ReadMacInt16(vmi + vmiLength) >= SIZEOF_VolumeMountInfoHeader + 2 ? ReadMacInt16(vmi + SIZEOF_VolumeMountInfoHeader) : 0;
	if (index >= num_volumes)
		return nsvErr;
	vol = &volumes[index];
	if (vol->vcb != 0)
		return volOnLinErr;

	// Create new VCB
	D(bug("  creating VCB\n"));
	r.a[0] = fs_data + fsReturn;
	r.a[1] = fs_data + fsReturn + 2;
	Execute68k(fs_data + fsAllocateVCB, &r);
#if DEBUG
	uint16 sysVCBLength = ReadMacInt16(fs_data + fsReturn);
#endif
	uint32 vcb = ReadMacInt32(fs_data + fsReturn + 2);
	D(bug("  UTAllocateVCB() returned %d, vcb %08x, size %d\n", r.d[0], vcb, sysVCBLength));
	if (r.d[0] & 0xffff)
		return (int16)r.d[0];

	// Init VCB
	WriteMacInt16(vcb + vcbSigWord, 0x4244);
	WriteMacInt32(vcb + vcbCrDate, vol->date);
	WriteMacInt32(vcb + vcbLsMod, TimeToMacTime(vol->mod_time));
	WriteMacInt32(vcb + vcbVolBkUp, 0);
	WriteMacInt16(vcb + vcbNmFls, 1);			//!!
	WriteMacInt16(vcb + vcbNmRtDirs, 1);		//!!
	WriteMacInt16(vcb + vcbNmAlBlks, NUM_AL_BLKS);
	WriteMacInt32(vcb + vcbAlBlkSiz, AL_BLK_SIZE);
	WriteMacInt32(vcb + vcbClpSiz, CLUMP_SIZE);
	WriteMacInt32(vcb + vcbNxtCNID, next_cnid);
	WriteMacInt16(vcb + vcbFreeBks, NUM_AL_BLKS);	//!!
	Host2Mac_memcpy(vcb + vcbVN, vol->name, 28);
	WriteMacInt16(vcb + vcbFSID, MY_FSID);
	WriteMacInt32(vcb + vcbFilCnt, 1);			//!!
	WriteMacInt32(vcb + vcbDirCnt, 1);			//!!

	// Add VCB to VCB queue
	D(bug("  adding VCB to queue\n"));
	r.d[0] = vol->drive_number;
	r.a[0] = fs_data + fsReturn;
	r.a[1] = vcb;
	Execute68k(fs_data + fsAddNewVCB, &r);
	int16 vRefNum = (int16)ReadMacInt16(fs_data + fsReturn);
	D(bug("  UTAddNewVCB() returned %d, vRefNum %d\n", r.d[0], vRefNum));
	if (r.d[0] & 0xffff)
		return (int16)r.d[0];
	vol->vcb = vcb;

	// Post diskInsertEvent
	D(bug("  posting diskInsertEvent\n"));
	r.d[0] = vol->drive_number;
	r.a[0] = 7;	// diskEvent
	Execute68kTrap(0xa02f, &r);		// PostEvent()

	// Return volume RefNum
	WriteMacInt16(pb + ioVRefNum, vRefNum);
	return noErr;
}

// Unmount volume
static int16 fs_unmount_vol(uint32 vcb)
{
	D(bug(" fs_unmount_vol(%08x), vRefNum %d\n", vcb, ReadMacInt16(vcb + vcbVRefNum)));
	M68kRegisters r;

	// Remove and free VCB
	D(bug("  freeing VCB\n"));
	open_desktop();
	save_desktop(*vol);
	release_desktop();
	vol->vcb = 0;
	r.a[0] = vcb;
	Execute68k(fs_data + fsDisposeVCB, &r);
	D(bug("  UTDisposeVCB() returned %d\n", r.d[0]));
	return (int16)r.d[0];
}

// Is Mac OS File Sharing the running program (CurApName)?
static bool called_by_file_sharing(void)
{
	static const char name[] = "\026File Sharing Extension";
	for (uint32 i = 0; i < sizeof(name) - 1; i++) {
		if (ReadMacInt8(0x910 + i) != (uint8)name[i])
			return false;
	}
	return true;
}

// Get information about a volume (HVolumeParam)
static int16 fs_get_vol_info(uint32 pb, bool hfs, uint32 vcb)
{
//	D(bug(" fs_get_vol_info(%08lx)\n", pb));
	if (vcb)
		WriteMacInt16(pb + ioVRefNum, ReadMacInt16(vcb + vcbVRefNum));

	// Fill in struct
	if (ReadMacInt32(pb + ioNamePtr))
		pstrcpy((char *)Mac2HostAddr(ReadMacInt32(pb + ioNamePtr)), vol->name);
	WriteMacInt32(pb + ioVCrDate, vol->date);
	WriteMacInt32(pb + ioVLsMod, TimeToMacTime(vol->mod_time));
	WriteMacInt16(pb + ioVAtrb, 0);
	WriteMacInt16(pb + ioVNmFls, 1);			//!!
	WriteMacInt16(pb + ioVBitMap, 0);
	WriteMacInt16(pb + ioAllocPtr, 0);
	WriteMacInt16(pb + ioVNmAlBlks, NUM_AL_BLKS);
	WriteMacInt32(pb + ioVAlBlkSiz, AL_BLK_SIZE);
	WriteMacInt32(pb + ioVClpSiz, CLUMP_SIZE);
	WriteMacInt16(pb + ioAlBlSt, 0);
	WriteMacInt32(pb + ioVNxtCNID, next_cnid);
	WriteMacInt16(pb + ioVFrBlk, NUM_AL_BLKS);	//!!
	if (hfs) {
		WriteMacInt16(pb + ioVSigWord, 0x4244);
		// File Sharing cannot share this volume and fails to start if it
		// tries, so report no drive to it, which makes it skip the volume
		bool skip = called_by_file_sharing();
		WriteMacInt16(pb + ioVDrvInfo, skip ? 0 : vol->drive_number);
		WriteMacInt16(pb + ioVDRefNum, skip ? 0 : ReadMacInt16(vol->drv_status + dsQRefNum));
		WriteMacInt16(pb + ioVFSID, MY_FSID);
		WriteMacInt32(pb + ioVBkUp, 0);
		WriteMacInt16(pb + ioVSeqNum, 0);
		WriteMacInt32(pb + ioVWrCnt, 0);
		WriteMacInt32(pb + ioVFilCnt, 1);			//!!
		WriteMacInt32(pb + ioVDirCnt, 1);			//!!
		Mac_memset(pb + ioVFndrInfo, 0, 32);
	}
	return noErr;
}

// Change volume information (HVolumeParam)
static int16 fs_set_vol_info([[maybe_unused]] uint32 pb)
{
	D(bug(" fs_set_vol_info(%08x)\n", pb));

	//!! times
	return noErr;
}

// Get volume parameter block
static int16 fs_get_vol_parms(uint32 pb)
{
//	D(bug(" fs_get_vol_parms(%08lx)\n", pb));

	// Return parameter block
	uint32 actual = ReadMacInt32(pb + ioReqCount);
	if (actual > SIZEOF_GetVolParmsInfoBuffer)
		actual = SIZEOF_GetVolParmsInfoBuffer;
	WriteMacInt32(pb + ioActCount, actual);
	uint32 p = ReadMacInt32(pb + ioBuffer);
	if (p == 0 && actual > 0)
		return paramErr;
	if (actual >= 2) WriteMacInt16(p + vMVersion, 2);
	// Mac OS File Sharing tries to share any volume with a Desktop Manager, and
	// cannot share this one, so hide the Desktop Manager from it
	uint32 attrib = kNoMiniFndr | kNoVNEdit | kNoLclSync | kTrshOffLine | kNoSwitchTo | kNoBootBlks | kNoSysDir | kHasExtFSVol;
	if (!called_by_file_sharing())
		attrib |= kHasDesktopMgr;
	if (actual >= 6) WriteMacInt32(p + vMAttrib, attrib);
	if (actual >= 10) WriteMacInt32(p + vMLocalHand, 0);
	if (actual >= 14) WriteMacInt32(p + vMServerAdr, 0);
	if (actual >= 18) WriteMacInt32(p + vMVolumeGrade, 0);
	if (actual >= 20) WriteMacInt16(p + vMForeignPrivID, 0);
	return noErr;
}

// Get default volume (WDParam)
static int16 fs_get_vol(uint32 pb, bool hfs)
{
	D(bug(" fs_get_vol(%08x)\n", pb));
	M68kRegisters r;

	// Non-HFS PBGetVol passes a 50-byte IOParam; use scratch WDParam so UTGetDefaultVol doesn't overflow ioWDDirID
	uint32 wdpb = hfs ? pb : (fs_data + fsReturn);
	if (!hfs) {
		Mac_memset(wdpb, 0, SIZEOF_WDParam);
		WriteMacInt32(wdpb + ioNamePtr, ReadMacInt32(pb + ioNamePtr));
	}

	D(bug("  getting default volume\n"));
	r.a[0] = wdpb;
	Execute68k(fs_data + fsGetDefaultVol, &r);
	D(bug("  UTGetDefaultVol() returned %d\n", r.d[0]));
	int16 err = (int16)r.d[0];
	if (!hfs && err == noErr)
		WriteMacInt16(pb + ioVRefNum, ReadMacInt16(wdpb + ioVRefNum));
	return err;
}

// Set default volume (WDParam)
static int16 fs_set_vol(uint32 pb, bool hfs, uint32 vcb)
{
	D(bug(" fs_set_vol(%08x), vRefNum %d, name %.31s, dirID %d\n", pb, ReadMacInt16(pb + ioVRefNum), Mac2HostAddr(ReadMacInt32(pb + ioNamePtr) + 1), ReadMacInt32(pb + ioWDDirID)));
	M68kRegisters r;

	// Determine parameters
	uint32 dirID;
	int16 refNum;
	if (hfs) {

		// Find FSItem for given dir
		FSItem *fs_item;
		int16 result = get_item_and_path(pb, ReadMacInt32(pb + ioWDDirID), fs_item);
		if (result != noErr)
			return result;

		// Is it a directory?
		struct stat st;
		if (stat(full_path, &st))
			return dirNFErr;
		if (!S_ISDIR(st.st_mode))
			return dirNFErr;

		// Get dirID and refNum
		dirID = fs_item->id;
		refNum = ReadMacInt16(vcb + vcbVRefNum);

	} else {

		// Is the given vRefNum a working directory number?
		D(bug("  checking for WDRefNum\n"));
		r.d[0] = ReadMacInt16(pb + ioVRefNum);
		Execute68k(fs_data + fsCheckWDRefNum, &r);
		D(bug("  UTCheckWDRefNum() returned %d\n", r.d[0]));
		if (r.d[0] & 0xffff) {
			// Volume refNum
			dirID = ROOT_ID;
			refNum = ReadMacInt16(vcb + vcbVRefNum);
		} else {
			// WD refNum
			dirID = 0;
			refNum = ReadMacInt16(pb + ioVRefNum);
		}
	}

	// Setting default volume
	D(bug("  setting default volume\n"));
	r.d[0] = 0;
	r.d[1] = dirID;
	r.d[2] = refNum;
	Execute68k(fs_data + fsSetDefaultVol, &r);
	D(bug("  UTSetDefaultVol() returned %d\n", r.d[0]));
	return (int16)r.d[0];
}

// Query file attributes (HFileParam)
static int16 fs_get_file_info(uint32 pb, uint32 dirID)
{
	D(bug(" fs_get_file_info(%08x), vRefNum %d, name %.31s, idx %d, dirID %d\n", pb, ReadMacInt16(pb + ioVRefNum), Mac2HostAddr(ReadMacInt32(pb + ioNamePtr) + 1), ReadMacInt16(pb + ioFDirIndex), dirID));

	FSItem *fs_item;
	int16 dir_index = ReadMacInt16(pb + ioFDirIndex);
	if (dir_index <= 0) {		// Query item specified by ioDirID and ioNamePtr

		// Find FSItem for given file
		int16 result = get_item_and_path(pb, dirID, fs_item);
		if (result != noErr)
			return result;

	} else {					// Query item in directory specified by ioDirID by index

		// Find FSItem for parent directory
		int16 result;
		uint32 current_dir;
		if ((result = get_current_dir(pb, dirID, current_dir, true)) != noErr)
			return result;
		FSItem *p = find_fsitem_by_id(current_dir);
		if (p == NULL)
			return dirNFErr;
		if (!get_path_for_fsitem(p))
			return bdNamErr;

		// Look for nth item in directory
		//!! suppress directories
		char name[256];
		if ((result = find_nth_mac_entry(full_path, p->id == ROOT_ID, dir_index, name, sizeof(name))) != noErr)
			return result;

		// Get FSItem and path for queried item
		fs_item = find_fsitem(name, p);
		if (!get_path_for_fsitem(fs_item))
			return bdNamErr;
	}

	// Get stats
	struct stat st;
	if (stat(full_path, &st) < 0) {
		if (dir_index <= 0 && (errno == ENOENT || errno == ENOTDIR))
			retire_fsitem(fs_item);
		return (errno == ENOTDIR) ? dirNFErr : fnfErr;
	}
	if (S_ISDIR(st.st_mode))
		return fnfErr;

	// Fill in struct from fs_item and stats
	if (dir_index > 0 && ReadMacInt32(pb + ioNamePtr))
		cstr2pstr((char *)Mac2HostAddr(ReadMacInt32(pb + ioNamePtr)), fs_item->guest_name);
	WriteMacInt16(pb + ioFRefNum, 0);
	WriteMacInt8(pb + ioFlAttrib, access(full_path, W_OK) == 0 ? 0 : faLocked);
	WriteMacInt32(pb + ioDirID, fs_item->id);

	WriteMacInt32(pb + ioFlCrDat, 0);
	WriteMacInt32(pb + ioFlMdDat, TimeToMacTime(st.st_mtime));

	get_finfo(full_path, pb + ioFlFndrInfo, 0, false);

	WriteMacInt16(pb + ioFlStBlk, 0);
	uint32 file_size = mac_file_size(st.st_size);
	WriteMacInt32(pb + ioFlLgLen, file_size);
	WriteMacInt32(pb + ioFlPyLen, (file_size | (AL_BLK_SIZE - 1)) + 1);
	WriteMacInt16(pb + ioFlRStBlk, 0);
	uint32 rf_size = mac_file_size(get_rfork_size(full_path));
	WriteMacInt32(pb + ioFlRLgLen, rf_size);
	WriteMacInt32(pb + ioFlRPyLen, (rf_size | (AL_BLK_SIZE - 1)) + 1);
	return noErr;
}

// Set file attributes (HFileParam)
static int16 fs_set_file_info(uint32 pb, uint32 dirID)
{
	D(bug(" fs_set_file_info(%08x), vRefNum %d, name %.31s, idx %d, dirID %d\n", pb, ReadMacInt16(pb + ioVRefNum), Mac2HostAddr(ReadMacInt32(pb + ioNamePtr) + 1), ReadMacInt16(pb + ioFDirIndex), dirID));

	// Find FSItem for given file/dir
	FSItem *fs_item;
	int16 result = get_item_and_path(pb, dirID, fs_item);
	if (result != noErr)
		return result;

	// Get stats
	struct stat st;
	if (stat(full_path, &st) < 0) {
		if (errno == ENOENT || errno == ENOTDIR)
			retire_fsitem(fs_item);
		return errno2oserr();
	}
	if (S_ISDIR(st.st_mode))
		return fnfErr;

	// Set Finder info
	set_finfo(full_path, pb + ioFlFndrInfo, 0, false);

	//!! times
	return noErr;
}

// Query file/directory attributes
static int16 fs_get_cat_info(uint32 pb)
{
	D(bug(" fs_get_cat_info(%08x), vRefNum %d, name %.31s, idx %d, dirID %d\n", pb, ReadMacInt16(pb + ioVRefNum), Mac2HostAddr(ReadMacInt32(pb + ioNamePtr) + 1), ReadMacInt16(pb + ioFDirIndex), ReadMacInt32(pb + ioDirID)));

	FSItem *fs_item;
	int16 dir_index = ReadMacInt16(pb + ioFDirIndex);
	if (dir_index < 0) {			// Query directory specified by ioDirID

		// Find FSItem for directory
		fs_item = find_fsitem_by_id(ReadMacInt32(pb + ioDrDirID));
		if (fs_item == NULL)
			return dirNFErr;
		if (!get_path_for_fsitem(fs_item))
			return bdNamErr;

	} else if (dir_index == 0) {	// Query item specified by ioDirID and ioNamePtr

		// Find FSItem for given file/dir
		int16 result = get_item_and_path(pb, ReadMacInt32(pb + ioDirID), fs_item);
		if (result != noErr)
			return result;

	} else {							// Query item in directory specified by ioDirID by index

		// Find FSItem for parent directory
		int16 result;
		uint32 current_dir;
		if ((result = get_current_dir(pb, ReadMacInt32(pb + ioDirID), current_dir, true)) != noErr)
			return result;
		FSItem *p = find_fsitem_by_id(current_dir);
		if (p == NULL)
			return dirNFErr;
		if (!get_path_for_fsitem(p))
			return bdNamErr;

		// Look for nth item in directory
		char name[256];
		if ((result = find_nth_mac_entry(full_path, p->id == ROOT_ID, dir_index, name, sizeof(name))) != noErr)
			return result;

		// Get FSItem and path for queried item
		fs_item = find_fsitem(name, p);
		if (!get_path_for_fsitem(fs_item))
			return bdNamErr;
	}
	D(bug("  path %s\n", full_path));

	// Get stats
	struct stat st;
	if (stat(full_path, &st) < 0) {
		if (errno == ENOENT || errno == ENOTDIR)
			retire_fsitem(fs_item);
		return (dir_index < 0) ? (int16)dirNFErr : errno2oserr();
	}
	if (dir_index < 0 && !S_ISDIR(st.st_mode))
		return dirNFErr;

	// Fill in struct from fs_item and stats
	if (dir_index != 0 && ReadMacInt32(pb + ioNamePtr))
		cstr2pstr((char *)Mac2HostAddr(ReadMacInt32(pb + ioNamePtr)), fs_item->guest_name);
	WriteMacInt16(pb + ioFRefNum, 0);
	WriteMacInt8(pb + ioFlAttrib, (S_ISDIR(st.st_mode) ? faIsDir : 0) | (access(full_path, W_OK) == 0 ? 0 : faLocked));
	WriteMacInt8(pb + ioACUser, 0);
	WriteMacInt32(pb + ioDirID, fs_item->id);
	WriteMacInt32(pb + ioFlParID, fs_item->parent_id);
	WriteMacInt32(pb + ioFlCrDat, 0);
	time_t mtime = st.st_mtime;
	if (fs_item->id == ROOT_ID) {
		// The root's listing includes .macos, so changes there count too
		char finder_dir[MAX_PATH_LENGTH];
		struct stat fst;
		if (make_root_path(finder_dir, NULL, EXTFS_MACOS_DIR) && stat(finder_dir, &fst) == 0 && fst.st_mtime > mtime)
			mtime = fst.st_mtime;
		// The newer of two dates can stay the same when a host program backdates
		// the root folder, and the Finder would then not list it again
		mtime = std::max(mtime, vol->root_changed);
	}
	if (S_ISDIR(st.st_mode) && !fs_item->watched) {
		fs_item->watched = true;
		fs_item->seen = st.st_mtim;
	}
	bool cached = true;
	if (mtime > fs_item->mtime) {
		fs_item->mtime = mtime;
		cached = false;
	}
	WriteMacInt32(pb + ioFlMdDat, TimeToMacTime(mtime));
	WriteMacInt32(pb + ioFlBkDat, 0);

	get_finfo(full_path, pb + ioFlFndrInfo, pb + ioFlXFndrInfo, S_ISDIR(st.st_mode));

	if (S_ISDIR(st.st_mode)) {

		// Determine number of files in directory (cached)
		int count;
		if (cached)
			count = fs_item->cache_dircount;
		else {
			count = 0;
			for_each_mac_entry(full_path, fs_item->id == ROOT_ID, [&](const char *) { count++; return true; });
			fs_item->cache_dircount = count;
		}
		WriteMacInt16(pb + ioDrNmFls, count);
	} else {
		WriteMacInt16(pb + ioFlStBlk, 0);
		uint32 file_size = mac_file_size(st.st_size);
		WriteMacInt32(pb + ioFlLgLen, file_size);
		WriteMacInt32(pb + ioFlPyLen, (file_size | (AL_BLK_SIZE - 1)) + 1);
		WriteMacInt16(pb + ioFlRStBlk, 0);
		uint32 rf_size = mac_file_size(get_rfork_size(full_path));
		WriteMacInt32(pb + ioFlRLgLen, rf_size);
		WriteMacInt32(pb + ioFlRPyLen, (rf_size | (AL_BLK_SIZE - 1)) + 1);
		WriteMacInt32(pb + ioFlClpSiz, 0);
	}
	return noErr;
}

// Set file/directory attributes
static int16 fs_set_cat_info(uint32 pb)
{
	D(bug(" fs_set_cat_info(%08x), vRefNum %d, name %.31s, idx %d, dirID %d\n", pb, ReadMacInt16(pb + ioVRefNum), Mac2HostAddr(ReadMacInt32(pb + ioNamePtr) + 1), ReadMacInt16(pb + ioFDirIndex), ReadMacInt32(pb + ioDirID)));

	// Find FSItem for given file/dir
	FSItem *fs_item;
	int16 result = get_item_and_path(pb, ReadMacInt32(pb + ioDirID), fs_item);
	if (result != noErr)
		return result;

	// Get stats
	struct stat st;
	if (stat(full_path, &st) < 0)
		return errno2oserr();

	// Set Finder info
	set_finfo(full_path, pb + ioFlFndrInfo, pb + ioFlXFndrInfo, S_ISDIR(st.st_mode));

	//!! times
	return noErr;
}

static int16 fs_make_fsspec(uint32 pb, uint32 dirID, uint32 vcb)
{
	uint32 spec = ReadMacInt32(pb + ioMisc);
	if (spec == 0)
		return paramErr;
	Mac_memset(spec, 0, SIZEOF_FSSpec);

	uint32 name_ptr = ReadMacInt32(pb + ioNamePtr);
	uint8 plen = name_ptr ? ReadMacInt8(name_ptr) : 0;
	bool dir_target = (plen == 0 || ReadMacInt8(name_ptr + plen) == ':');

	FSItem *fs_item = NULL;
	int16 result = get_item_and_path(pb, dirID, fs_item);
	if (result != noErr)
		return result;
	if (fs_item == NULL || fs_item->id < ROOT_ID || (fs_item->parent_id == ROOT_PARENT_ID && fs_item->id != ROOT_ID)) {
		retire_fsitem(fs_item);
		return dirNFErr;
	}

	int16 vol_ref_num = vcb ? (int16)ReadMacInt16(vcb + vcbVRefNum) : 0;
	struct stat st;
	if (stat(full_path, &st) == 0) {
		if (dir_target && !S_ISDIR(st.st_mode))
			return dirNFErr;
		WriteMacInt16(spec + fsSpecVRefNum, vol_ref_num);
		WriteMacInt32(spec + fsSpecParID, fs_item->parent_id);
		cstr2pstr((char *)Mac2HostAddr(spec + fsSpecName), fs_item->guest_name);
		return noErr;
	}
	if (errno != ENOENT && errno != ENOTDIR)
		return errno2oserr();

	FSItem *parent_item = fs_item->parent;
	char leaf[32];
	strcpy(leaf, fs_item->guest_name);
	retire_fsitem(fs_item);
	for (bool check_leaf_parent = !dir_target; parent_item != NULL && parent_item->id >= ROOT_ID; check_leaf_parent = false) {
		if (!get_path_for_fsitem(parent_item))
			return bdNamErr;
		if (stat(full_path, &st) == 0) {
			if (check_leaf_parent && S_ISDIR(st.st_mode)) {
				WriteMacInt16(spec + fsSpecVRefNum, vol_ref_num);
				WriteMacInt32(spec + fsSpecParID, parent_item->id);
				cstr2pstr((char *)Mac2HostAddr(spec + fsSpecName), leaf);
				return fnfErr;
			}
			break;
		}
		if (parent_item->id <= ROOT_ID || (errno != ENOENT && errno != ENOTDIR))
			break;
		FSItem *anc = parent_item->parent;
		retire_fsitem(parent_item);
		parent_item = anc;
	}
	return dirNFErr;
}

// Open file
static int16 fs_open(uint32 pb, uint32 dirID, uint32 vcb, bool resource_fork)
{
	D(bug(" fs_open(%08x), %s, vRefNum %d, name %.31s, dirID %d, perm %d\n", pb, resource_fork ? "rsrc" : "data", ReadMacInt16(pb + ioVRefNum), Mac2HostAddr(ReadMacInt32(pb + ioNamePtr) + 1), dirID, ReadMacInt8(pb + ioPermssn)));
	M68kRegisters r;

	// Find FSItem for given file
	FSItem *fs_item;
	int16 result = get_item_and_path(pb, dirID, fs_item);
	if (result != noErr)
		return result;

	// Convert ioPermssn to open() flag
	int flag = 0;
	bool write_ok = (access(full_path, W_OK) == 0);
	switch (ReadMacInt8(pb + ioPermssn)) {
		case fsCurPerm:		// Whatever is currently allowed
			if (write_ok)
				flag = O_RDWR;
			else
				flag = O_RDONLY;
			break;
		case fsRdPerm:		// Exclusive read
			flag = O_RDONLY;
			break;
		case fsWrPerm:		// Exclusive write
			flag = O_WRONLY;
			break;
		case fsRdWrPerm:	// Exclusive read/write
		case fsRdWrShPerm:	// Shared read/write
		default:
			flag = O_RDWR;
			break;
	}

	// Try to open and stat the file
	int fd = -1;
	struct stat st;
	if (resource_fork) {
		if (access(full_path, F_OK))
			return fnfErr;
		fd = open_rfork(full_path, flag);
		if (fd >= 0) {
			if (fstat(fd, &st) < 0) {
				close(fd);
				return errno2oserr();
			}
		} else {	// Resource fork not supported, silently ignore it ("pseudo" resource fork)
			st.st_size = 0;
			st.st_mode = 0;
		}
	} else {
		fd = open(full_path, flag);
		if (fd < 0)
			return errno2oserr();
		if (fstat(fd, &st) < 0) {
			close(fd);
			return errno2oserr();
		}
	}

	// Opening a file that is too big would quietly give the Mac only part of it
	if (st.st_size > (off_t)MAX_FILE_SIZE) {
		close(fd);
		return permErr;
	}

	// File open, allocate FCB
	D(bug("  allocating FCB\n"));
	r.a[0] = pb + ioRefNum;
	r.a[1] = fs_data + fsReturn;
	Execute68k(fs_data + fsAllocateFCB, &r);
	uint32 fcb = ReadMacInt32(fs_data + fsReturn);
	D(bug("  UTAllocateFCB() returned %d, fRefNum %d, fcb %08x\n", r.d[0], ReadMacInt16(pb + ioRefNum), fcb));
	if (r.d[0] & 0xffff) {
		close(fd);
		return (int16)r.d[0];
	}

	// Initialize FCB, fd is stored in fcbCatPos
	WriteMacInt32(fcb + fcbFlNm, fs_item->id);
	WriteMacInt8(fcb + fcbFlags, ((flag == O_WRONLY || flag == O_RDWR) ? fcbWriteMask : 0) | (resource_fork ? fcbResourceMask : 0) | (write_ok ? 0 : fcbFileLockedMask));
	uint32 file_size = (uint32) st.st_size;
	WriteMacInt32(fcb + fcbEOF, file_size);
	WriteMacInt32(fcb + fcbPLen, (file_size | (AL_BLK_SIZE - 1)) + 1);
	WriteMacInt32(fcb + fcbCrPs, 0);
	WriteMacInt32(fcb + fcbVPtr, vcb);
	WriteMacInt32(fcb + fcbClmpSize, CLUMP_SIZE);

	get_finfo(full_path, fs_data + fsPB, 0, false);
	WriteMacInt32(fcb + fcbFType, ReadMacInt32(fs_data + fsPB + fdType));

	WriteMacInt32(fcb + fcbCatPos, fd);
	WriteMacInt32(fcb + fcbDirID, fs_item->parent_id);
	cstr2pstr((char *)Mac2HostAddr(fcb + fcbCName), fs_item->guest_name);
	return noErr;
}

// Close file
static int16 fs_close(uint32 pb)
{
	D(bug(" fs_close(%08x), refNum %d\n", pb, ReadMacInt16(pb + ioRefNum)));
	M68kRegisters r;

	// Find FCB and fd for file
	uint32 fcb = find_fcb(ReadMacInt16(pb + ioRefNum));
	if (fcb == 0)
		return rfNumErr;
	if (ReadMacInt32(fcb + fcbFlNm) == 0)
		return fnOpnErr;
	int fd = ReadMacInt32(fcb + fcbCatPos);

	// Close file
	if (ReadMacInt8(fcb + fcbFlags) & fcbResourceMask) {
		SharedVolume *v = find_volume_by_vcb(ReadMacInt32(fcb + fcbVPtr));
		if (v)
			vol = v;
		FSItem *item = find_fsitem_by_id(ReadMacInt32(fcb + fcbFlNm));
		if (item && get_path_for_fsitem(item))
			close_rfork(full_path, fd);
		else if (item)
			close(fd);
	} else {
		// MacOS (e.g. its B-tree Manager) can lengthen a file by writing the
		// FCB directly, which HFS saves on close. Our own values always have
		// PLen following from EOF, so a file the host shortened is left alone
		uint32 eof = ReadMacInt32(fcb + fcbEOF);
		struct stat st;
		if ((ReadMacInt8(fcb + fcbFlags) & fcbWriteMask) && eof <= MAX_FILE_SIZE
		 && ReadMacInt32(fcb + fcbPLen) != (eof | (AL_BLK_SIZE - 1)) + 1
		 && fstat(fd, &st) == 0 && (off_t)eof > st.st_size
		 && ftruncate(fd, eof) < 0) {
			D(bug("  cannot extend file to %u bytes\n", eof));
		}
		close(fd);
	}
	WriteMacInt32(fcb + fcbCatPos, (uint32)-1);

	// Release FCB
	D(bug("  releasing FCB\n"));
	r.d[0] = ReadMacInt16(pb + ioRefNum);
	Execute68k(fs_data + fsReleaseFCB, &r);
	D(bug("  UTReleaseFCB() returned %d\n", r.d[0]));
	return (int16)r.d[0];
}

// Query information about FCB (FCBPBRec)
static int16 fs_get_fcb_info(uint32 pb, uint32 vcb)
{
	D(bug(" fs_get_fcb_info(%08x), vRefNum %d, refNum %d, idx %d\n", pb, ReadMacInt16(pb + ioVRefNum), ReadMacInt16(pb + ioRefNum), ReadMacInt16(pb + ioFCBIndx)));
	M68kRegisters r;

	uint32 fcb = 0;
	if (ReadMacInt16(pb + ioFCBIndx) == 0) {	// Get information about single file

		// Find FCB for file
		fcb = find_fcb(ReadMacInt16(pb + ioRefNum));

	} else {					// Get information about file specified by index

		// Find FCB by index
		WriteMacInt16(pb + ioRefNum, 0);
		for (int i=0; i<(int)ReadMacInt16(pb + ioFCBIndx); i++) {
			D(bug("  indexing FCBs\n"));
			r.a[0] = vcb;
			r.a[1] = pb + ioRefNum;
			r.a[2] = fs_data + fsReturn;
			Execute68k(fs_data + fsIndexFCB, &r);
			fcb = ReadMacInt32(fs_data + fsReturn);
			D(bug("  UTIndexFCB() returned %d, fcb %08x\n", r.d[0], fcb));
			if (r.d[0] & 0xffff)
				return (int16)r.d[0];
		}
	}
	if (fcb == 0)
		return rfNumErr;

	// Copy information from FCB
	if (ReadMacInt32(pb + ioNamePtr))
		pstrcpy((char *)Mac2HostAddr(ReadMacInt32(pb + ioNamePtr)), (char *)Mac2HostAddr(fcb + fcbCName));
	WriteMacInt32(pb + ioFCBFlNm, ReadMacInt32(fcb + fcbFlNm));
	WriteMacInt8(pb + ioFCBFlags, ReadMacInt8(fcb + fcbFlags));
	WriteMacInt16(pb + ioFCBStBlk, ReadMacInt16(fcb + fcbSBlk));
	WriteMacInt32(pb + ioFCBEOF, ReadMacInt32(fcb + fcbEOF));
	WriteMacInt32(pb + ioFCBPLen, ReadMacInt32(fcb + fcbPLen));
	WriteMacInt32(pb + ioFCBCrPs, ReadMacInt32(fcb + fcbCrPs));
	WriteMacInt16(pb + ioFCBVRefNum, ReadMacInt16(ReadMacInt32(fcb + fcbVPtr) + vcbVRefNum));
	WriteMacInt32(pb + ioFCBClpSiz, ReadMacInt32(fcb + fcbClmpSize));
	WriteMacInt32(pb + ioFCBParID, ReadMacInt32(fcb + fcbDirID));
	return noErr;
}

// Obtain logical size of an open file
static int16 fs_get_eof(uint32 pb)
{
	D(bug(" fs_get_eof(%08x), refNum %d\n", pb, ReadMacInt16(pb + ioRefNum)));
	M68kRegisters r;

	// Find FCB and fd for file
	uint32 fcb = find_fcb(ReadMacInt16(pb + ioRefNum));
	if (fcb == 0)
		return rfNumErr;
	if (ReadMacInt32(fcb + fcbFlNm) == 0)
		return fnOpnErr;
	int fd = ReadMacInt32(fcb + fcbCatPos);
	if (fd < 0) {
		if (ReadMacInt8(fcb + fcbFlags) & fcbResourceMask) {	// "pseudo" resource fork
			WriteMacInt32(pb + ioMisc, 0);
			return noErr;
		} else
			return fnOpnErr;
	}

	// Get file size
	struct stat st;
	if (fstat(fd, &st) < 0)
		return errno2oserr();

	// Adjust FCBs
	uint32 file_size = mac_file_size(st.st_size);
	WriteMacInt32(fcb + fcbEOF, file_size);
	WriteMacInt32(fcb + fcbPLen, (file_size | (AL_BLK_SIZE - 1)) + 1);
	WriteMacInt32(pb + ioMisc, file_size);
	D(bug("  adjusting FCBs\n"));
	r.d[0] = ReadMacInt16(pb + ioRefNum);
	Execute68k(fs_data + fsAdjustEOF, &r);
	D(bug("  UTAdjustEOF() returned %d\n", r.d[0]));
	return noErr;
}

// Truncate file
static int16 fs_set_eof(uint32 pb)
{
	D(bug(" fs_set_eof(%08x), refNum %d, size %d\n", pb, ReadMacInt16(pb + ioRefNum), ReadMacInt32(pb + ioMisc)));
	M68kRegisters r;

	// Find FCB and fd for file
	uint32 fcb = find_fcb(ReadMacInt16(pb + ioRefNum));
	if (fcb == 0)
		return rfNumErr;
	if (ReadMacInt32(fcb + fcbFlNm) == 0)
		return fnOpnErr;
	int fd = ReadMacInt32(fcb + fcbCatPos);
	if (fd < 0) {
		if (ReadMacInt8(fcb + fcbFlags) & fcbResourceMask)	// "pseudo" resource fork
			return noErr;
		else
			return fnOpnErr;
	}

	// Truncate file
	uint32 size = ReadMacInt32(pb + ioMisc);
	if (ftruncate(fd, size) < 0)
		return errno2oserr();

	// Adjust FCBs
	WriteMacInt32(fcb + fcbEOF, size);
	WriteMacInt32(fcb + fcbPLen, (size | (AL_BLK_SIZE - 1)) + 1);
	D(bug("  adjusting FCBs\n"));
	r.d[0] = ReadMacInt16(pb + ioRefNum);
	Execute68k(fs_data + fsAdjustEOF, &r);
	D(bug("  UTAdjustEOF() returned %d\n", r.d[0]));
	return noErr;
}

// Query current file position
static int16 fs_get_fpos(uint32 pb)
{
	D(bug(" fs_get_fpos(%08x), refNum %d\n", pb, ReadMacInt16(pb + ioRefNum)));

	WriteMacInt32(pb + ioReqCount, 0);
	WriteMacInt32(pb + ioActCount, 0);
	WriteMacInt16(pb + ioPosMode, 0);

	// Find FCB and fd for file
	uint32 fcb = find_fcb(ReadMacInt16(pb + ioRefNum));
	if (fcb == 0)
		return rfNumErr;
	if (ReadMacInt32(fcb + fcbFlNm) == 0)
		return fnOpnErr;
	int fd = ReadMacInt32(fcb + fcbCatPos);
	if (fd < 0) {
		if (ReadMacInt8(fcb + fcbFlags) & fcbResourceMask) {	// "pseudo" resource fork
			WriteMacInt32(pb + ioPosOffset, 0);
			return noErr;
		} else
			return fnOpnErr;
	}

	// Get file position
	uint32 pos = (uint32) lseek(fd, 0, SEEK_CUR);
	WriteMacInt32(fcb + fcbCrPs, pos);
	WriteMacInt32(pb + ioPosOffset, pos);
	return noErr;
}

// Set current file position
static int16 fs_set_fpos(uint32 pb)
{
	D(bug(" fs_set_fpos(%08x), refNum %d, posMode %d, offset %d\n", pb, ReadMacInt16(pb + ioRefNum), ReadMacInt16(pb + ioPosMode), ReadMacInt32(pb + ioPosOffset)));

	// Find FCB and fd for file
	uint32 fcb = find_fcb(ReadMacInt16(pb + ioRefNum));
	if (fcb == 0)
		return rfNumErr;
	if (ReadMacInt32(fcb + fcbFlNm) == 0)
		return fnOpnErr;
	int fd = ReadMacInt32(fcb + fcbCatPos);
	if (fd < 0) {
		if (ReadMacInt8(fcb + fcbFlags) & fcbResourceMask) {	// "pseudo" resource fork
			WriteMacInt32(pb + ioPosOffset, 0);
			return noErr;
		} else
			return fnOpnErr;
	}

	// Set file position
	switch (ReadMacInt16(pb + ioPosMode) & 3) {
		case fsFromStart:
			if (lseek(fd, ReadMacInt32(pb + ioPosOffset), SEEK_SET) < 0)
				return posErr;
			break;
		case fsFromLEOF:
			if (lseek(fd, (int32)ReadMacInt32(pb + ioPosOffset), SEEK_END) < 0)
				return posErr;
			break;
		case fsFromMark:
			if (lseek(fd, (int32)ReadMacInt32(pb + ioPosOffset), SEEK_CUR) < 0)
				return posErr;
			break;
		default:
			break;
	}
	uint32 pos = (uint32) lseek(fd, 0, SEEK_CUR);
	WriteMacInt32(fcb + fcbCrPs, pos);
	WriteMacInt32(pb + ioPosOffset, pos);
	return noErr;
}

// Read from file
static int16 fs_read(uint32 pb)
{
	D(bug(" fs_read(%08x), refNum %d, buffer %08x, count %d, posMode %d, posOffset %d\n", pb, ReadMacInt16(pb + ioRefNum), ReadMacInt32(pb + ioBuffer), ReadMacInt32(pb + ioReqCount), ReadMacInt16(pb + ioPosMode), ReadMacInt32(pb + ioPosOffset)));

	// Check parameters
	if ((int32)ReadMacInt32(pb + ioReqCount) < 0)
		return paramErr;
	// The buffer: RAM or a frame buffer
	if (ReadMacInt32(pb + ioReqCount) > 0 && !MacBufferOK(ReadMacInt32(pb + ioBuffer), ReadMacInt32(pb + ioReqCount)))
		return paramErr;

	// Find FCB and fd for file
	uint32 fcb = find_fcb(ReadMacInt16(pb + ioRefNum));
	if (fcb == 0)
		return rfNumErr;
	if (ReadMacInt32(fcb + fcbFlNm) == 0)
		return fnOpnErr;
	int fd = ReadMacInt32(fcb + fcbCatPos);
	if (fd < 0) {
		if (ReadMacInt8(fcb + fcbFlags) & fcbResourceMask) {	// "pseudo" resource fork
			WriteMacInt32(pb + ioActCount, 0);
			return eofErr;
		} else
			return fnOpnErr;
	}

	// Seek
	switch (ReadMacInt16(pb + ioPosMode) & 3) {
		case fsFromStart:
			if (lseek(fd, ReadMacInt32(pb + ioPosOffset), SEEK_SET) < 0)
				return posErr;
			break;
		case fsFromLEOF:
			if (lseek(fd, (int32)ReadMacInt32(pb + ioPosOffset), SEEK_END) < 0)
				return posErr;
			break;
		case fsFromMark:
			if (lseek(fd, (int32)ReadMacInt32(pb + ioPosOffset), SEEK_CUR) < 0)
				return posErr;
			break;
	}

	// Read
	ssize_t actual = extfs_read(fd, Mac2HostAddr(ReadMacInt32(pb + ioBuffer)), ReadMacInt32(pb + ioReqCount));
	int16 read_err = errno2oserr();
	D(bug("  actual %zd\n", actual));
	WriteMacInt32(pb + ioActCount, actual >= 0 ? actual : 0);
	uint32 pos = (uint32) lseek(fd, 0, SEEK_CUR);
	WriteMacInt32(fcb + fcbCrPs, pos);
	WriteMacInt32(pb + ioPosOffset, pos);
	if (actual != (ssize_t)ReadMacInt32(pb + ioReqCount))
		return actual < 0 ? read_err : (int16)eofErr;
	else
		return noErr;
}

// Write to file
static int16 fs_write(uint32 pb)
{
	D(bug(" fs_write(%08x), refNum %d, buffer %08x, count %d, posMode %d, posOffset %d\n", pb, ReadMacInt16(pb + ioRefNum), ReadMacInt32(pb + ioBuffer), ReadMacInt32(pb + ioReqCount), ReadMacInt16(pb + ioPosMode), ReadMacInt32(pb + ioPosOffset)));

	// Check parameters
	if ((int32)ReadMacInt32(pb + ioReqCount) < 0)
		return paramErr;
	// The buffer: RAM or a frame buffer, or ROM to write from
	if (ReadMacInt32(pb + ioReqCount) > 0 && !MacSourceOK(ReadMacInt32(pb + ioBuffer), ReadMacInt32(pb + ioReqCount)))
		return paramErr;

	// Find FCB and fd for file
	uint32 fcb = find_fcb(ReadMacInt16(pb + ioRefNum));
	if (fcb == 0)
		return rfNumErr;
	if (ReadMacInt32(fcb + fcbFlNm) == 0)
		return fnOpnErr;
	int fd = ReadMacInt32(fcb + fcbCatPos);
	if (fd < 0) {
		if (ReadMacInt8(fcb + fcbFlags) & fcbResourceMask) {	// "pseudo" resource fork
			WriteMacInt32(pb + ioActCount, ReadMacInt32(pb + ioReqCount));
			return noErr;
		} else
			return fnOpnErr;
	}

	// Seek
	switch (ReadMacInt16(pb + ioPosMode) & 3) {
		case fsFromStart:
			if (lseek(fd, ReadMacInt32(pb + ioPosOffset), SEEK_SET) < 0)
				return posErr;
			break;
		case fsFromLEOF:
			if (lseek(fd, (int32)ReadMacInt32(pb + ioPosOffset), SEEK_END) < 0)
				return posErr;
			break;
		case fsFromMark:
			if (lseek(fd, (int32)ReadMacInt32(pb + ioPosOffset), SEEK_CUR) < 0)
				return posErr;
			break;
	}

	// Write
	ssize_t actual = extfs_write(fd, Mac2HostAddr(ReadMacInt32(pb + ioBuffer)), ReadMacInt32(pb + ioReqCount));
	int16 write_err = errno2oserr();
	D(bug("  actual %zd\n", actual));
	WriteMacInt32(pb + ioActCount, actual >= 0 ? actual : 0);
	uint32 pos = (uint32) lseek(fd, 0, SEEK_CUR);
	WriteMacInt32(fcb + fcbCrPs, pos);
	WriteMacInt32(pb + ioPosOffset, pos);
	if (actual != (ssize_t)ReadMacInt32(pb + ioReqCount))
		return write_err;
	else
		return noErr;
}

// Create file
static int16 fs_create(uint32 pb, uint32 dirID)
{
	D(bug(" fs_create(%08x), vRefNum %d, name %.31s, dirID %d\n", pb, ReadMacInt16(pb + ioVRefNum), Mac2HostAddr(ReadMacInt32(pb + ioNamePtr) + 1), dirID));

	// Find FSItem for given file
	FSItem *fs_item;
	int16 result = get_item_and_path(pb, dirID, fs_item);
	if (result != noErr)
		return result;

	// Does the file already exist?
	if (access(full_path, F_OK) == 0)
		return dupFNErr;

	// Create file
	int fd = creat(full_path, 0666);
	if (fd < 0)
		return errno2oserr();
	else {
		close(fd);
		return noErr;
	}
}

// Create directory
static int16 fs_dir_create(uint32 pb)
{
	D(bug(" fs_dir_create(%08x), vRefNum %d, name %.31s, dirID %d\n", pb, ReadMacInt16(pb + ioVRefNum), Mac2HostAddr(ReadMacInt32(pb + ioNamePtr) + 1), ReadMacInt32(pb + ioDirID)));

	// Find FSItem for given directory
	FSItem *fs_item;
	int16 result = get_item_and_path(pb, ReadMacInt32(pb + ioDirID), fs_item);
	if (result != noErr)
		return result;

	// Does the directory already exist?
	if (access(full_path, F_OK) == 0)
		return dupFNErr;

	// Create directory
	if (mkdir(full_path, 0777) < 0)
		return errno2oserr();
	else {
		WriteMacInt32(pb + ioDirID, fs_item->id);
		return noErr;
	}
}

// Delete file/directory
static int16 fs_delete(uint32 pb, uint32 dirID)
{
	D(bug(" fs_delete(%08x), vRefNum %d, name %.31s, dirID %d\n", pb, ReadMacInt16(pb + ioVRefNum), Mac2HostAddr(ReadMacInt32(pb + ioNamePtr) + 1), dirID));

	// Find FSItem for given file/dir
	FSItem *fs_item;
	int16 result = get_item_and_path(pb, dirID, fs_item);
	if (result != noErr)
		return result;

	// Delete file
	if (!extfs_remove(full_path))
		return errno2oserr();
	open_desktop();
	vol->desktop.path_removed(relative_path(full_path));
	retire_fsitem(fs_item);
	return noErr;
}

// Rename file/directory
static int16 fs_rename(uint32 pb, uint32 dirID)
{
	D(bug(" fs_rename(%08x), vRefNum %d, name %.31s, dirID %d, new name %.31s\n", pb, ReadMacInt16(pb + ioVRefNum), Mac2HostAddr(ReadMacInt32(pb + ioNamePtr) + 1), dirID, Mac2HostAddr(ReadMacInt32(pb + ioMisc) + 1)));

	// Find path of given file/dir
	FSItem *fs_item;
	int16 result = get_item_and_path(pb, dirID, fs_item);
	if (result != noErr)
		return result;

	// Save path of existing item
	char old_path[MAX_PATH_LENGTH];
	strcpy(old_path, full_path);

	// Find path for new name
	Mac2Mac_memcpy(fs_data + fsPB, pb, SIZEOF_IOParam);
	WriteMacInt32(fs_data + fsPB + ioNamePtr, ReadMacInt32(pb + ioMisc));
	FSItem *new_item;
	result = get_item_and_path(fs_data + fsPB, dirID, new_item);
	if (result != noErr)
		return result;

	// Does the new name already exist?
	if (access(full_path, F_OK) == 0)
		return dupFNErr;

	// Rename item
	D(bug("  renaming %s -> %s\n", old_path, full_path));
	if (!extfs_rename(old_path, full_path))
		return errno2oserr();
	else {
		open_desktop();
		vol->desktop.path_renamed(relative_path(old_path), relative_path(full_path));
		// The ID of the old file/dir has to stay the same
		swap_identities(fs_item, new_item);
		return noErr;
	}
}

// Move file/directory (CMovePBRec)
static int16 fs_cat_move(uint32 pb)
{
	D(bug(" fs_cat_move(%08x), vRefNum %d, name %.31s, dirID %d, new name %.31s, new dirID %d\n", pb, ReadMacInt16(pb + ioVRefNum), Mac2HostAddr(ReadMacInt32(pb + ioNamePtr) + 1), ReadMacInt32(pb + ioDirID), Mac2HostAddr(ReadMacInt32(pb + ioNewName) + 1), ReadMacInt32(pb + ioNewDirID)));

	// Find path of given file/dir
	FSItem *fs_item;
	int16 result = get_item_and_path(pb, ReadMacInt32(pb + ioDirID), fs_item);
	if (result != noErr)
		return result;

	// Save path of existing item
	char old_path[MAX_PATH_LENGTH];
	strcpy(old_path, full_path);

	// Find path for new directory
	Mac2Mac_memcpy(fs_data + fsPB, pb, SIZEOF_IOParam);
	WriteMacInt32(fs_data + fsPB + ioNamePtr, ReadMacInt32(pb + ioNewName));
	FSItem *new_dir_item;
	result = get_item_and_path(fs_data + fsPB, ReadMacInt32(pb + ioNewDirID), new_dir_item);
	if (result != noErr)
		return result;

	// Path of the item in its new directory
	FSItem *new_item = find_fsitem(fs_item->name, new_dir_item);
	if (!get_path_for_fsitem(new_item))
		return bdNamErr;

	// Does the new name already exist?
	if (access(full_path, F_OK) == 0)
		return dupFNErr;

	// Move item
	D(bug("  moving %s -> %s\n", old_path, full_path));
	if (!extfs_rename(old_path, full_path))
		return errno2oserr();
	else {
		open_desktop();
		vol->desktop.path_renamed(relative_path(old_path), relative_path(full_path));
		// The ID of the old file/dir has to stay the same
		swap_identities(fs_item, new_item);
		return noErr;
	}
}

// Open working directory (WDParam)
static int16 fs_open_wd(uint32 pb)
{
	D(bug(" fs_open_wd(%08x), vRefNum %d, name %.31s, dirID %d\n", pb, ReadMacInt16(pb + ioVRefNum), Mac2HostAddr(ReadMacInt32(pb + ioNamePtr) + 1), ReadMacInt32(pb + ioWDDirID)));
	M68kRegisters r;

	// Allocate WDCB
	D(bug("  allocating WDCB\n"));
	r.a[0] = pb;
	Execute68k(fs_data + fsAllocateWDCB, &r);
	D(bug("  UTAllocateWDCB returned %d, refNum is %d\n", r.d[0], ReadMacInt16(pb + ioVRefNum)));
	return (int16)r.d[0];
}

// Close working directory (WDParam)
static int16 fs_close_wd(uint32 pb)
{
	D(bug(" fs_close_wd(%08x), vRefNum %d\n", pb, ReadMacInt16(pb + ioVRefNum)));
	M68kRegisters r;

	// Release WDCB
	D(bug("  releasing WDCB\n"));
	r.d[0] = ReadMacInt16(pb + ioVRefNum);
	Execute68k(fs_data + fsReleaseWDCB, &r);
	D(bug("  UTReleaseWDCB returned %d\n", r.d[0]));
	return (int16)r.d[0];
}

// Query information about working directory (WDParam)
static int16 fs_get_wd_info(uint32 pb, uint32 vcb)
{
	D(bug(" fs_get_wd_info(%08x), vRefNum %d, idx %d, procID %d\n", pb, ReadMacInt16(pb + ioVRefNum), ReadMacInt16(pb + ioWDIndex), ReadMacInt32(pb + ioWDProcID)));
	M68kRegisters r;

	// Querying volume?
	if (ReadMacInt16(pb + ioWDIndex) == 0 && ReadMacInt16(pb + ioVRefNum) == ReadMacInt16(vcb + vcbVRefNum)) {
		WriteMacInt32(pb + ioWDProcID, 0);
		WriteMacInt16(pb + ioWDVRefNum, ReadMacInt16(vcb + vcbVRefNum));
		if (ReadMacInt32(pb + ioNamePtr))
			Mac2Mac_memcpy(ReadMacInt32(pb + ioNamePtr), vcb + vcbVN, 28);
		WriteMacInt32(pb + ioWDDirID, ROOT_ID);
		return noErr;
	}

	// Resolve WDCB
	D(bug("  resolving WDCB\n"));
	r.d[0] = ReadMacInt32(pb + ioWDProcID);
	r.d[1] = ReadMacInt16(pb + ioWDIndex);
	r.d[2] = ReadMacInt16(pb + ioVRefNum);
	r.a[0] = fs_data + fsReturn;
	Execute68k(fs_data + fsResolveWDCB, &r);
	uint32 wdcb = ReadMacInt32(fs_data + fsReturn);
	D(bug("  UTResolveWDCB() returned %d, dirID %d\n", r.d[0], ReadMacInt32(wdcb + wdDirID)));
	if (r.d[0] & 0xffff)
		return (int16)r.d[0];

	// Return information
	WriteMacInt32(pb + ioWDProcID, ReadMacInt32(wdcb + wdProcID));
	WriteMacInt16(pb + ioWDVRefNum, ReadMacInt16(ReadMacInt32(wdcb + wdVCBPtr) + vcbVRefNum));
	if (ReadMacInt32(pb + ioNamePtr))
		Mac2Mac_memcpy(ReadMacInt32(pb + ioNamePtr), ReadMacInt32(wdcb + wdVCBPtr) + vcbVN, 28);
	WriteMacInt32(pb + ioWDDirID, ReadMacInt32(wdcb + wdDirID));
	return noErr;
}

// Calls that look up files or describe a volume, and so need to know which one
static bool needs_volume(uint16 trapWord)
{
	switch (trapWord) {
		case kFSMOpen: case kFSMOpenDF: case kFSMOpenRF: case kFSMCreate: case kFSMDelete:
		case kFSMRename: case kFSMGetFileInfo: case kFSMSetFileInfo: case kFSMGetCatInfo:
		case kFSMSetCatInfo: case kFSMCatMove: case kFSMDirCreate: case kFSMMakeFSSpec:
		case kFSMGetVolInfo: case kFSMSetVol: case kFSMUnmountVol: case kFSMGetWDInfo:
		case kFSMDTGetPath: case kFSMDTOpenInform: case kFSMDTDelete:
			return true;
		default:
			return false;
	}
}

// Main dispatch routine
int16 ExtFSHFS(uint32 vcb, uint16 selectCode, uint32 paramBlock, [[maybe_unused]] uint32 globalsPtr, [[maybe_unused]] int16 fsid)
{
	uint16 trapWord = selectCode & 0xf0ff;
	bool hfs = (selectCode & kHFSMask) != 0;

	SharedVolume *v = find_volume_by_vcb(vcb);
	if (v == NULL && num_volumes == 1)
		v = volumes;
	if (v != NULL)
		vol = v;
	else if (needs_volume(trapWord))
		return extFSErr;

	switch (trapWord) {
		case kFSMOpen:
			return fs_open(paramBlock, hfs ? ReadMacInt32(paramBlock + ioDirID) : 0, vcb, false);

		case kFSMOpenDF: {
			// Mac OS 9's FSM strips kHFSMask from selectCode on kFSMOpenDF, so also check ioTrap
			bool open_hfs = ((selectCode | ReadMacInt16(paramBlock + ioTrap)) & kHFSMask) != 0;
			return fs_open(paramBlock, open_hfs ? ReadMacInt32(paramBlock + ioDirID) : 0, vcb, false);
		}

		case kFSMClose:
			return fs_close(paramBlock);

		case kFSMRead:
			return fs_read(paramBlock);

		case kFSMWrite:
			return fs_write(paramBlock);

		case kFSMGetVolInfo:
			return fs_get_vol_info(paramBlock, hfs, vcb);

		case kFSMCreate:
			return fs_create(paramBlock, hfs ? ReadMacInt32(paramBlock + ioDirID) : 0);

		case kFSMDelete:
			return fs_delete(paramBlock, hfs ? ReadMacInt32(paramBlock + ioDirID) : 0);

		case kFSMOpenRF:
			return fs_open(paramBlock, hfs ? ReadMacInt32(paramBlock + ioDirID) : 0, vcb, true);

		case kFSMRename:
			return fs_rename(paramBlock, hfs ? ReadMacInt32(paramBlock + ioDirID) : 0);

		case kFSMGetFileInfo:
			return fs_get_file_info(paramBlock, hfs ? ReadMacInt32(paramBlock + ioDirID) : 0);

		case kFSMSetFileInfo:
			return fs_set_file_info(paramBlock, hfs ? ReadMacInt32(paramBlock + ioDirID) : 0);

		case kFSMUnmountVol:
			return fs_unmount_vol(vcb);

		case kFSMMountVol:
			return fs_mount_vol(paramBlock);

		case kFSMAllocate:
			D(bug(" allocate\n"));
			WriteMacInt32(paramBlock + ioActCount, ReadMacInt32(paramBlock + ioReqCount));
			return noErr;

		case kFSMGetEOF:
			return fs_get_eof(paramBlock);

		case kFSMSetEOF:
			return fs_set_eof(paramBlock);

		case kFSMGetVol:
			return fs_get_vol(paramBlock, hfs);

		case kFSMSetVol:
			return fs_set_vol(paramBlock, hfs, vcb);

		case kFSMEject:
			D(bug(" eject\n"));
			return noErr;

		case kFSMGetFPos:
			return fs_get_fpos(paramBlock);

		case kFSMOffline:
			D(bug(" offline\n"));
			return noErr;

		case kFSMSetFilLock:
			return noErr;	//!!

		case kFSMRstFilLock:
			return noErr;	//!!

		case kFSMSetFPos:
			return fs_set_fpos(paramBlock);

		case kFSMOpenWD:
			return fs_open_wd(paramBlock);

		case kFSMCloseWD:
			return fs_close_wd(paramBlock);

		case kFSMCatMove:
			return fs_cat_move(paramBlock);

		case kFSMDirCreate:
			return fs_dir_create(paramBlock);

		case kFSMGetWDInfo:
			return fs_get_wd_info(paramBlock, vcb);

		case kFSMGetFCBInfo:
			return fs_get_fcb_info(paramBlock, vcb);

		case kFSMGetCatInfo:
			return fs_get_cat_info(paramBlock);

		case kFSMSetCatInfo:
			return fs_set_cat_info(paramBlock);

		case kFSMSetVolInfo:
			return fs_set_vol_info(paramBlock);

		case kFSMMakeFSSpec:
			// _HFSDispatch 0x001B (PBMakeFSSpecSync) always passes HParmBlkPtr without kHFSMask
			return fs_make_fsspec(paramBlock, ReadMacInt32(paramBlock + ioDirID), vcb);

		case kFSMGetVolParms:
			return fs_get_vol_parms(paramBlock);

		case kFSMDTGetPath:
			return fs_dt_open(paramBlock, false);

		case kFSMDTOpenInform:
			return fs_dt_open(paramBlock, true);

		case kFSMDTDelete:
			open_desktop();
			return vol->desktop.remove_file() ? (int16)noErr : (int16)ioErr;

		case kFSMDTCloseDown: case kFSMDTAddIcon: case kFSMDTGetIcon: case kFSMDTGetIconInfo:
		case kFSMDTAddAPPL: case kFSMDTRemoveAPPL: case kFSMDTGetAPPL: case kFSMDTSetComment:
		case kFSMDTRemoveComment: case kFSMDTGetComment: case kFSMDTFlush: case kFSMDTReset:
		case kFSMDTGetInfo:
			return fs_dt_call(paramBlock, trapWord);

		case kFSMVolumeMount:
			return fs_volume_mount(paramBlock);

		case kFSMFlushVol:
		case kFSMFlushFile:
			D(bug(" flush_vol/flush_file\n"));
			return noErr;

		default:
			D(bug("ExtFSHFS(%08x, %04x, %08x, %08x, %d)\n", vcb, selectCode, paramBlock, globalsPtr, fsid));
			return paramErr;
	}
}
