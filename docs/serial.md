# Serial ports

The Mac has two serial ports, the **Modem port** and the **Printer port** (Ports tab; prefs `seriala` and `serialb`). Each can be connected to a real serial port on your PC, to a program, or to nothing ("None", the default for new setups).

## Choosing a port

The list next to each port shows:

- **None**: the port is not connected. Mac programs that try to use it get an error.
- **USB serial adapters** (`ttyUSB0`, `ttyACM0`, ...), shown only while plugged in. An adapter that has a `/dev/serial/by-id/...` name is listed and saved under that name: it stays the same when you replug it or plug in a second adapter, while `ttyUSB0` and `ttyUSB1` can swap.
- **Built-in serial ports** (`/dev/ttyS0`, ...), only those with hardware behind them. Linux makes several `ttyS` devices whether or not the PC has the ports.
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

The command runs in its own session, with the port as its terminal, and gets none of the emulator's open files. When the Mac program closes the port, the command's terminal hangs up; a command that is still running 2 seconds later is stopped, so it can't freeze the Mac. Quitting the emulator does the same.

## Connecting to a program that wants a serial device

Some programs, such as modem emulators (tcpser and similar) that answer the Mac's AT commands and "dial" telnet BBSes, need a serial device rather than running as a `|command`. `socat` can make a pair of connected pseudo-terminals:

```
socat pty,raw,echo=0,link=/tmp/macmodem pty,raw,echo=0,link=/tmp/hostmodem
```

Type `/tmp/macmodem` as the Mac's port and give `/tmp/hostmodem` to the other program. The same pair can connect two copies of the emulator, as a null-modem cable would. Start `socat` before the emulator, and keep it running.

## Not supported

- **LocalTalk** on the Printer port. It needs the Mac's serial chip itself, which basilisk68k does not emulate (it replaces the Mac's serial driver). For AppleTalk between Macs use Ethernet (EtherTalk), with a tap or the UDP tunnel.
- **Parallel printers.** 68k Macs had no parallel port, so Linux's `/dev/lp*` devices are not listed. A typed `/dev/lp0` still sends the port's output there, which is useful only for a printer that understands what the Mac sends.
