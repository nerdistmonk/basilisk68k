/*
 *  prefs_editor_imgui.cpp - Preferences editor on Dear ImGui and SDL3
 *
 *  The panes, preference keys and Start/Quit behaviour match the settings
 *  window the emulator has always shown. PrefsEditor() returns true only
 *  when the user clicked Start.
 */

#include "sysdeps.h"
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <spawn.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#include <algorithm>
#include <memory>
#include <string>
#include <vector>
#include "my_sdl.h"
#include "imgui.h"
#include "imgui_app.h"
#include "user_strings.h"
#include "version.h"
#include "xpram.h"
#include "prefs.h"
#include "prefs_editor.h"
#include "cpu_speed.h"
#include "mac_model.h"
#include "gamepad_unix.h"
#include "tap_mac.h"
#include "extra_screens_sdl3.h"
#include "filewriter.h"
#include "extfs.h"
#include "cdrom.h"
#include "sony.h"
#include "scanner_host.h"

#ifdef STANDALONE_GUI
#include <errno.h>
#include <signal.h>
#include <sys/wait.h>
#include "rpc.h"
#endif

extern int open_default_rom(void);	// from prefs_unix.cpp

#define VOLUME_SIZE_DEFAULT 64
#define LABEL_WIDTH 240.0f
#define HELP_URL "https://github.com/kanjitalk755/macemu"

#define ABOUT_MODE "Addressing mode: Direct"
#define ABOUT_COPYRIGHT "© 1997-2008 Christian Bauer et al."
static const char *sysinfo = ABOUT_MODE "\nBuilt with SDL 3 video and audio";

struct int_item_t {
	int value;
	const char *label;
};

struct preset_t {
	std::string value;
	std::string label;
	bool type_after = false;	// Picking it puts the cursor in the text box, after the value, to type the rest
};

struct str_item_t {
	const char *value;
	const char *label;
};

static const int_item_t frameskip_items[] = {
	{ 12, "5 Hz" }, { 8, "7.5 Hz" }, { 6, "10 Hz" }, { 4, "15 Hz" }, { 2, "30 Hz" }, { 1, "60 Hz" } };
static const int_item_t modelid_items[] = {
	{ 5, "Mac IICI (System 7.0+)" }, { 30, "Quadra 650 (System 7.5+)" } };
static const str_item_t speedhotkey_items[] = {
	{ "ctrl+f12", "Ctrl+F12" }, { "esc+f12", "Esc+F12" }, { "ctrl+f11", "Ctrl+F11" }, { "ctrl+f10", "Ctrl+F10" }, { "none", "None" } };
static const str_item_t gamepadpointer_items[] = {
	{ "none", "None" }, { "leftstick", "Left stick" }, { "rightstick", "Right stick" }, { "dpad", "D-pad" } };
static const str_item_t gamepadpointermode_items[] = {
	{ "mouse", "Like a mouse (moves while held)" }, { "joystick", "Like a joystick (position on screen)" } };
static const str_item_t sdlrender_items[] = {
	{ "opengl", "OpenGL (default)" }, { "software", "Software" }, { "vulkan", "Vulkan" } };

static const char *screen_res_values[] = {
	"512 x 384", "640 x 480", "800 x 600", "1024 x 768", "1280 x 800",
	"1440 x 900", "1600 x 1200", "1920 x 1080", "Native", NULL };

// Interactive state for the whole editor
namespace {

struct volume_t {
	std::string path;
	std::string size;
	bool folder;	// a shared folder (prefs "extfs") rather than an image or device
	bool cdrom;
	bool floppy;	// in the Mac's floppy drive (prefs "floppy"): ejectable, like a real floppy
	bool locked;	// write-protected floppy (a '*' before the path in prefs)
	bool boot;		// the Mac starts up from this one (prefs "bootvolume"); at most one
	bool on;		// plugged in; off keeps it listed but hidden from the Mac (prefs "volumeoff")
};

struct editor_t {
	std::vector<volume_t> volumes;
	int selected_volume;
	bool display_full;
	std::string screen_res;
	std::string extra_res[2];		// Screens 2 and 3
	std::string mag_rate;
	std::string rom, keycodefile, gamecontrollerdb, redir_lan_addr;
	std::string seriala, serialb, filewriterdir, cupsprinter, ether, tapmac;
	std::string ramsize, jitcachesize;
	std::vector<preset_t> serial_presets, cups_presets, ether_presets, scanner_presets;
	std::string scanner;
	bool rom_error;
	bool start_clicked;
	bool done;
};

editor_t ed;

} // namespace

/*
 *  Preference helpers
 */

// Writes a string pref, or removes it when empty
static void set_string_pref(const char *name, const std::string &value)
{
	if (value.empty())
		PrefsRemoveItem(name);
	else
		PrefsReplaceString(name, value.c_str());
}

static bool check_pref(const char *label, const char *pref, bool inverted = false, bool enabled = true)
{
	bool value = PrefsFindBool(pref) != inverted;
	ImGui::BeginDisabled(!enabled);
	bool changed = ImGui::Checkbox(label, &value);
	ImGui::EndDisabled();
	if (changed)
		PrefsReplaceBool(pref, value != inverted);
	return changed;
}

static void spin_pref(const char *id, const char *pref, int min, int max, bool enabled = true)
{
	int value = PrefsFindInt32(pref);
	ImGui::BeginDisabled(!enabled);
	ImGui::SetNextItemWidth(120);
	if (ImGui::InputInt(id, &value, 1, 10)) {
		if (value < min)
			value = min;
		if (value > max)
			value = max;
		PrefsReplaceInt32(pref, value);
	}
	ImGui::EndDisabled();
}

// Radio-style int pref. Writes the value of the clicked choice.
static void combo_int_pref(const char *id, const char *pref, const int_item_t *items, int count, bool enabled = true)
{
	int current = PrefsFindInt32(pref);
	const char *preview = "";
	for (int i = 0; i < count; i++) {
		if (items[i].value == current)
			preview = items[i].label;
	}
	ImGui::BeginDisabled(!enabled);
	ImGui::SetNextItemWidth(260);
	if (ImGui::BeginCombo(id, preview)) {
		for (int i = 0; i < count; i++) {
			bool selected = (items[i].value == current);
			if (ImGui::Selectable(items[i].label, selected) && !selected)
				PrefsReplaceInt32(pref, items[i].value);
		}
		ImGui::EndCombo();
	}
	ImGui::EndDisabled();
}

// String-valued pref dropdown. An unset pref shows default_value. Choosing
// default_value removes the pref, so an unset pref is never written back.
static void combo_str_pref(const char *id, const char *pref, const str_item_t *items, int count, const char *default_value,
                           bool enabled = true)
{
	const char *pref_value = PrefsFindString(pref);
	std::string current = pref_value ? pref_value : default_value;
	std::string preview = current;
	for (int i = 0; i < count; i++) {
		if (current == items[i].value)
			preview = items[i].label;
	}
	ImGui::BeginDisabled(!enabled);
	ImGui::SetNextItemWidth(260);
	if (ImGui::BeginCombo(id, preview.c_str())) {
		for (int i = 0; i < count; i++) {
			bool selected = (current == items[i].value);
			if (ImGui::Selectable(items[i].label, selected) && !selected) {
				if (std::string(items[i].value) == default_value)
					PrefsRemoveItem(pref);
				else
					PrefsReplaceString(pref, items[i].value);
			}
		}
		ImGui::EndCombo();
	}
	ImGui::EndDisabled();
}

// Names of the host's recording devices, listed once
static const std::vector<std::string> &sound_input_names(void)
{
	static std::vector<std::string> names;
	static bool listed = false;
	if (listed)
		return names;
	listed = true;
	sound_input_hints();
	if (SDL_InitSubSystem(SDL_INIT_AUDIO)) {
		int count = 0;
		SDL_AudioDeviceID *ids = SDL_GetAudioRecordingDevices(&count);
		for (int i = 0; i < count; i++) {
			const char *s = SDL_GetAudioDeviceName(ids[i]);
			if (s != NULL)
				names.push_back(s);
		}
		SDL_free(ids);
		SDL_QuitSubSystem(SDL_INIT_AUDIO);
	}
	// The emulator chooses its audio driver again after the editor closes
	SDL_ResetHint(SDL_HINT_AUDIO_INCLUDE_MONITORS);
	SDL_ResetHint(SDL_HINT_AUDIO_DRIVER);
	return names;
}

// Text entry with a drop-down of presets.
// The edit_combo whose text box gets the keyboard focus next, and the one whose cursor then goes to the end
static std::string focus_combo, cursor_to_end_combo;

static int cursor_to_end(ImGuiInputTextCallbackData *data)
{
	data->CursorPos = data->SelectionStart = data->SelectionEnd = data->BufTextLen;
	cursor_to_end_combo.clear();
	return 0;
}

static bool edit_combo(const char *id, std::string &text, const std::vector<preset_t> &presets, float width, bool enabled = true,
                       const char *hint = NULL)
{
	bool changed = false;
	std::string arrow_id = std::string("##arrow") + id;
	std::string popup_id = std::string("##popup") + id;
	ImGui::BeginDisabled(!enabled);
	float arrow = ImGui::GetFrameHeight();
	ImGui::SetNextItemWidth(width - arrow - ImGui::GetStyle().ItemInnerSpacing.x);
	char buf[256];
	snprintf(buf, sizeof buf, "%s", text.c_str());
	if (focus_combo == id) {
		ImGui::SetKeyboardFocusHere();
		focus_combo.clear();
		cursor_to_end_combo = id;
	}
	ImGuiInputTextFlags flags = cursor_to_end_combo == id ? ImGuiInputTextFlags_CallbackAlways : 0;
	if (ImGui::InputTextWithHint(id, hint ? hint : "", buf, sizeof buf, flags, cursor_to_end)) {
		text = buf;
		changed = true;
	}
	ImGui::SameLine(0, ImGui::GetStyle().ItemInnerSpacing.x);
	if (ImGui::ArrowButton(arrow_id.c_str(), ImGuiDir_Down))
		ImGui::OpenPopup(popup_id.c_str());
	if (ImGui::BeginPopup(popup_id.c_str())) {
		for (size_t i = 0; i < presets.size(); i++) {
			if (ImGui::Selectable(presets[i].label.c_str())) {
				text = presets[i].value;
				changed = true;
				if (presets[i].type_after)
					focus_combo = id;
			}
		}
		ImGui::EndPopup();
	}
	ImGui::EndDisabled();
	return changed;
}

static bool edit_text(const char *id, std::string &text, float width, bool enabled = true, const char *hint = NULL)
{
	bool changed = false;
	char buf[1024];
	snprintf(buf, sizeof buf, "%s", text.c_str());
	ImGui::BeginDisabled(!enabled);
	ImGui::SetNextItemWidth(width);
	if (hint ? ImGui::InputTextWithHint(id, hint, buf, sizeof buf) : ImGui::InputText(id, buf, sizeof buf)) {
		text = buf;
		changed = true;
	}
	ImGui::EndDisabled();
	return changed;
}

static void label(const char *text)
{
	ImGui::AlignTextToFramePadding();
	ImGui::TextUnformatted(text);
	ImGui::SameLine(LABEL_WIDTH);
}

static void sound_input_combo(void)
{
	bool enabled = PrefsFindBool("soundinput");
	std::vector<str_item_t> items = {{"", "System default"}};
	if (enabled) {
		for (const std::string &name : sound_input_names())
			items.push_back({name.c_str(), name.c_str()});
	}
	label("Input source:");
	combo_str_pref("##soundinputdevice", "soundinputdevice", items.data(), (int)items.size(), "", enabled);
}

/*
 *  Volumes
 */

static bool has_ext(const std::string &path, const char *ext)
{
	size_t n = strlen(ext);
	return path.size() >= n && strcasecmp(path.c_str() + path.size() - n, ext) == 0;
}

static bool guess_if_cdrom(const std::string &path)
{
	return has_ext(path, ".iso") || has_ext(path, ".cue") || has_ext(path, ".toast");
}

static std::string file_size_text(const std::string &path)
{
	struct stat st;
	if (stat(path.c_str(), &st) == 0)
		return S_ISBLK(st.st_mode) ? "Device" : imgui_format_size((uint64_t)st.st_size);
	return "Not Found";
}

// Linux won't let us write it, so the Mac sees it locked whatever we choose
static bool host_read_only(const std::string &path)
{
	return access(path.c_str(), W_OK) != 0 && (errno == EACCES || errno == EROFS);
}

