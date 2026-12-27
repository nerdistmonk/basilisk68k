# CD-ROM drives and images

The Mac gets a CD-ROM drive for each entry in the Volumes list that has **CD-ROM** and **On** ticked (prefs `cdrom`; `volumeoff` switches one off), plus one spare empty drive. **Use CD-ROM driver** (prefs `nocdrom`) turns all of them off.

A CD starts up the Mac only if its **Boot** box is ticked. To insert an image while the Mac is running, drag it onto the Mac's window: it goes into the spare drive, so listed CDs stay in. Eject it before dropping another.

## Images

- `.iso` and `.toast` files hold the data of a CD.
- `.cue` files describe the `.bin` file (or one `.bin` per track, as Redump rips have) in the same folder, or at the path given. These can hold audio tracks as well as data, and the Mac can play the audio (see CD audio below).

What the emulator reads from a cue sheet:

- `FILE` lines, `BINARY` (audio samples in Intel byte order, the usual case) or `MOTOROLA` (big-endian samples), all of one kind: one `.bin` for the disc, or one per track. A track's gap can be at the start of its own file (Redump) or at the end of the previous track's file.
- `TRACK` lines with `AUDIO`, `MODE1/2352`, `MODE1/2048` or `MODE2/2352` tracks.
- `INDEX 00` and `INDEX 01`, `PREGAP` and `POSTGAP` (silence that is not in the file), and `FLAGS` (`DCP`, `PRE`, `4CH`).
- `REM`, `TITLE`, `PERFORMER`, `SONGWRITER`, `CATALOG`, `CDTEXTFILE` and `ISRC` lines are skipped, before or after `FILE`, and so are lines the emulator does not know. Windows line endings and a UTF-8 byte order mark are fine.

## Real drives

On the Volumes tab, **Add CD Drive...** lists the CD drives Linux has found (`/dev/sr0`, `/dev/sr1`, ...). Pick one to add it to the list. A drive that has a `/dev/disk/by-id/...` name is listed as `sr0: <that name>` and saved under that name, which stays the same if you add a USB CD drive later, while `sr0` and `sr1` can swap. A drive already in the list is not offered again. **Remove** takes a drive out.

New setups have no drive in the list. Older prefs files may have `cdrom /dev/cdrom`, the old default; it stays until you remove it.

CD drives belong to a group, usually `cdrom`. If you are not in it, the drive can't be opened, and the emulator says so in the terminal and names the group, for example:

```
WARNING: Cannot open /dev/sr0 (Permission denied)
  To use it, add yourself to the cdrom group (sudo usermod -aG cdrom $USER) and log in again.
```

## CD audio

When a Mac program plays an audio track (for example the AppleCD Audio Player, or a game with CD music), the emulator reads the audio digitally and plays it through its own sound output, for images and real drives alike. Older versions sent a real drive's audio to the drive's analogue output, which modern computers do not connect.

- The Mac's sound must be on (**Enable sound output** on the Audio/Video tab, prefs `nosound false`). With sound off, the Mac's play commands fail.
- The CD volume starts at the emulator's volume; Mac programs can set the left and right channels separately.
- Fast forward and rewind (AudioScan) play short pieces while moving through the tracks, at a lower volume.
- Addresses follow real CDs: the first track starts at 00:02:00, and logical block 0 is that address.
