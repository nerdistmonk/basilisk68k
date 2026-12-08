/*
 * fakecd.c - LD_PRELOAD library that makes the emulator see a Linux CD drive
 * that is not there. Build: claude/cputest/build-fakecd.sh [out dir].
 *
 * The drive answers to the paths in FAKECD_DEVS (default "/dev/sr0,/dev/cdrom";
 * /dev/cdrom is a link to the first drive, as udev makes it). open, access,
 * stat and fstat see a block device with the SCSI CD major (11); ioctl answers
 * the CD-ROM calls from <linux/cdrom.h> the way the kernel's cdrom driver does;
 * read and lseek go to the data track. Every call is logged.
 *
 * Environment:
 *   FAKECD_DATA   HFS image for track 1 (2048-byte sectors). Unset: an audio-only disc.
 *   FAKECD_AUDIO  raw CD audio for the audio tracks (44.1 kHz, 16-bit, stereo,
 *                 little-endian, 2352 bytes a frame), the tracks one after another.
 *   FAKECD_TRACKS frames in each audio track, comma separated (75 frames a second).
 *   FAKECD_STATE  file holding "disc", "empty" or "open" (missing: disc). The host
 *                 writes it to insert or remove the disc; eject writes "open".
 *   FAKECD_LOG    file the calls are appended to.
 *   FAKECD_PLAY   "analog" (default): CDROMPLAYMSF and friends succeed, as on a
 *                 drive with an analogue output; "none": they fail with EIO, as on a
 *                 drive that has no audio play commands.
 *
 * Layout: with a data track, audio track 2 starts 150 frames (2 s) after it.
 * Track addresses in the TOC are given in MSF, 150 frames after the LBA.
 */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/sysmacros.h>
#include <time.h>
#include <unistd.h>
#include <linux/cdrom.h>
#include <linux/fs.h>

#define MAX_TRACKS 99
#define MAX_FD 4096

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static int inited;
static char devs[8][64];
static int ndevs;
static const char *data_path, *audio_path, *state_path, *log_path;
static int play_ok = 1;
static int log_fd = -1;
static int audio_fd = -1;
static long data_frames;	// 2048-byte sectors in track 1
static int ntracks;		// all tracks, data included
static long trk_start[MAX_TRACKS + 1], trk_len[MAX_TRACKS + 1];	// LBA; [ntracks] is the lead-out
static int trk_audio[MAX_TRACKS + 1];
static long trk_file[MAX_TRACKS + 1];	// audio file offset of the track's first frame
static char ours[MAX_FD];	// fd refers to the fake drive
static int locked;
static char last_state[16] = "";
static int media_changed;

// Play state, timed with the monotonic clock the way a drive plays in real time
static int play_status = CDROM_AUDIO_NO_STATUS;
static long play_pos, play_end;	// LBA
static double play_t0;			// time play_pos was valid (while playing)
static unsigned char vol[4] = {255, 255, 255, 255};

static int (*r_open)(const char *, int, ...);
static int (*r_open64)(const char *, int, ...);
static int (*r_openat)(int, const char *, int, ...);
static int (*r_openat64)(int, const char *, int, ...);
static int (*r_close)(int);
static int (*r_ioctl)(int, unsigned long, ...);
static ssize_t (*r_read)(int, void *, size_t);
static ssize_t (*r_pread)(int, void *, size_t, off_t);
static ssize_t (*r_pread64)(int, void *, size_t, off_t);
static int (*r_access)(const char *, int);
static int (*r_stat)(const char *, struct stat *);
static int (*r_lstat)(const char *, struct stat *);
static int (*r_fstat)(int, struct stat *);
static int (*r_stat64)(const char *, struct stat64 *);
static int (*r_lstat64)(const char *, struct stat64 *);
static int (*r_fstat64)(int, struct stat64 *);

static double now(void)
{
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return ts.tv_sec + ts.tv_nsec / 1e9;
}

static void logf_(const char *fmt, ...)
{
	if (log_fd < 0)
		return;
	char buf[512];
	struct timespec ts;
	clock_gettime(CLOCK_REALTIME, &ts);
	int n = snprintf(buf, sizeof(buf), "%ld.%03ld ", (long)ts.tv_sec % 100000, ts.tv_nsec / 1000000);
	va_list ap;
	va_start(ap, fmt);
	n += vsnprintf(buf + n, sizeof(buf) - n, fmt, ap);
	va_end(ap);
	if (n > (int)sizeof(buf) - 2)
		n = sizeof(buf) - 2;
	buf[n++] = '\n';
	ssize_t w = write(log_fd, buf, n);
	(void)w;
}