static void add_volume(const std::string &path, bool cdrom, bool floppy = false, bool locked = false)
{
	// Adding one that is switched off plugs it back in
	for (size_t i = 0; i < ed.volumes.size(); i++) {
		volume_t &old = ed.volumes[i];
		if (!old.on && !old.folder && old.path == path) {
			old.on = true;
			old.cdrom = cdrom;
			old.floppy = floppy;
			old.locked = locked;
			ed.selected_volume = (int)i;
			return;
		}
	}
	volume_t v;
	v.path = path;
	v.size = file_size_text(path);
	v.folder = false;
	v.cdrom = cdrom;
	v.floppy = floppy;
	v.locked = locked;
	v.boot = false;
	v.on = true;
	ed.volumes.push_back(v);
}

static bool is_folder(const std::string &path)
{
	struct stat st;
	return stat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
}

static void add_folder(const std::string &path)
{
	volume_t v;
	v.path = path;
	// The default folder is made when the Mac starts, so it is not missing before that
	const char *def = extfs_default_root();
	v.size = is_folder(path) || (def != NULL && path == def) ? "" : "Not Found";
	v.folder = true;
	v.cdrom = false;
	v.floppy = false;
	v.locked = false;
	v.boot = false;
	v.on = true;
	ed.volumes.push_back(v);
}

static int count_folders(void)
{
	return (int)std::count_if(ed.volumes.begin(), ed.volumes.end(), [](const volume_t &v) { return v.folder; });
}

// Shares a folder the user picked, or selects it if it is in the list already
static void share_folder(const std::string &path)
{
	struct stat st, other;
	bool found = stat(path.c_str(), &st) == 0;
	for (size_t i = 0; i < ed.volumes.size(); i++) {
		if (ed.volumes[i].folder && found && stat(ed.volumes[i].path.c_str(), &other) == 0
		 && other.st_dev == st.st_dev && other.st_ino == st.st_ino) {
			ed.volumes[i].on = true;
			ed.selected_volume = (int)i;
			return;
		}
	}
	if (count_folders() < EXTFS_MAX_FOLDERS)
		add_folder(path);
}

// Saves the volume list to the disk, cdrom, floppy, extfs, bootvolume and volumeoff prefs
static void save_volumes(void)
{
	while (PrefsFindString("disk"))
		PrefsRemoveItem("disk");
	while (PrefsFindString("cdrom"))
		PrefsRemoveItem("cdrom");
	while (PrefsFindString("floppy"))
		PrefsRemoveItem("floppy");
	while (PrefsFindString("extfs"))
		PrefsRemoveItem("extfs");
	while (PrefsFindString("bootvolume"))
		PrefsRemoveItem("bootvolume");
	while (PrefsFindString("volumeoff"))
		PrefsRemoveItem("volumeoff");
	// The Boot column is the only choice of startup volume made here
	PrefsReplaceInt32("bootdriver", 0);
	PrefsReplaceInt32("bootdrive", 0);
	for (size_t i = 0; i < ed.volumes.size(); i++) {
		if (ed.volumes[i].boot)
			PrefsAddString("bootvolume", ed.volumes[i].path.c_str() + (ed.volumes[i].path[0] == '*' ? 1 : 0));
		if (!ed.volumes[i].on)
			PrefsAddString("volumeoff", ed.volumes[i].path.c_str() + (ed.volumes[i].path[0] == '*' ? 1 : 0));
		if (ed.volumes[i].folder)
			PrefsAddString("extfs", ed.volumes[i].path.c_str());
		else if (ed.volumes[i].cdrom)
			PrefsAddString("cdrom", ed.volumes[i].path.c_str());
		else if (ed.volumes[i].floppy)
			PrefsAddString("floppy", ((ed.volumes[i].locked ? "*" : "") + ed.volumes[i].path).c_str());
		else
			PrefsAddString("disk", ed.volumes[i].path.c_str());
	}
	// An empty entry keeps the default folder from coming back
	if (count_folders() == 0)
		PrefsAddString("extfs", "");
}

// Loads the disk, cdrom, floppy and extfs prefs. A '*' prefix marks a disk as a CD-ROM
// (for a floppy it means locked).
static void load_volumes(void)
{
	const char *str;
	int32_t index = 0;
	while ((str = PrefsFindString("disk", index++)) != NULL) {
		bool cdrom = (str[0] == '*');
		add_volume(str + (cdrom ? 1 : 0), cdrom);
	}
	index = 0;
	while ((str = PrefsFindString("cdrom", index++)) != NULL)
		add_volume(str, true);
	index = 0;
	while ((str = PrefsFindString("floppy", index++)) != NULL) {
		bool locked = (str[0] == '*');
		add_volume(str + (locked ? 1 : 0), false, true, locked);
	}
	index = 0;
	while ((str = PrefsFindString("extfs", index++)) != NULL)
		if (*str)
			add_folder(str);
	for (auto &v : ed.volumes)
		v.on = !PrefsIsVolumeOff(v.path.c_str());
	// Tick the startup volume. Settings from before the Boot column named a driver
	// instead ("CD-ROM" in the old "Boot from" list): tick its first volume.
	int32_t driver = PrefsFindString("bootvolume") ? 0 : PrefsFindInt32("bootdriver");
	for (auto &v : ed.volumes) {
		if (!v.folder && (PrefsIsBootVolume(v.path.c_str()) || (driver == CDROMRefNum && v.cdrom)
		                  || (driver == SonyRefNum && v.floppy))) {
			v.boot = true;
			break;
		}
	}
}

static bool create_volume_file(const std::string &path, int size_mb)
{
	int fd = open(path.c_str(), O_CREAT | O_TRUNC | O_WRONLY, 0666);
	if (fd < 0)
		return false;
	bool ok = ftruncate(fd, (off_t)size_mb * 1024 * 1024) == 0;
	close(fd);
	if (ok)
		add_volume(path, false);
	return ok;
}

// An empty HFS floppy named "untitled", of 800, 1600 or 2880 512-byte blocks, laid out
// as hformat (hfsutils) lays out 800K and 1.4 MB disks: no boot blocks, 512-byte
// allocation blocks, extents and catalog B-trees of blocks/128 nodes each. The Mac
// cannot initialise blank 400K or 800K images (the floppy driver offers only 1.4 MB).
static std::vector<uint8_t> hfs_floppy_image(uint32_t blocks)
{
	const uint32_t bs = 512;
	std::vector<uint8_t> img(blocks * bs, 0);
	auto put16 = [&](uint32_t o, uint32_t v) { img[o] = uint8_t(v >> 8); img[o + 1] = uint8_t(v); };
	auto put32 = [&](uint32_t o, uint32_t v) { put16(o, v >> 16); put16(o + 2, v & 0xffff); };
	static const char name[] = "untitled";
	const uint32_t name_len = sizeof(name) - 1;

	time_t now = time(NULL);
	struct tm lt;
	localtime_r(&now, &lt);
	const uint32_t date = uint32_t(now + lt.tm_gmtoff + 2082844800L);	// Local time, seconds since 1904

	const uint32_t first_alloc = 4;		// Blocks 0-1 boot blocks, 2 MDB, 3 volume bitmap
	const uint32_t alloc_blocks = blocks - first_alloc - 2;	// The last two: spare MDB, unused
	const uint32_t tree_nodes = blocks / 128;	// Each B-tree file, one node per allocation block

	// Master directory block, and its spare
	const uint32_t m = 2 * bs;
	put16(m + 0, 0x4244);				// drSigWord 'BD'
	put32(m + 2, date);					// drCrDate
	put32(m + 6, date);					// drLsMod
	put16(m + 10, 0x0100);				// drAtrb: unmounted cleanly
	put16(m + 14, 3);					// drVBMSt
	put16(m + 16, 2 * tree_nodes);		// drAllocPtr
	put16(m + 18, alloc_blocks);		// drNmAlBlks
	put32(m + 20, bs);					// drAlBlkSiz
	put32(m + 24, 4 * bs);				// drClpSiz
	put16(m + 28, first_alloc);			// drAlBlSt
	put32(m + 30, 16);					// drNxtCNID
	put16(m + 34, alloc_blocks - 2 * tree_nodes);	// drFreeBks
	img[m + 36] = uint8_t(name_len);	// drVN
	memcpy(&img[m + 37], name, name_len);
	put32(m + 74, tree_nodes * bs);		// drXTClpSiz
	put32(m + 78, tree_nodes * bs);		// drCTClpSiz
	put32(m + 130, tree_nodes * bs);	// drXTFlSize
	put16(m + 136, tree_nodes);			// drXTExtRec: allocation blocks 0 to tree_nodes-1
	put32(m + 146, tree_nodes * bs);	// drCTFlSize
	put16(m + 150, tree_nodes);			// drCTExtRec: the next tree_nodes blocks
	put16(m + 152, tree_nodes);
	memcpy(&img[(blocks - 2) * bs], &img[m], bs);

	// Volume bitmap: the two B-tree files
	for (uint32_t i = 0; i < 2 * tree_nodes; i++)
		img[3 * bs + i / 8] |= uint8_t(0x80 >> (i % 8));

	// B-tree header nodes: descriptor, header record, 128-byte user record, node map.
	// leaf is 0 for an empty tree, 1 when node 1 is its only (leaf and root) node.
	auto header_node = [&](uint32_t n, uint32_t key_len, uint32_t leaf, uint32_t records) {
		img[n + 8] = 1;						// ndType: header
		put16(n + 10, 3);					// ndNRecs
		put16(n + 14, leaf);				// bthDepth
		put32(n + 16, leaf);				// bthRoot
		put32(n + 20, records);				// bthNRecs
		put32(n + 24, leaf);				// bthFNode
		put32(n + 28, leaf);				// bthLNode
		put16(n + 32, bs);					// bthNodeSize
		put16(n + 34, key_len);				// bthKeyLen
		put32(n + 36, tree_nodes);			// bthNNodes
		put32(n + 40, tree_nodes - 1 - leaf);	// bthFree
		img[n + 0xf8] = leaf ? 0xc0 : 0x80;	// Nodes in use
		put16(n + bs - 2, 0x0e);			// Record offsets, then free space
		put16(n + bs - 4, 0x78);
		put16(n + bs - 6, 0xf8);
		put16(n + bs - 8, 0x1f8);
	};
	const uint32_t xt = first_alloc * bs, ct = (first_alloc + tree_nodes) * bs;
	header_node(xt, 7, 0, 0);
	header_node(ct, 37, 1, 2);

	// Catalog leaf (node 1): the root folder (parent 1, the volume name), then its thread
	// (parent 2, no name). Keys are padded to an even length.
	const uint32_t leaf = ct + bs;
	img[leaf + 8] = 0xff;				// ndType: leaf
	img[leaf + 9] = 1;					// ndNHeight
	put16(leaf + 10, 2);				// ndNRecs
	uint32_t r = leaf + 14;
	put16(leaf + bs - 2, r - leaf);
	img[r] = uint8_t((6 + name_len) | 1);	// ckrKeyLen
	put32(r + 2, 1);					// ckrParID
	img[r + 6] = uint8_t(name_len);
	memcpy(&img[r + 7], name, name_len);
	r += img[r] + 1;
	img[r] = 1;							// cdrType: folder
	put32(r + 6, 2);					// dirDirID: the root
	put32(r + 10, date);				// dirCrDat
	put32(r + 14, date);				// dirMdDat
	r += 70;
	put16(leaf + bs - 4, r - leaf);
	img[r] = 7;							// ckrKeyLen
	put32(r + 2, 2);					// ckrParID
	r += 8;
	img[r] = 3;							// cdrType: folder thread
	put32(r + 10, 1);					// thdParID
	img[r + 14] = uint8_t(name_len);	// thdCName
	memcpy(&img[r + 15], name, name_len);
	r += 46;
	put16(leaf + bs - 6, r - leaf);		// Free space
	return img;
}

static bool create_floppy_file(const std::string &path, uint32_t blocks)
{
	int fd = open(path.c_str(), O_CREAT | O_TRUNC | O_WRONLY, 0666);
	if (fd < 0)
		return false;
	std::vector<uint8_t> img = hfs_floppy_image(blocks);
	bool ok = write(fd, img.data(), img.size()) == (ssize_t)img.size();
	ok = (close(fd) == 0) && ok;
	if (ok)
		add_volume(path, false, true);
	return ok;
}

