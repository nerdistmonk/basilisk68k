# Serial ports

The Mac has two serial ports, the **Modem port** and the **Printer port** (Ports tab; prefs `seriala` and `serialb`). Each can be connected to a real serial port on your PC, to a program, or to nothing ("None", the default for new setups).

## Choosing a port

The list next to each port shows:

- **None**: the port is not connected. Mac programs that try to use it get an error.
- **USB serial adapters** (`ttyUSB0`, `ttyACM0`, ...), shown only while plugged in. An adapter that has a `/dev/serial/by-id/...` name is listed and saved under that name: it stays the same when you replug it or plug in a second adapter, while `ttyUSB0` and `ttyUSB1` can swap.
- **Built-in serial ports** (`/dev/ttyS0`, ...), only those with hardware behind them. Linux makes several `ttyS` devices whether or not the PC has the ports.
- **FileWriter Printer**: a printer that saves each page as a picture file (below).
- **Print to CUPS**: the same printer, but each page is printed on one of your PC's printers (below).
- **Linux Shell**: your own shell on the host, for a Mac terminal program (see [virtual_modem.md](virtual_modem.md#a-shell-on-the-host-without-ssh)).
- **Program (|command)...**: puts `|` in the box with the cursor after it, ready for you to type a command to run on the port (see below).

You can also type any device path, or a `|command`, into the box.

## Permissions

Serial devices usually belong to a group, `dialout` on Debian, Ubuntu and Fedora, `uucp` on Arch. If you are not in it, the Mac's program gets an error and the emulator prints the reason in the terminal, for example:

```
WARNING: Modem port: cannot open /dev/ttyUSB0: Permission denied
  To use it, add yourself to the dialout group (sudo usermod -aG dialout $USER) and log in again.
```

A port that can't be opened is reported once per launch. Older prefs files may still name `/dev/ttyS0` and `/dev/ttyS1`, the old defaults, which most modern PCs don't have; set those ports to None to stop the message.

## What the Mac can set

Mac programs set the port's speed, data bits, parity and stop bits, and the emulator passes them to the port:

- Any speed from 50 to 57600 bits per second exactly, including the Mac's 3600, 7200, 14400 and 28800, plus the 115200 and 230400 settings. Most USB adapters can do any speed; a built-in port may round it to one it can do.
- Odd, even or no parity; 5 to 8 data bits; 1 or 2 stop bits.
- Hardware handshaking (RTS/CTS) and the DTR and RTS lines.
- Software handshaking (XOn/XOff) is not supported.

## Running a program on a port: `|command`

A port set to `|` followed by a command runs that command with `/bin/sh` when a Mac program opens the port. What the Mac sends goes to the command's input, and the command's output comes back to the Mac. For example, to connect a Mac terminal program such as ZTerm straight to a telnet BBS or another computer (needs `socat`):

```
|socat - TCP:bbs.example.com:23
```

This is a plain TCP connection: there is no modem to dial, so the terminal program is connected as soon as it opens the port. Speed and parity settings have no effect on a command.

For a shell or ssh session on the port, Hayes `AT` dialing, file transfers and troubleshooting, see [virtual_modem.md](virtual_modem.md).

The command runs in its own session, with the port as its terminal, and gets none of the emulator's open files. When the Mac program closes the port, the command's terminal hangs up; a command that is still running 2 seconds later is stopped, so it can't freeze the Mac. Quitting the emulator does the same.

## FileWriter Printer

**FileWriter Printer** is a built-in printer that behaves like an Apple ImageWriter II and saves each page as a PNG file instead of printing it. Set the Modem or Printer port to it (pref value `filewriter`), choose the ImageWriter in the Mac's Chooser on that port, and print as usual.

- Pages go in **FileWriter folder** (Ports tab; pref `filewriterdir`), `MacOS Printouts` in your home folder unless you choose another. The default folder is created when the first page is saved; a folder you choose must already exist.
- Each page is named `FileWriter-<date>-<time>-<n>.png`, 1360 x 1584 pixels for a US Letter page (160 x 144 dots per inch). A page printed only in black is saved in black and white; a page with color from the ImageWriter's color ribbon is saved in color.
- A page is saved when the Mac ends it (form feed, or feeding the paper past the end of the page, which is how the Mac's ImageWriter driver does it), when the port is closed (the driver closes it after each job, so the next job starts on a new page) and when you quit the emulator. A page that is still being printed is also saved after a second without data, and that file is updated as the page continues.
- The printer answers the Mac's "who are you" query as an ImageWriter II with a color ribbon.
- Text printed in the ImageWriter's own font (draft quality) uses the public-domain X11 6x9 font, so it does not look exactly like a real ImageWriter's. The Mac's Faithful and Best qualities send everything as graphics, which come out dot for dot.
- Not emulated: the ImageWriter's paper-out and status signals, true proportional spacing, and the near-letter-quality font (text marked NLQ is printed twice, a little bolder).

## Print to CUPS

**Print to CUPS** (pref value `cups`) is the FileWriter Printer sending its pages to a printer on your PC through CUPS, the Linux printing system, instead of keeping them. Set it up on the Mac the same way: choose the ImageWriter in the Chooser on that port.

- Pick the printer in **CUPS printer** (Ports tab; pref `cupsprinter`). The list shows **Default printer** (CUPS's default, also used when the pref is unset) and the printers CUPS knows; you can also type a printer's name. The list is greyed out unless the Modem or Printer port is set to Print to CUPS.
- The pages are printed when the Mac closes the port, which its ImageWriter driver does after each job. Each page is sent with `lp` as a print job of its own, scaled to fit the printer's paper with its proportions kept.
- Each page is first saved as a PNG in the FileWriter folder and deleted once `lp` has taken it. If CUPS is not installed, the printer doesn't exist or `lp` fails, the page stays in the folder and the emulator prints the reason in the terminal.
- Needs the `lp` and `lpstat` commands (package `cups-client` on Debian, Ubuntu and Fedora).

## Connecting to a program that wants a serial device

Some programs, such as modem emulators (tcpser and similar) that answer the Mac's AT commands and "dial" telnet BBSes, need a serial device rather than running as a `|command`. `socat` can make a pair of connected pseudo-terminals:

```
socat pty,raw,echo=0,link=/tmp/macmodem pty,raw,echo=0,link=/tmp/hostmodem
```

Type `/tmp/macmodem` as the Mac's port and give `/tmp/hostmodem` to the other program. The same pair can connect two copies of the emulator, as a null-modem cable would. Start `socat` before the emulator, and keep it running.

## Not supported

- **LocalTalk** on the Printer port. It needs the Mac's serial chip itself, which basilisk68k does not emulate (it replaces the Mac's serial driver). For AppleTalk between Macs use Ethernet (EtherTalk), with a tap or the UDP tunnel.
- **Parallel printers.** 68k Macs had no parallel port, so Linux's `/dev/lp*` devices are not listed. A typed `/dev/lp0` still sends the port's output there, which is useful only for a printer that understands what the Mac sends.
