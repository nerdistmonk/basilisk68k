/*
 *  extfs_unix.cpp - MacOS file system for access native file system access, Unix specific stuff
 *
 *  Basilisk II (C) 1997-2008 Christian Bauer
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

#include <sys/types.h>
#include <sys/stat.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <dirent.h>
#include <errno.h>
#include <utime.h>
#include <fcntl.h>
#include <ftw.h>
#include <stdint.h>

#include "sysdeps.h"
#include "prefs.h"
#include "extfs.h"
#include "extfs_defs.h"

#define DEBUG 0
#include "debug.h"


// Default Finder flags
const uint16 DEFAULT_FINDER_FLAGS = kHasBeenInited;


/*
 *  Initialization
 */

void extfs_init(void)
{
	// Create the default shared folder the first time it is used; a folder the user chose is never created
	const char *def = extfs_default_root();
	const char *path;
	for (int i = 0; def != NULL && (path = PrefsFindString("extfs", i)) != NULL; i++) {
		if (strcmp(path, def) == 0 && !PrefsIsVolumeOff(path) && mkdir(path, 0755) < 0 && errno != EEXIST)
			fprintf(stderr, "WARNING: Unable to create shared folder %s (%s)\n", path, strerror(errno));
	}
}


/*
 *  Deinitialization
 */

void extfs_exit(void)
{
}


/*
 *  Add component to path name
 */

bool add_path_component(char *path, const char *component)
{
	size_t l = strlen(path);
	bool add_slash = l > 0 && path[l-1] != '/';
	if (l + add_slash + strlen(component) >= (size_t)MAX_PATH_LENGTH) {
		errno = ENAMETOOLONG;
		return false;
	}
	if (add_slash)
		path[l++] = '/';
	strcpy(path + l, component);
	return true;
}


/*
 *  Finder info and resource forks are kept in one hidden store in the shared
 *  folder, <root>/.macos/meta, laid out like the shared folder itself:
 *
 *  Finder info:
 *    <root>/.macos/meta/path/.finf/file   for <root>/path/file
 *    <root>/.macos/.finf/meta             for the shared folder itself
 *  Resource fork:
 *    <root>/.macos/meta/path/.rsrc/file
 *
 *  The .finf files store a FInfo/DInfo, followed by a FXInfo/DXInfo
 *  (16+16 bytes)
 */

static const char META_DIR[] = "meta";

// Returns false (dest empty, errno ENAMETOOLONG) if the result doesn't fit in MAX_PATH_LENGTH
static bool make_helper_path(const char *src, char *dest, const char *add)
{
	// Get pointer to last component of path
	const char *last_part = strrchr(src, '/');
	if (last_part)
		last_part++;
	else
		last_part = src;

	// Everything before the last component, then the additional component, then the last component
	int n = snprintf(dest, MAX_PATH_LENGTH, "%.*s%s%s", (int)(last_part - src), src, add, last_part);
	if (n < 0 || n >= MAX_PATH_LENGTH) {
		dest[0] = 0;
		errno = ENAMETOOLONG;
		return false;
	}
	return true;
}

// Path of an item's place in the store, <root>/.macos/meta/<path below the root>.
// Returns false (errno EINVAL or ENAMETOOLONG) if path is not in the shared folder
// or the result doesn't fit; *is_root tells whether path is the shared folder itself.
static bool make_mirror_path(const char *path, char *dest, bool *is_root = NULL)
{
	const char *root = extfs_root_path();
	size_t root_len = strlen(root);
	while (root_len > 0 && root[root_len - 1] == '/')
		root_len--;
	if (root[0] == 0 || strncmp(path, root, root_len) != 0 || (path[root_len] != '/' && path[root_len] != 0)) {
		errno = EINVAL;
		return false;
	}
	const char *rel = path + root_len;
	while (*rel == '/')
		rel++;
	if (is_root)
		*is_root = (*rel == 0);
	int n = snprintf(dest, MAX_PATH_LENGTH, "%.*s/%s/%s%s%s", (int)root_len, root, EXTFS_MACOS_DIR, META_DIR, *rel ? "/" : "", rel);
	if (n < 0 || n >= MAX_PATH_LENGTH) {
		dest[0] = 0;
		errno = ENAMETOOLONG;
		return false;
	}
	return true;
}

