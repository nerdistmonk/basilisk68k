# Virtual modem guide

Basilisk68k has no built-in modem, but a Mac terminal program on the Modem or Printer port can still reach the host computer, the internet and telnet BBSes. The port can run a program on the host (a `|command`), which takes the place of the modem and the phone line. This guide covers the usual setups: a shell on the host, ssh, telnet BBSes, Hayes `AT` dialing with tcpser, and file transfers.

Settings tagged **(tested)** have been tried in the emulator with ZTerm 1.0.1 on System 7. The others use the same mechanism but have not been tried yet.

## How it works

Set the Modem port (pref `seriala`) or the Printer port (pref `serialb`) to `|` followed by a command. In the settings window, choose **Program (|command)...** from the port's list and type the command after the `|`. When a Mac program opens the port, the emulator runs the command with `/bin/sh` on a pseudo-terminal:

- What the Mac sends goes to the command's input; the command's output goes back to the Mac.
- The command's controlling terminal is that pseudo-terminal, so programs that ask for a password on the terminal, such as ssh and sudo, can ask through the Mac.
- The command runs as you, in your own environment, with none of the emulator's open files.
- When the Mac program closes the port (for example when you quit the terminal program), the command's terminal hangs up. A command still running 2 seconds later is stopped. Quitting the emulator does the same.
- Speed, parity and handshaking settings on the Mac have no effect: data moves as fast as the emulated port takes it.

