/*
 *  prefs_unix.cpp - Preferences handling, Unix specific stuff
 *
 *  Basilisk II, SheepShaver (C) 1997-2008 Christian Bauer and Marc Hellwig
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

#include "sysdeps.h"
#include <sys/stat.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <pwd.h>
#include <unistd.h>
#include <string>
using std::string;

#include "prefs.h"
#include "extfs.h"
#include "filewriter.h"

// Platform-specific preferences items
prefs_desc platform_prefs_items[] = {
	{"idlewait", TYPE_BOOLEAN, false,      "sleep when idle"},
#ifdef USE_SDL_VIDEO
	{"sdlrender", TYPE_STRING, false,      "SDL_Renderer driver (\"opengl\" (default), \"software\" (may be faster), \"vulkan\", etc.)"},
	{"sdl_vsync", TYPE_BOOLEAN, false,      "synchronize the SDL renderer with the display refresh (vsync)"},
#endif
	{NULL, TYPE_END, false, NULL} // End of list
};


// Standard file names and paths
static const char PREFS_FILE_NAME[] = "/.basilisk68k_prefs";
static const char XDG_PREFS_FILE_NAME[] = "/prefs";
static const char XPRAM_FILE_NAME[] = "/.basilisk68k_xpram";
static const char XDG_XPRAM_FILE_NAME[] = "/xpram";
static const char XDG_CONFIG_SUBDIR[] = "/basilisk68k";

// Names used before the rename to basilisk68k
static const char LEGACY_PREFS_FILE_NAME[] = "/.basilisk_ii_prefs";
static const char LEGACY_XPRAM_FILE_NAME[] = "/.basilisk_ii_xpram";
static const char LEGACY_XDG_CONFIG_SUBDIR[] = "/BasiliskII";

// Prefs file name and path
string UserPrefsPath;
static string home_dir;
string xdg_config_dir;
static string prefs_name;
extern string xpram_name;

static string get_xdg_config_dir(const char *subdir)
{
	char *env;
	if ((env = getenv("XDG_CONFIG_HOME")))
		return string(env) + subdir;
	if ((env = getenv("HOME")))
		return string(env) + "/.config" + subdir;
	return "";
}

static string get_home_dir(void)
{
	char *env;
	if ((env = getenv("HOME")))
		return string(env);
	return "."; // last resort, use the current directory
}

static string get_dir(string *path)
{
	std::string::size_type pos = path->find_last_of('/');
	if (pos == 0)
		return ""; // file is in root folder
	if (pos == std::string::npos)
		return "."; // file is in current folder
	return path->substr(0, pos);
}

/*
 *  Copy a file written by an earlier version to its new name, if the new file
 *  does not exist yet. The old file is left in place.
 */
static void copy_legacy_file(const string& legacy_path, const string& path)
{
	struct stat info;
	if (stat(path.c_str(), &info) == 0 || stat(legacy_path.c_str(), &info) != 0)
		return;
	FILE *in = fopen(legacy_path.c_str(), "rb");
	if (in == NULL)
		return;
	string dir = path;
	mkdir(get_dir(&dir).c_str(), 0700); // The new directory may not exist yet
	FILE *out = fopen(path.c_str(), "wb");
	if (out == NULL)
	{
		fprintf(stderr, "WARNING: Unable to copy %s to %s (%s)\n",
		        legacy_path.c_str(), path.c_str(), strerror(errno));
		fclose(in);
		return;
	}
	char buf[4096];
	size_t n;
	while ((n = fread(buf, 1, sizeof buf, in)) > 0)
		fwrite(buf, 1, n, out);
	fclose(out);
	fclose(in);
	printf("Copied %s to %s\n", legacy_path.c_str(), path.c_str());
}

static void exit_if_dir(const string& path)
{
	struct stat info;
	if (stat(path.c_str(), &info) != 0){
		return;
	}
	if ((info.st_mode & S_IFDIR) != 0)
	{
		fprintf(stderr, "ERROR: Cannot open %s (Is a directory)\n", prefs_name.c_str());
		exit(1);
	}
}

static bool load_prefs_file(const string& path, bool exit_on_failure)
{
	exit_if_dir(path);
	FILE *prefs = fopen(path.c_str(), "r");
	if (prefs != NULL)
	{
		LoadPrefsFromStream(prefs);
		fclose(prefs);
		printf("Using prefs file at %s\n", prefs_name.c_str());
		return true;
	}
	else if (exit_on_failure)
	{
		fprintf(stderr, "ERROR: Could not load prefs file from %s (%s)\n",
		        path.c_str(), strerror(errno));
		exit(1);
	}
	return false;
}

