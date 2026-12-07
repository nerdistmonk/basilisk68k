# Basilisk68k - Emulator of 68k-era MacOS
### AI Team Member Notice: 
- Claude is my coding partner on all of my projects, use my projects or don't, that's up to you, just know this project would not of been done without Claude's help and given basiliskII's codebase is 30 years old, it's safe to say no one was going to modernize it otherwise. I do care immensely about the quality of my work, and a great deal of effort is put into Q/A.

![Alt text](screenshot.png)

## Features
- Native Linux Codebase, 64bit codebase, all of the old/ancient architectures/operating systems have been cleanly removed.
- SDL3 powered with imgui for the config window (vendored in src/imgui), SDL1/2 and GTK2/3 cleanly removed.
- Uses SDL3 Audio, OSS/ESD cleanly removed.
- Uses libslirp with original slirp removed, libslirp is vendored in the codebase just as slirp was.
- Numerous old-world bugs fixed in codebase.
- Modern build system, ported fully to cmake.
- Support for mapping gamepads to the MacOS keyboard layout.
- Renderer chosen in the Audio/Video pane: OpenGL (default), Software or Vulkan.
- Focused on supporting the IICI and Quadra 650 specifically, with the correct CPU auto selected for which machine you choose. (Both systems work in 7.6.1, while the 650 requires a minimum of 7.5, 7.1 can be made to work if you got the correct enabler on the disk.)
- Optional CPU speed limit that locks the Mac to the exact speed of a real 68030 or 68040, for software that misbehaves on an unrealistically fast CPU (e.g. Full Tilt! Pinball running in slow motion). A hotkey (Ctrl+F12 by default, configurable) toggles it while the Mac runs, and the window title shows when it is on. Prefs: `cpulimit`, `cpuspeed` (MHz), `speedhotkey`.
- Newly modernized CPU/FPU core code, allowing for a more accurate imitation of the 68030 and 68040 with their FPU units while doing far more accurate arithmetic.
- The new CPU core has been tested in over 350 different metrics, it scores identical to qemu in the paranoia.c floating point test, where qemu has one reported flaw, compared to BasiliskII which reports 1 serious defect and two flaws.

## Build Requirements
- GNU/Linux x86-64
- GCC (tested with 14.2 and 16.2)
- CMake 3.16 or newer
- SDL3 3.0 or newer, found through pkg-config. Set `PKG_CONFIG_PATH` if SDL3 is installed outside the default paths.

## Build Instructions
- `./build_release` does a clean optimised Release build in `build/release/`, with the emulator at `build/release/basilisk68k`. The Release binary has no debug info, so use `build_debug` for gdb backtraces.
- `./build_debug` does a clean unoptimised debug build (`-O0 -g`) in `build/debug/`, with the emulator at `build/debug/basilisk68k`.
- From the repository root, run `cmake -S src/Unix -B build` and then `cmake --build build -j$(nproc)`. The emulator is `build/basilisk68k`.
- Options are set with `-D`, for example `-DENABLE_STANDALONE_GUI=ON`:
  - `ENABLE_STANDALONE_GUI` (OFF): also build `basilisk68kGUI`, the settings window on its own.
  - `ENABLE_JIT_COMPILER` (ON), `WITH_BINCUE` (OFF).
  - `ENABLE_WERROR` (OFF): stop the build on any compiler warning. The project's own code builds with `-Wall -Wextra -Wshadow` and no warnings; the bundled libslirp keeps its upstream settings and is not affected.
  - `ADDRESSING` (fastest): `fastest`, `direct` or `banks`. The JIT needs direct addressing, so `banks` turns it off.
- Install with `cmake --install build`. The default prefix is `/usr/local`.

