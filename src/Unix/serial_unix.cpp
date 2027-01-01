/*
 *  serial_unix.cpp - Serial device driver, Unix specific stuff
 *
 *  Basilisk II (C) 1997-2008 Christian Bauer
 *  Basilisk68k (C) nerdistmonk (R.Shaklfrd) and Claude
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program; if not, write to the Free Software
 *  Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
 */

#include "sysdeps.h"

#include <sys/ioctl.h>


#include <sys/stat.h>
#include <sys/wait.h>
#include <pthread.h>
#include <semaphore.h>
#include <termios.h>
#include <errno.h>
#include <fcntl.h>
#include <grp.h>
#include <limits.h>
#include <poll.h>
#include <pty.h>
#include <signal.h>
#include <spawn.h>
#include <sys/socket.h>

#include <linux/lp.h>
#include <linux/major.h>
#include <linux/kdev_t.h>

#include "cpu_emulation.h"
#include "main.h"
#include "macos_util.h"
#include "prefs.h"
#include "serial.h"
#include "serial_defs.h"
#include "serial_termios2.h"
#include "filewriter.h"


#define DEBUG 0
#include "debug.h"

#define MONITOR 0


// Missing functions


// Wake pipes let KillIO and close() interrupt poll() in the I/O threads
static bool open_wake_pipe(int p[2])
{
	if (pipe(p) < 0)
		return false;
	for (int i = 0; i < 2; i++)
		fcntl(p[i], F_SETFL, fcntl(p[i], F_GETFL) | O_NONBLOCK);
	return true;
}

static void signal_wake_pipe(const int p[2])
{
	if (p[1] >= 0) {
		char c = 1;
		ssize_t n = write(p[1], &c, 1);	// A full pipe already has a wake-up pending
		(void)n;
	}
}

static void drain_wake_pipe(int fd)
{
	char buf[16];
	while (read(fd, buf, sizeof buf) > 0)
		;
}

static void close_wake_pipe(int p[2])
{
	for (int i = 0; i < 2; i++) {
		if (p[i] >= 0)
			::close(p[i]);
		p[i] = -1;
	}
}

// Speed in bits per second of a baud rate code in the Mac's config word, or 0
static uint32 mac_baud_rate(uint16 code)
{
	switch (code) {
		case baud150: return 150;
		case baud300: return 300;
		case baud600: return 600;
		case baud1200: return 1200;
		case baud1800: return 1800;
		case baud2400: return 2400;
		case baud3600: return 3600;
		case baud4800: return 4800;
		case baud7200: return 7200;
		case baud9600: return 9600;
		case baud14400: return 14400;
		case baud19200: return 19200;
		case baud28800: return 28800;
		case baud38400: return 38400;
		case baud57600: return 57600;
		default: return 0;
	}
}

// Waits up to ms milliseconds for a child to exit; true once it has been reaped
static bool wait_child(pid_t pid, int ms)
{
	for (int t = 0; ; t += 20) {
		pid_t r = waitpid(pid, NULL, WNOHANG);
		if (r == pid || (r < 0 && errno == ECHILD))
			return true;
		if (t >= ms)
			return false;
		usleep(20000);
	}
}

// Driver private variables
class XSERDPort : public SERDPort {
public:
	XSERDPort(const char *label, const char *dev)
	{
		port_label = label;
		device_name = dev;
		protocol = serial;
		fd = -1;
		pid = 0;
		fw_fd = -1;
		fw = NULL;
		fw_thread_active = false;
		fw_cups = false;
		speed = 9600;
		open_warned = false;
		input_thread_active = output_thread_active = false;
		input_wake[0] = input_wake[1] = output_wake[0] = output_wake[1] = -1;

		Set_pthread_attr(&thread_attr, 2);
	}

	virtual ~XSERDPort()
	{
		if (input_thread_active) {
			input_thread_cancel = true;
			pthread_cancel(input_thread);
			pthread_join(input_thread, NULL);
			sem_destroy(&input_signal);
			input_thread_active = false;
		}
		if (output_thread_active) {
			output_thread_cancel = true;
			pthread_cancel(output_thread);
			pthread_join(output_thread, NULL);
			sem_destroy(&output_signal);
			output_thread_active = false;
		}
		close_wake_pipe(input_wake);
		close_wake_pipe(output_wake);

		// Quitting with the port open: hang up and stop a |command, or let
		// the FileWriter printer save its last page
		if (fd >= 0)
			::close(fd);
		fd = -1;
		stop_child();
		stop_filewriter();
	}