static void ask_volume_size(const std::string &path)
{
	std::shared_ptr<int> size = std::make_shared<int>(VOLUME_SIZE_DEFAULT);
	imgui_modal_open("Volume Size (MB):", [path, size]() {
		ImGui::SetNextItemWidth(120);
		ImGui::InputInt("##volume-size", size.get(), 1, 100);
		if (*size < 1)
			*size = 1;
		if (*size > 2000)
			*size = 2000;
		ImGui::TextUnformatted("Or an empty floppy disk:");
		static const struct { const char *label; uint32_t blocks; } floppies[] = {
			{"1.44MB", 2880}, {"800KB", 1600}, {"400KB", 800}
		};
		uint32_t floppy = 0;
		for (size_t i = 0; i < sizeof(floppies) / sizeof(floppies[0]); i++) {
			if (i)
				ImGui::SameLine();
			if (ImGui::Button(floppies[i].label, ImVec2(100, 0)))
				floppy = floppies[i].blocks;
		}
		bool ok = ImGui::Button("OK", ImVec2(100, 0));
		ImGui::SameLine();
		bool cancel = ImGui::Button("Cancel", ImVec2(100, 0));
		if (ok)
			create_volume_file(path, *size);
		if (floppy)
			create_floppy_file(path, floppy);
		return ok || cancel || floppy;
	});
}

static void ask_create_volume(const std::string &path)
{
	struct stat st;
	if (stat(path.c_str(), &st) != 0) {
		ask_volume_size(path);
		return;
	}
	imgui_modal_open("Replace File?", [path]() {
		ImGui::Text("%s already exists.", path.c_str());
		ImGui::TextUnformatted("Do you want to replace it?");
		bool replace = ImGui::Button("Replace", ImVec2(100, 0));
		ImGui::SameLine();
		bool cancel = ImGui::Button("Cancel", ImVec2(100, 0));
		if (replace)
			ask_volume_size(path);
		return replace || cancel;
	});
}

// CD drives for Add CD Drive: /dev/srN, by their /dev/disk/by-id name when
// they have one (as the serial port lists do for USB adapters), leaving out
// drives already in the volume list. found is set to the number of drives.
static std::vector<preset_t> cd_drive_names(int &found)
{
	// Drives already listed, by the device they lead to (/dev/cdrom is a link to sr0)
	std::vector<std::string> listed;
	for (size_t i = 0; i < ed.volumes.size(); i++) {
		char target[PATH_MAX];
		if (realpath(ed.volumes[i].path.c_str(), target) != NULL)
			listed.push_back(target);
	}

	std::vector<std::string> drives;
	DIR *d = opendir("/dev");
	if (d) {
		struct dirent *de;
		while ((de = readdir(d)) != NULL) {
			const char *n = de->d_name;
			if (strncmp(n, "sr", 2) != 0 || !isdigit((unsigned char)n[2]))
				continue;
			struct stat st;
			if (stat(("/dev/" + std::string(n)).c_str(), &st) == 0 && S_ISBLK(st.st_mode))
				drives.push_back(n);
		}
		closedir(d);
	}
	std::sort(drives.begin(), drives.end(), [](const std::string &x, const std::string &y) {
		return strverscmp(x.c_str(), y.c_str()) < 0;
	});
	found = (int)drives.size();

	// by-id links, sorted so the choice is stable; a wwn- name says nothing about the drive, so it comes last
	std::vector<std::string> links;
	d = opendir("/dev/disk/by-id");
	if (d) {
		struct dirent *de;
		while ((de = readdir(d)) != NULL) {
			if (de->d_name[0] != '.')
				links.push_back(de->d_name);
		}
		closedir(d);
	}
	std::sort(links.begin(), links.end(), [](const std::string &x, const std::string &y) {
		bool wx = x.compare(0, 4, "wwn-") == 0, wy = y.compare(0, 4, "wwn-") == 0;
		return wx != wy ? wy : x < y;
	});

	std::vector<preset_t> names;
	for (size_t i = 0; i < drives.size(); i++) {
		std::string dev = "/dev/" + drives[i];
		if (std::find(listed.begin(), listed.end(), dev) != listed.end())
			continue;
		preset_t p;
		p.value = dev;
		p.label = dev;
		for (size_t j = 0; j < links.size(); j++) {
			std::string link = "/dev/disk/by-id/" + links[j];
			char target[PATH_MAX];
			if (realpath(link.c_str(), target) != NULL && dev == target) {
				p.value = link;
				p.label = drives[i] + ": " + links[j];
				break;
			}
		}
		names.push_back(p);
	}
	return names;
}

static void ask_add_cd_drive(void)
{
	int found = 0;
	std::vector<preset_t> drives = cd_drive_names(found);
	imgui_modal_open("Add CD Drive", [drives, found]() {
		if (drives.empty())
			ImGui::TextUnformatted(found ? "Every CD drive is already in the list." : "No CD drives found.");
		for (size_t i = 0; i < drives.size(); i++) {
			if (ImGui::Selectable(drives[i].label.c_str(), false, ImGuiSelectableFlags_NoAutoClosePopups)) {
				add_volume(drives[i].value, true);
				return true;
			}
		}
		ImGui::Spacing();
		return ImGui::Button("Cancel", ImVec2(100, 0));
	});
}

static void move_volume(int from, int to)
{
	if (from < 0 || from >= (int)ed.volumes.size() || from == to)
		return;
	volume_t item = ed.volumes[from];
	ed.volumes.erase(ed.volumes.begin() + from);
	int dest = (from < to) ? to - 1 : to;
	ed.volumes.insert(ed.volumes.begin() + dest, item);
	ed.selected_volume = dest;
}

static void draw_volume_table(void)
{
	int move_from = -1, move_to = -1;
	if (ImGui::BeginTable("volumes", 8, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY,
	                      ImVec2(0, 220))) {
		ImGui::TableSetupScrollFreeze(0, 1);
		ImGui::TableSetupColumn("On", ImGuiTableColumnFlags_WidthFixed, 30);
		ImGui::TableSetupColumn("Location");
		ImGui::TableSetupColumn("Type", ImGuiTableColumnFlags_WidthFixed, 70);
		ImGui::TableSetupColumn("Boot", ImGuiTableColumnFlags_WidthFixed, 50);
		ImGui::TableSetupColumn("CD-ROM", ImGuiTableColumnFlags_WidthFixed, 70);
		ImGui::TableSetupColumn("Floppy", ImGuiTableColumnFlags_WidthFixed, 70);
		ImGui::TableSetupColumn("Locked", ImGuiTableColumnFlags_WidthFixed, 60);
		ImGui::TableSetupColumn("Size", ImGuiTableColumnFlags_WidthFixed, 130);
		ImGui::TableHeadersRow();
		for (int i = 0; i < (int)ed.volumes.size(); i++) {
			volume_t &v = ed.volumes[i];
			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(1);
			std::string row = v.path + "##volume" + std::to_string(i);
			// Selectable pads half the item spacing above and below, so a frame-height size fills the row beside the checkbox.
			ImGui::PushStyleVar(ImGuiStyleVar_SelectableTextAlign, ImVec2(0.0f, 0.5f));
			// AllowOverlap lets the checkboxes drawn over the row take their own clicks
			bool row_clicked = ImGui::Selectable(row.c_str(), ed.selected_volume == i,
			                                     ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowOverlap,
			                                     ImVec2(0, ImGui::GetFrameHeight()));
			ImGui::PopStyleVar();
			if (row_clicked)
				ed.selected_volume = i;
			if (ImGui::BeginDragDropSource()) {
				ImGui::SetDragDropPayload("VOLUME_ROW", &i, sizeof i);
				ImGui::TextUnformatted(v.path.c_str());
				ImGui::EndDragDropSource();
			}
			if (ImGui::BeginDragDropTarget()) {
				if (const ImGuiPayload *payload = ImGui::AcceptDragDropPayload("VOLUME_ROW")) {
					move_from = *(const int *)payload->Data;
					move_to = i;
				}
				ImGui::EndDragDropTarget();
			}
			ImGui::TableSetColumnIndex(0);
			std::string on_id = "##on" + std::to_string(i);
			ImGui::Checkbox(on_id.c_str(), &v.on);
			ImGui::TableSetColumnIndex(2);
			ImGui::AlignTextToFramePadding();
			ImGui::TextUnformatted(v.folder ? "Folder" : v.cdrom ? "CD-ROM" : v.floppy ? "Floppy" : "Disk");
			if (!v.folder) {
				ImGui::BeginDisabled(!v.on);
				ImGui::TableSetColumnIndex(3);
				std::string boot_id = "##boot" + std::to_string(i);
				if (ImGui::Checkbox(boot_id.c_str(), &v.boot) && v.boot)
					for (auto &other : ed.volumes)
						other.boot = &other == &v;
				ImGui::TableSetColumnIndex(4);
				std::string cd_id = "##cdrom" + std::to_string(i);
				if (ImGui::Checkbox(cd_id.c_str(), &v.cdrom) && v.cdrom)
					v.floppy = false;	// a volume goes in one kind of drive
				ImGui::TableSetColumnIndex(5);
				std::string fd_id = "##floppy" + std::to_string(i);
				if (ImGui::Checkbox(fd_id.c_str(), &v.floppy) && v.floppy)
					v.cdrom = false;
				if (!v.floppy)
					v.locked = false;	// '*' on a disk would make it a CD-ROM
				else {
					ImGui::TableSetColumnIndex(6);
					bool read_only = host_read_only(v.path);
					bool shown = v.locked || read_only;
					std::string lock_id = "##locked" + std::to_string(i);
					ImGui::BeginDisabled(read_only);
					if (ImGui::Checkbox(lock_id.c_str(), &shown))
						v.locked = shown;
					ImGui::EndDisabled();
				}
				ImGui::EndDisabled();
			}
			ImGui::TableSetColumnIndex(7);
			ImGui::AlignTextToFramePadding();
			ImGui::TextUnformatted(v.size.c_str());
		}
		ImGui::EndTable();
	}
	move_volume(move_from, move_to);
}

static void draw_volumes_pane(void)
{
	check_pref("Use CD-ROM driver", "nocdrom", true);

	ImGui::Spacing();
	draw_volume_table();
	ImGui::Spacing();

	if (ImGui::Button("Add...", ImVec2(120, 0))) {
		imgui_browse_open(IMGUI_BROWSE_OPEN_FILE, GetString(STR_ADD_VOLUME_TITLE), NULL,
		                  GetString(STR_SELECT_BUTTON), [](const std::string &p) {
			add_volume(p, guess_if_cdrom(p));
		}, true, true);
	}
	ImGui::SameLine();
	ImGui::BeginDisabled(count_folders() >= EXTFS_MAX_FOLDERS);
	if (ImGui::Button("Add Folder...", ImVec2(120, 0))) {
		imgui_browse_open(IMGUI_BROWSE_SELECT_FOLDER, GetString(STR_BROWSE_FOLDER_TITLE), NULL,
		                  GetString(STR_SELECT_BUTTON), [](const std::string &p) {
			share_folder(p);
		}, false, true);
	}
	ImGui::EndDisabled();
	ImGui::SameLine();
	if (ImGui::Button("Add CD Drive...", ImVec2(120, 0)))
		ask_add_cd_drive();
	ImGui::SameLine();
	if (ImGui::Button("Create...", ImVec2(120, 0))) {
		imgui_browse_open(IMGUI_BROWSE_SAVE_FILE, GetString(STR_CREATE_VOLUME_TITLE), NULL,
		                  GetString(STR_CREATE_BUTTON), [](const std::string &p) {
			ask_create_volume(p);
		});
	}
	ImGui::SameLine();
	bool can_remove = ed.selected_volume >= 0 && ed.selected_volume < (int)ed.volumes.size();
	ImGui::BeginDisabled(!can_remove);
	if (ImGui::Button("Remove", ImVec2(120, 0))) {
		ed.volumes.erase(ed.volumes.begin() + ed.selected_volume);
		ed.selected_volume = -1;
	}
	ImGui::EndDisabled();
}

/*
 *  Video and audio
 */

// Writes the "screen" pref from the display mode and the resolution text.
static void set_screen_pref(void)
{
	int width = 0, height = 0;
	sscanf(ed.screen_res.c_str(), "%d x %d", &width, &height);
	char screen[64];
	snprintf(screen, sizeof screen, ed.display_full ? "dga/%d/%d" : "win/%d/%d", width, height);
	PrefsReplaceString("screen", screen);
	// Old prefs are now migrated
	PrefsRemoveItem("windowmodes");
	PrefsRemoveItem("screenmodes");
}

