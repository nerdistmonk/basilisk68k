/*
 *  prefs_items.cpp - Common preferences items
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

#include "sysdeps.h"

#include "sys.h"
#include "prefs.h"


// Common preferences items (those which exist on all platforms)
// Except for "disk", "floppy", "cdrom", "screen", "rom" and "ether",
// these are guaranteed to be in the prefs.
prefs_desc common_prefs_items[] = {
	{"displaycolordepth", TYPE_INT32, false, "display color depth"},
	{"disk", TYPE_STRING, true,       "device/file name of Mac volume"},
	{"floppy", TYPE_STRING, true,     "device/file name of Mac floppy drive"},
	{"cdrom", TYPE_STRING, true,      "device/file names of Mac CD-ROM drive"},
	{"extfs", TYPE_STRING, true,      "shared folder (may be given more than once)"},
	{"screen", TYPE_STRING, false,    "video mode"},
	{"seriala", TYPE_STRING, false,   "device name of Mac serial port A"},
	{"serialb", TYPE_STRING, false,   "device name of Mac serial port B"},
	{"filewriterdir", TYPE_STRING, false, "folder for the FileWriter printer's pages (PNG)"},
	{"cupsprinter", TYPE_STRING, false, "CUPS printer for Print to CUPS (unset = the default printer)"},
	{"ether", TYPE_STRING, false,     "device name of Mac ethernet adapter"},
	{"etherconfig", TYPE_STRING, false,"path of network config script"},
	{"tapmac", TYPE_STRING, false,    "Mac's Ethernet address on a tap, xx:xx:xx:xx:xx:xx (unset = new each launch)"},
	{"udptunnel", TYPE_BOOLEAN, false, "tunnel all network packets over UDP"},
	{"udpport", TYPE_INT32, false,    "IP port number for tunneling"},
	{"udpappletalkonly", TYPE_BOOLEAN, false, "tunnel only AppleTalk over UDP, other packets use ether"},
	{"redir", TYPE_STRING, true,      "port forwarding for slirp"},
	{"redir_lan", TYPE_BOOLEAN, false, "bind slirp port forwards to redir_lan_addr instead of the loopback address"},
	{"redir_lan_addr", TYPE_STRING, false, "host address for slirp port forwards when redir_lan is set"},
	{"gdb-port", TYPE_INT32, false,   "TCP port for the gdb remote stub on 127.0.0.1 (0 = off)"},
	{"rom", TYPE_STRING, false,       "path of ROM file"},
	{"bootdrive", TYPE_INT32, false,  "boot drive number"},
	{"bootdriver", TYPE_INT32, false, "boot driver number"},
	{"bootvolume", TYPE_STRING, false, "disk, cdrom or floppy entry to start up from"},
	{"volumeoff", TYPE_STRING, true,  "disk, cdrom, floppy or extfs entry to leave unplugged"},
	{"ramsize", TYPE_INT32, false,    "size of Mac RAM in bytes"},
	{"frameskip", TYPE_INT32, false,  "number of frames to skip in refreshed video modes"},
	{"modelid", TYPE_INT32, false,    "Mac Model ID (Gestalt Model ID minus 6)"},
	{"cpu", TYPE_INT32, false,        "CPU type (2 = 68020, 3 = 68030, 4 = 68040), ignored when modelid is 5 or 30"},
	{"fpu", TYPE_BOOLEAN, false,      "enable FPU emulation, ignored when modelid is 5 or 30"},
	{"nocdrom", TYPE_BOOLEAN, false,  "don't install CD-ROM driver"},
	{"nosound", TYPE_BOOLEAN, false,  "don't enable sound output"},
	{"scanner", TYPE_STRING, false,  "SANE scanner the emulated HP ScanJet scans with (auto = the first found; unset = no scanner)"},
	{"scannerid", TYPE_INT32, false,  "SCSI ID of the emulated scanner, 0-6"},
	{"soundinput", TYPE_BOOLEAN, false, "give the Mac a sound input device (the host's microphone)"},
	{"soundinputdevice", TYPE_STRING, false, "name of the host device sound input records from (unset = the system default)"},
	{"startupchime", TYPE_BOOLEAN, false, "play the Mac's startup chime at power on and restart"},
	{"noclipconversion", TYPE_BOOLEAN, false, "don't convert clipboard contents"},
	{"nogui", TYPE_BOOLEAN, false,    "disable GUI"},
	{"jit", TYPE_BOOLEAN, false,         "enable JIT compiler"},
	{"jitfpu", TYPE_BOOLEAN, false,      "enable JIT compilation of FPU instructions"},
	{"jitcachesize", TYPE_INT32, false,  "translation cache size in KB"},
	{"jitlazyflush", TYPE_BOOLEAN, false, "enable lazy invalidation of translation cache"},
	{"jitinline", TYPE_BOOLEAN, false,   "enable translation through constant jumps"},
	{"jitblacklist", TYPE_STRING, false, "blacklist opcodes from translation"},
	{"keyboardtype", TYPE_INT32, false, "hardware keyboard type"},
	{"keycodes", TYPE_BOOLEAN, false, "use keycodes rather than keysyms to decode keyboard"},
	{"keycodefile", TYPE_STRING, false, "path of keycode translation file"},
	{"gamecontrollerdb", TYPE_STRING, false, "path of SDL game controller database file"},
	{"gamepad", TYPE_STRING, true, "gamepad binding: <controller GUID> <control> <Mac keycode, 128 mouse button, 129 Control-click, -1 for none>"},
	{"gamepadpointer", TYPE_STRING, false, "gamepad controls that move the pointer: none, leftstick, rightstick or dpad"},
	{"gamepadpointermode", TYPE_STRING, false, "how they move it: mouse (speed) or joystick (position on the screen)"},
	{"gamepadpointerspeed", TYPE_INT32, false, "pointer speed in mouse mode, pixels per second at full deflection"},
	{"mousewheelmode", TYPE_INT32, false, "mouse wheel support (0=page up/down, 1=cursor up/down)"},
	{"mousewheellines", TYPE_INT32, false, "number of lines to scroll in mouse wheel mode 1"},
	{"scale_nearest",TYPE_BOOLEAN,false,"nearest neighbor scaling"},
	{"scale_integer",TYPE_BOOLEAN,false,"integer scaling"},
	{"yearofs", TYPE_INT32, 0,			"year offset"},
	{"dayofs", TYPE_INT32, 0,			"day offset"},
	{"mag_rate", TYPE_STRING, 0,			"rate of magnification"},
	{"swap_opt_cmd", TYPE_BOOLEAN, false,	"swap option and command key"},
	{"ignoresegv", TYPE_BOOLEAN, false,    "ignore illegal memory accesses"},
	{"host_domain", TYPE_STRING, true,	"handle DNS requests for this domain on the host (slirp only)"},
	{"title", TYPE_STRING, false,	"window title"},
	{"sound_buffer", TYPE_INT32, false,	"sound buffer length"},
	{"cpulimit", TYPE_BOOLEAN, false,	"limit CPU to the speed of a real Mac at startup"},
	{"cpuspeed", TYPE_INT32, false,	"CPU speed limit [MHz], snapped to the speeds Macs shipped with"},
	{"speedhotkey", TYPE_STRING, false,	"hotkey toggling the CPU speed limit (ctrl+f12, esc+f12, ctrl+f11, ctrl+f10 or none)"},
	{"init_grab", TYPE_BOOLEAN, false,	"initially grabbing mouse"},
	{"hardcursor", TYPE_BOOLEAN, false,	"never grab the mouse (overrides init_grab and click to grab)"},
	{"monitors", TYPE_INT32, false,	"number of Mac screens, 1 to 3 (screens 2 and 3 open in their own windows)"},
	{"screen2", TYPE_STRING, false,	"size of screen 2, <width>/<height> (0/0 = size of the host monitor its window is on)"},
	{"screen3", TYPE_STRING, false,	"size of screen 3, <width>/<height> (0/0 = size of the host monitor its window is on)"},
	{"screen2pos", TYPE_STRING, false,	"desktop position of the screen 2 window, <x>/<y>"},
	{"screen3pos", TYPE_STRING, false,	"desktop position of the screen 3 window, <x>/<y>"},
	{"hardcursor_saved", TYPE_BOOLEAN, false,	"hardcursor setting to restore when monitors goes back to 1 (set by the settings window)"},
	{NULL, TYPE_END, false, NULL} // End of list
};


/*
 *  Set default values for preferences items
 */