	virtual int16 open(uint16 config);
	virtual int16 prime_in(uint32 pb, uint32 dce);
	virtual int16 prime_out(uint32 pb, uint32 dce);
	virtual int16 control(uint32 pb, uint32 dce, uint16 code);
	virtual int16 status(uint32 pb, uint32 dce, uint16 code);
	virtual int16 close(void);

private:
	bool open_pty(void);
	void stop_child(void);
	bool open_filewriter(bool to_cups);
	void stop_filewriter(void);
	static void *filewriter_func(void *arg);
	void warn_open(const char *what, const char *name, int err);
	uint32 apply(bool flush);
	bool configure(uint16 config);
	void set_handshake(uint32 s, bool with_dtr);
	static void *input_func(void *arg);
	static void *output_func(void *arg);

	const char *port_label;				// "Modem port" or "Printer port", for messages
	const char *device_name;			// Device name
	enum {serial, parallel, pty, filewriter}
		protocol;						// Type of device
	int fd;								// FD of device
	pid_t pid;							// PID of child process
	int fw_fd;							// FileWriter printer's end of the socket pair
	FileWriter *fw;						// FileWriter printer
	bool fw_thread_active;				// Flag: FileWriter printer thread running
	pthread_t fw_thread;				// FileWriter printer thread
	bool fw_cups;						// Flag: the printer's jobs go to CUPS (Print to CUPS)
	std::string cups_printer;			// CUPS printer for them, empty = the default
	uint32 speed;						// Speed in bits per second
	bool open_warned;					// Flag: a failed open was already reported

	volatile bool io_killed;			// Flag: KillIO called, I/O threads must not call deferred tasks
	volatile bool quitting;				// Flag: Quit threads

	pthread_attr_t thread_attr;			// Input/output thread attributes

	bool input_thread_active;			// Flag: Input thread installed
	volatile bool input_thread_cancel;	// Flag: Cancel input thread
	pthread_t input_thread;				// Data input thread
	sem_t input_signal;					// Signal for input thread: execute command
	uint32 input_pb;					// Command parameter for input thread
	int input_wake[2];					// Pipe that wakes the input thread from poll()

	bool output_thread_active;			// Flag: Output thread installed
	volatile bool output_thread_cancel;	// Flag: Cancel output thread
	pthread_t output_thread;			// Data output thread
	sem_t output_signal;				// Signal for output thread: execute command
	uint32 output_pb;					// Command parameter for output thread
	int output_wake[2];					// Pipe that wakes the output thread from poll()

	struct termios mode;				// Terminal configuration
};


/*
 *  Initialization
 */

void SerialInit(void)
{
	// Read serial preferences and create structs for both ports
	the_serd_port[0] = new XSERDPort("Modem port", PrefsFindString("seriala"));
	the_serd_port[1] = new XSERDPort("Printer port", PrefsFindString("serialb"));
}


/*
 *  Deinitialization
 */

void SerialExit(void)
{
	delete (XSERDPort *)the_serd_port[0];
	delete (XSERDPort *)the_serd_port[1];
}


/*
 *  Open serial port
 */

int16 XSERDPort::open(uint16 config)
{
	// Don't open NULL name devices
	if (device_name == NULL || device_name[0] == 0)
		return openErr;

	// Init variables
	io_killed = false;
	quitting = false;

	// Open port, according to the syntax of the path
	if (device_name[0] == '|') {
		// Open a process via ptys
		if (!open_pty())
			goto open_error;
	}
	else if (strcmp(device_name, FILEWRITER_PORT_NAME) == 0 || strcmp(device_name, CUPS_PORT_NAME) == 0) {
		// The FileWriter printer, on the other end of a socket pair
		if (!open_filewriter(strcmp(device_name, CUPS_PORT_NAME) == 0))
			goto open_error;
	}
	else {
		// Device special file
		fd = ::open(device_name, O_RDWR | O_CLOEXEC);
		if (fd < 0) {
			warn_open("cannot open", device_name, errno);
			goto open_error;
		}

		// Parallel port?
		struct stat st;
		if (fstat(fd, &st) == 0)
			if (S_ISCHR(st.st_mode))
				protocol = ((MAJOR(st.st_rdev) == LP_MAJOR) ? parallel : serial);
	}

	// Configure port for raw mode
	if (protocol == serial || protocol == pty) {
		if (tcgetattr(fd, &mode) < 0)
			goto open_error;
		cfmakeraw(&mode);
		mode.c_cflag |= HUPCL;
		mode.c_cc[VMIN] = 1;
		mode.c_cc[VTIME] = 0;
		speed = serial_get_speed(fd);
		if (speed == 0)
			speed = 9600;
		apply(true);
	}
	configure(config);

	// Start input/output threads
	input_thread_cancel = false;
	output_thread_cancel = false;
	if (!open_wake_pipe(input_wake) || !open_wake_pipe(output_wake))
		goto open_error;
	if (fcntl(fd, F_SETFL, fcntl(fd, F_GETFL) | O_NONBLOCK) < 0)
		goto open_error;
	if (sem_init(&input_signal, 0, 0) < 0)
		goto open_error;
	if (sem_init(&output_signal, 0, 0) < 0)
		goto open_error; 
	input_thread_active = (pthread_create(&input_thread, &thread_attr, input_func, this) == 0);
	output_thread_active = (pthread_create(&output_thread, &thread_attr, output_func, this) == 0);
	if (!input_thread_active || !output_thread_active)
		goto open_error;
	return noErr;

open_error:
	if (input_thread_active) {
		input_thread_cancel = true;
		pthread_cancel(input_thread);
		pthread_join(input_thread, NULL);
		sem_destroy(&input_signal);
		input_thread_active = false;
	}
	if (output_thread_active) {
		output_thread_cancel = true;
		pthread_cancel(output_thread);
		pthread_join(output_thread, NULL);
		sem_destroy(&output_signal);
		output_thread_active = false;
	}
	if (fd >= 0) {
		::close(fd);
		fd = -1;
	}
	stop_child();
	stop_filewriter();
	close_wake_pipe(input_wake);
	close_wake_pipe(output_wake);
	return openErr;
}