/*
 *  Look for prefs file in the following locations (in order of priority):
 *  1. From vmdir/prefs if a vmdir has been specified
 *  2. From path specified with --config command line
 *  3. From $HOME/.basilisk68k_prefs if it exists
 *  4. From $XDG_CONFIG_HOME/basilisk68k/prefs if it exists
 *  5. Create a new prefs file at $XDG_CONFIG_HOME/basilisk68k/prefs
 *  If $XDG_CONFIG_HOME doesn't exist, $HOME/.config is used instead,
 *  in accordance with XDG Base Directory Specification:
 *  https://specifications.freedesktop.org/basedir-spec/basedir-spec-latest.html
 *  For options 2, 3 and 4, a missing new file is first copied from the file
 *  of the same kind that earlier versions used (.basilisk_ii_prefs,
 *  .basilisk_ii_xpram, $XDG_CONFIG_HOME/BasiliskII/).
 */

void LoadPrefs(const char* vmdir)
{
	home_dir = get_home_dir();
	xdg_config_dir = get_xdg_config_dir(XDG_CONFIG_SUBDIR);
	string legacy_xdg_config_dir = get_xdg_config_dir(LEGACY_XDG_CONFIG_SUBDIR);

	// vmdir was specified on the command line
	if (vmdir)
	{
		prefs_name = string(vmdir) + XDG_PREFS_FILE_NAME;
		xpram_name = string(vmdir) + XDG_XPRAM_FILE_NAME;
		if (load_prefs_file(prefs_name, true))
			return;
	}

	// --config was specified
	if (!UserPrefsPath.empty())
	{
		prefs_name = UserPrefsPath;
		xpram_name = get_dir(&prefs_name) + XPRAM_FILE_NAME;
		copy_legacy_file(get_dir(&prefs_name) + LEGACY_XPRAM_FILE_NAME, xpram_name);
		if (load_prefs_file(prefs_name, true))
			return;
	}

	// Load .basilisk68k_prefs from $HOME if it exists, copying the old .basilisk_ii_* files first
	if (!home_dir.empty())
	{
		prefs_name = home_dir + PREFS_FILE_NAME;
		xpram_name = home_dir + XPRAM_FILE_NAME;
		copy_legacy_file(home_dir + LEGACY_PREFS_FILE_NAME, prefs_name);
		copy_legacy_file(home_dir + LEGACY_XPRAM_FILE_NAME, xpram_name);
		if (load_prefs_file(prefs_name, false))
			return;
	}

	// If no other prefs file exists, try the $XDG_CONFIG_HOME directory
	if (!xdg_config_dir.empty())
	{
		prefs_name = xdg_config_dir + XDG_PREFS_FILE_NAME;
		xpram_name = xdg_config_dir + XDG_XPRAM_FILE_NAME;
		copy_legacy_file(legacy_xdg_config_dir + XDG_PREFS_FILE_NAME, prefs_name);
		copy_legacy_file(legacy_xdg_config_dir + XDG_XPRAM_FILE_NAME, xpram_name);
		if (load_prefs_file(prefs_name, false))
			return;
	}

	// No prefs file, save defaults in $XDG_CONFIG_HOME directory
	printf("No prefs file found, creating new one at %s\n", prefs_name.c_str());
	SavePrefs();
}

static bool is_dir(const string& path)
{
	struct stat info;
	if (stat(path.c_str(), &info) != 0){
		return false;
	}
	return (info.st_mode & S_IFDIR) != 0;
}

static bool create_directories(const string& path, mode_t mode)
{
	if (mkdir(path.c_str(), mode) == 0)
		return true;

	switch (errno)
	{
		case ENOENT:
			{
				std::string::size_type pos = path.find_last_of('/');
				if (pos == std::string::npos)
					return false;
				if (!create_directories(path.substr(0,pos),mode))
					return false;
			}
			return 0 == mkdir(path.c_str(),mode);

		case EEXIST:
			return is_dir(path);
		default:
			return false;
	}
}

/*
 *  Save preferences to settings file
 */