#if EXTRA_SCREENS_SUPPORTED
// Writes "screen2"/"screen3" from the resolution text
static void set_extra_screen_pref(int i)
{
	int width = 0, height = 0;
	sscanf(ed.extra_res[i].c_str(), "%d x %d", &width, &height);
	char size[64];
	snprintf(size, sizeof size, "%d/%d", width, height);
	PrefsReplaceString(i ? "screen3" : "screen2", size);
}

// More than one screen means the pointer moves between windows, so "Never grab the mouse"
// is forced on; going back to one screen restores the user's own setting
static void set_monitors(int from, int to)
{
	if (from == 1 && to > 1) {
		PrefsReplaceBool("hardcursor_saved", PrefsFindBool("hardcursor"));
		PrefsReplaceBool("hardcursor", true);
	} else if (from > 1 && to == 1) {
		PrefsReplaceBool("hardcursor", PrefsFindBool("hardcursor_saved"));
		PrefsRemoveItem("hardcursor_saved");
	}
	PrefsReplaceInt32("monitors", to);
}
#endif

static void draw_video_pane(void)
{
	label("Start as:");
	ImGui::BeginGroup();
	if (ImGui::RadioButton("Window", !ed.display_full)) {
		ed.display_full = false;
		set_screen_pref();
	}
	ImGui::SameLine();
	if (ImGui::RadioButton("Full screen", ed.display_full)) {
		ed.display_full = true;
		set_screen_pref();
	}
	ImGui::EndGroup();

	label("Resolution:");
	std::vector<preset_t> res_presets;
	for (int i = 0; screen_res_values[i]; i++) {
		preset_t p;
		p.value = screen_res_values[i];
		p.label = p.value;
		res_presets.push_back(p);
	}
	if (edit_combo("##screen-res", ed.screen_res, res_presets, 200))
		set_screen_pref();

#if EXTRA_SCREENS_SUPPORTED
	label("Monitors:");
	int monitors = extra_screens_monitors_pref();
	static const char *const monitor_counts[] = { "1", "2", "3" };
	ImGui::SetNextItemWidth(80);
	if (ImGui::BeginCombo("##monitors", monitor_counts[monitors - 1])) {
		for (int n = 1; n <= 3; n++) {
			if (ImGui::Selectable(monitor_counts[n - 1], n == monitors) && n != monitors)
				set_monitors(monitors, n);
		}
		ImGui::EndCombo();
	}
	monitors = extra_screens_monitors_pref();
	for (int i = 0; i < 2; i++) {
		char text[48], id[32];
		snprintf(text, sizeof text, "Monitor %d resolution:", i + 2);
		snprintf(id, sizeof id, "##screen%d-res", i + 2);
		label(text);
		if (edit_combo(id, ed.extra_res[i], res_presets, 200, monitors >= i + 2))
			set_extra_screen_pref(i);
	}
#endif

	label("Refresh rate:");
	combo_int_pref("##frameskip", "frameskip", frameskip_items, 6);

	label("Renderer (next launch):");
	combo_str_pref("##sdlrender", "sdlrender", sdlrender_items, 3, "opengl");
	ImGui::SameLine();
	check_pref("VSync", "sdl_vsync");

	label("Scale factor:");
	if (edit_text("##mag_rate", ed.mag_rate, 80))
		PrefsReplaceString("mag_rate", ed.mag_rate.c_str());
	ImGui::SameLine();
	check_pref("Integer Scaling", "scale_integer");
	ImGui::SameLine();
	check_pref("Nearest", "scale_nearest");

	ImGui::Spacing();
	ImGui::SeparatorText("Audio");
	check_pref("Enable sound output", "nosound", true);
	check_pref("Startup chime", "startupchime", false, !PrefsFindBool("nosound"));
	check_pref("Enable sound input (microphone)", "soundinput");
	sound_input_combo();
}

/*
 *  Gamepad remapping
 */

// Mac keys offered for controller bindings, as ADB keycodes
static const struct {
	int code;
	const char *name;
} mac_keys[] = {
	{ 0, "A" }, { 11, "B" }, { 8, "C" }, { 2, "D" }, { 14, "E" }, { 3, "F" }, { 5, "G" }, { 4, "H" },
	{ 34, "I" }, { 38, "J" }, { 40, "K" }, { 37, "L" }, { 46, "M" }, { 45, "N" }, { 31, "O" }, { 35, "P" },
	{ 12, "Q" }, { 15, "R" }, { 1, "S" }, { 17, "T" }, { 32, "U" }, { 9, "V" }, { 13, "W" }, { 7, "X" },
	{ 16, "Y" }, { 6, "Z" },
	{ 29, "0" }, { 18, "1" }, { 19, "2" }, { 20, "3" }, { 21, "4" }, { 23, "5" }, { 22, "6" }, { 26, "7" },
	{ 28, "8" }, { 25, "9" },
	{ 50, "`" }, { 27, "-" }, { 24, "=" }, { 33, "[" }, { 30, "]" }, { 42, "\\" }, { 41, ";" }, { 39, "'" },
	{ 43, "," }, { 47, "." }, { 44, "/" },
	{ 36, "Return" }, { 48, "Tab" }, { 49, "Space" }, { 51, "Delete" }, { 53, "Escape" },
	{ 117, "Forward Delete" }, { 114, "Help" }, { 115, "Home" }, { 116, "Page Up" }, { 119, "End" },
	{ 121, "Page Down" },
	{ 56, "Shift" }, { 57, "Caps Lock" }, { 54, "Control" }, { 58, "Option" }, { 55, "Command" },
	{ 59, "Left Arrow" }, { 60, "Right Arrow" }, { 61, "Down Arrow" }, { 62, "Up Arrow" },
	{ 122, "F1" }, { 120, "F2" }, { 99, "F3" }, { 118, "F4" }, { 96, "F5" }, { 97, "F6" }, { 98, "F7" },
	{ 100, "F8" }, { 101, "F9" }, { 109, "F10" }, { 103, "F11" }, { 111, "F12" },
	{ 82, "Keypad 0" }, { 83, "Keypad 1" }, { 84, "Keypad 2" }, { 85, "Keypad 3" }, { 86, "Keypad 4" },
	{ 87, "Keypad 5" }, { 88, "Keypad 6" }, { 89, "Keypad 7" }, { 91, "Keypad 8" }, { 92, "Keypad 9" },
	{ 65, "Keypad ." }, { 69, "Keypad +" }, { 78, "Keypad -" }, { 67, "Keypad *" }, { 75, "Keypad /" },
	{ 76, "Keypad Enter" },
};

static std::string mac_key_name(int code)
{
	if (code == GAMEPAD_NO_KEY)
		return "None";
	if (code == GAMEPAD_MOUSE_BUTTON)
		return "Mouse button";
	if (code == GAMEPAD_CONTROL_CLICK)
		return "Control-click";
	for (const auto &key : mac_keys)
		if (key.code == code)
			return key.name;
	return "Keycode " + std::to_string(code);
}

// Drop-down of Mac keys; returns true when the user picked a different one
static bool key_combo(const char *id, int *code)
{
	bool changed = false;
	if (ImGui::BeginCombo(id, mac_key_name(*code).c_str())) {
		if (ImGui::Selectable("None", *code == GAMEPAD_NO_KEY)) {
			*code = GAMEPAD_NO_KEY;
			changed = true;
		}
		if (ImGui::Selectable("Mouse button", *code == GAMEPAD_MOUSE_BUTTON)) {
			*code = GAMEPAD_MOUSE_BUTTON;
			changed = true;
		}
		if (ImGui::Selectable("Control-click", *code == GAMEPAD_CONTROL_CLICK)) {
			*code = GAMEPAD_CONTROL_CLICK;
			changed = true;
		}
		ImGui::Separator();
		for (const auto &key : mac_keys) {
			if (ImGui::Selectable(key.name, key.code == *code)) {
				*code = key.code;
				changed = true;
			}
		}
		ImGui::EndCombo();
	}
	return changed;
}

static SDL_JoystickID remap_controller_id;

static const char *controller_name(SDL_JoystickID id)
{
	const char *name = SDL_GetGamepadNameForID(id);
	return name ? name : "Unknown controller";
}

static bool draw_remap_controller(void)
{
	int count = 0;
	SDL_JoystickID *ids = SDL_GetGamepads(&count);
	if (count == 0) {
		ImGui::TextUnformatted("No controllers detected. Connect one, then reopen this window.");
	} else {
		int selected = 0;
		for (int i = 0; i < count; i++)
			if (ids[i] == remap_controller_id)
				selected = i;
		remap_controller_id = ids[selected];

		ImGui::SetNextItemWidth(360);
		if (ImGui::BeginCombo("Controller", controller_name(remap_controller_id))) {
			for (int i = 0; i < count; i++)
				if (ImGui::Selectable(controller_name(ids[i]), i == selected))
					remap_controller_id = ids[i];
			ImGui::EndCombo();
		}

		char guid[64];
		SDL_GUIDToString(SDL_GetGamepadGUIDForID(remap_controller_id), guid, sizeof guid);
		int codes[GAMEPAD_CONTROL_COUNT];
		gamepad_get_bindings(guid, codes);

		bool changed = false;
		int source = gamepad_pointer_source();
		if (ImGui::BeginChild("bindings", ImVec2(560, 380), ImGuiChildFlags_Borders)) {
			if (ImGui::BeginTable("controls", 2)) {
				ImGui::TableSetupColumn("Control", ImGuiTableColumnFlags_WidthFixed, LABEL_WIDTH);
				ImGui::TableSetupColumn("Mac key", ImGuiTableColumnFlags_WidthStretch);
				for (int c = 0; c < GAMEPAD_CONTROL_COUNT; c++) {
					ImGui::TableNextRow();
					ImGui::TableSetColumnIndex(0);
					ImGui::AlignTextToFramePadding();
					ImGui::TextUnformatted(gamepad_controls[c].label);
					ImGui::TableSetColumnIndex(1);
					if (gamepad_moves_pointer(c, source)) {
						ImGui::AlignTextToFramePadding();
						ImGui::TextDisabled("Moves the pointer");
						continue;
					}
					ImGui::PushID(c);
					ImGui::SetNextItemWidth(200);
					if (key_combo("##key", &codes[c]))
						changed = true;
					ImGui::PopID();
				}
				ImGui::EndTable();
			}
		}
		ImGui::EndChild();
		if (changed)
			gamepad_set_bindings(guid, codes);
	}
	SDL_free(ids);

	ImGui::Spacing();
	return ImGui::Button("Close", ImVec2(120, 0));
}

static void open_remap_controller(void)
{
	imgui_modal_open("Remap Controller", []() { return draw_remap_controller(); });
}

/*
 *  Input
 */