There is no modem in between: the "call" is connected as soon as the Mac program opens the port, and `AT` commands the program sends go straight to the command (see [Modem init strings](#modem-init-strings)).

## The terminal settings: always start with `stty sane`

The emulator puts the port's terminal into raw mode, with no screen size, because that suits programs that just pass bytes along, such as `socat`. A shell or ssh session needs an ordinary terminal instead, so start such commands with:

```
stty sane rows 24 cols 80; exec ...
```

Without it:

- Output staircases: each line starts where the last one ended, because line feeds are not turned into carriage return and line feed.
- Ctrl-C, Ctrl-Z and Ctrl-\ do nothing.
- Full-screen programs (top, vi, nano, less) don't know the screen size and draw wrongly; `stty size` reports `0 0`.

ssh copies the local terminal's settings and size to the remote end when it connects, so the `stty` has to come before ssh starts, as in the examples below. Change `rows` and `cols` if your terminal window is a different size (ZTerm shows it in its status bar, for example `24x80`).

`exec` replaces the shell with the program, so the hangup reaches it directly.

## Recipes

### ssh into the host or another computer (tested)

```
|stty sane rows 24 cols 80; exec env TERM=vt100 ssh -e none you@localhost
```

- `TERM=vt100` tells the far end what the Mac terminal understands. Without it, ssh passes on the terminal type the emulator was started with (often `xterm-256color`), and the Mac program shows stray escape codes. Use `vt102` or `ansi` if your terminal program emulates those.
- `-e none` turns off ssh's `~` escape sequences, so a `~.` in typed text or in a file transfer can't drop the connection.
- With a password: ssh asks for it in the Mac terminal. With a key: use a key without a passphrase or one held by your ssh-agent; the command inherits `SSH_AUTH_SOCK` from the emulator's environment.
- The first time you connect, ssh asks whether to trust the host key; answer `yes` in the Mac terminal.
- ssh to `localhost` needs an ssh server running on the host (`sudo apt install openssh-server` on Debian and Ubuntu).

Tested: login, `top` (full screen, VT100), Ctrl-C interrupting a program, and `exit` ending the session.

### A shell on the host, without ssh

In the settings window, choose **Linux Shell** from the port's list. It fills in the command below with your own shell (`$SHELL`), started in your home folder:

```
|stty sane rows 24 cols 80; cd; exec env TERM=vt100 ${SHELL:-/bin/sh} -l
```

To do the same by hand with bash:

```
|stty sane rows 24 cols 80; exec env TERM=vt100 bash -l
```

This runs a login shell as you, straight on the port. It's the quickest way to a host shell, but it is not a separate login: it has your full access with no password.

### Telnet BBSes

Most telnet BBSes work over a plain TCP connection, with `socat` (`sudo apt install socat`):

```
|socat - TCP:bbs.example.com:23
```

This one does **not** want `stty sane`: socat passes the bytes through unchanged and the raw terminal is what it needs. The connection is made as soon as the terminal program opens the port.

socat doesn't speak the telnet protocol, so a BBS that sends telnet option negotiation shows a few stray characters when you connect, and 8-bit file transfers to it may fail. A real telnet client handles that:

```
|stty sane rows 24 cols 80; exec env TERM=ansi telnet -8 -E bbs.example.com 23
```

`-8` asks for an 8-bit path and `-E` turns off telnet's escape character. `TERM=ansi` suits BBSes that use ANSI colour and graphics, if your terminal program supports it. The telnet client is in the `telnet` package on Debian and Ubuntu.

### Hayes `AT` dialing with tcpser

To dial with `ATDT` as on a real modem, run [tcpser](https://github.com/FozzTexx/tcpser), which emulates a Hayes modem and "dials" telnet addresses. It needs a serial device rather than a `|command`, so connect it through a pair of pseudo-terminals made by `socat`:

```
socat pty,raw,echo=0,link=/tmp/macmodem pty,raw,echo=0,link=/tmp/hostmodem &
tcpser -d /tmp/hostmodem -s 38400 -l 4
```

Then set the Mac's port to `/tmp/macmodem`. Start both before the emulator, and leave them running. In the Mac terminal:

- `ATDTbbs.example.com:23` (or `ATDTbbs.example.com`; port 23 is the default) connects, `+++` then `ATH0` hangs up.
- tcpser's phone book lets programs that only accept digits dial a name: `-n5551212=bbs.example.com:23` makes `ATDT5551212` connect to it.
- With `-p 6400` tcpser also answers incoming telnet connections on port 6400, so the Mac can run a BBS. Add `-i "s0=1"` to answer on the first ring.

tcpser is not in Debian or Ubuntu; build it from its source (`make`). See `tcpser -h` for all options.

### Two Macs, null-modem style

Two copies of the emulator (or the emulator and another emulator) can be connected as with a null-modem cable:

```
socat pty,raw,echo=0,link=/tmp/mac1 pty,raw,echo=0,link=/tmp/mac2
```

Set one emulator's port to `/tmp/mac1` and the other's to `/tmp/mac2`. Terminal programs, file transfers and serial games then talk to each other. See also [serial.md](serial.md).

## File transfers

ZTerm and most Mac terminal programs can send and receive files with XMODEM, YMODEM and ZMODEM. On the host, install `lrzsz` (`sudo apt install lrzsz`); then, in an ssh or shell session:

- **Host to Mac:** `sz file` sends a file with ZMODEM. ZTerm starts receiving automatically.
- **Mac to host:** type `rz`, then send the file from the terminal program (ZTerm: File > Send ZModem).

Use `ssh -e none` (above) so ssh's escape character can't interfere. Over socat or telnet, 8-bit transfers depend on the far end; the `telnet -8 -E` form is the safer choice.

A Mac file has a resource fork, which ZMODEM doesn't carry. Send applications and other files with resource forks as MacBinary (most Mac terminal programs, ZTerm included, can send and receive it) or in a StuffIt archive. For moving files between the Mac and the host, a shared folder is usually simpler.

## Modem init strings

Terminal programs send a modem init string when they start or "dial", such as ZTerm's `ATE1`. With a `|command` there is no modem to read it, so the command gets it as typed text: a shell shows `ATE1: command not found`, and an ssh login may take it as part of a password. Clear the init and dial strings in the terminal program's modem settings, or use tcpser, which understands them.

## Terminal programs

- **ZTerm 1.0.1** works on 68k Macs (tested). **ZTerm 1.1** and later are PowerPC-only and won't start on a 68k Mac (System 7 reports error -192, "resource not found", because there is no 68k code to load).
- Programs built on the Communications Toolbox (ClarisWorks/AppleWorks Communications, MicroPhone and others) use a connection tool: choose the **Serial Tool** for a `|command` or a pseudo-terminal pair, or the **Apple Modem Tool** with tcpser.
- The Mac's Control key (the host's Ctrl) sends control characters, such as Ctrl-C.

## Troubleshooting

| What you see | Cause and fix |
|---|---|
| Lines staircase across the screen | The terminal is still raw; start the command with `stty sane`. |
| Ctrl-C doesn't interrupt programs | Same: add `stty sane`. |
| top, vi or less draw wrongly; `stty size` shows `0 0` | No screen size; add `rows 24 cols 80` to the `stty`. |
| Stray escape codes or the wrong characters | `TERM` doesn't match what the terminal program emulates; set it with `env TERM=vt100` (or `ansi`). |
| `ATE1: command not found` or similar at the start | The terminal program's modem init string; clear it in its modem settings. |
| Nothing at all when the program opens the port | The port is set to a different one in the program, or the command failed at once; run the command in a host terminal to see its error. |
| The session ends when you quit the terminal program | Expected: closing the port hangs up the command. |
| A Mac program can't open the port | Another program has it open, or (for a device path) the device is missing; for a socat pair, start socat first. |

## Not supported

- A built-in Hayes modem: use tcpser as above.
- Real modem status lines on a `|command`: the port always reports carrier detect, DSR and CTS as on, and never rings. A program that waits for carrier sees it at once; one that watches for carrier loss to notice a hangup won't see one (the command's exit shows as the connection going quiet instead).
- Networking over PPP or SLIP through the serial port has not been tried. For networking, the emulator's Ethernet support is the better route (see the readme and [bridging.md](bridging.md)).