/*
 *  Read data from port
 */

int16 XSERDPort::prime_in(uint32 pb, uint32 dce)
{
	uint32 length = ReadMacInt32(pb + ioReqCount);
	if (length > 0 && !MacBufferOK(ReadMacInt32(pb + ioBuffer), length))
		return paramErr;

	// Send input command to input_thread
	read_done = false;
	read_pending = true;
	input_pb = pb;
	WriteMacInt32(input_dt + serdtDCE, dce);
	sem_post(&input_signal);
	return 1;	// Command in progress
}


/*
 *  Write data to port
 */

int16 XSERDPort::prime_out(uint32 pb, uint32 dce)
{
	uint32 length = ReadMacInt32(pb + ioReqCount);
	if (length > 0 && !MacSourceOK(ReadMacInt32(pb + ioBuffer), length))
		return paramErr;

	// Send output command to output_thread
	write_done = false;
	write_pending = true;
	output_pb = pb;
	WriteMacInt32(output_dt + serdtDCE, dce);
	sem_post(&output_signal);
	return 1;	// Command in progress
}


/*
 *	Control calls
 */

int16 XSERDPort::control(uint32 pb, [[maybe_unused]] uint32 dce, uint16 code)
{
	switch (code) {
		case 1:			// KillIO
			io_killed = true;
			signal_wake_pipe(input_wake);
			signal_wake_pipe(output_wake);
			if (protocol == serial)
				tcflush(fd, TCIOFLUSH);
			// A transfer that finished before the Mac took its interrupt is cancelled
			// here: the interrupt cannot run until this call returns
			while (read_pending || write_pending) {
				if (read_pending && read_done) {
					WriteMacInt16(input_pb + ioResult, uint16(abortErr));
					WriteMacInt32(input_pb + ioActCount, 0);
					read_pending = read_done = false;
				}
				if (write_pending && write_done) {
					WriteMacInt16(output_pb + ioResult, uint16(abortErr));
					WriteMacInt32(output_pb + ioActCount, 0);
					write_pending = write_done = false;
				}
				if (read_pending || write_pending)
					usleep(10000);
			}
			io_killed = false;
			return noErr;

		case kSERDConfiguration:
			if (configure(ReadMacInt16(pb + csParam)))
				return noErr;
			else
				return paramErr;

		case kSERDInputBuffer:
			return noErr;	// Not supported under Unix

		case kSERDSerHShake:
			set_handshake(pb + csParam, false);
			return noErr;

		case kSERDSetBreak:
			if (protocol == serial)
				tcsendbreak(fd, 0);
			return noErr;

		case kSERDClearBreak:
			return noErr;

		case kSERDBaudRate: {
			if (protocol != serial)
				return noErr;
			// Any speed the port can do: most USB adapters set it exactly
			uint16 rate = ReadMacInt16(pb + csParam);
			if (rate < 50)
				rate = 50;
			speed = rate;
			uint32 actual = apply(false);
			if (actual != 0 && actual <= 0xffff)
				rate = actual;
			WriteMacInt16(pb + csParam, rate);
			return noErr;
		}

		case kSERDHandshake:
		case kSERDHandshakeRS232:
			set_handshake(pb + csParam, true);
			return noErr;

		case kSERDMiscOptions:
			if (protocol != serial)
				return noErr;
			if (ReadMacInt8(pb + csParam) & kOptionPreserveDTR)
				mode.c_cflag &= ~HUPCL;
			else
				mode.c_cflag |= HUPCL;
			apply(false);
			return noErr;

		case kSERDAssertDTR: {
			if (protocol != serial)
				return noErr;
			unsigned int status = TIOCM_DTR;
			ioctl(fd, TIOCMBIS, &status);
			return noErr;
		}

		case kSERDNegateDTR: {
			if (protocol != serial)
				return noErr;
			unsigned int status = TIOCM_DTR;
			ioctl(fd, TIOCMBIC, &status);
			return noErr;
		}

		case kSERDSetPEChar:
		case kSERDSetPEAltChar:
			return noErr;	// Not supported under Unix

		case kSERDResetChannel:
			if (protocol == serial)
				tcflush(fd, TCIOFLUSH);
			return noErr;

		case kSERDAssertRTS: {
			if (protocol != serial)
				return noErr;
			unsigned int status = TIOCM_RTS;
			ioctl(fd, TIOCMBIS, &status);
			return noErr;
		}

		case kSERDNegateRTS: {
			if (protocol != serial)
				return noErr;
			unsigned int status = TIOCM_RTS;
			ioctl(fd, TIOCMBIC, &status);
			return noErr;
		}

		case kSERD115KBaud:
			if (protocol != serial)
				return noErr;
			speed = 115200;
			apply(false);
			return noErr;

		case kSERD230KBaud:
		case kSERDSetHighSpeed:
			if (protocol != serial)
				return noErr;
			speed = 230400;
			apply(false);
			return noErr;

		default:
			printf("WARNING: SerialControl(): unimplemented control code %d\n", code);
			return controlErr;
	}
}