void SavePrefs(void)
{
	FILE *f;
	string prefs_dir = get_dir(&prefs_name);
	if (!prefs_dir.empty() && !is_dir(prefs_dir))
	{
		create_directories(prefs_dir, 0700);
	}
	if ((f = fopen(prefs_name.c_str(), "w")) != NULL)
	{
		SavePrefsToStream(f);
		fclose(f);
	}
	else
	{
		fprintf(stderr, "WARNING: Unable to save %s (%s)\n",
		        prefs_name.c_str(), strerror(errno));
	}
}


/*
 *  Rewrite only the named items in the settings file, leaving every other
 *  line as it is (used by the emulator, whose in-memory prefs include
 *  command-line overrides that must not be written back)
 */

void SavePrefsItems(const char *const names[])
{
	string out;
	FILE *f = fopen(prefs_name.c_str(), "r");
	if (f != NULL) {
		char *line = NULL;
		size_t line_size = 0;
		while (getline(&line, &line_size, f) != -1) {
			size_t key_len = strcspn(line, " \t\r\n");
			bool drop = false;
			for (int i = 0; names[i] && !drop; i++)
				drop = strlen(names[i]) == key_len && strncmp(line, names[i], key_len) == 0;
			if (!drop) {
				out += line;
				if (out.back() != '\n')
					out += '\n';
			}
		}
		free(line);
		fclose(f);
	}
	string prefs_dir = get_dir(&prefs_name);
	if (!prefs_dir.empty() && !is_dir(prefs_dir))
		create_directories(prefs_dir, 0700);
	if ((f = fopen(prefs_name.c_str(), "w")) != NULL) {
		fputs(out.c_str(), f);
		SavePrefsItemsToStream(f, names);
		fclose(f);
	} else
		fprintf(stderr, "WARNING: Unable to save %s (%s)\n", prefs_name.c_str(), strerror(errno));
}


/*
 *  Default shared folder ("MacOS Shared" in the home folder)
 */

// The home folder, or NULL
static const char *user_home(void)
{
	const char *home = getenv("HOME");
	if (home == NULL || home[0] == 0) {
		struct passwd *pw = getpwuid(getuid());
		home = pw ? pw->pw_dir : NULL;
	}
	return (home == NULL || home[0] == 0) ? NULL : home;
}

const char *extfs_default_root(void)
{
	static string path;
	if (path.empty()) {
		const char *home = user_home();
		if (home == NULL)
			return NULL;
		path = string(home) + "/MacOS Shared";
	}
	return path.c_str();
}


/*
 *  Default folder for FileWriter printer pages ("MacOS Printouts" in the home folder)
 */

const char *filewriter_default_dir(void)
{
	static string path;
	if (path.empty()) {
		const char *home = user_home();
		if (home == NULL)
			return NULL;
		path = string(home) + "/MacOS Printouts";
	}
	return path.c_str();
}


/*
 *  Folder for screenshots ("basilisk-screenshots" in the home folder)
 */

const char *screenshot_dir(void)
{
	static string path;
	if (path.empty()) {
		const char *home = user_home();
		if (home == NULL)
			return NULL;
		path = string(home) + "/basilisk-screenshots";
	}
	return path.c_str();
}

/*
 *  Add defaults of platform-specific prefs items
 *  You may also override the defaults set in PrefsInit()
 */

void AddPlatformPrefsDefaults(void)
{
	PrefsAddBool("keycodes", false);
	const char *shared = extfs_default_root();
	if (shared != NULL)
		PrefsReplaceString("extfs", shared);
	const char *printouts = filewriter_default_dir();
	if (printouts != NULL)
		PrefsReplaceString("filewriterdir", printouts);
	PrefsReplaceInt32("mousewheelmode", 1);
	PrefsReplaceInt32("mousewheellines", 3);
	PrefsAddBool("idlewait", true);
}

extern const char ROM_FILE_NAME[] = "ROM";

// Open the default ROM file from the launch directory, then from the executable's directory
int open_default_rom(void)
{
	int fd = open(ROM_FILE_NAME, O_RDONLY);
	if (fd >= 0)
		return fd;

	char exe_path[PATH_MAX];
	ssize_t len = readlink("/proc/self/exe", exe_path, sizeof(exe_path) - 1);
	if (len <= 0)
		return -1;
	exe_path[len] = 0;
	std::string exe_rom(exe_path);
	exe_rom.erase(exe_rom.rfind('/') + 1);
	exe_rom += ROM_FILE_NAME;
	return open(exe_rom.c_str(), O_RDONLY);
}