static void draw_input_pane(void)
{
	ImGui::SeparatorText("Keyboard");
	bool keycodes = PrefsFindBool("keycodes");
	check_pref("Use keycode file:", "keycodes");
	label("Keycode file:");
	if (edit_text("##keycodefile", ed.keycodefile, 380, keycodes)) set_string_pref("keycodefile", ed.keycodefile);
	ImGui::SameLine();
	ImGui::BeginDisabled(!keycodes);
	if (ImGui::Button("Browse...##keycodefile"))
		imgui_browse_open(IMGUI_BROWSE_OPEN_FILE, GetString(STR_BROWSE_TITLE), ed.keycodefile.c_str(),
		                  GetString(STR_SELECT_BUTTON), [](const std::string &p) {
			ed.keycodefile = p;
			set_string_pref("keycodefile", p);
		});
	ImGui::EndDisabled();

	ImGui::Spacing();
	bool swapped = PrefsFindBool("swap_opt_cmd");
	check_pref("Swap Mac OS modifier keys", "swap_opt_cmd");
	ImGui::Text("%s  ->  Opt", swapped ? "Super" : "Alt");
	ImGui::Text("%s  ->  Cmd", swapped ? "Alt" : "Super");

	ImGui::SeparatorText("Mouse");
	check_pref("Never grab the mouse", "hardcursor", false, extra_screens_monitors_pref() == 1);
	label("Mouse wheel:");
	int mode = PrefsFindInt32("mousewheelmode");
	if (ImGui::RadioButton("Scrolls page##wheel", mode == 0))
		PrefsReplaceInt32("mousewheelmode", 0);
	ImGui::SameLine();
	if (ImGui::RadioButton("Moves cursor:##wheel", mode != 0))
		PrefsReplaceInt32("mousewheelmode", 1);
	ImGui::SameLine();
	spin_pref("##mousewheellines", "mousewheellines", -99, 99, mode != 0);
	ImGui::SameLine();
	ImGui::TextUnformatted("lines");

	ImGui::SeparatorText("Gamepad");
	label("Controller database:");
	if (edit_text("##gamecontrollerdb", ed.gamecontrollerdb, 380)) {
		set_string_pref("gamecontrollerdb", ed.gamecontrollerdb);
		gamepad_load_database();
	}
	ImGui::SameLine();
	if (ImGui::Button("Browse...##gamecontrollerdb"))
		imgui_browse_open(IMGUI_BROWSE_OPEN_FILE, GetString(STR_BROWSE_TITLE), ed.gamecontrollerdb.c_str(),
		                  GetString(STR_SELECT_BUTTON), [](const std::string &p) {
			ed.gamecontrollerdb = p;
			set_string_pref("gamecontrollerdb", p);
			gamepad_load_database();
		});
	ImGui::TextDisabled("Empty: use gamecontrollerdb.txt from the config directory, the executable's directory, or the install.");
	label("Moves the pointer:");
	combo_str_pref("##gamepadpointer", "gamepadpointer", gamepadpointer_items,
	               sizeof gamepadpointer_items / sizeof gamepadpointer_items[0], "none");
	bool pointer = gamepad_pointer_source() != GAMEPAD_POINTER_NONE;
	label("Pointer mode:");
	combo_str_pref("##gamepadpointermode", "gamepadpointermode", gamepadpointermode_items,
	               sizeof gamepadpointermode_items / sizeof gamepadpointermode_items[0], "mouse", pointer);
	const char *pmode = PrefsFindString("gamepadpointermode");
	label("Pointer speed:");
	spin_pref("##gamepadpointerspeed", "gamepadpointerspeed", 50, 5000,
	          pointer && !(pmode && !strcmp(pmode, "joystick")));
	ImGui::SameLine();
	ImGui::TextUnformatted("pixels per second");
	ImGui::Spacing();
	if (ImGui::Button("Remap Controller..."))
		open_remap_controller();
}

/*
 *  Ports
 */

/*
 *  Create and delete tap devices
 *
 *  Making a tap needs root, so the commands run through pkexec, which asks
 *  the session's polkit agent for authorization. The child runs in the
 *  background and is polled each frame so the window stays responsive while
 *  the password prompt is open.
 */

#if ENABLE_TUNTAP
extern char **environ;
static std::vector<preset_t> ethernet_names(void);
static bool ethernet_usable(void);

namespace {

struct tap_job_t {
	pid_t pid = -1;
	int fd = -1;
	bool create = false;
	std::string name, output;
};

tap_job_t tap_job;

} // namespace

static bool tap_job_busy(void)
{
	return tap_job.pid >= 0;
}

static bool tap_name_ok(const std::string &name)
{
	if (name.compare(0, 3, "tap") != 0 || name.size() >= 16)	// IFNAMSIZ is 16
		return false;
	for (size_t i = 0; i < name.size(); i++) {
		if (!isalnum((unsigned char)name[i]))
			return false;
	}
	return true;
}

// True for a tap device owned by the current user, the only kind we may delete
static bool tap_is_mine(const std::string &name)
{
	if (!tap_name_ok(name))
		return false;
	std::string base = "/sys/class/net/" + name;
	unsigned flags = 0;
	long owner = -1;
	FILE *f = fopen((base + "/tun_flags").c_str(), "r");
	if (!f)
		return false;
	bool ok = fscanf(f, "%x", &flags) == 1;
	fclose(f);
	if (!ok || !(flags & 0x0002))	// IFF_TAP
		return false;
	f = fopen((base + "/owner").c_str(), "r");
	if (!f)
		return false;
	ok = fscanf(f, "%ld", &owner) == 1;
	fclose(f);
	return ok && owner == (long)getuid();
}

// pkexec runs commands with PATH=/usr/sbin:/usr/bin:/sbin:/bin
static bool ip_installed(void)
{
	static const char *const paths[] = { "/usr/sbin/ip", "/usr/bin/ip", "/sbin/ip", "/bin/ip" };
	for (const char *p : paths) {
		if (access(p, X_OK) == 0)
			return true;
	}
	return false;
}

static const char IP_MISSING_MSG[] = "The ip command (package iproute2) was not found. Install iproute2 and try again.";

static std::string next_free_tap(void)
{
	for (int i = 0; i < 64; i++) {
		std::string name = "tap" + std::to_string(i);
		struct stat st;
		if (stat(("/sys/class/net/" + name).c_str(), &st) != 0)
			return name;
	}
	return std::string();
}

static void tap_job_start(bool create, const std::string &name)
{
	// Exit 3, not the shell's 127, if ip is missing: pkexec uses 127 for refused authorization
	const char *script = create
		? "command -v ip >/dev/null || { echo 'The ip command (package iproute2) was not found.' >&2; exit 3; }; "
		  "ip tuntap add dev \"$1\" mode tap user \"$2\" && ip link set dev \"$1\" up"
		: "command -v ip >/dev/null || { echo 'The ip command (package iproute2) was not found.' >&2; exit 3; }; "
		  "ip tuntap del dev \"$1\" mode tap";
	std::string uid = std::to_string(getuid());
	std::vector<const char *> args = { "pkexec", "/bin/sh", "-c", script, "sh", name.c_str() };
	if (create)
		args.push_back(uid.c_str());
	args.push_back(NULL);

	int p[2];
	if (pipe2(p, O_CLOEXEC) < 0) {
		imgui_message_box("Tap device", strerror(errno), "OK");
		return;
	}
	// No terminal for pkexec: it must use the session's graphical or TUI agent
	posix_spawn_file_actions_t fa;
	posix_spawn_file_actions_init(&fa);
	posix_spawn_file_actions_addopen(&fa, 0, "/dev/null", O_RDONLY, 0);
	posix_spawn_file_actions_addopen(&fa, 1, "/dev/null", O_WRONLY, 0);
	posix_spawn_file_actions_adddup2(&fa, p[1], 2);
	pid_t pid;
	int rc = posix_spawnp(&pid, "pkexec", &fa, NULL, (char *const *)args.data(), environ);
	posix_spawn_file_actions_destroy(&fa);
	close(p[1]);
	if (rc != 0) {
		close(p[0]);
		std::string msg = "Cannot run pkexec (" + std::string(strerror(rc)) + "). Install polkit, or run this as root yourself:\n\n";
		msg += create ? "ip tuntap add dev " + name + " mode tap user " + uid + "\nip link set dev " + name + " up"
		              : "ip tuntap del dev " + name + " mode tap";
		imgui_message_box(create ? "Create tap" : "Delete tap", msg.c_str(), "OK");
		return;
	}
	fcntl(p[0], F_SETFL, O_NONBLOCK);
	tap_job.pid = pid;
	tap_job.fd = p[0];
	tap_job.create = create;
	tap_job.name = name;
	tap_job.output.clear();
}

static void tap_job_drain(void)
{
	char buf[256];
	ssize_t n;
	while ((n = read(tap_job.fd, buf, sizeof buf)) > 0) {
		if (tap_job.output.size() < 1024)
			tap_job.output.append(buf, (size_t)n);
	}
}

// Called every frame; finishes the job once pkexec has exited
static void tap_job_poll(void)
{
	if (!tap_job_busy())
		return;
	tap_job_drain();
	int status = 0;
	pid_t r = waitpid(tap_job.pid, &status, WNOHANG);
	if (r == 0)
		return;
	tap_job_drain();
	close(tap_job.fd);
	bool ok = r > 0 && WIFEXITED(status) && WEXITSTATUS(status) == 0;
	int code = (r > 0 && WIFEXITED(status)) ? WEXITSTATUS(status) : -1;
	tap_job_t job = tap_job;
	tap_job.pid = -1;
	tap_job.fd = -1;

	ed.ether_presets = ethernet_names();
	const char *title = job.create ? "Create tap" : "Delete tap";
	if (ok) {
		if (job.create) {
			ed.ether = job.name;
			PrefsReplaceString("ether", ed.ether.c_str());
		} else if (ed.ether == job.name) {
			ed.ether.clear();
			set_string_pref("ether", ed.ether);
		}
		return;
	}
	std::string msg = std::string(job.create ? "Could not create " : "Could not delete ") + job.name + ".";
	if (code == 126 || code == 127)
		msg += " Authorization was cancelled or refused.";
	while (!job.output.empty() && (job.output.back() == '\n' || job.output.back() == ' '))
		job.output.pop_back();
	if (!job.output.empty())
		msg += "\n\n" + job.output;
	else if (code > 0 && code != 126 && code != 127)
		msg += " (exit status " + std::to_string(code) + ")";
	imgui_message_box(title, msg.c_str(), "OK");
}

static void ask_create_tap(void)
{
	if (!ip_installed()) {
		imgui_message_box("Create tap", IP_MISSING_MSG, "OK");
		return;
	}
	std::string name = next_free_tap();
	if (name.empty()) {
		imgui_message_box("Create tap", "Tap names tap0 to tap63 are all in use.", "OK");
		return;
	}
	std::string uid = std::to_string(getuid());
	imgui_modal_open("Create tap", [name, uid]() {
		ImGui::PushTextWrapPos(ImGui::GetFontSize() * 34.0f);
		ImGui::TextWrapped("Create the tap device %s for your user and bring it up? "
		                   "This needs administrator rights, so you will be asked to authorize it. It runs, as root:", name.c_str());
		ImGui::PopTextWrapPos();
		ImGui::Spacing();
		ImGui::Text("  ip tuntap add dev %s mode tap user %s", name.c_str(), uid.c_str());
		ImGui::Text("  ip link set dev %s up", name.c_str());
		ImGui::Spacing();
		bool ok = ImGui::Button("Create", ImVec2(100, 0));
		ImGui::SameLine();
		bool cancel = ImGui::Button("Cancel", ImVec2(100, 0));
		if (ok)
			tap_job_start(true, name);
		return ok || cancel;
	});
}

static void ask_delete_tap(const std::string &name)
{
	if (!ip_installed()) {
		imgui_message_box("Delete tap", IP_MISSING_MSG, "OK");
		return;
	}
	imgui_modal_open("Delete tap", [name]() {
		ImGui::PushTextWrapPos(ImGui::GetFontSize() * 34.0f);
		ImGui::TextWrapped("Delete the tap device %s? This needs administrator rights, so you will be asked to authorize it. "
		                   "Any emulator using it loses its network, and the Ethernet setting is cleared. It runs, as root:", name.c_str());
		ImGui::PopTextWrapPos();
		ImGui::Spacing();
		ImGui::Text("  ip tuntap del dev %s mode tap", name.c_str());
		ImGui::Spacing();
		bool ok = ImGui::Button("Delete", ImVec2(100, 0));
		ImGui::SameLine();
		bool cancel = ImGui::Button("Cancel", ImVec2(100, 0));
		if (ok && tap_is_mine(name))
			tap_job_start(false, name);
		return ok || cancel;
	});
}

static void draw_tap_buttons(void)
{
	bool busy = tap_job_busy();
	ImGui::BeginDisabled(busy || !ethernet_usable());
	if (ImGui::Button(busy ? "Waiting..." : "Create tap", ImVec2(90, 0)))
		ask_create_tap();
	ImGui::EndDisabled();
	ImGui::SameLine();
	ImGui::BeginDisabled(busy || !tap_is_mine(ed.ether));
	if (ImGui::Button("Delete tap", ImVec2(90, 0)))
		ask_delete_tap(ed.ether);
	ImGui::EndDisabled();
}
#else
static bool tap_job_busy(void)
{
	return false;
}
#endif

static bool ethernet_usable(void)
{
	return !PrefsFindBool("udptunnel") || PrefsFindBool("udpappletalkonly");
}

#if ENABLE_TUNTAP
// The TAP MAC address applies to a tap without the UDP tunnel, which
// replaces the Mac's address with one made from the host's IP address
static void draw_tap_mac(void)
{
	bool tap = ed.ether == "tun" || ed.ether.compare(0, 3, "tap") == 0;
	bool enabled = tap && !PrefsFindBool("udptunnel");
	label("TAP MAC Address:");
	if (edit_text("##tapmac", ed.tapmac, 160, enabled, "new each launch"))
		set_string_pref("tapmac", ed.tapmac);
	ImGui::SameLine();
	ImGui::BeginDisabled(!enabled);
	if (ImGui::Button("New", ImVec2(90, 0))) {
		char mac[18];
		if (new_tap_mac(mac)) {
			ed.tapmac = mac;
			set_string_pref("tapmac", ed.tapmac);
		}
	}
	ImGui::EndDisabled();
	uint8_t bytes[6];
	if (enabled && !ed.tapmac.empty() && !parse_tap_mac(ed.tapmac.c_str(), bytes)) {
		ImGui::SameLine();
		ImGui::AlignTextToFramePadding();
		ImGui::TextColored(ImVec4(1.0f, 0.5f, 0.4f, 1.0f), "Not a valid MAC address");
	}
}
#endif