void AddPrefsDefaults(void)
{
	PrefsAddBool("udptunnel", false);
	PrefsAddInt32("udpport", 6066);
	PrefsAddBool("udpappletalkonly", false);
	PrefsAddBool("redir_lan", false);
	PrefsAddString("redir_lan_addr", "0.0.0.0");
	PrefsAddInt32("gdb-port", 0);
	PrefsAddInt32("bootdriver", 0);
	PrefsAddInt32("bootdrive", 0);
	PrefsAddInt32("ramsize", 8 * 1024 * 1024);
	PrefsAddInt32("frameskip", 6);
	PrefsAddInt32("modelid", 5);	// Mac IIci
	PrefsAddInt32("cpu", 3);		// 68030
	PrefsAddBool("cpulimit", false);
	PrefsAddInt32("cpuspeed", 25);
	PrefsAddString("speedhotkey", "ctrl+f12");
	PrefsAddInt32("displaycolordepth", 0);
	PrefsAddInt32("monitors", 1);
	PrefsAddBool("fpu", false);
	PrefsAddBool("nocdrom", false);
	PrefsAddBool("nosound", false);
	PrefsAddBool("soundinput", false);
	PrefsAddInt32("scannerid", 2);
	PrefsAddInt32("gamepadpointerspeed", 600);
	PrefsAddBool("startupchime", true);
	PrefsAddBool("noclipconversion", false);
	PrefsAddBool("nogui", false);
	
#if USE_JIT
	// JIT compiler specific options
//	PrefsAddBool("jit", true);
	PrefsAddBool("jitfpu", true);
	PrefsAddInt32("jitcachesize", 8192);
	PrefsAddBool("jitlazyflush", true);
	PrefsAddBool("jitinline", true);
#else
	PrefsAddBool("jit", false);
#endif

    PrefsAddInt32("keyboardtype", 5);

	PrefsAddBool("swap_opt_cmd", true);
	PrefsAddBool("ignoresegv", true);
}