static void init(void)
{
	if (inited)
		return;
	inited = 1;
	r_open = dlsym(RTLD_NEXT, "open");
	r_open64 = dlsym(RTLD_NEXT, "open64");
	r_openat = dlsym(RTLD_NEXT, "openat");
	r_openat64 = dlsym(RTLD_NEXT, "openat64");
	r_close = dlsym(RTLD_NEXT, "close");
	r_ioctl = dlsym(RTLD_NEXT, "ioctl");
	r_read = dlsym(RTLD_NEXT, "read");
	r_pread = dlsym(RTLD_NEXT, "pread");
	r_pread64 = dlsym(RTLD_NEXT, "pread64");
	r_access = dlsym(RTLD_NEXT, "access");
	r_stat = dlsym(RTLD_NEXT, "stat");
	r_lstat = dlsym(RTLD_NEXT, "lstat");
	r_fstat = dlsym(RTLD_NEXT, "fstat");
	r_stat64 = dlsym(RTLD_NEXT, "stat64");
	r_lstat64 = dlsym(RTLD_NEXT, "lstat64");
	r_fstat64 = dlsym(RTLD_NEXT, "fstat64");

	const char *d = getenv("FAKECD_DEVS");
	char tmp[512];
	snprintf(tmp, sizeof(tmp), "%s", d ? d : "/dev/sr0,/dev/cdrom");
	for (char *s = strtok(tmp, ","); s && ndevs < 8; s = strtok(NULL, ","))
		snprintf(devs[ndevs++], sizeof(devs[0]), "%s", s);
	data_path = getenv("FAKECD_DATA");
	audio_path = getenv("FAKECD_AUDIO");
	state_path = getenv("FAKECD_STATE");
	log_path = getenv("FAKECD_LOG");
	const char *p = getenv("FAKECD_PLAY");
	play_ok = !(p && strcmp(p, "none") == 0);
	if (log_path)
		log_fd = r_open(log_path, O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC, 0666);

	// Track layout
	long lba = 0;
	ntracks = 0;
	if (data_path) {
		struct stat st;
		if (r_stat(data_path, &st) == 0)
			data_frames = st.st_size / 2048;
		trk_start[0] = 0;
		trk_len[0] = data_frames;
		trk_audio[0] = 0;
		ntracks = 1;
		lba = data_frames + 150;
	}
	const char *t = getenv("FAKECD_TRACKS");
	long off = 0;
	if (t && audio_path) {
		snprintf(tmp, sizeof(tmp), "%s", t);
		for (char *s = strtok(tmp, ","); s && ntracks < MAX_TRACKS; s = strtok(NULL, ",")) {
			trk_start[ntracks] = lba;
			trk_len[ntracks] = atol(s);
			trk_audio[ntracks] = 1;
			trk_file[ntracks] = off;
			off += trk_len[ntracks] * 2352L;
			lba += trk_len[ntracks];
			ntracks++;
		}
		audio_fd = r_open(audio_path, O_RDONLY | O_CLOEXEC);
	}
	trk_start[ntracks] = ntracks ? trk_start[ntracks - 1] + trk_len[ntracks - 1] : 0;
	logf_("init tracks %d data_frames %ld leadout %ld play %s", ntracks, data_frames, trk_start[ntracks], play_ok ? "analog" : "none");
}

static int is_dev(const char *path)
{
	if (!path)
		return 0;
	for (int i = 0; i < ndevs; i++)
		if (strcmp(path, devs[i]) == 0)
			return 1;
	return 0;
}

static int is_ours(int fd)
{
	return fd >= 0 && fd < MAX_FD && ours[fd];
}

// "disc", "empty" or "open"; notes a change for CDROM_MEDIA_CHANGED
static const char *state(void)
{
	static char cur[16];
	snprintf(cur, sizeof(cur), "disc");
	if (state_path) {
		int fd = r_open(state_path, O_RDONLY | O_CLOEXEC);
		if (fd >= 0) {
			ssize_t n = r_read(fd, cur, sizeof(cur) - 1);
			r_close(fd);
			if (n > 0) {
				cur[n] = 0;
				cur[strcspn(cur, " \r\n")] = 0;
			}
		}
	}
	if (last_state[0] && strcmp(last_state, cur) != 0) {
		media_changed = 1;
		if (strcmp(cur, "disc") != 0)
			play_status = CDROM_AUDIO_NO_STATUS;
	}
	snprintf(last_state, sizeof(last_state), "%s", cur);
	return cur;
}