static std::vector<preset_t> scanner_names(bool search);

// "redir" lines, which slirp reads when the emulator starts
static void draw_port_forwards(void)
{
	static const char *const protocols[] = { "tcp", "udp" };
	static int protocol = 0, host_port = 5555, guest_port = 5555;
	bool slirp = ed.ether == "slirp";

	ImGui::BeginDisabled(!slirp);
	label("Port forwards:");
	ImGui::SetNextItemWidth(70);
	ImGui::Combo("##redir_protocol", &protocol, protocols, 2);
	ImGui::SameLine();
	ImGui::TextUnformatted("Linux");
	ImGui::SameLine();
	ImGui::SetNextItemWidth(80);
	ImGui::InputInt("##redir_host", &host_port, 0, 0);
	ImGui::SameLine();
	ImGui::TextUnformatted("to Mac");
	ImGui::SameLine();
	ImGui::SetNextItemWidth(80);
	ImGui::InputInt("##redir_guest", &guest_port, 0, 0);
	ImGui::SameLine();
	bool valid = host_port >= 1 && host_port <= 65535 && guest_port >= 1 && guest_port <= 65535;
	ImGui::BeginDisabled(!valid);
	if (ImGui::Button("Add")) {
		char line[32];
		snprintf(line, sizeof line, "%s:%d::%d", protocols[protocol], host_port, guest_port);
		const char *old;
		int i = 0;
		while ((old = PrefsFindString("redir", i)) != NULL && strcmp(old, line) != 0)
			i++;
		if (old == NULL)
			PrefsAddString("redir", line);
	}
	ImGui::EndDisabled();

	int remove = -1;
	const char *line;
	for (int i = 0; (line = PrefsFindString("redir", i)) != NULL; i++) {
		ImGui::PushID(i);
		label("");
		if (ImGui::SmallButton("Remove"))
			remove = i;
		ImGui::SameLine();
		ImGui::TextUnformatted(line);
		ImGui::PopID();
	}
	if (remove >= 0)
		PrefsRemoveItem("redir", remove);
	ImGui::EndDisabled();
	if (!slirp) {
		label("");
		ImGui::TextDisabled("Needs the Ethernet interface set to slirp");
	}
}

static void draw_ports_pane(void)
{
	label("Modem port:");
	if (edit_combo("##seriala", ed.seriala, ed.serial_presets, 260, true, "None"))
		set_string_pref("seriala", ed.seriala);
	label("Printer port:");
	if (edit_combo("##serialb", ed.serialb, ed.serial_presets, 260, true, "None"))
		set_string_pref("serialb", ed.serialb);
	label("CUPS printer:");
	bool cups = ed.seriala == CUPS_PORT_NAME || ed.serialb == CUPS_PORT_NAME;
	if (edit_combo("##cupsprinter", ed.cupsprinter, ed.cups_presets, 260, cups, "Default printer"))
		set_string_pref("cupsprinter", ed.cupsprinter);
	label("Scanner:");
	if (edit_combo("##scanner", ed.scanner, ed.scanner_presets, 260, true, "None"))
		set_string_pref("scanner", ed.scanner);
	ImGui::SameLine();
	if (ImGui::Button("Find Scanners"))
		ed.scanner_presets = scanner_names(true);
	label("Scanner SCSI ID:");
	spin_pref("##scannerid", "scannerid", 0, 6, !ed.scanner.empty());
	label("FileWriter folder:");
	if (edit_text("##filewriterdir", ed.filewriterdir, 380)) set_string_pref("filewriterdir", ed.filewriterdir);
	ImGui::SameLine();
	if (ImGui::Button("Browse...##filewriterdir"))
		imgui_browse_open(IMGUI_BROWSE_SELECT_FOLDER, GetString(STR_BROWSE_FOLDER_TITLE), ed.filewriterdir.c_str(),
		                  GetString(STR_SELECT_BUTTON), [](const std::string &p) {
			ed.filewriterdir = p;
			set_string_pref("filewriterdir", p);
		});
	label("Ethernet interface:");
	if (edit_combo("##ether", ed.ether, ed.ether_presets, 260, ethernet_usable()))
		PrefsReplaceString("ether", ed.ether.c_str());
#if ENABLE_TUNTAP
	ImGui::SameLine();
	draw_tap_buttons();
	draw_tap_mac();
#endif

	ImGui::Spacing();
	bool tunnel = PrefsFindBool("udptunnel");
	check_pref("Tunnel Mac OS networking over UDP", "udptunnel");
	label("UDP Port:");
	spin_pref("##udpport", "udpport", 1, 65535, tunnel);
	check_pref("Tunnel AppleTalk only (use Ethernet for Internet)", "udpappletalkonly", false, tunnel);

	ImGui::Spacing();
	draw_port_forwards();
	bool redir = PrefsFindBool("redir_lan");
	check_pref("Allow port forwards from other computers", "redir_lan");
	label("SLIRP Forward Address:");
	if (edit_text("##redir_lan_addr", ed.redir_lan_addr, 200, redir))
		set_string_pref("redir_lan_addr", ed.redir_lan_addr);

	ImGui::Spacing();
	label("GDB Debug Server Port:");
	spin_pref("##gdb-port", "gdb-port", 0, 65535);

#if ENABLE_TUNTAP
	ImGui::Spacing();
	ImGui::TextDisabled("Note: NAT is disabled by default on legacy tun mode");
	ImGui::TextDisabled("Note: You must make a bridge for the TAP to access the internet");
#endif
}

/*
 *  Memory and misc
 */

static void draw_system_pane(void)
{
	std::vector<preset_t> ram_presets;
	int ram_sizes[] = { 16, 32, 64, 128, 256, 512 };
	for (int size : ram_sizes) {
		preset_t p;
		p.value = std::to_string(size) + " MB";
		p.label = p.value;
		ram_presets.push_back(p);
	}
	label("Mac OS RAM size:");
	if (edit_combo("##ramsize", ed.ramsize, ram_presets, 160)) {
		int size_mb = atoi(ed.ramsize.c_str());
		if (size_mb >= 4 && size_mb <= 1024)
			PrefsReplaceInt32("ramsize", size_mb << 20);
	}

	label("Mac model ID:");
	int modelid = PrefsFindInt32("modelid");
	const char *model_preview = "";
	for (const int_item_t &item : modelid_items) {
		if (item.value == modelid)
			model_preview = item.label;
	}
	ImGui::SetNextItemWidth(260);
	if (ImGui::BeginCombo("##modelid", model_preview)) {
		for (const int_item_t &item : modelid_items) {
			if (ImGui::Selectable(item.label, item.value == modelid) && item.value != modelid) {
				int model_cpu = ModelCPUType(item.value);
				PrefsReplaceInt32("modelid", item.value);
				PrefsReplaceInt32("cpu", model_cpu);
				PrefsReplaceBool("fpu", true);
				PrefsReplaceInt32("cpuspeed", CPUSpeedSnap(model_cpu, PrefsFindInt32("cpuspeed")));
			}
		}
		ImGui::EndCombo();
	}

	// The model decides the CPU (see mac_model.h); "cpu" and "fpu" apply only to unlisted models
	int cpu = ModelCPUType(PrefsFindInt32("modelid"));
	bool fpu = true;
	if (cpu < 0) {
		cpu = PrefsFindInt32("cpu");
		fpu = PrefsFindBool("fpu") || cpu >= 4;
	}
	label("CPU type:");
	ImGui::Text("%s%s", CPUSpeedInfo(cpu).name, fpu ? " with FPU" : "");

	label("CPU speed limit:");
	bool limit = PrefsFindBool("cpulimit");
	if (ImGui::Checkbox("##cpulimit", &limit))
		PrefsReplaceBool("cpulimit", limit);
	ImGui::SameLine();
	int mhz = CPUSpeedSnap(cpu, PrefsFindInt32("cpuspeed"));
	std::string mhz_preview = std::to_string(mhz) + " MHz";
	ImGui::SetNextItemWidth(120);
	if (ImGui::BeginCombo("##cpuspeed", mhz_preview.c_str())) {
		for (const cpu_speed_preset_t &preset : CPUSpeedPresets(cpu)) {
			std::string item = std::to_string(preset.mhz) + " MHz";
			if (ImGui::Selectable(item.c_str(), preset.mhz == mhz))
				PrefsReplaceInt32("cpuspeed", preset.mhz);
		}
		ImGui::EndCombo();
	}

	label("Speed limit hotkey:");
	const char *hotkey_pref = PrefsFindString("speedhotkey");
	std::string hotkey = hotkey_pref ? hotkey_pref : "ctrl+f12";
	const char *hotkey_preview = hotkey.c_str();
	for (const str_item_t &item : speedhotkey_items) {
		if (hotkey == item.value)
			hotkey_preview = item.label;
	}
	ImGui::SetNextItemWidth(120);
	if (ImGui::BeginCombo("##speedhotkey", hotkey_preview)) {
		for (const str_item_t &item : speedhotkey_items) {
			if (ImGui::Selectable(item.label, hotkey == item.value))
				PrefsReplaceString("speedhotkey", item.value);
		}
		ImGui::EndCombo();
	}

	label("ROM file:");
	if (edit_text("##rom", ed.rom, 380)) set_string_pref("rom", ed.rom);
	ImGui::SameLine();
	if (ImGui::Button("Browse...##rom"))
		imgui_browse_open(IMGUI_BROWSE_OPEN_FILE, GetString(STR_BROWSE_TITLE), ed.rom.c_str(),
		                  GetString(STR_SELECT_BUTTON), [](const std::string &p) {
			ed.rom = p;
			set_string_pref("rom", p);
		});

	ImGui::Spacing();
	check_pref("Ignore illegal memory accesses", "ignoresegv");
	check_pref("Don't use CPU when idle", "idlewait");
	check_pref("Show settings window on startup", "nogui", true);
}

/*
 *  JIT
 */

static bool is_jit_capable(void)
{
#if USE_JIT
	return true;
#else
	return false;
#endif
}

static void draw_jit_pane(void)
{
	bool capable = is_jit_capable();
	bool jit = PrefsFindBool("jit") && capable;
	ImGui::BeginDisabled(!capable);
	check_pref("Enable JIT compiler", "jit");
	ImGui::EndDisabled();
	check_pref("Compile FPU instructions", "jitfpu", false, jit);
	check_pref("Enable lazy invalidation of translation cache", "jitlazyflush", false, jit);
	check_pref("Translate through constant jumps (inline blocks)", "jitinline", false, jit);

	std::vector<preset_t> cache_presets;
	int cache_sizes[] = { 2, 4, 8, 16 };
	for (int size : cache_sizes) {
		preset_t p;
		p.value = std::to_string(size) + " MB";
		p.label = p.value;
		cache_presets.push_back(p);
	}
	label("Translation cache size:");
	if (edit_combo("##jitcachesize", ed.jitcachesize, cache_presets, 160, jit)) {
		int size_mb = atoi(ed.jitcachesize.c_str());
		if (size_mb >= 1 && size_mb <= 128)
			PrefsReplaceInt32("jitcachesize", size_mb << 10);
	}
}

/*
 *  Dialogs
 */

static void open_about(void)
{
	imgui_modal_open("About Basilisk68k", []() {
		ImGui::Text("Basilisk68k - Version %s", VERSION_NUMBER);
		ImGui::TextUnformatted("© 2026 nerdistmonk (R.Shaklfrd) and Claude");
		ImGui::Spacing();
		ImGui::TextUnformatted(sysinfo);
		ImGui::Spacing();
		ImGui::TextUnformatted("Based on Basilisk II, Developed by Christian Bauer.");
		ImGui::TextUnformatted(ABOUT_COPYRIGHT);
		ImGui::Spacing();
		ImGui::TextUnformatted(GetString(STR_ABOUT_WEBSITE));
		ImGui::Spacing();
		ImGui::TextUnformatted("See 'credits.md' for full list of development credits, 1997 to present.");
		ImGui::Spacing();
		bool close = ImGui::Button("Close", ImVec2(120, 0));
		return close;
	});
}