## Ethernet
The `ether` setting (Ports tab, "Ethernet interface") chooses how the Mac reaches the network:
- `slirp`: built-in user-mode networking. Gives the Mac internet access with no setup and no privileges.
- `tapN` (for example `tap0`): attaches to a tap device that already exists, so the Mac appears as a machine on that host interface (bridge it, route it, or use it for AppleTalk). No root and no script are needed to run the emulator; the tap only has to be created once, for your user.
  - In the settings window, **Create tap** (next to the Ethernet interface) makes the next free `tapN`, owned by you, brings it up and selects it. **Delete tap** removes the selected tap, if it is one of yours. Both ask you to confirm, show the exact commands, and then run them through `pkexec`, so the system's polkit agent (a desktop one, or a terminal one such as polkit-tui-agent registered for your session) asks for the administrator password. If `pkexec` is not installed, you get a message with the commands to run yourself. If there is no agent, or the password is refused or cancelled, you get "Authorization was cancelled or refused" with pkexec's own message; then use the commands below. Both buttons need the `ip` command from iproute2; if it is missing you are told so instead of being asked for a password. Create tap is greyed out while the UDP tunnel is on, unless it is set to tunnel AppleTalk only.
  - By hand: `sudo ip tuntap add dev tap0 mode tap user $USER` and `sudo ip link set tap0 up`; remove it with `sudo ip tuntap del dev tap0 mode tap`.
  - Attaching to a tap that does not exist, belongs to someone else, or is already in use shows a warning and leaves Ethernet off. The Mac gets no network until the tap is up; the emulator prints a warning if it is down.
  - A tap on its own reaches nothing: the Mac cannot get to the internet, and Open Transport set to DHCP waits a minute or two at startup for an answer that never comes. To put the Mac on your real network, bridge the tap with your wired card, as below; the Mac then gets its address from your router like any other machine, so set its TCP/IP to DHCP.
  - Bridging only works with a wired card; Wi-Fi generally cannot be bridged. In the commands below, replace `enp3s0` with your wired card's name (`ip -br link` lists them). Your PC's own connection moves from the card to the bridge `br0`, so it drops for a few seconds and may get a different address. Use whichever of the two your system runs (`systemctl is-active NetworkManager systemd-networkd`); never both.
  - **Bridge with NetworkManager** (most desktops). `Wired connection 1` is the name of your current wired connection (see `nmcli connection show`):

    ```
    sudo nmcli connection add type bridge ifname br0 con-name br0 stp no
    sudo nmcli connection add type ethernet ifname enp3s0 con-name br0-wired slave-type bridge master br0
    sudo nmcli connection modify "Wired connection 1" connection.autoconnect no
    sudo nmcli connection up br0-wired
    ```

    NetworkManager does not add taps made by **Create tap** to the bridge. Add one with `sudo ip link set tap0 master br0`; repeat this whenever the tap is made again, for example after a reboot. Or let NetworkManager make a permanent tap that is always in the bridge, then choose it as the Ethernet interface:

    ```
    sudo nmcli connection add type tun ifname tap0 con-name br0-tap0 mode tap owner $(id -u) slave-type bridge master br0
    ```

    Remove that tap with `sudo nmcli connection delete br0-tap0`, not **Delete tap**. To undo the bridge: `sudo nmcli connection delete br0-wired br0`, then `sudo nmcli connection modify "Wired connection 1" connection.autoconnect yes` and `sudo nmcli connection up "Wired connection 1"`.
  - **Bridge with systemd-networkd.** Create these four files in `/etc/systemd/network/`:

    ```
    # 05-br0.netdev
    [NetDev]
    Name=br0
    Kind=bridge

    # 05-br0.network
    [Match]
    Name=br0

    [Network]
    DHCP=yes

    # 05-br0-wired.network
    [Match]
    Name=enp3s0

    [Network]
    Bridge=br0

    # 05-br0-tap.network
    [Match]
    Name=tap*

    [Network]
    Bridge=br0
    ```

    Then run `sudo networkctl reload` and `sudo networkctl reconfigure enp3s0`. Every tap, including those made by **Create tap**, joins the bridge by itself. networkd uses the first `.network` file, in name order, that matches a card, so the names start with `05-` to come before your existing file for the card (for example `20-wired.network`, or netplan's `10-netplan-*.network`); that file is left alone and takes over again when these are removed. To undo, delete the four files, run the same two commands, then `sudo ip link delete br0`.
- `tun` (legacy): creates a `tunN` device itself and runs `tunconfig` (`etherconfig` sets another script path) to give it the address `172.20.(40+N).1/24`. This needs root, or passwordless sudo for `ip`. Masquerading (NAT) is off by default; set `TUNCONFIG_NAT=yes` in the environment to add it (nftables, or iptables if nft is missing; IP forwarding must also be enabled). Prefer `tapN` or `slirp`.

## Gamepads
- In the Input tab, **Remap Controller** assigns each button, D-pad direction, stick direction and trigger to a Mac key. Bindings are saved per controller, and a change takes effect the next time the emulator starts.
- A controller with no saved bindings uses the default layout: the D-pad sends the arrow keys, and A, B, X and Y send Space, Return, Z and X.
- A stick or trigger holds its key while it is pushed past half its travel.
- Controllers are read through SDL's controller database, `gamecontrollerdb.txt`. It is looked up in this order: the **Controller database** path in the Input tab, `$XDG_CONFIG_HOME/basilisk68k/`, the executable's directory, then the installed data directory. The build copies it beside the executables.

## Licensing and Credit
- Licensed under GPL2, some vendor code uses a compatible BSD license.
- Basilisk68k is designed by R.Shaklfrd and developed alongside Claude, I only ask that the credits.md file be kept with any forks, as Basilisk68k is derived from BasiliskII, which has a 30 year development history, I tried to capture the names of every person who ever contributed to it's codebase into credits.md, forgive me if I missed anyone. (This includes contributors from the 1990's, from the original git, from the cebix branch and from the kanji branch that is currently the most popular variant of BII)
