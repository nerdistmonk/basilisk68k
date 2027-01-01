# Basilisk68k - Emulator of 68k-era MacOS

My main project thread can be found on the garden, all my active projects are on in the first post:
https://macintoshgarden.org/forum/basilisk68k-modernized-variant-of-basilisk-ii-64bit-linux

### AI Team Member Notice: 
- Claude is my coding partner on all of my projects, use my projects or don't, that's up to you, just know this project would not of been done without Claude's help. I do care immensely about the quality of my work, and a great deal of effort is put into Q/A.

![Alt text](screenshot.png)
![Alt text](screenshot2.png)
(Picture of triple monitor setup, with one screen above the other two, different resolutions for each)

## Codebase Features
- Scores of Basilisk II era bugs fixed.
- Native Linux Codebase, 64bit codebase.
- Powered by SDL3 for graphics and sound.
- Fully modernized networking stack built on libslirp.
- Modern cmake build system.
- Modern CPU/FPU/jit core built off of fs-uae, allowing for a near perfect emulation of the 68030/68040 processors, tested in over 350 metrics, Basilisk68k scores identical to qemu in the paranoia.c floating point tests.
- Officially supports System 7.1, 7.5.3, 7.6.1 and 8.1. All other versions are caveat emptor.

## Unique Features
- Support for mapping gamepads to the MacOS keyboard layout or to the mouse.
- Multi-monitor output for up to 3 displays, each in its own window (see Multiple Monitors below).
- Renderer chosen in the Audio/Video pane: OpenGL (default), Software or Vulkan.
- Supports mounting multiple folders as disks MacOS can read/write to, featuring instant updating when either host or guest performs a file operation.
- Enhanced GUI designed for ease of use, allowing to set any image as a boot disk, or turning off any image so it isn't used by MacOS.
- The startup chime at power on and restart (Startup chime in the Audio/Video pane, on by default; needs sound on): the IICI's is made the way its ROM makes it, the Quadra 650's is the recording in its ROM, read from your ROM file.
- Sound input: your PC's microphone, or what it is playing, as the Mac's "Built-in" recording device (Enable sound input (microphone) in the Audio/Video pane, pref `soundinput`, off by default). Input source (pref `soundinputdevice`) picks the device, including "Monitor of" entries; with sound input on, sound goes through PulseAudio (or PipeWire's PulseAudio service) so those can be listed. Programs that record through the Sound Input Manager use it (tested with the Sound control panel and its Add... button); it records uncompressed 8-bit or 16-bit sound, mono or stereo, at 11 to 44 kHz. The device is open only while a Mac program has it open. With no input source, recordings are silent. Play-through is not supported, and the device has no Options dialog.
- An emulated HP ScanJet IIc SCSI scanner that scans with your PC's scanner through SANE (see Scanner below).
- Supports printing via the FileWriter module and via CUPS to your modern printer (The FileWriter is a virtual ImageWriter II capable of color output)
- Focused on supporting the IICI and Quadra 650 specifically, with the correct CPU auto selected for which machine you choose. (Both systems work in 7.6.1, while the 650 requires a minimum of 7.5, 7.1 can be made to work if you got the correct enabler on the disk.)
- Optional CPU speed limit that locks the Mac to the exact speed of a real 68030 or 68040, for software that misbehaves on an unrealistically fast CPU (e.g. Full Tilt! Pinball running in slow motion). A hotkey (Ctrl+F12 by default, configurable) toggles it while the Mac runs, and the window title shows when it is on. Prefs: `cpulimit`, `cpuspeed` (MHz), `speedhotkey`.

## Note about Apple IIGS
- You can create an hdv image by using the create button and ending the file in .hdv, when formatted as regular HFS (System 7 only supports HFS, 8.1 supports HFS+), IIGS-Emu is able to use an HFS formatted hdv image, allowing for interchangability between the two emulators.

## Build Requirements
- GNU/Linux x86-64
- GCC (tested with 14.2 and 16.2)
- CMake 3.16 or newer
- SDL3 3.0 or newer, found through pkg-config. Set `PKG_CONFIG_PATH` if SDL3 is installed outside the default paths.
- Optional: SANE (`sane-backends`, found through pkg-config) for the emulated scanner.

## Build Instructions
- `./build_release` does a clean optimised Release build in `build/release/`, with the emulator at `build/release/basilisk68k`. The Release binary has no debug info, so use `build_debug` for gdb backtraces.
- `./build_debug` does a clean unoptimised debug build (`-O0 -g`) in `build/debug/`, with the emulator at `build/debug/basilisk68k`.
- From the repository root, run `cmake -S src/Unix -B build` and then `cmake --build build -j$(nproc)`. The emulator is `build/basilisk68k`.
- Options are set with `-D`, for example `-DENABLE_STANDALONE_GUI=ON`:
  - `ENABLE_STANDALONE_GUI` (OFF): also build `basilisk68kGUI`, the settings window on its own.
  - `ENABLE_JIT_COMPILER` (ON).
  - `ENABLE_SANE` (ON): scan with the PC's scanners for the emulated scanner, if SANE is installed.
  - `ENABLE_WERROR` (OFF): stop the build on any compiler warning. The project's own code builds with `-Wall -Wextra -Wshadow` and no warnings; the bundled libslirp keeps its upstream settings and is not affected.
  - `ADDRESSING` (fastest): `fastest`, `direct` or `banks`. The JIT needs direct addressing, so `banks` turns it off.
- Install with `cmake --install build`. The default prefix is `/usr/local`.

## Ethernet
The `ether` setting (Ports tab, "Ethernet interface") chooses how the Mac reaches the network:
- `slirp`: built-in networking with internet access, no setup and no privileges. Use this unless you need a tap.
- `tapN` (for example `tap0`): puts the Mac on a host tap device. **Create tap** and **Delete tap** in the settings window make and remove one (they ask for the administrator password and need the `ip` command). A tap on its own reaches nothing; to get the Mac onto your network and the internet, bridge it with your wired card. See [docs/bridging.md](docs/bridging.md).
- `tun` (legacy): creates a `tunN` device itself and runs `tunconfig` (`etherconfig` sets another script path) to give it the address `172.20.(40+N).1/24`. This needs root, or passwordless sudo for `ip`. Masquerading (NAT) is off by default; set `TUNCONFIG_NAT=yes` in the environment to add it (nftables, or iptables if nft is missing; IP forwarding must also be enabled). Prefer `tapN` or `slirp`.

**Port forwards** (Ports tab) let other programs reach a server on the Mac through `slirp`, which otherwise can't be connected to. Pick `tcp` or `udp`, give the Linux port and the Mac port, and click **Add**; it takes effect when the emulator starts. For example, `ccs` calling ArLeeTermy needs `tcp` 5555 to 5555, then dials `127.0.0.1`. The Mac must use DHCP (address `10.0.2.15`). Only the same computer can connect unless **Allow port forwards from other computers** is ticked. In the prefs file this is the line `redir tcp:5555::5555`.

**TAP MAC Address** (Ports tab, pref `tapmac`) is the Mac's hardware address on a tap (`tapN` or `tun`). Left empty, the Mac gets a new address each launch, so your router sees a new device each time. Click **New** to pick a random address that is kept from then on, or type one as `xx:xx:xx:xx:xx:xx`. It is greyed out for `slirp` and while the UDP tunnel is on, which makes the Mac's address from your PC's IP address instead.

If you run Docker and a bridged Mac gets no network: Docker's firewall blocks traffic passing through bridges, including `br0`. This is Docker's doing, not the emulator's. Let it through with `sudo iptables -I DOCKER-USER -i br0 -o br0 -j ACCEPT`. The rule is lost when the PC restarts, so run it again after each restart.

## Serial Ports
- The Modem and Printer ports (Ports tab) can be connected to a USB serial adapter, a built-in serial port, the **FileWriter Printer** (an ImageWriter II that saves each page as a PNG file), **Print to CUPS** (the same printer, printing each page on a CUPS printer), or a program (`|command`, for example `|socat - TCP:bbs.example.com:23` for a telnet BBS). New setups start with both set to None.
- Serial devices usually need you in the `dialout` group; the emulator tells you which group when it can't open a port. See [docs/serial.md](docs/serial.md).
- A Mac terminal program such as ZTerm can use a `|command` port as a virtual modem: ssh or a shell on the host, telnet BBSes, Hayes `AT` dialing with tcpser, and ZMODEM transfers. See [docs/virtual_modem.md](docs/virtual_modem.md).

## Scanner
- The Mac can have an **HP ScanJet IIc** on its SCSI bus. Mac scanning software that drives a ScanJet (tested with HP DeskScan II 2.4) sees it as a real one; the scanning itself is done by a scanner on your PC through SANE, so any scanner that works with `scanimage` can be used.
- **Scanner** (Ports tab, pref `scanner`): None (no ScanJet), **First scanner found** (`auto`), or a SANE device. **Find Scanners** lists the scanners SANE can see, which can take a few seconds. **Scanner SCSI ID** (pref `scannerid`, 0-6, default 2) is where the ScanJet sits on the bus.
- Each scan opens the PC's scanner, scans the area and resolution the Mac asked for (the nearest one the scanner has; the image is then resized to what the Mac expects), and closes it again, so other programs can use the scanner between scans. Brightness, contrast, mirror, inverse, the Mac program's tone map and line art and halftone settings are applied by the emulator. Colour correction matrices are ignored.
- The ScanJet's glass is 8.5 x 14 inches. A smaller scanner fills the part of the Mac's area beyond its own glass with white.
- If the scan fails (no scanner found, or it is busy), the emulator prints a warning and the Mac program gets an error from the ScanJet.
- The automatic document feeder and transparency adapter are not emulated. Scanning programs for other scanner makes won't find a scanner.
- Building with SANE needs its development files (`libsane-dev` on Debian and Ubuntu). Without them, or with `-DENABLE_SANE=OFF`, the ScanJet is still on the bus but has nothing to scan with: Find Scanners finds nothing and every scan fails.

## CD-ROM
- To insert a CD image while the Mac is running, drag it onto the Mac's window. It goes into a spare drive, so listed CDs stay in; eject it before dropping another.
- CD images (`.iso`, `.toast`, and `.cue` with its `.bin` files, one per disc or one per track, audio tracks included) go in the Volumes list with CD-ROM ticked. Real drives are added with **Add CD Drive...** on the Volumes tab; new setups have none.
- CD audio, from images and real drives, is read digitally and played through the emulator's sound output, so it needs sound on.
- CD drives usually need you in the `cdrom` group; the emulator tells you which group when it can't open a drive. See [docs/cdrom.md](docs/cdrom.md).

## Floppy Disks
- Tick **Floppy** next to a volume on the Volumes tab to put it in one of the Mac's floppy drives instead of attaching it as a hard disk: the Mac sees it as a floppy, and can eject it. This works for floppy images and for a floppy drive itself: to add a drive, tick **Show device files** in the **Add...** browser, which goes to `/dev/disk/by-id` (a USB floppy drive is a `usb-...` entry there; clearing the box goes back), pick it, then tick Floppy. New setups have no floppy drives.
- To make an empty floppy image, click **Create...**, name the file, then **1.44MB**, **800KB** or **400KB** instead of a size in MB. The image is already formatted (Mac HFS, named "untitled") and is added with Floppy ticked. The Mac cannot initialise blank 400K or 800K images itself.
- A floppy starts up the Mac only if its **Boot** box is ticked (pref `bootvolume`, the path of one `disk`, `cdrom` or `floppy` entry). Other floppies, bootable or not, appear on the desktop once the Mac has started.
- **Special > Eject Disk** leaves a grey icon, and the emulator puts the disk back about five seconds later, so the Mac is not left asking for a disk you cannot insert. To take a floppy out for good, drag it to the Trash.
- The disk must be in place when the Mac starts; one inserted later is not noticed. PC floppy drives, USB ones included, read only 1.4 MB disks, not the Mac's 400K and 800K disks.
- 400K disk images (anything smaller than 800K) go in only after the Mac has started up, whether ticked Floppy or not, so the Mac never tries to start up from one: their boot blocks are too old for the emulated Macs. Their files can still be used from the desktop.

## Shared Folders
- **Shared folders** (Volumes tab, **Add Folder...**, pref `extfs`) are Linux folders the Mac sees as disks, each named after its folder. New setups share `~/MacOS Shared`. Up to 8 can be shared; give one `extfs` line for each.
- MacOS names are at most 27 characters, so longer folder names are cut short, and a number is added when two would be the same. The name can't be changed from the Mac: rename the folder in Linux.
- Dragging from one shared disk to another copies, as between any two Mac disks.
- The Finder's own files (`Desktop`, `Desktop Folder`, `Trash`, `DesktopPrinters DB` and so on) are kept in a hidden `.macos` folder inside each shared folder, so the folder itself only holds your files. Finder info (type, creator, icon position) and resource forks are kept there too, under `.macos/meta`.
- Each shared folder has its own desktop database (`.macos/DesktopDB`), where the Mac keeps icons, applications and Get Info comments. The `Desktop` file used up to 3.2 is no longer needed, and comments stored in it are not carried over.
- Shared folders cannot be shared with other computers through the Mac's File Sharing; it leaves them out. The Mac's own disks can be shared as usual.
- Unlike on a Mac disk, capitals matter in shared folder names. A program that asks for `KPT BRYCE Hub` does not find `KPT Bryce Hub`; run it from a disk image instead.
- Moving or renaming a file on the Linux side loses its Finder info and resource fork. Move Mac files from the Mac.
- Every shared folder shows 1.8 GB available, whatever the Linux drive has free, so up to that much can be copied to it at once. The Mac counts each file as at least 32 KB there.
- MacOS can't handle files of 2 GiB or more. They show as just under 2 GiB and can't be opened or copied from the Mac.
- Finder info and resource forks saved by versions before 3.0 (in `.finf` and `.rsrc` folders) are not read. Copy files that need them to the Mac again.

## Mouse
- The right button sends a Control-click (the Mac has one mouse button). A Ctrl key held down at the same time stays down.

## Gamepads
- In the Input tab, **Remap Controller** assigns each button, D-pad direction, stick direction and trigger to a Mac key, the Mac's **Mouse button**, or a **Control-click**. Bindings are saved per controller, and a change takes effect the next time the emulator starts.
- A controller with no saved bindings uses the default layout: the D-pad sends the arrow keys, and A, B, X and Y send Space, Return, Z and X.
- A stick or trigger holds its key while it is pushed past half its travel.
- **Moves the pointer** (Input tab) lets the left stick, the right stick or the D-pad move the Mac's pointer instead of sending keys; while chosen, its rows in Remap Controller show "Moves the pointer" and its bindings are kept but not used. **Pointer mode**: *like a mouse* moves the pointer while the control is pushed (**Pointer speed**, pixels per second at full push; the D-pad starts slower and speeds up over a second), *like a joystick* puts the pointer where the stick points on the main screen (centre to edge), as the ADB joysticks that worked as mice did, for games such as flight simulators. In joystick mode the pointer moves only when the stick does, so the mouse still works while the stick rests; a D-pad in joystick mode can only reach the centre and the edges. Prefs: `gamepadpointer` (`none`, `leftstick`, `rightstick`, `dpad`), `gamepadpointermode` (`mouse`, `joystick`), `gamepadpointerspeed`.
- Controllers are read through SDL's controller database, `gamecontrollerdb.txt`. It is looked up in this order: the **Controller database** path in the Input tab, `$XDG_CONFIG_HOME/basilisk68k/`, the executable's directory, then the installed data directory. The build copies it beside the executables.

## Multiple Monitors
- **Monitors** (Audio/Video tab, pref `monitors`) gives the Mac 1, 2 or 3 screens, like a Mac with several video cards. Screens 2 and 3 have their own resolution boxes below the main one (prefs `screen2`, `screen3`). **Native** takes the full size of the host monitor the screen's window is on when you click Start.
- When Monitors is set to 2 or 3, a window with a large "2" or "3" opens for each extra screen. Move each one where you want it; its place is remembered (prefs `screen2pos`, `screen3pos`). Then, in the Mac's Monitors control panel, arrange the screens to match where the windows sit.
- Each screen has its own colour depth, set in the Monitors control panel.
- The pointer moves freely between the windows, so "Never grab the mouse" is ticked and greyed out while Monitors is 2 or 3. Ctrl+Return makes every window fullscreen on the monitor it is on. Closing any of the windows does the same as closing the main one.
- Wayland does not let a program place its own windows, so in a window the extra screens open wherever the compositor puts them; move them yourself. In fullscreen each screen goes back to the monitor it was last on. In a window, a drag only crosses from one screen to another if the Monitors control panel arrangement matches where the windows are.
- Not available in `banks` builds.

## Screenshots
- **Ctrl+F9** saves a screenshot as a PNG file in `basilisk-screenshots` in your home folder, which is made the first time. Files are named `Basilisk68k-<date>-<time>.png`.
- With Monitors set to 2 or 3, one picture holds every screen, laid out as the Mac's Monitors control panel arranges them; space the screens don't cover is black.
- The picture is the Mac's screen at its own resolution, not scaled to the window. Up to 256 colours it is saved as a palette image, otherwise in full colour. The image data is not compressed, so a full-colour 1920 x 1080 screen takes about 6 MB.

## Debugging Mac code
- A built-in gdb server lets gdb stop the Mac, step through 68k code, set breakpoints and read or change its registers and memory. Turn it on with **GDB Debug Server Port** in the Ports tab (pref `gdb-port`). See [docs/gdb_userguide.md](docs/gdb_userguide.md).

## Licensing and Credit
- Licensed under GPL2, some vendor code uses a compatible BSD license.
- Basilisk68k is designed by nerdistmonk (R.Shaklfrd) and developed alongside Claude, My only wish is that the [credits.md](docs/credits.md) file be kept with any forks, though you are not required to do so.
- Basilisk68k is derived from BasiliskII, which has a 30 year development history, I tried to capture the names of every person who ever contributed to it's codebase into credits.md, forgive me if I missed anyone. (This includes contributors from the 1990's, from the original git, from the cebix branch and from the kanji branch that is currently the most popular variant of BII)