static void open_shortcuts(void)
{
	imgui_modal_open("Keyboard Shortcuts", []() {
		ImGui::SeparatorText("Settings");
		ImGui::TextUnformatted("Ctrl+S      Start");
		ImGui::TextUnformatted("Ctrl+Q      Quit");
		ImGui::SeparatorText("Emulator");
		ImGui::TextUnformatted("Ctrl+Return Toggle full screen");
		ImGui::TextUnformatted("Ctrl+F9     Screenshot (~/basilisk-screenshots)");
		const char *hotkey_pref = PrefsFindString("speedhotkey");
		std::string hotkey = hotkey_pref ? hotkey_pref : "ctrl+f12";
		for (const str_item_t &item : speedhotkey_items) {
			if (hotkey == item.value && hotkey != "none")
				ImGui::Text("%-11s Toggle CPU speed limit", item.label);
		}
		ImGui::TextUnformatted("Left click  Grab mouse");
		ImGui::TextUnformatted("Middle click Release mouse");
		ImGui::TextUnformatted("Right click Control-click");
		ImGui::SeparatorText("Mac OS Modifier Keys");
		ImGui::TextUnformatted("Ctrl     Control");
		ImGui::TextUnformatted("Alt      Option");
		ImGui::TextUnformatted("Super    Command");
		ImGui::Spacing();
		return ImGui::Button("Close", ImVec2(120, 0));
	});
}

/*
 *  Start and Quit
 */

static void start_emulator(void)
{
	// A tap job still running would be reaped by the SIGCHLD handler below
	if (tap_job_busy())
		return;
	const char *rom_path = PrefsFindString("rom");
	bool rom_found;
	if (rom_path) {
		rom_found = access(rom_path, F_OK) == 0;
	} else {
		int fd = open_default_rom();
		rom_found = fd >= 0;
		if (fd >= 0)
			close(fd);
	}
	if (!rom_found) {
		ed.rom_error = true;
		return;
	}
	save_volumes();
	extra_screens_store_positions();
	SavePrefs();
	ed.start_clicked = true;
	ed.done = true;
}

static void quit_editor(void)
{
	ed.start_clicked = false;
	ed.done = true;
}

static void draw_menu_bar(void)
{
	if (ImGui::BeginMenuBar()) {
		if (ImGui::BeginMenu("File")) {
			if (ImGui::MenuItem("Start Basilisk68k", "Ctrl+S"))
				start_emulator();
			if (ImGui::MenuItem("Save Settings")) {
				save_volumes();
				extra_screens_store_positions();
				SavePrefs();
			}
			if (ImGui::MenuItem("Clear XPRAM Data"))
				ZapPRAM();
			ImGui::Separator();
			if (ImGui::MenuItem("Quit", "Ctrl+Q"))
				quit_editor();
			ImGui::EndMenu();
		}
		if (ImGui::BeginMenu("Help")) {
			if (ImGui::MenuItem("Keyboard Shortcuts"))
				open_shortcuts();
			if (ImGui::MenuItem("Help"))
				SDL_OpenURL(HELP_URL);
			if (ImGui::MenuItem("About Basilisk68k"))
				open_about();
			ImGui::EndMenu();
		}
		ImGui::EndMenuBar();
	}
}

static void draw_rom_error(void)
{
	ImGui::TextColored(ImVec4(1.0f, 0.5f, 0.4f, 1.0f), "You must select a valid ROM file first.");
	ImGui::SameLine();
	if (ImGui::Button("Browse...##rom-error"))
		imgui_browse_open(IMGUI_BROWSE_OPEN_FILE, GetString(STR_BROWSE_TITLE), ed.rom.c_str(),
		                  GetString(STR_SELECT_BUTTON), [](const std::string &p) {
			ed.rom = p;
			set_string_pref("rom", p);
			ed.rom_error = false;
		});
	ImGui::SameLine();
	if (ImGui::Button("Dismiss##rom-error"))
		ed.rom_error = false;
	ImGui::Separator();
}

static void draw_window(void)
{
	ImGuiViewport *viewport = ImGui::GetMainViewport();
	ImGui::SetNextWindowPos(viewport->WorkPos);
	ImGui::SetNextWindowSize(viewport->WorkSize);
	ImGui::Begin("Preferences", NULL,
	             ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_MenuBar | ImGuiWindowFlags_NoSavedSettings);

	if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_S))
		start_emulator();
	if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_Q))
		quit_editor();

	draw_menu_bar();
	if (ed.rom_error)
		draw_rom_error();

	float footer = ImGui::GetFrameHeightWithSpacing() + ImGui::GetStyle().WindowPadding.y * 2.0f;
	if (ImGui::BeginChild("content", ImVec2(0, -footer), ImGuiChildFlags_None)) {
		if (ImGui::BeginTabBar("panes")) {
			if (ImGui::BeginTabItem("Volumes")) {
				draw_volumes_pane();
				ImGui::EndTabItem();
			}
			if (ImGui::BeginTabItem("Audio/Video")) {
				draw_video_pane();
				ImGui::EndTabItem();
			}
			if (ImGui::BeginTabItem("Input")) {
				draw_input_pane();
				ImGui::EndTabItem();
			}
			if (ImGui::BeginTabItem("Ports")) {
				draw_ports_pane();
				ImGui::EndTabItem();
			}
			if (ImGui::BeginTabItem("System")) {
				draw_system_pane();
				ImGui::EndTabItem();
			}
			if (ImGui::BeginTabItem("JIT")) {
				draw_jit_pane();
				ImGui::EndTabItem();
			}
			ImGui::EndTabBar();
		}
	}
	ImGui::EndChild();

	float button_width = 120.0f;
	float spacing = ImGui::GetStyle().ItemSpacing.x;
	ImGui::SetCursorPosX(ImGui::GetWindowWidth() - 2.0f * button_width - spacing - ImGui::GetStyle().WindowPadding.x);
	if (ImGui::Button("Start", ImVec2(button_width, 0)))
		start_emulator();
	ImGui::SameLine();
	if (ImGui::Button("Quit", ImVec2(button_width, 0)))
		quit_editor();
	ImGui::End();
}

static bool prefs_frame(void *)
{
	for (const std::string &path : imgui_app_take_drops()) {
		if (is_folder(path))
			share_folder(path);
		else
			add_volume(path, guess_if_cdrom(path));
	}
#if ENABLE_TUNTAP
	tap_job_poll();
#endif
	draw_window();
	imgui_modals_draw();
	extra_screens_preview(extra_screens_monitors_pref());
	return !ed.done;
}

/*
 *  Loading state from the prefs
 */

// Ports for the Modem and Printer port lists: None, then USB serial adapters
// (by their /dev/serial/by-id name when they have one, as it stays the same
// when replugged), then built-in ports with hardware behind them, then the
// FileWriter printer and an entry for running a program (|command)
static std::vector<preset_t> serial_port_names(void)
{
	std::vector<preset_t> names;
	preset_t none;
	none.label = "None";
	names.push_back(none);

	// Device name (ttyUSB0) and its /dev/serial/by-id link
	std::vector<std::pair<std::string, std::string>> by_id;
	DIR *d = opendir("/dev/serial/by-id");
	if (d) {
		struct dirent *de;
		while ((de = readdir(d)) != NULL) {
			if (de->d_name[0] == '.')
				continue;
			std::string link = std::string("/dev/serial/by-id/") + de->d_name;
			char target[PATH_MAX];
			if (realpath(link.c_str(), target) != NULL) {
				const char *base = strrchr(target, '/');
				by_id.push_back(std::make_pair(std::string(base ? base + 1 : target), link));
			}
		}
		closedir(d);
	}

	// USB adapters' devices exist only while plugged in
	std::vector<std::string> usb, builtin;
	d = opendir("/dev");
	if (d) {
		struct dirent *de;
		while ((de = readdir(d)) != NULL) {
			std::string name = de->d_name;
			if (name.compare(0, 6, "ttyUSB") == 0 || name.compare(0, 6, "ttyACM") == 0)
				usb.push_back(name);
			else if (name.compare(0, 4, "ttyS") == 0) {
				// Linux makes several ttyS devices whether or not the hardware exists; type 0 means none
				FILE *f = fopen(("/sys/class/tty/" + name + "/type").c_str(), "r");
				int type = 0;
				if (f) {
					if (fscanf(f, "%d", &type) != 1)
						type = 0;
					fclose(f);
				}
				if (type != 0)
					builtin.push_back(name);
			}
		}
		closedir(d);
	}
	auto by_number = [](const std::string &x, const std::string &y) { return strverscmp(x.c_str(), y.c_str()) < 0; };
	std::sort(usb.begin(), usb.end(), by_number);
	std::sort(builtin.begin(), builtin.end(), by_number);

	for (size_t i = 0; i < usb.size(); i++) {
		preset_t p;
		p.value = "/dev/" + usb[i];
		p.label = p.value;
		for (size_t j = 0; j < by_id.size(); j++) {
			if (by_id[j].first == usb[i]) {
				p.value = by_id[j].second;
				p.label = usb[i] + ": " + by_id[j].second.substr(strlen("/dev/serial/by-id/"));
				break;
			}
		}
		names.push_back(p);
	}
	for (size_t i = 0; i < builtin.size(); i++) {
		preset_t p;
		p.value = "/dev/" + builtin[i];
		p.label = p.value;
		names.push_back(p);
	}

	// The FileWriter printer, an ImageWriter II that saves its pages as PNG files
	preset_t printer;
	printer.value = FILEWRITER_PORT_NAME;
	printer.label = "FileWriter Printer";
	names.push_back(printer);

	// The FileWriter printer sending each job to a CUPS printer
	preset_t cups;
	cups.value = CUPS_PORT_NAME;
	cups.label = "Print to CUPS";
	names.push_back(cups);

	// The user's login shell on the port (docs/virtual_modem.md)
	preset_t shell;
	shell.value = "|stty sane rows 24 cols 80; cd; exec env TERM=vt100 ${SHELL:-/bin/sh} -l";
	shell.label = "Linux Shell";
	names.push_back(shell);

	// A program run on the port (docs/serial.md)
	preset_t program;
	program.value = "|";
	program.label = "Program (|command)...";
	program.type_after = true;
	names.push_back(program);
	return names;
}

// Scanners for the emulated HP ScanJet: None, the first SANE finds, then
// (after Find Scanners, as looking can take a while) each one SANE lists
static std::vector<preset_t> scanner_names(bool search)
{
	std::vector<preset_t> names;
	preset_t none, first;
	none.label = "None";
	first.value = "auto";
	first.label = "First scanner found";
	names.push_back(none);
	names.push_back(first);
	if (search)
		for (const host_scanner &s : host_list_scanners()) {
			preset_t p;
			p.value = s.name;
			p.label = s.label;
			names.push_back(p);
		}
	return names;
}

// CUPS printers for Print to CUPS: the default printer, then each printer
// lpstat lists (none if CUPS is not installed)
static std::vector<preset_t> cups_printer_names(void)
{
	std::vector<preset_t> names;
	preset_t def;
	def.label = "Default printer";
	names.push_back(def);
	FILE *f = popen("lpstat -e 2>/dev/null", "re");
	if (f == NULL)
		return names;
	char line[256];
	while (fgets(line, sizeof line, f) != NULL) {
		line[strcspn(line, "\r\n")] = 0;
		if (line[0]) {
			preset_t p;
			p.value = p.label = line;
			names.push_back(p);
		}
	}
	pclose(f);
	return names;
}

static std::vector<preset_t> ethernet_names(void)
{
	std::vector<preset_t> names;
#ifdef HAVE_SLIRP
	preset_t slirp;
	slirp.value = "slirp";
	slirp.label = slirp.value;
	names.push_back(slirp);
#endif
#if ENABLE_TUNTAP
	// Existing tap devices ("ip tuntap add dev tap0 mode tap user ..."); the
	// kernel only publishes tun_flags for tun/tap devices. 0x0002 is IFF_TAP.
	std::vector<std::string> taps;
	if (DIR *d = opendir("/sys/class/net")) {
		while (struct dirent *e = readdir(d)) {
			if (strncmp(e->d_name, "tap", 3) != 0)
				continue;
			std::string path = std::string("/sys/class/net/") + e->d_name + "/tun_flags";
			FILE *f = fopen(path.c_str(), "r");
			if (!f)
				continue;
			unsigned flags = 0;
			if (fscanf(f, "%x", &flags) == 1 && (flags & 0x0002))
				taps.push_back(e->d_name);
			fclose(f);
		}
		closedir(d);
	}
	std::sort(taps.begin(), taps.end());
	for (size_t i = 0; i < taps.size(); i++) {
		preset_t tap;
		tap.value = taps[i];
		tap.label = tap.value;
		names.push_back(tap);
	}
#endif
	if (names.empty()) {
		preset_t none;
		none.value = "<none>";
		none.label = none.value;
		names.push_back(none);
	}
	return names;
}