static void set_state(const char *s)
{
	if (!state_path)
		return;
	int fd = r_open(state_path, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0666);
	if (fd >= 0) {
		ssize_t w = write(fd, s, strlen(s));
		(void)w;
		r_close(fd);
	}
	state();
}

static int disc(void)
{
	return strcmp(state(), "disc") == 0;
}

static void fake_stat(struct stat *st)
{
	memset(st, 0, sizeof(*st));
	st->st_mode = S_IFBLK | 0660;
	st->st_rdev = makedev(11, 0);
	st->st_blksize = 2048;
}

static int open_dev(const char *path, int flags)
{
	init();
	pthread_mutex_lock(&lock);
	int nb = (flags & O_NONBLOCK) != 0;
	int has = disc();
	if ((flags & O_ACCMODE) != O_RDONLY) {
		logf_("open %s flags 0x%x -> EROFS", path, flags);
		pthread_mutex_unlock(&lock);
		errno = EROFS;
		return -1;
	}
	if (!nb && !has) {
		logf_("open %s flags 0x%x -> ENOMEDIUM (%s)", path, flags, last_state);
		pthread_mutex_unlock(&lock);
		errno = ENOMEDIUM;
		return -1;
	}
	int fd = r_open(data_path ? data_path : "/dev/null", O_RDONLY | (flags & O_CLOEXEC));
	if (fd >= 0 && fd < MAX_FD)
		ours[fd] = 1;
	logf_("open %s flags 0x%x -> fd %d (%s)", path, flags, fd, last_state);
	pthread_mutex_unlock(&lock);
	return fd;
}

#define OPEN_MODE(flags) \
	mode_t mode = 0; \
	if ((flags) & (O_CREAT | O_TMPFILE)) { va_list ap; va_start(ap, flags); mode = va_arg(ap, mode_t); va_end(ap); }

int open(const char *path, int flags, ...)
{
	OPEN_MODE(flags);
	init();
	if (is_dev(path))
		return open_dev(path, flags);
	return r_open(path, flags, mode);
}

int open64(const char *path, int flags, ...)
{
	OPEN_MODE(flags);
	init();
	if (is_dev(path))
		return open_dev(path, flags);
	return r_open64(path, flags, mode);
}

int openat(int dirfd, const char *path, int flags, ...)
{
	OPEN_MODE(flags);
	init();
	if (is_dev(path))
		return open_dev(path, flags);
	return r_openat(dirfd, path, flags, mode);
}

int openat64(int dirfd, const char *path, int flags, ...)
{
	OPEN_MODE(flags);
	init();
	if (is_dev(path))
		return open_dev(path, flags);
	return r_openat64(dirfd, path, flags, mode);
}

int __open_2(const char *path, int flags) { return open(path, flags); }
int __open64_2(const char *path, int flags) { return open64(path, flags); }

int close(int fd)
{
	init();
	if (is_ours(fd)) {
		pthread_mutex_lock(&lock);
		ours[fd] = 0;
		logf_("close fd %d", fd);
		pthread_mutex_unlock(&lock);
	}
	return r_close(fd);
}

ssize_t read(int fd, void *buf, size_t n)
{
	init();
	if (is_ours(fd)) {
		pthread_mutex_lock(&lock);
		int has = disc();
		pthread_mutex_unlock(&lock);
		if (!has) {
			errno = ENOMEDIUM;
			return -1;
		}
	}
	return r_read(fd, buf, n);
}

ssize_t pread(int fd, void *buf, size_t n, off_t off)
{
	init();
	if (is_ours(fd) && !disc()) {
		errno = ENOMEDIUM;
		return -1;
	}
	return r_pread(fd, buf, n, off);
}

ssize_t pread64(int fd, void *buf, size_t n, off_t off)
{
	init();
	if (is_ours(fd) && !disc()) {
		errno = ENOMEDIUM;
		return -1;
	}
	return r_pread64(fd, buf, n, off);
}