// Path of an item's Finder info (add ".finf/") or resource fork (add ".rsrc/") in the store
static bool make_store_path(const char *path, char *dest, const char *add)
{
	char mirror[MAX_PATH_LENGTH];
	if (!make_mirror_path(path, mirror)) {
		dest[0] = 0;
		return false;
	}
	return make_helper_path(mirror, dest, add);
}

// Creates the folders above path that are missing
static void create_parent_dirs(const char *path)
{
	char dir[MAX_PATH_LENGTH];
	strcpy(dir, path);
	for (char *p = dir + 1; *p; p++) {
		if (*p == '/') {
			*p = 0;
			mkdir(dir, 0777);
			*p = '/';
		}
	}
}

static int remove_entry(const char *path, const struct stat *, int, struct FTW *)
{
	remove(path);
	return 0;
}

// Removes path and everything in it, without following symbolic links
static void remove_tree(const char *path)
{
	nftw(path, remove_entry, 16, FTW_DEPTH | FTW_PHYS);
}

static int open_helper(const char *path, const char *add, int flag)
{
	char helper_path[MAX_PATH_LENGTH];
	if (!make_store_path(path, helper_path, add))
		return -1;

	if ((flag & O_ACCMODE) == O_RDWR || (flag & O_ACCMODE) == O_WRONLY)
		flag |= O_CREAT;
	int fd = open(helper_path, flag, 0666);
	if (fd < 0 && errno == ENOENT && (flag & O_CREAT)) {
		// Folders on the way are missing, create them and re-open the file
		create_parent_dirs(helper_path);
		fd = open(helper_path, flag, 0666);
	}
	return fd;
}

static int open_finf(const char *path, int flag)
{
	return open_helper(path, ".finf/", flag);
}

static int open_rsrc(const char *path, int flag)
{
	return open_helper(path, ".rsrc/", flag);
}


/*
 *  Get/set finder info for file/directory specified by full path
 */

struct ext2type {
	const char *ext;
	uint32 type;
	uint32 creator;
};