/*
 *	Status calls
 */

int16 XSERDPort::status(uint32 pb, [[maybe_unused]] uint32 dce, uint16 code)
{
	switch (code) {
		case kSERDInputCount: {
			int num;
			ioctl(fd, FIONREAD, &num);
			WriteMacInt32(pb + csParam, num);
			return noErr;
		}

		case kSERDStatus: {
			uint32 p = pb + csParam;
			WriteMacInt8(p + staCumErrs, cum_errors);
			cum_errors = 0;
			WriteMacInt8(p + staXOffSent, 0);
			WriteMacInt8(p + staXOffHold, 0);
			WriteMacInt8(p + staRdPend, read_pending);
			WriteMacInt8(p + staWrPend, write_pending);
			if (protocol != serial) {
				WriteMacInt8(p + staCtsHold, 0);
				WriteMacInt8(p + staDsrHold, 0);
				WriteMacInt8(p + staModemStatus, dsrEvent | dcdEvent | ctsEvent);
			} else {
				unsigned int status;
				ioctl(fd, TIOCMGET, &status);
				WriteMacInt8(p + staCtsHold, status & TIOCM_CTS ? 0 : 1);
				WriteMacInt8(p + staDsrHold, status & TIOCM_DTR ? 0 : 1);
				WriteMacInt8(p + staModemStatus,
					(status & TIOCM_DSR ? dsrEvent : 0)
					| (status & TIOCM_RI ? riEvent : 0)
					| (status & TIOCM_CD ? dcdEvent : 0)
					| (status & TIOCM_CTS ? ctsEvent : 0));
			}
			return noErr;
		}

		default:
			printf("WARNING: SerialStatus(): unimplemented status code %d\n", code);
			return statusErr;
	}
}


/*
 *	Close serial port
 */

int16 XSERDPort::close()
{
	// Kill threads
	if (input_thread_active) {
		quitting = true;
		signal_wake_pipe(input_wake);
		sem_post(&input_signal);
		pthread_join(input_thread, NULL);
		input_thread_active = false;
		sem_destroy(&input_signal);
	}
	if (output_thread_active) {
		quitting = true;
		signal_wake_pipe(output_wake);
		sem_post(&output_signal);
		pthread_join(output_thread, NULL);
		output_thread_active = false;
		sem_destroy(&output_signal);
	}
	close_wake_pipe(input_wake);
	close_wake_pipe(output_wake);

	// Close port; for a |command this hangs up its terminal, and the
	// FileWriter printer saves its last page
	if (fd >= 0)
		::close(fd);
	fd = -1;
	stop_child();
	stop_filewriter();

	return noErr;
}


/*
 *  Open a process via ptys: "|command" runs command with /bin/sh, with the
 *  port as its terminal
 */

