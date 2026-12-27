#!/usr/bin/env python3
"""boot.py <binary> <name> <pref line>...: boot with these drives, screenshot, shut down.

In pref lines, A, B, C and F stand for scratch disks: A/B/C are copies of the test
system volume renamed AAAAAAAA etc., E is a blank disk, F is a floppy whose boot
blocks just return, and T/I are copies of Apple's Disk Tools and Install Disk 1
(set FLOPPIES to the folder holding them). Needs Xvfb, the AppleBridge host, and
the test user's ROM, ab.prefs and system disk under /home/macemutest.

BOOTDIR and BOOTDISPLAY run a second copy beside the first. NOBRIDGE=<seconds>
is for disks without AppleBridge: screenshot and leave the Mac running."""
import mmap, os, shutil, subprocess, sys, time

H = '/home/macemutest'
R = os.environ.get('BOOTDIR', H + '/boot')
X = os.environ.get('BOOTDISPLAY', ':77')
UPLOADS = {'T': 'Disk_Tools.image', 'I': 'Install_Disk_1.image'}


def disk(letter):
    path = f'{R}/{letter}.img'
    if os.path.exists(path):
        return path
    if letter in UPLOADS:   # the user's Apple floppies, as scratch copies
        shutil.copy(os.path.join(os.environ['FLOPPIES'], UPLOADS[letter]), path)
    elif letter == 'E':     # a blank, unformatted hard disk
        with open(path, 'wb') as f:
            f.truncate(20 * 1024 * 1024)
    elif letter == 'F':
        with open(path, 'wb') as f:
            f.truncate(1440 * 1024)
        subprocess.run(['hformat', '-l', 'floppy', path], check=True, stdout=subprocess.DEVNULL,
                       env=dict(os.environ, HOME='/tmp'))
        # rts: hand straight back to the Start Manager
        code = bytes.fromhex('4e75')
        with open(path, 'r+b') as f:
            # "LK", bbEntry = bra.l to offset 0x8a, bbVersion = execute
            f.write(b'LK\x60\x00\x00\x86\xc4\x00')
            f.seek(0x8a)
            f.write(code)
    else:
        subprocess.run(['cp', '--sparse=always', H + '/bii-hdd/system7-ab.img', path], check=True)
        # same-length rename of every copy of the volume name (MDB and catalog)
        with open(path, 'r+b') as f, mmap.mmap(f.fileno(), 0) as m:
            at = m.find(b'\x08untitled')
            while at >= 0:
                m[at:at + 9] = b'\x08' + letter.encode() * 8
                at = m.find(b'\x08untitled', at + 9)
    os.chmod(path, 0o644)
    return path


def connected():
    return open('/tmp/ab-host.log', errors='replace').read().count('Mac connected')


binary, name, lines = sys.argv[1], sys.argv[2], sys.argv[3:]
os.makedirs(R, exist_ok=True)
prefs = [l for l in open(H + '/ab.prefs').read().splitlines()
         if l.split()[0] not in ('disk', 'nocdrom')]
for line in lines:
    words = line.split(' ')
    prefs.append(' '.join(disk(w) if w in ('A', 'B', 'C', 'E', 'F', 'I', 'T') else w for w in words))
open(R + '/boot.prefs', 'w').write('\n'.join(prefs) + '\n')
subprocess.run(['chown', '-R', 'macemutest', R], check=True)
before = connected()
emu = subprocess.Popen(['runuser', '-u', 'macemutest', '--', 'env', f'DISPLAY={X}', f'HOME={H}/bii-home',
                        'XDG_RUNTIME_DIR=/tmp/rt-b68k', binary, '--config', R + '/boot.prefs'],
                       cwd=H, stdout=open(R + '/emu.log', 'w'), stderr=subprocess.STDOUT,
                       start_new_session=True)
if os.environ.get('NOBRIDGE'):  # a floppy system has no AppleBridge: look, and leave it running
    time.sleep(int(os.environ['NOBRIDGE']))
    subprocess.run(['import', '-window', 'root', f'/tmp/boot-{name}.png'],
                   env=dict(os.environ, DISPLAY=X), check=True)
    sys.exit(0)
for i in range(200):
    if connected() > before or emu.poll() is not None:
        break
    if i >= 25 and i % 5 == 0:   # a CD start stops at an "ATM damaged" alert: click OK
        subprocess.run('xdotool mousemove 676 366 sleep 0.5 mousedown 1 sleep 0.5 mouseup 1',
                       shell=True, env=dict(os.environ, DISPLAY=X), check=True)
    time.sleep(2)
up = connected() > before
time.sleep(8)
subprocess.run(['import', '-window', 'root', '-crop', '640x480+192+144', f'/tmp/boot-{name}.png'],
               env=dict(os.environ, DISPLAY=X), check=True)
print(name, 'connected' if up else 'NOT connected')
print(''.join(l for l in open(R + '/emu.log', errors='replace') if 'BOOTDBG' in l or 'rror' in l or 'ARNING' in l or 'renderer' in l.lower()), end='')
if up:
    subprocess.run(['timeout', '60', 'python3', 'send_command.py', 'SHUTDOWN'],
                   cwd='/root/ref/AppleBridge-main/host', stdout=subprocess.DEVNULL)
    emu.wait(timeout=120)
elif emu.poll() is not None:
    print('emulator quit, status', emu.returncode)
    sys.exit(1)
else:
    print('left running, pid', emu.pid)
    sys.exit(1)