static const ext2type e2t_translation[] = {
	{".Z", FOURCC('Z','I','V','M'), FOURCC('L','Z','I','V')},
	{".gz", FOURCC('G','z','i','p'), FOURCC('G','z','i','p')},
	{".hqx", FOURCC('T','E','X','T'), FOURCC('S','I','T','x')},
	{".bin", FOURCC('T','E','X','T'), FOURCC('S','I','T','x')},
	{".pdf", FOURCC('P','D','F',' '), FOURCC('C','A','R','O')},
	{".ps", FOURCC('T','E','X','T'), FOURCC('t','t','x','t')},
	{".sit", FOURCC('S','I','T','!'), FOURCC('S','I','T','x')},
	{".tar", FOURCC('T','A','R','F'), FOURCC('T','A','R',' ')},
	{".uu", FOURCC('T','E','X','T'), FOURCC('S','I','T','x')},
	{".uue", FOURCC('T','E','X','T'), FOURCC('S','I','T','x')},
	{".zip", FOURCC('Z','I','P',' '), FOURCC('Z','I','P',' ')},
	{".8svx", FOURCC('8','S','V','X'), FOURCC('S','N','D','M')},
	{".aifc", FOURCC('A','I','F','C'), FOURCC('T','V','O','D')},
	{".aiff", FOURCC('A','I','F','F'), FOURCC('T','V','O','D')},
	{".au", FOURCC('U','L','A','W'), FOURCC('T','V','O','D')},
	{".mid", FOURCC('M','I','D','I'), FOURCC('T','V','O','D')},
	{".midi", FOURCC('M','I','D','I'), FOURCC('T','V','O','D')},
	{".mp2", FOURCC('M','P','G',' '), FOURCC('T','V','O','D')},
	{".mp3", FOURCC('M','P','G',' '), FOURCC('T','V','O','D')},
	{".wav", FOURCC('W','A','V','E'), FOURCC('T','V','O','D')},
	{".bmp", FOURCC('B','M','P','f'), FOURCC('o','g','l','e')},
	{".gif", FOURCC('G','I','F','f'), FOURCC('o','g','l','e')},
	{".lbm", FOURCC('I','L','B','M'), FOURCC('G','K','O','N')},
	{".ilbm", FOURCC('I','L','B','M'), FOURCC('G','K','O','N')},
	{".jpg", FOURCC('J','P','E','G'), FOURCC('o','g','l','e')},
	{".jpeg", FOURCC('J','P','E','G'), FOURCC('o','g','l','e')},
	{".pict", FOURCC('P','I','C','T'), FOURCC('o','g','l','e')},
	{".png", FOURCC('P','N','G','f'), FOURCC('o','g','l','e')},
	{".sgi", FOURCC('.','S','G','I'), FOURCC('o','g','l','e')},
	{".tga", FOURCC('T','P','I','C'), FOURCC('o','g','l','e')},
	{".tif", FOURCC('T','I','F','F'), FOURCC('o','g','l','e')},
	{".tiff", FOURCC('T','I','F','F'), FOURCC('o','g','l','e')},
	{".htm", FOURCC('T','E','X','T'), FOURCC('M','O','S','S')},
	{".html", FOURCC('T','E','X','T'), FOURCC('M','O','S','S')},
	{".txt", FOURCC('T','E','X','T'), FOURCC('t','t','x','t')},
	{".rtf", FOURCC('T','E','X','T'), FOURCC('M','S','W','D')},
	{".c", FOURCC('T','E','X','T'), FOURCC('R','*','c','h')},
	{".C", FOURCC('T','E','X','T'), FOURCC('R','*','c','h')},
	{".cc", FOURCC('T','E','X','T'), FOURCC('R','*','c','h')},
	{".cpp", FOURCC('T','E','X','T'), FOURCC('R','*','c','h')},
	{".cxx", FOURCC('T','E','X','T'), FOURCC('R','*','c','h')},
	{".h", FOURCC('T','E','X','T'), FOURCC('R','*','c','h')},
	{".hh", FOURCC('T','E','X','T'), FOURCC('R','*','c','h')},
	{".hpp", FOURCC('T','E','X','T'), FOURCC('R','*','c','h')},
	{".hxx", FOURCC('T','E','X','T'), FOURCC('R','*','c','h')},
	{".s", FOURCC('T','E','X','T'), FOURCC('R','*','c','h')},
	{".S", FOURCC('T','E','X','T'), FOURCC('R','*','c','h')},
	{".i", FOURCC('T','E','X','T'), FOURCC('R','*','c','h')},
	{".mpg", FOURCC('M','P','E','G'), FOURCC('T','V','O','D')},
	{".mpeg", FOURCC('M','P','E','G'), FOURCC('T','V','O','D')},
	{".mov", FOURCC('M','o','o','V'), FOURCC('T','V','O','D')},
	{".fli", FOURCC('F','L','I',' '), FOURCC('T','V','O','D')},
	{".avi", FOURCC('V','f','W',' '), FOURCC('T','V','O','D')},
	{".qxd", FOURCC('X','D','O','C'), FOURCC('X','P','R','3')},
	{".hfv", FOURCC('D','D','i','m'), FOURCC('d','d','s','k')},
	{".dsk", FOURCC('D','D','i','m'), FOURCC('d','d','s','k')},
	{".img", FOURCC('r','o','h','d'), FOURCC('d','d','s','k')},
	{NULL, 0, 0}	// End marker
};

void get_finfo(const char *path, uint32 finfo, uint32 fxinfo, bool is_dir)
{
	// Set default finder info
	Mac_memset(finfo, 0, SIZEOF_FInfo);
	if (fxinfo)
		Mac_memset(fxinfo, 0, SIZEOF_FXInfo);
	WriteMacInt16(finfo + fdFlags, DEFAULT_FINDER_FLAGS);
	WriteMacInt32(finfo + fdLocation, (uint32)-1);

	// Read Finder info file
	int fd = open_finf(path, O_RDONLY);
	if (fd >= 0) {
		ssize_t actual = read(fd, Mac2HostAddr(finfo), SIZEOF_FInfo);
		if (fxinfo)
			actual += read(fd, Mac2HostAddr(fxinfo), SIZEOF_FXInfo);
		close(fd);
		if (actual >= SIZEOF_FInfo)
			return;
	}

	// No Finder info file, translate file name extension to MacOS type/creator
	if (!is_dir) {
		int path_len = strlen(path);
		for (int i=0; e2t_translation[i].ext; i++) {
			int ext_len = strlen(e2t_translation[i].ext);
			if (path_len < ext_len)
				continue;
			if (!strcmp(path + path_len - ext_len, e2t_translation[i].ext)) {
				WriteMacInt32(finfo + fdType, e2t_translation[i].type);
				WriteMacInt32(finfo + fdCreator, e2t_translation[i].creator);
				break;
			}
		}
	}
}