bool XSERDPort::open_pty(void)
{
	protocol = pty;
	const char *command = device_name + 1;
	int slavefd;
	if (openpty(&fd, &slavefd, NULL, NULL, NULL) < 0) {
		warn_open("cannot make a terminal for", command, errno);
		fd = -1;
		return false;
	}
	fcntl(fd, F_SETFD, FD_CLOEXEC);
	char slave[PATH_MAX];
	int err = ttyname_r(slavefd, slave, sizeof slave);
	if (err != 0) {
		warn_open("cannot make a terminal for", command, err);
		::close(slavefd);
		return false;
	}

	// The command gets default signal handling, none of our open files, and its
	// own session with the terminal as the controlling one: opening the terminal
	// by name after setsid() makes it so, and a hangup then reaches the command.
	posix_spawnattr_t attr;
	posix_spawn_file_actions_t actions;
	posix_spawnattr_init(&attr);
	posix_spawn_file_actions_init(&actions);
	sigset_t sigdef, sigmask;
	sigfillset(&sigdef);	// The emulator ignores some signals; the command starts with none ignored
	sigemptyset(&sigmask);
	posix_spawnattr_setsigdefault(&attr, &sigdef);
	posix_spawnattr_setsigmask(&attr, &sigmask);
	posix_spawnattr_setflags(&attr, POSIX_SPAWN_SETSIGDEF | POSIX_SPAWN_SETSIGMASK | POSIX_SPAWN_SETSID);
	posix_spawn_file_actions_addopen(&actions, 0, slave, O_RDWR, 0);
	posix_spawn_file_actions_adddup2(&actions, 0, 1);
	posix_spawn_file_actions_adddup2(&actions, 0, 2);
#if defined(__GLIBC__)
#if __GLIBC_PREREQ(2, 34)
	posix_spawn_file_actions_addclosefrom_np(&actions, 3);
#endif
#endif

	char *args[4] = { (char *)"/bin/sh", (char *)"-c", (char *)command, NULL };
	err = posix_spawn(&pid, "/bin/sh", &actions, &attr, args, environ);
	posix_spawn_file_actions_destroy(&actions);
	posix_spawnattr_destroy(&attr);
	::close(slavefd);
	if (err != 0) {
		pid = 0;
		warn_open("cannot run", command, err);
		return false;
	}
	return true;
}


/*
 *  Wait for a |command to exit after its hangup. One that is still running
 *  after 2 s, or ignores hangups, is stopped with its whole session, so
 *  closing the port can't hang the emulator.
 */

void XSERDPort::stop_child(void)
{
	if (pid <= 0)
		return;
	if (!wait_child(pid, 2000)) {
		kill(-pid, SIGTERM);
		if (!wait_child(pid, 1000)) {
			kill(-pid, SIGKILL);
			while (waitpid(pid, NULL, 0) < 0 && errno == EINTR)
				;
		}
	}
	pid = 0;
}


/*
 *  The FileWriter printer: an ImageWriter II that saves its pages as PNG
 *  files. The port's fd is one end of a socket pair; a thread reads the Mac's
 *  bytes from the other end, prints them and sends the printer's answers back.
 *  For Print to CUPS, the pages of a job are sent to CUPS when the Mac closes
 *  the port (the ImageWriter driver closes it after each job), one lp job each.
 */

bool XSERDPort::open_filewriter(bool to_cups)
{
	protocol = filewriter;
	fw_cups = to_cups;
	const char *name = to_cups ? "Print to CUPS" : "the FileWriter printer";
	const char *printer = PrefsFindString("cupsprinter");
	cups_printer = printer ? printer : "";
	const char *dir = PrefsFindString("filewriterdir");
	const char *def = filewriter_default_dir();
	if (dir == NULL || dir[0] == 0)
		dir = def;
	if (dir == NULL) {
		warn_open("cannot start", to_cups ? "Print to CUPS (no folder for its pages)" : "the FileWriter printer (no folder for its pages)", ENOENT);
		return false;
	}
	int sv[2];
	if (socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, sv) < 0) {
		warn_open("cannot start", name, errno);
		return false;
	}
	fd = sv[0];
	fw_fd = sv[1];
	fw = FileWriterNew(dir, def != NULL && strcmp(dir, def) == 0, to_cups);
	if (fw == NULL) {
		warn_open("cannot start", name, ENOMEM);
		::close(fw_fd);
		fw_fd = -1;
		return false;
	}
	fw_thread_active = (pthread_create(&fw_thread, &thread_attr, filewriter_func, this) == 0);
	if (!fw_thread_active) {
		FileWriterDelete(fw);
		fw = NULL;
		::close(fw_fd);
		fw_fd = -1;
		return false;
	}
	return true;
}

// Waits for the printer thread, which saves the last page and ends once the
// port's end of the socket pair is closed
void XSERDPort::stop_filewriter(void)
{
	if (!fw_thread_active)
		return;
	if (fd >= 0) {
		::close(fd);
		fd = -1;
	}
	pthread_join(fw_thread, NULL);
	fw_thread_active = false;
}

