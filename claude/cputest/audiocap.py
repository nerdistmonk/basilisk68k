import array, math, sys
# audiocap.py <capture.raw> [rate]: what the test tones did in an SDL disk-driver capture
# (run the emulator with SDL_AUDIO_DRIVER=disk SDL_AUDIO_DISK_OUTPUT_FILE=<file>; the file
# is 16-bit stereo at the Mac's output rate, 44100 Hz with the default sound settings).
# Prints one line per run of quarter seconds with the same result: for each channel the
# loudest test tone (441, 882 or 1323 Hz, the fake disc's tracks 2, 3 and 4) and its level,
# or "-" for silence.
TONES = (441, 882, 1323)
path = sys.argv[1]; rate = int(sys.argv[2]) if len(sys.argv) > 2 else 44100
s = array.array('h'); s.frombytes(open(path, 'rb').read()[:(1 << 30) & ~3])
n = rate // 4
def tone(x):
    # Goertzel power of each tone, as an amplitude
    best, amp = '-', 0
    for hz in TONES:
        k = 2 * math.cos(2 * math.pi * hz / rate); a = b = 0.0
        for v in x:
            a, b = v + k * a - b, a
        p = math.sqrt(max(a * a + b * b - k * a * b, 0)) * 2 / len(x)
        if p > amp: best, amp = hz, p
    return (best, int(amp)) if amp > 300 else ('-', 0)
rows = []
for i in range(0, len(s) // 2 - n + 1, n):
    w = s[2 * i:2 * (i + n)]
    rows.append((tone(w[0::2]), tone(w[1::2])))
def fmt(r): return ' '.join(f'{c[0]}' + (f'@{c[1]}' if c[0] != '-' else '') for c in r)
start = 0
for i in range(1, len(rows) + 1):
    if i == len(rows) or [c[0] for c in rows[i]] != [c[0] for c in rows[start]]:
        lv = rows[start]
        print(f'{start / 4:7.2f}-{i / 4:7.2f} s  L {lv[0][0]}{"@" + str(lv[0][1]) if lv[0][0] != "-" else ""}  R {lv[1][0]}{"@" + str(lv[1][1]) if lv[1][0] != "-" else ""}')
        start = i
print(f'total {len(s) / 2 / rate:.2f} s')