int access(const char *path, int mode)
{
	init();
	if (is_dev(path)) {
		logf_("access %s %d -> 0", path, mode);
		return (mode & W_OK) ? (errno = EROFS, -1) : 0;
	}
	return r_access(path, mode);
}

int stat(const char *path, struct stat *st)
{
	init();
	if (is_dev(path)) {
		fake_stat(st);
		return 0;
	}
	return r_stat(path, st);
}

int lstat(const char *path, struct stat *st)
{
	init();
	if (is_dev(path)) {
		fake_stat(st);
		return 0;
	}
	return r_lstat(path, st);
}

int fstat(int fd, struct stat *st)
{
	init();
	if (is_ours(fd)) {
		fake_stat(st);
		return 0;
	}
	return r_fstat(fd, st);
}

int stat64(const char *path, struct stat64 *st)
{
	init();
	if (is_dev(path)) {
		fake_stat((struct stat *)st);
		return 0;
	}
	return r_stat64(path, st);
}

int lstat64(const char *path, struct stat64 *st)
{
	init();
	if (is_dev(path)) {
		fake_stat((struct stat *)st);
		return 0;
	}
	return r_lstat64(path, st);
}

int fstat64(int fd, struct stat64 *st)
{
	init();
	if (is_ours(fd)) {
		fake_stat((struct stat *)st);
		return 0;
	}
	return r_fstat64(fd, st);
}

static void lba2msf(long lba, struct cdrom_msf0 *m)
{
	lba += 150;
	m->minute = lba / (60 * 75);
	m->second = (lba / 75) % 60;
	m->frame = lba % 75;
}

static long msf2lba(int m, int s, int f)
{
	return (m * 60L + s) * 75 + f - 150;
}

static int track_of(long lba)
{
	for (int i = ntracks - 1; i >= 0; i--)
		if (lba >= trk_start[i])
			return i;
	return 0;
}

// Brings play_pos up to now while playing
static void play_update(void)
{
	if (play_status != CDROM_AUDIO_PLAY)
		return;
	long adv = (long)((now() - play_t0) * 75);
	play_pos += adv;
	play_t0 += adv / 75.0;
	if (play_pos >= play_end) {
		play_pos = play_end;
		play_status = CDROM_AUDIO_COMPLETED;
	}
}

static int fail(int e)
{
	errno = e;
	return -1;
}