// Prints one page on a CUPS printer (empty = the default) with lp; true if lp accepted it
static bool cups_lp(const std::string &printer, const std::string &page)
{
	std::vector<std::string> args;
	args.push_back("lp");
	if (!printer.empty()) {
		args.push_back("-d");
		args.push_back(printer);
	}
	args.push_back("-t");
	args.push_back("Basilisk68k");
	args.push_back("-o");
	args.push_back("fit-to-page");
	args.push_back(page[0] == '/' ? page : "./" + page);	// never read as an option
	std::vector<char *> argv;
	for (size_t i = 0; i < args.size(); i++)
		argv.push_back((char *)args[i].c_str());
	argv.push_back(NULL);

	posix_spawnattr_t attr;
	posix_spawn_file_actions_t actions;
	posix_spawnattr_init(&attr);
	posix_spawn_file_actions_init(&actions);
	sigset_t sigdef, sigmask;
	sigfillset(&sigdef);
	sigemptyset(&sigmask);
	posix_spawnattr_setsigdefault(&attr, &sigdef);
	posix_spawnattr_setsigmask(&attr, &sigmask);
	posix_spawnattr_setflags(&attr, POSIX_SPAWN_SETSIGDEF | POSIX_SPAWN_SETSIGMASK);
	posix_spawn_file_actions_addopen(&actions, 0, "/dev/null", O_RDONLY, 0);
#if defined(__GLIBC__)
#if __GLIBC_PREREQ(2, 34)
	posix_spawn_file_actions_addclosefrom_np(&actions, 3);
#endif
#endif
	pid_t pid;
	int err = posix_spawnp(&pid, "lp", &actions, &attr, argv.data(), environ);
	posix_spawn_file_actions_destroy(&actions);
	posix_spawnattr_destroy(&attr);
	if (err != 0) {
		fprintf(stderr, "WARNING: Print to CUPS: cannot run lp (%s)\n", strerror(err));
		return false;
	}

	// lp only hands the file to the CUPS server; a minute is plenty, and a
	// stuck server can't keep the Mac or the emulator waiting for ever
	int status = 0;
	pid_t r = 0;
	for (int t = 0; t < 60000; t += 20) {
		r = waitpid(pid, &status, WNOHANG);
		if (r != 0 && !(r < 0 && errno == EINTR))
			break;
		usleep(20000);
	}
	if (r == 0) {
		kill(pid, SIGKILL);
		while (waitpid(pid, &status, 0) < 0 && errno == EINTR)
			;
		fprintf(stderr, "WARNING: Print to CUPS: lp did not finish within a minute\n");
		return false;
	}
	return r == pid && WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

// Sends a job's pages to CUPS, one lp job per page (a job of several files
// can lose all but the first), deleting each page once lp has taken it. A page
// lp doesn't take stays where it is (the FileWriter folder).
static void cups_print(const std::string &printer, const std::vector<std::string> &pages)
{
	const char *dest = printer.empty() ? "the default printer" : printer.c_str();
	int sent = 0;
	for (size_t i = 0; i < pages.size(); i++) {
		if (cups_lp(printer, pages[i])) {
			unlink(pages[i].c_str());
			sent++;
		} else
			fprintf(stderr, "WARNING: Print to CUPS: could not print to %s; page kept as %s\n", dest, pages[i].c_str());
	}
	if (sent > 0)
		printf("Print to CUPS: sent %d page%s to %s\n", sent, sent == 1 ? "" : "s", dest);
}

void *XSERDPort::filewriter_func(void *arg)
{
	XSERDPort *s = (XSERDPort *)arg;
	int idle = 0;
	std::string reply;
	for (;;) {
		struct pollfd pfd;
		pfd.fd = s->fw_fd;
		pfd.events = POLLIN;
		pfd.revents = 0;
		int r = poll(&pfd, 1, 1000);
		if (r < 0) {
			if (errno == EINTR)
				continue;
			break;
		}
		if (r == 0) {
			FileWriterIdle(s->fw, ++idle);
			continue;
		}
		unsigned char buf[4096];
		ssize_t n = read(s->fw_fd, buf, sizeof buf);
		if (n < 0 && (errno == EINTR || errno == EAGAIN))
			continue;
		if (n <= 0)
			break;		// The port was closed
		idle = 0;
		for (ssize_t i = 0; i < n; i++)
			FileWriterPut(s->fw, buf[i], reply);
		if (!reply.empty()) {
			ssize_t w = write(s->fw_fd, reply.data(), reply.size());
			(void)w;	// A few bytes always fit; if the Mac has gone, they don't matter
			reply.clear();
		}
	}
	std::vector<std::string> pages;
	FileWriterDelete(s->fw, s->fw_cups ? &pages : NULL);
	s->fw = NULL;
	::close(s->fw_fd);
	s->fw_fd = -1;
	if (!pages.empty())
		cups_print(s->cups_printer, pages);
	return NULL;
}


/*
 *  Report a port that can't be opened, once per launch
 */

void XSERDPort::warn_open(const char *what, const char *name, int err)
{
	if (open_warned)
		return;
	open_warned = true;
	printf("WARNING: %s: %s %s: %s\n", port_label, what, name, strerror(err));

	// The usual cause: the device belongs to a group such as dialout
	struct stat st;
	if (err == EACCES && stat(name, &st) == 0 && st.st_gid != 0) {
		struct group *g = getgrgid(st.st_gid);
		if (g)
			printf("  To use it, add yourself to the %s group (sudo usermod -aG %s $USER) and log in again.\n",
			       g->gr_name, g->gr_name);
	}
}


/*
 *  Send the terminal settings in "mode" and the speed in "speed" to the port.
 *  Returns the speed the port reports, or 0.
 */

uint32 XSERDPort::apply(bool flush)
{
	return serial_set_termios2(fd, flush, mode.c_iflag, mode.c_oflag, mode.c_cflag, mode.c_lflag,
	                           mode.c_cc, sizeof mode.c_cc, speed);
}


/*
 *  Configure serial port with MacOS config word
 */

bool XSERDPort::configure(uint16 config)
{
	D(bug(" configure %04x\n", config));
	if (protocol != serial)
		return true;

	// Build the new settings in a copy, so a config word that is rejected changes nothing
	struct termios m = mode;

	// Set number of stop bits
	switch (config & 0xc000) {
		case stop10:
			m.c_cflag &= ~CSTOPB;
			break;
		case stop20:
			m.c_cflag |= CSTOPB;
			break;
		default:
			return false;
	}

	// Set parity mode
	switch (config & 0x3000) {
		case noParity:
			m.c_iflag &= ~INPCK;
			m.c_cflag &= ~(PARENB | PARODD);
			break;
		case oddParity:
			m.c_iflag |= INPCK;
			m.c_cflag |= PARENB | PARODD;
			break;
		case evenParity:
			m.c_iflag |= INPCK;
			m.c_cflag = (m.c_cflag | PARENB) & ~PARODD;
			break;
		default:
			return false;
	}

	// Set number of data bits
	switch (config & 0x0c00) {
		case data5:
			m.c_cflag = (m.c_cflag & ~CSIZE) | CS5;
			break;
		case data6:
			m.c_cflag = (m.c_cflag & ~CSIZE) | CS6;
			break;
		case data7:
			m.c_cflag = (m.c_cflag & ~CSIZE) | CS7;
			break;
		case data8:
			m.c_cflag = (m.c_cflag & ~CSIZE) | CS8;
			break;
	}

	// Set baud rate
	uint32 rate = mac_baud_rate(config & 0x03ff);
	if (rate == 0)
		return false;

	mode = m;
	speed = rate;
	apply(false);
	return true;
}


/*
 *  Set serial handshaking
 */

void XSERDPort::set_handshake(uint32 s, bool with_dtr)
{
	D(bug(" set_handshake %02x %02x %02x %02x %02x %02x %02x %02x\n",
		ReadMacInt8(s + 0), ReadMacInt8(s + 1), ReadMacInt8(s + 2), ReadMacInt8(s + 3),
		ReadMacInt8(s + 4), ReadMacInt8(s + 5), ReadMacInt8(s + 6), ReadMacInt8(s + 7)));
	if (protocol != serial)
		return;

	if (with_dtr) {
		if (ReadMacInt8(s + shkFCTS) || ReadMacInt8(s + shkFDTR))
			mode.c_cflag |= CRTSCTS;
		else
			mode.c_cflag &= ~CRTSCTS;
	} else {
		if (ReadMacInt8(s + shkFCTS))
			mode.c_cflag |= CRTSCTS;
		else
			mode.c_cflag &= ~CRTSCTS;
	}

	D(bug(" %sware flow control\n", mode.c_cflag & CRTSCTS ? "hard" : "soft"));
	apply(false);
}


/*
 *  Data input thread
 */

void *XSERDPort::input_func(void *arg)
{
	XSERDPort *s = (XSERDPort *)arg;
	while (!s->input_thread_cancel) {

		// Wait for commands
		sem_wait(&s->input_signal);
		if (s->quitting)
			break;

		// Execute command
		void *buf = Mac2HostAddr(ReadMacInt32(s->input_pb + ioBuffer));
		uint32 length = ReadMacInt32(s->input_pb + ioReqCount);
		D(bug("input_func waiting for %u bytes of data...\n", length));
		// Wait for data, or for KillIO/close to wake us. Data that is
		// ready when KillIO arrives is read and discarded, as before.
		int32 actual = -1;
		while (!s->quitting) {
			struct pollfd pfd[2];
			pfd[0].fd = s->fd;
			pfd[0].events = POLLIN;
			pfd[0].revents = 0;
			pfd[1].fd = s->input_wake[0];
			pfd[1].events = POLLIN;
			pfd[1].revents = 0;
			if (poll(pfd, 2, -1) < 0) {
				if (errno == EINTR)
					continue;
				break;
			}
			if (pfd[1].revents)
				drain_wake_pipe(s->input_wake[0]);
			if (pfd[0].revents) {
				ssize_t n = read(s->fd, buf, length);
				if (n >= 0 || (errno != EAGAIN && errno != EINTR)) {
					actual = (int32)n;
					break;
				}
			}
			if (s->io_killed)
				break;
		}
		if (s->quitting)
			break;
		D(bug(" %d bytes received\n", actual));

#if MONITOR
		bug("Receiving serial data:\n");
		uint8 *adr = (uint8 *)buf;
		for (int i=0; i<actual; i++) {
			bug("%02x ", adr[i]);
		}
		bug("\n");
#endif

		// KillIO called? Then simply return
		if (s->io_killed) {

			WriteMacInt16(s->input_pb + ioResult, uint16(abortErr));
			WriteMacInt32(s->input_pb + ioActCount, 0);
			s->read_pending = s->read_done = false;

		} else {

			// Set error code
			if (actual >= 0) {
				WriteMacInt32(s->input_pb + ioActCount, actual);
				WriteMacInt32(s->input_dt + serdtResult, noErr);
			} else {
				WriteMacInt32(s->input_pb + ioActCount, 0);
				WriteMacInt32(s->input_dt + serdtResult, uint16(readErr));
			}

			// Trigger serial interrupt
			D(bug(" triggering serial interrupt\n"));
			s->read_done = true;
			SetInterruptFlag(INTFLAG_SERIAL);
			TriggerInterrupt();
		}
	}
	return NULL;
}


/*
 *  Data output thread
 */

void *XSERDPort::output_func(void *arg)
{
	XSERDPort *s = (XSERDPort *)arg;
	while (!s->output_thread_cancel) {

		// Wait for commands
		sem_wait(&s->output_signal);
		if (s->quitting)
			break;

		// Execute command
		void *buf = Mac2HostAddr(ReadMacInt32(s->output_pb + ioBuffer));
		uint32 length = ReadMacInt32(s->output_pb + ioReqCount);
		D(bug("output_func transmitting %u bytes of data...\n", length));

#if MONITOR
		bug("Sending serial data:\n");
		uint8 *adr = (uint8 *)buf;
		for (int i=0; i<length; i++) {
			bug("%02x ", adr[i]);
		}
		bug("\n");
#endif

		// Write until done. Once KillIO is set, poll without blocking: a stalled
		// write is abandoned, and a writable port finishes as before.
		uint32 done = 0;
		int write_error = 0;
		while (done < length && !s->quitting) {
			struct pollfd pfd[2];
			pfd[0].fd = s->fd;
			pfd[0].events = POLLOUT;
			pfd[0].revents = 0;
			pfd[1].fd = s->output_wake[0];
			pfd[1].events = POLLIN;
			pfd[1].revents = 0;
			if (poll(pfd, 2, s->io_killed ? 0 : -1) < 0) {
				if (errno == EINTR)
					continue;
				write_error = errno;
				break;
			}
			if (pfd[1].revents)
				drain_wake_pipe(s->output_wake[0]);
			if (pfd[0].revents) {
				ssize_t n = write(s->fd, (uint8 *)buf + done, length - done);
				if (n >= 0) {
					done += (uint32)n;
					continue;
				}
				if (errno == EAGAIN)
					usleep(1000);	// Port reported writable but refused data: don't spin
				else if (errno != EINTR) {
					write_error = errno;
					break;
				}
			}
			if (s->io_killed)
				break;
		}
		if (s->quitting)
			break;
		int32 actual = write_error ? -1 : (int32)done;
		D(bug(" %d bytes transmitted\n", actual));

		// KillIO called? Then simply return
		if (s->io_killed) {

			WriteMacInt16(s->output_pb + ioResult, uint16(abortErr));
			WriteMacInt32(s->output_pb + ioActCount, 0);
			s->write_pending = s->write_done = false;

		} else {

			// Set error code
			if (actual >= 0) {
				WriteMacInt32(s->output_pb + ioActCount, actual);
				WriteMacInt32(s->output_dt + serdtResult, noErr);
			} else {
				WriteMacInt32(s->output_pb + ioActCount, 0);
				WriteMacInt32(s->output_dt + serdtResult, uint16(writErr));
			}
	
			// Trigger serial interrupt
			D(bug(" triggering serial interrupt\n"));
			s->write_done = true;
			SetInterruptFlag(INTFLAG_SERIAL);
			TriggerInterrupt();
		}
	}
	return NULL;
}