static void load_screen_settings(void)
{
	SDL_InitSubSystem(SDL_INIT_VIDEO);
	int screen_width = 1024, screen_height = 768;
	const SDL_DisplayMode *mode = SDL_GetDesktopDisplayMode(SDL_GetPrimaryDisplay());
	if (mode) {
		screen_width = mode->w;
		screen_height = mode->h;
	}

	int dis_width = 640, dis_height = 480;
	bool display_full = false;
	const char *str = PrefsFindString("screen");
	if (str) {
		if (sscanf(str, "win/%d/%d", &dis_width, &dis_height) == 2)
			display_full = false;
		else if (sscanf(str, "dga/%d/%d", &dis_width, &dis_height) == 2)
			display_full = true;
	} else {
		uint32_t window_modes = PrefsFindInt32("windowmodes");
		uint32_t screen_modes = PrefsFindInt32("screenmodes");
		if (screen_modes) {
			display_full = true;
			static const struct {
				int id;
				int width;
				int height;
			} modes[] = {
				{ 1, 640, 480 }, { 2, 800, 600 }, { 4, 1024, 768 }, { 64, 1152, 768 },
				{ 8, 1152, 900 }, { 16, 1280, 1024 }, { 32, 1600, 1200 }, { 0, 0, 0 } };
			for (int i = 0; modes[i].id != 0; i++) {
				if ((screen_modes & modes[i].id) && modes[i].width <= screen_width && modes[i].height <= screen_height) {
					dis_width = modes[i].width;
					dis_height = modes[i].height;
				}
			}
		} else if (window_modes) {
			display_full = false;
			if (window_modes & 1)
				dis_width = 640, dis_height = 480;
			if (window_modes & 2)
				dis_width = 800, dis_height = 600;
		}
	}
	if (dis_width == screen_width)
		dis_width = 0;
	if (dis_height == screen_height)
		dis_height = 0;
	ed.display_full = display_full;
	// 0 x 0 (the host screen's own size) is shown as "Native"; it reads back as 0 x 0
	auto res_text = [](int w, int h) {
		return w == 0 && h == 0 ? std::string("Native") : std::to_string(w) + " x " + std::to_string(h);
	};
	ed.screen_res = res_text(dis_width, dis_height);

	const char *mag = PrefsFindString("mag_rate");
	ed.mag_rate = mag ? mag : "1.0";

	for (int i = 0; i < 2; i++) {
		int w = 640, h = 480;
		const char *size = PrefsFindString(i ? "screen3" : "screen2");
		if (size && sscanf(size, "%d/%d", &w, &h) != 2)
			w = h = 0;
		ed.extra_res[i] = res_text(w, h);
	}
#if EXTRA_SCREENS_SUPPORTED
	// A prefs file edited by hand may ask for several screens with "Never grab" off
	int monitors = extra_screens_monitors_pref();
	if (monitors > 1 && !PrefsFindBool("hardcursor"))
		set_monitors(1, monitors);
#endif
}

static void load_editor_state(void)
{
	ed.selected_volume = -1;
	ed.rom_error = false;
	ed.start_clicked = false;
	ed.done = false;
	ed.volumes.clear();
	load_volumes();
	load_screen_settings();

	auto str = [](const char *name) { const char *s = PrefsFindString(name); return std::string(s ? s : ""); };
	ed.rom = str("rom");
	ed.keycodefile = str("keycodefile");
	ed.gamecontrollerdb = str("gamecontrollerdb");
	ed.redir_lan_addr = str("redir_lan_addr");
	ed.seriala = str("seriala");
	ed.serialb = str("serialb");
	ed.filewriterdir = str("filewriterdir");
	ed.cupsprinter = str("cupsprinter");
	ed.ether = str("ether");
	ed.tapmac = str("tapmac");
	ed.serial_presets = serial_port_names();
	ed.cups_presets = cups_printer_names();
	ed.scanner = str("scanner");
	ed.scanner_presets = scanner_names(false);
	ed.ether_presets = ethernet_names();

	char ram[32];
	int ramsize = PrefsFindInt32("ramsize");
	int ram_mb = (ramsize <= 1000) ? ramsize : ramsize >> 20;
	snprintf(ram, sizeof ram, "%d MB", ram_mb);
	ed.ramsize = ram;
	char jit[32];
	snprintf(jit, sizeof jit, "%d MB", PrefsFindInt32("jitcachesize") >> 10);
	ed.jitcachesize = jit;
}

/*
 *  Preferences editor entry point
 */

bool PrefsEditor(void)
{
	load_editor_state();
	bool ok = imgui_app_run(GetString(STR_PREFS_TITLE), 860, 640, prefs_frame, NULL);
#ifdef STANDALONE_GUI
	// The emulator runs in another process, which opens its own windows
	extra_screens_preview_close();
#else
	// The emulator keeps the pattern windows, so their places on the desktop are kept
	if (!ok || !ed.start_clicked)
		extra_screens_preview_close();
#endif
	return ok && ed.start_clicked;
}

/*
 *  Alerts
 */

static bool alert_frame(void *)
{
	imgui_modals_draw();
	return imgui_modal_count() > 0;
}

void display_alert(int title_id, int prefix_id, int button_id, const char *text)
{
	(void)prefix_id;
	imgui_message_box(GetString(title_id), text, GetString(button_id));
	if (!imgui_app_run(GetString(title_id), 520, 220, alert_frame, NULL))
		printf("%s\n", text);
}

#ifdef STANDALONE_GUI

/*
 *  Fake unused data and functions
 */

uint8_t XPRAM[XPRAM_SIZE];
void MountVolume([[maybe_unused]] void *fh) { }
void FileDiskLayout([[maybe_unused]] loff_t size, [[maybe_unused]] uint8_t *data, [[maybe_unused]] loff_t &start_byte, [[maybe_unused]] loff_t &real_size) { }

/*
 *  Display error alert
 */

void ErrorAlert(const char *text)
{
	display_alert(STR_ERROR_ALERT_TITLE, STR_GUI_ERROR_PREFIX, STR_QUIT_BUTTON, text);
}

/*
 *  Display warning alert
 */

void WarningAlert(const char *text)
{
	display_alert(STR_WARNING_ALERT_TITLE, STR_GUI_WARNING_PREFIX, STR_OK_BUTTON, text);
}

/*
 *  RPC handlers
 */

static bool gui_running = true;

static int handle_ErrorAlert(rpc_connection_t *connection)
{
	int error;
	char *str;
	if ((error = rpc_method_get_args(connection, RPC_TYPE_STRING, &str, RPC_TYPE_INVALID)) < 0)
		return error;

	ErrorAlert(str);
	free(str);
	return RPC_ERROR_NO_ERROR;
}

static int handle_WarningAlert(rpc_connection_t *connection)
{
	int error;
	char *str;
	if ((error = rpc_method_get_args(connection, RPC_TYPE_STRING, &str, RPC_TYPE_INVALID)) < 0)
		return error;

	WarningAlert(str);
	free(str);
	return RPC_ERROR_NO_ERROR;
}

static int handle_Exit([[maybe_unused]] rpc_connection_t *connection)
{
	gui_running = false;
	return RPC_ERROR_NO_ERROR;
}

/*
 *  SIGCHLD handler
 */

static char g_app_path[PATH_MAX];
static rpc_connection_t *g_gui_connection = NULL;

static void sigchld_handler([[maybe_unused]] int sig, siginfo_t *sip, void *)
{
	// The status is read again because sip->si_status is sometimes the raw
	// waitpid() status rather than the exit value
	int status;
	if (waitpid(sip->si_pid, &status, 0) < 0)
		status = sip->si_status;
	if (WIFEXITED(status))
		status = WEXITSTATUS(status);
	if (status & 0x80)
		status |= -1 ^ 0xff;

	if (status < 0) {	// negative -> execlp/-errno
		char str[512];
		snprintf(str, sizeof str, GetString(STR_NO_B2_EXE_FOUND), g_app_path, strerror(-status));
		ErrorAlert(str);
		status = 1;
	}

	if (status != 0) {
		if (g_gui_connection)
			rpc_exit(g_gui_connection);
		exit(status);
	}
}

/*
 *  Start standalone GUI
 */

extern std::string UserPrefsPath; // from prefs_unix.cpp

int main(int argc, char *argv[])
{
	for (int i=1; i<argc; i++) {
		if (strcmp(argv[i], "--config") == 0) {
			argv[i++] = NULL;
			if (i < argc) {
				UserPrefsPath = argv[i];
				argv[i] = NULL;
			}
		}
	}

	// Read preferences
	PrefsInit(0, argc, argv);
	if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) {
		printf("ERROR: SDL video init failed: %s\n", SDL_GetError());
		return 1;
	}
	gamepad_load_database();
	// Show preferences editor
	bool start = PrefsEditor();

	// Exit preferences
	PrefsExit();

	// Transfer control to the executable
	if (start) {
		// Catch exits from the child process
		struct sigaction sigchld_sa, old_sigchld_sa;
		sigemptyset(&sigchld_sa.sa_mask);
		sigchld_sa.sa_sigaction = sigchld_handler;
		sigchld_sa.sa_flags = SA_NOCLDSTOP | SA_SIGINFO;
		if (sigaction(SIGCHLD, &sigchld_sa, &old_sigchld_sa) < 0) {
			char str[512];
			snprintf(str, sizeof str, GetString(STR_SIG_INSTALL_ERR), "SIGCHLD", strerror(errno));
			ErrorAlert(str);
			return 1;
		}

		// Run the basilisk68k executable from the same directory as the GUI
		const char *slash = strrchr(argv[0], '/');
		int dir_len = slash ? (int)(slash - argv[0] + 1) : 0;
		int path_len = snprintf(g_app_path, sizeof g_app_path, "%.*sbasilisk68k", dir_len, argv[0]);
		if (path_len < 0 || (size_t)path_len >= sizeof g_app_path) {
			char str[512];
			snprintf(str, sizeof str, GetString(STR_NO_B2_EXE_FOUND), g_app_path, strerror(ENAMETOOLONG));
			ErrorAlert(str);
			return 1;
		}

		char gui_connection_path[256];
		snprintf(gui_connection_path, sizeof gui_connection_path, "/org/basilisk68k/GUI/%d", getpid());
		const char *child_argv[] = { g_app_path, "--gui-connection", gui_connection_path, NULL, NULL, NULL };
		if (!UserPrefsPath.empty()) {
			child_argv[3] = "--config";
			child_argv[4] = UserPrefsPath.c_str();
		}
		int pid = fork();
		if (pid == 0) {
			execvp(g_app_path, (char *const *)child_argv);
			_exit(-errno);
		}

		// Establish a connection to Basilisk68k
		if ((g_gui_connection = rpc_init_server(gui_connection_path)) == NULL) {
			printf("ERROR: failed to initialize GUI-side RPC server connection\n");
			return 1;
		}

		static const rpc_method_descriptor_t vtable[] = {
			{ RPC_METHOD_ERROR_ALERT,			handle_ErrorAlert },
			{ RPC_METHOD_WARNING_ALERT,			handle_WarningAlert },
			{ RPC_METHOD_EXIT,					handle_Exit }
		};
		if (rpc_method_add_callbacks(g_gui_connection, vtable, sizeof(vtable) / sizeof(vtable[0])) < 0) {
			printf("ERROR: failed to setup GUI method callbacks\n");
			return 1;
		}
		int socket;
		if ((socket = rpc_listen_socket(g_gui_connection)) < 0) {
			printf("ERROR: failed to initialize RPC server thread\n");
			return 1;
		}

		while (gui_running) {
			// Check for RPC events (100 ms timeout)
			int ret = rpc_wait_dispatch(g_gui_connection, 100000);
			if (ret == 0)
				continue;
			if (ret < 0)
				break;
			rpc_dispatch(g_gui_connection);
		}
		rpc_exit(g_gui_connection);
	}
	SDL_Quit();
	return 0;
}

#endif