static int cd_ioctl(int fd, unsigned long req, void *arg)
{
	const char *st = state();
	int has = strcmp(st, "disc") == 0;
	switch (req) {
	case CDROM_GET_CAPABILITY: {
		int cap = CDC_CLOSE_TRAY | CDC_OPEN_TRAY | CDC_LOCK | CDC_SELECT_SPEED | CDC_MCN |
			CDC_MEDIA_CHANGED | CDC_PLAY_AUDIO | CDC_RESET | CDC_DRIVE_STATUS | CDC_GENERIC_PACKET |
			CDC_CD_R | CDC_CD_RW | CDC_DVD;
		logf_("ioctl fd %d CDROM_GET_CAPABILITY -> 0x%x", fd, cap);
		return cap;
	}
	case CDROM_DRIVE_STATUS: {
		int r = has ? CDS_DISC_OK : strcmp(st, "open") == 0 ? CDS_TRAY_OPEN : CDS_NO_DISC;
		logf_("ioctl fd %d CDROM_DRIVE_STATUS -> %d", fd, r);
		return r;
	}
	case CDROM_MEDIA_CHANGED: {
		int r = media_changed;
		media_changed = 0;
		logf_("ioctl fd %d CDROM_MEDIA_CHANGED -> %d", fd, r);
		return r;
	}
	case CDROM_DISC_STATUS: {
		int r = !has ? CDS_NO_INFO : (data_path && ntracks > 1) ? CDS_MIXED : data_path ? CDS_DATA_1 : CDS_AUDIO;
		logf_("ioctl fd %d CDROM_DISC_STATUS -> %d", fd, r);
		return r;
	}
	case CDROM_LOCKDOOR:
		locked = (int)(long)arg;
		logf_("ioctl fd %d CDROM_LOCKDOOR %d", fd, locked);
		return 0;
	case CDROMEJECT:
		if (locked) {
			logf_("ioctl fd %d CDROMEJECT -> EBUSY (locked)", fd);
			return fail(EBUSY);
		}
		logf_("ioctl fd %d CDROMEJECT", fd);
		play_status = CDROM_AUDIO_NO_STATUS;
		set_state("open");
		return 0;
	case CDROMCLOSETRAY:
		logf_("ioctl fd %d CDROMCLOSETRAY", fd);
		return 0;
	case BLKGETSIZE: {
		unsigned long n = has ? (unsigned long)trk_start[ntracks] * 4 : 0;
		logf_("ioctl fd %d BLKGETSIZE -> %lu", fd, n);
		if (!has)
			return fail(ENOMEDIUM);
		*(unsigned long *)arg = n;
		return 0;
	}
	case BLKGETSIZE64: {
		unsigned long long n = (unsigned long long)trk_start[ntracks] * 2048;
		logf_("ioctl fd %d BLKGETSIZE64 -> %llu", fd, n);
		if (!has)
			return fail(ENOMEDIUM);
		*(unsigned long long *)arg = n;
		return 0;
	}
	case BLKSSZGET:
		*(int *)arg = 2048;
		return 0;
	}

	if (!has) {
		logf_("ioctl fd %d 0x%lx -> ENOMEDIUM (%s)", fd, req, st);
		return fail(ENOMEDIUM);
	}

	switch (req) {
	case CDROMREADTOCHDR: {
		struct cdrom_tochdr *h = arg;
		h->cdth_trk0 = 1;
		h->cdth_trk1 = ntracks;
		logf_("ioctl fd %d CDROMREADTOCHDR -> %d-%d", fd, h->cdth_trk0, h->cdth_trk1);
		return 0;
	}
	case CDROMREADTOCENTRY: {
		struct cdrom_tocentry *e = arg;
		int t = e->cdte_track;
		int i = t == CDROM_LEADOUT ? ntracks : t - 1;
		if (i < 0 || i > ntracks) {
			logf_("ioctl fd %d CDROMREADTOCENTRY %d -> EINVAL", fd, t);
			return fail(EINVAL);
		}
		e->cdte_adr = 1;
		e->cdte_ctrl = (i < ntracks && !trk_audio[i]) ? CDROM_DATA_TRACK : 0;
		if (e->cdte_format == CDROM_MSF)
			lba2msf(trk_start[i], &e->cdte_addr.msf);
		else
			e->cdte_addr.lba = trk_start[i];
		e->cdte_datamode = 0;
		logf_("ioctl fd %d CDROMREADTOCENTRY %d fmt %d -> lba %ld ctrl %d", fd, t, e->cdte_format, trk_start[i], e->cdte_ctrl);
		return 0;
	}
	case CDROMSUBCHNL: {
		struct cdrom_subchnl *s = arg;
		play_update();
		long pos = play_pos;
		int i = track_of(pos);
		s->cdsc_audiostatus = play_status;
		s->cdsc_adr = 1;
		s->cdsc_ctrl = (i < ntracks && !trk_audio[i]) ? CDROM_DATA_TRACK : 0;
		s->cdsc_trk = i + 1;
		s->cdsc_ind = 1;
		if (s->cdsc_format == CDROM_MSF) {
			lba2msf(pos, &s->cdsc_absaddr.msf);
			long rel = pos - trk_start[i];
			s->cdsc_reladdr.msf.minute = rel / (60 * 75);
			s->cdsc_reladdr.msf.second = (rel / 75) % 60;
			s->cdsc_reladdr.msf.frame = rel % 75;
		} else {
			s->cdsc_absaddr.lba = pos;
			s->cdsc_reladdr.lba = pos - trk_start[i];
		}
		logf_("ioctl fd %d CDROMSUBCHNL -> status 0x%x trk %d lba %ld", fd, play_status, i + 1, pos);
		if (play_status == CDROM_AUDIO_COMPLETED || play_status == CDROM_AUDIO_ERROR)
			play_status = CDROM_AUDIO_NO_STATUS;
		return 0;
	}
	case CDROMPLAYMSF: {
		struct cdrom_msf *m = arg;
		long a = msf2lba(m->cdmsf_min0, m->cdmsf_sec0, m->cdmsf_frame0);
		long b = msf2lba(m->cdmsf_min1, m->cdmsf_sec1, m->cdmsf_frame1);
		if (!play_ok) {
			logf_("ioctl fd %d CDROMPLAYMSF %ld-%ld -> EIO (no play commands)", fd, a, b);
			return fail(EIO);
		}
		if (a < 0 || b > trk_start[ntracks] || a >= b) {
			logf_("ioctl fd %d CDROMPLAYMSF %ld-%ld -> EINVAL", fd, a, b);
			return fail(EINVAL);
		}
		play_pos = a;
		play_end = b;
		play_t0 = now();
		play_status = CDROM_AUDIO_PLAY;
		logf_("ioctl fd %d CDROMPLAYMSF %ld-%ld (analogue output only)", fd, a, b);
		return 0;
	}
	case CDROMPLAYTRKIND:
		logf_("ioctl fd %d CDROMPLAYTRKIND", fd);
		return play_ok ? 0 : fail(EIO);
	case CDROMPAUSE:
		play_update();
		logf_("ioctl fd %d CDROMPAUSE (status 0x%x)", fd, play_status);
		if (!play_ok)
			return fail(EIO);
		if (play_status == CDROM_AUDIO_PLAY)
			play_status = CDROM_AUDIO_PAUSED;
		return 0;
	case CDROMRESUME:
		logf_("ioctl fd %d CDROMRESUME (status 0x%x)", fd, play_status);
		if (!play_ok)
			return fail(EIO);
		if (play_status == CDROM_AUDIO_PAUSED) {
			play_status = CDROM_AUDIO_PLAY;
			play_t0 = now();
		}
		return 0;
	case CDROMSTOP:
		logf_("ioctl fd %d CDROMSTOP", fd);
		play_status = CDROM_AUDIO_NO_STATUS;
		return 0;
	case CDROMSTART:
		logf_("ioctl fd %d CDROMSTART", fd);
		return 0;
	case CDROMVOLCTRL: {
		struct cdrom_volctrl *v = arg;
		vol[0] = v->channel0; vol[1] = v->channel1; vol[2] = v->channel2; vol[3] = v->channel3;
		logf_("ioctl fd %d CDROMVOLCTRL %d %d", fd, vol[0], vol[1]);
		return play_ok ? 0 : fail(EIO);
	}
	case CDROMVOLREAD: {
		struct cdrom_volctrl *v = arg;
		v->channel0 = vol[0]; v->channel1 = vol[1]; v->channel2 = vol[2]; v->channel3 = vol[3];
		logf_("ioctl fd %d CDROMVOLREAD -> %d %d", fd, vol[0], vol[1]);
		return play_ok ? 0 : fail(EIO);
	}
	case CDROMREADAUDIO: {
		struct cdrom_read_audio *ra = arg;
		long lba = ra->addr_format == CDROM_MSF ?
			msf2lba(ra->addr.msf.minute, ra->addr.msf.second, ra->addr.msf.frame) : ra->addr.lba;
		int n = ra->nframes;
		if (n < 1 || n > 75 || lba < 0 || lba + n > trk_start[ntracks]) {
			logf_("ioctl fd %d CDROMREADAUDIO %ld+%d -> EINVAL", fd, lba, n);
			return fail(EINVAL);
		}
		for (int k = 0; k < n; k++) {
			long l = lba + k;
			int i = track_of(l);
			unsigned char *dst = ra->buf + k * 2352L;
			if (i < ntracks && trk_audio[i] && l < trk_start[i] + trk_len[i] && audio_fd >= 0) {
				if (r_pread(audio_fd, dst, 2352, trk_file[i] + (l - trk_start[i]) * 2352L) != 2352)
					memset(dst, 0, 2352);
			} else if (i < ntracks && !trk_audio[i] && l < trk_start[i] + trk_len[i]) {
				logf_("ioctl fd %d CDROMREADAUDIO %ld+%d -> EIO (data track)", fd, lba, n);
				return fail(EIO);
			} else {
				memset(dst, 0, 2352);	// gap
			}
		}
		logf_("ioctl fd %d CDROMREADAUDIO %ld+%d", fd, lba, n);
		return 0;
	}
	}
	logf_("ioctl fd %d 0x%lx -> ENOTTY (not faked)", fd, req);
	return fail(ENOTTY);
}

int ioctl(int fd, unsigned long req, ...)
{
	va_list ap;
	va_start(ap, req);
	void *arg = va_arg(ap, void *);
	va_end(ap);
	init();
	if (!is_ours(fd))
		return r_ioctl(fd, req, arg);
	pthread_mutex_lock(&lock);
	int r = cd_ioctl(fd, req, arg);
	int e = errno;
	pthread_mutex_unlock(&lock);
	errno = e;
	return r;
}
