import os, select, sys, time
# fakesw.py <pty> <log>: a fake StyleWriter on one end of a pty pair (socat).
# It answers the driver's commands as the user's StyleWriter II did in their
# strace logs (2026-12-08), enough for the StyleWriter II and 1200 drivers to
# identify the printer and start sending page data ("R" and "G" records).
# It does not know the paper-size query ("\xff\xff\xffS"), so a print
# that gets that far ends with "The paper in the StyleWriter is smaller than
# the size selected"; that is expected and means the driver got past setup.
# Every chunk received and every answer is logged with a timestamp.
peer = sys.argv[1]
log = open(sys.argv[2], 'w', buffering=1)
fd = os.open(peer, os.O_RDWR | os.O_NOCTTY)
REPLY = {
    b'\xff\xff\xff1': b'\x01',   # status poll during the page
    b'\xff\xff\xff2': b'\0',     # status poll
    b'\xff\xff\xffB': b'\xf8',
    b'\xff\xff\xffH': b'\0',
    b'?': b'SW\r',               # identify: StyleWriter
}
buf = b''
t0 = time.time()
while True:
    r, _, _ = select.select([fd], [], [], 1)
    if not r:
        continue
    try:
        d = os.read(fd, 4096)
    except OSError:
        time.sleep(0.2)
        continue
    if not d:
        time.sleep(0.2)
        continue
    log.write(f"{time.time() - t0:8.3f} recv {d!r}\n")
    buf += d
    while buf:
        if buf.startswith(b'\xff\xff\xff'):
            if len(buf) < 4:
                break
            cmd, buf = buf[:4], buf[4:]
        else:
            cmd, buf = buf[:1], buf[1:]
        rep = REPLY.get(cmd)
        if rep is not None:
            time.sleep(0.03)
            os.write(fd, rep)
            log.write(f"{time.time() - t0:8.3f} sent {rep!r} for {cmd!r}\n")