void set_finfo(const char *path, uint32 finfo, uint32 fxinfo, [[maybe_unused]] bool is_dir)
{
	struct utimbuf times;
	times.actime = MacTimeToTime(ReadMacInt32(finfo - ioFlFndrInfo + ioFlCrDat));
	times.modtime = MacTimeToTime(ReadMacInt32(finfo - ioFlFndrInfo + ioFlMdDat));

	if (utime(path, &times) < 0) {
		D(bug("utime failed on %s\n", path));
	}

	// Open Finder info file
	int fd = open_finf(path, O_RDWR);
	if (fd < 0)
		return;

	// Write file
	bool ok = write(fd, Mac2HostAddr(finfo), SIZEOF_FInfo) == SIZEOF_FInfo;
	if (ok && fxinfo)
		ok = write(fd, Mac2HostAddr(fxinfo), SIZEOF_FXInfo) == SIZEOF_FXInfo;
	if (!ok)
		fprintf(stderr, "WARNING: Unable to write Finder info for %s (%s)\n",
		        path, strerror(errno));
	close(fd);
}


/*
 *  Resource fork emulation functions
 */

uint32 get_rfork_size(const char *path)
{
	// Open resource file
	int fd = open_rsrc(path, O_RDONLY);
	if (fd < 0)
		return 0;

	// Get size
	off_t size = lseek(fd, 0, SEEK_END);
	
	// Close file and return size
	close(fd);
	return size < 0 ? 0 : size > (off_t)UINT32_MAX ? UINT32_MAX : (uint32)size;
}

int open_rfork(const char *path, int flag)
{
	return open_rsrc(path, flag);
}

void close_rfork([[maybe_unused]] const char *path, int fd)
{
	close(fd);
}


/*
 *  Read "length" bytes from file to "buffer",
 *  returns number of bytes read (or -1 on error)
 */

ssize_t extfs_read(int fd, void *buffer, size_t length)
{
	return read(fd, buffer, length);
}


/*
 *  Write "length" bytes from "buffer" to file,
 *  returns number of bytes written (or -1 on error)
 */

ssize_t extfs_write(int fd, void *buffer, size_t length)
{
	return write(fd, buffer, length);
}


/*
 *  Remove file/directory (and associated helper files),
 *  returns false on error (and sets errno)
 */

bool extfs_remove(const char *path)
{
	if (remove(path) < 0)
		return false;

	// The item is gone, so is its Finder info, resource fork and, for a folder,
	// everything kept for the items in it; don't complain if this fails
	char store_path[MAX_PATH_LENGTH];
	bool is_root = false;
	if (make_store_path(path, store_path, ".finf/"))
		remove(store_path);
	if (make_store_path(path, store_path, ".rsrc/"))
		remove(store_path);
	if (make_mirror_path(path, store_path, &is_root) && !is_root)
		remove_tree(store_path);
	return true;
}


/*
 *  Rename/move file/directory (and associated helper files),
 *  returns false on error (and sets errno)
 */

// Moves what the store keeps at old_path to new_path; anything at new_path
// is left over from an item that is gone and is removed first
static void move_store_entry(const char *old_path, const char *new_path, bool tree)
{
	if (tree)
		remove_tree(new_path);
	else
		remove(new_path);
	if (rename(old_path, new_path) < 0 && errno == ENOENT && access(old_path, F_OK) == 0) {
		create_parent_dirs(new_path);
		rename(old_path, new_path);
	}
}

bool extfs_rename(const char *old_path, const char *new_path)
{
	if (rename(old_path, new_path) < 0)
		return false;

	// Then the Finder info, resource fork and, for a folder, what is kept for the
	// items in it; don't complain if this fails
	char old_store[MAX_PATH_LENGTH], new_store[MAX_PATH_LENGTH];
	bool old_root = false, new_root = false;
	if (make_store_path(old_path, old_store, ".finf/") && make_store_path(new_path, new_store, ".finf/"))
		move_store_entry(old_store, new_store, false);
	if (make_store_path(old_path, old_store, ".rsrc/") && make_store_path(new_path, new_store, ".rsrc/"))
		move_store_entry(old_store, new_store, false);
	if (make_mirror_path(old_path, old_store, &old_root) && make_mirror_path(new_path, new_store, &new_root) && !old_root && !new_root)
		move_store_entry(old_store, new_store, true);
	return true;
}


// Convert from the host OS filename encoding to MacRoman
const char *host_encoding_to_macroman(const char *filename)
{
	return filename;
}

// Convert from MacRoman to host OS filename encoding
const char *macroman_to_host_encoding(const char *filename)
{
	return filename;
}
