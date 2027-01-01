/*
 *  ether_unix.cpp - Ethernet device driver, Unix specific stuff (Linux)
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

#include <sys/poll.h>

#include <sys/ioctl.h>
#include <sys/socket.h>

#include <sys/wait.h>
#include <sys/stat.h>
#include <netinet/in.h>
#include <spawn.h>
#include <pthread.h>
#include <semaphore.h>
#include <errno.h>
#include <stdio.h>
#include <signal.h>
#include <map>
#include <string>

#if defined(HAVE_LINUX_IF_H) && defined(HAVE_LINUX_IF_TUN_H)
#include <linux/if.h>
#include <linux/if_tun.h>
#endif


#ifdef HAVE_SLIRP
#include "slirp_glue.h"
#include <arpa/inet.h>
#endif

#include "cpu_emulation.h"
#include "main.h"
#include "macos_util.h"
#include "prefs.h"
#include "user_strings.h"
#include "ether.h"
#include "ether_defs.h"
#include "tap_mac.h"

using std::map;

#define DEBUG 0
#include "debug.h"

#define STATISTICS 0
#define MONITOR 0


// Ethernet device types
enum {
	NET_IF_TUNTAP,		// "tun": create a tap device and configure it with a script
	NET_IF_TAP,			// "tapN": attach to an existing tap device
	NET_IF_SLIRP
};


// Constants
#if ENABLE_TUNTAP
static const char ETHERCONFIG_FILE_NAME[] = DATADIR "/tunconfig";
#endif

// Global variables
static int fd = -1;							// fd of Ethernet device
static pthread_t ether_thread;				// Packet reception thread
static pthread_attr_t ether_thread_attr;	// Packet reception thread attributes
static bool thread_active = false;			// Flag: Packet reception thread installed
static sem_t int_ack;						// Interrupt acknowledge semaphore
static int udp_fd = -1;						// fd of UDP tunnel socket
static int net_if_type = -1;				// Ethernet device type
static char *net_if_name = NULL;			// TUN/TAP device name
#if ENABLE_TUNTAP
static const char *net_if_script = NULL;	// Network config script
static bool net_if_script_run = false;		// Flag: network config script was started with "up"
#endif
static pthread_t slirp_thread;				// Slirp reception thread
static bool slirp_thread_active = false;	// Flag: Slirp reception threadinstalled
static int slirp_output_fd = -1;			// fd of slirp output pipe
static int slirp_input_fds[2] = { -1, -1 };	// fds of slirp input pipe
#ifdef HAVE_SLIRP
static uint8 slirp_rx_buf[16384];	// Output pipe data not yet split into frames
static size_t slirp_rx_len = 0;		// Bytes in slirp_rx_buf
#endif
const bool ether_driver_opened = true;		// Flag: is the MacOS driver opened?


// Attached network protocols, maps protocol type to MacOS handler address
static map<uint16, uint32> net_protocols;

// Prototypes
static void *receive_func(void *arg);
static void *slirp_receive_func(void *arg);
static int16 ether_do_add_multicast(uint8 *addr);
static int16 ether_do_del_multicast(uint8 *addr);
static int16 ether_do_write(uint32 arg);
static void ether_do_interrupt(void);
static void slirp_close_pipes();
#ifdef HAVE_SLIRP
static void slirp_send_frame(const uint8 *packet, int len);
static void slirp_read_frames(uint32 packet);
static void slirp_add_redirs();
static int slirp_add_redir(const char *redir_str, uint32_t host_addr_nbo);
#endif

/*
 *  Start packet reception thread
 */

static bool start_thread(void)
{
	if (sem_init(&int_ack, 0, 0) < 0) {
		printf("WARNING: Cannot init semaphore");
		return false;
	}

	Set_pthread_attr(&ether_thread_attr, 1);
	thread_active = (pthread_create(&ether_thread, &ether_thread_attr, receive_func, NULL) == 0);
	if (!thread_active) {
		printf("WARNING: Cannot start Ethernet thread");
		return false;
	}

#ifdef HAVE_SLIRP
	if (net_if_type == NET_IF_SLIRP) {
		slirp_thread_active = (pthread_create(&slirp_thread, NULL, slirp_receive_func, NULL) == 0);
		if (!slirp_thread_active) {
			printf("WARNING: Cannot start slirp reception thread\n");
			return false;
		}
	}
#endif

	return true;
}


/*
 *  Stop packet reception thread
 */

static void stop_thread(void)
{
#ifdef HAVE_SLIRP
	if (slirp_thread_active) {
		pthread_cancel(slirp_thread);
		pthread_join(slirp_thread, NULL);
		slirp_thread_active = false;
	}
#endif

	if (thread_active) {
		pthread_cancel(ether_thread);
		pthread_join(ether_thread, NULL);
		sem_destroy(&int_ack);
		thread_active = false;
	}
}


#if ENABLE_TUNTAP
/*
 *  Execute network script up|down
 *  On failure, a short reason is left in "why"
 */

static bool execute_network_script(const char *action, char *why, size_t why_size)
{
	if (net_if_script == NULL || net_if_name == NULL) {
		snprintf(why, why_size, "no script");
		return false;
	}

	// The script gets default signal handling and none of our open files
	posix_spawnattr_t attr;
	posix_spawn_file_actions_t actions;
	posix_spawnattr_init(&attr);
	posix_spawn_file_actions_init(&actions);
	sigset_t sigdef, sigmask;
	sigemptyset(&sigdef);
	sigaddset(&sigdef, SIGPIPE);
	sigemptyset(&sigmask);
	posix_spawnattr_setsigdefault(&attr, &sigdef);
	posix_spawnattr_setsigmask(&attr, &sigmask);
	posix_spawnattr_setflags(&attr, POSIX_SPAWN_SETSIGDEF | POSIX_SPAWN_SETSIGMASK);
#if defined(__GLIBC__)
#if __GLIBC_PREREQ(2, 34)
	posix_spawn_file_actions_addclosefrom_np(&actions, 3);
#endif
#endif

	char *args[4] = { (char *)net_if_script, net_if_name, (char *)action, NULL };
	pid_t pid;
	int err = posix_spawn(&pid, net_if_script, &actions, &attr, args, environ);
	posix_spawn_file_actions_destroy(&actions);
	posix_spawnattr_destroy(&attr);
	if (err != 0) {
		snprintf(why, why_size, "cannot run %s: %s", net_if_script, strerror(err));
		return false;
	}

	int status;
	while (waitpid(pid, &status, 0) < 0) {
		if (errno != EINTR) {
			snprintf(why, why_size, "cannot wait for %s: %s", net_if_script, strerror(errno));
			return false;
		}
	}
	if (WIFEXITED(status) && WEXITSTATUS(status) == 0)
		return true;
	if (WIFEXITED(status))
		snprintf(why, why_size, "%s %s exited with status %d", net_if_script, action, WEXITSTATUS(status));
	else
		snprintf(why, why_size, "%s %s was killed by signal %d", net_if_script, action, WIFSIGNALED(status) ? WTERMSIG(status) : 0);
	return false;
}

// A name of the form tapN selects an existing tap device
static bool is_tap_name(const char *name)
{
	return strncmp(name, "tap", 3) == 0 && strlen(name) < IFNAMSIZ && strpbrk(name, "%/ \t") == NULL;
}

// Does the tap device exist? Assume so when sysfs can't tell.
static bool tap_exists(const char *name)
{
	char path[64 + IFNAMSIZ];
	struct stat st;
	snprintf(path, sizeof(path), "/sys/class/net/%s", name);
	if (stat(path, &st) == 0)
		return true;
	return errno != ENOENT || stat("/sys/class/net", &st) != 0;
}

// Is the tap device up? Assume so when it can't be read.
static bool tap_is_up(const char *name)
{
	bool up = true;
	int s = socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC, 0);
	if (s >= 0) {
		struct ifreq ifr;
		memset(&ifr, 0, sizeof(ifr));
		snprintf(ifr.ifr_name, sizeof(ifr.ifr_name), "%s", name);
		if (ioctl(s, SIOCGIFFLAGS, &ifr) == 0)
			up = (ifr.ifr_flags & IFF_UP) != 0;
		close(s);
	}
	return up;
}
#endif


/*
 *  Initialization
 */

bool ether_init(void)
{
	int val;
	char str[512];

	// Do nothing if no Ethernet device specified
	const char *name = PrefsFindString("ether");
	if (name == NULL)
		return false;

	// Determine Ethernet device type
	net_if_type = -1;
#if ENABLE_TUNTAP
	if (strcmp(name, "tun") == 0) {
		net_if_type = NET_IF_TUNTAP;
		printf("selected Ethernet device type tun\n");
	}
	else if (is_tap_name(name)) {
		net_if_type = NET_IF_TAP;
		net_if_name = strdup(name);
		if (net_if_name == NULL)
			return false;
		printf("selected Ethernet device type tap (%s)\n", name);
	}
	else
#endif
#ifdef HAVE_SLIRP
	if (strcmp(name, "slirp") == 0) {
		net_if_type = NET_IF_SLIRP;
		printf("selected Ethernet device type slirp\n");
	}
	else
#endif
	{
		printf("WARNING: Unknown Ethernet device type %s, Ethernet disabled\n", name);
		return false;
	}

	// Don't raise SIGPIPE, let errno be set to EPIPE
	struct sigaction sigpipe_sa;
	if (sigaction(SIGPIPE, NULL, &sigpipe_sa) == 0) {
		if (sigpipe_sa.sa_handler == SIG_DFL || sigpipe_sa.sa_handler == SIG_IGN) {
			sigfillset(&sigpipe_sa.sa_mask);
			sigpipe_sa.sa_flags = 0;
			sigpipe_sa.sa_handler = SIG_IGN;
			sigaction(SIGPIPE, &sigpipe_sa, NULL);
		}
		// If something else in the process has installed a SIGPIPE handler (SDL kmsdrm?),
		// and wants to eat our unwanted signals instead, that's fine too.
	}

#ifdef HAVE_SLIRP
	// Initialize slirp library
	if (net_if_type == NET_IF_SLIRP) {
		// Open slirp output pipe
		int fds[2];
		if (pipe(fds) < 0)
			return false;
		fd = fds[0];
		slirp_output_fd = fds[1];

		// Open slirp input pipe
		if (pipe(slirp_input_fds) < 0)
			return false;

		std::vector<std::string> host_domains;
		const char *domain;
		for (int i = 0; (domain = PrefsFindString("host_domain", i)) != NULL; i++)
			host_domains.push_back(domain);

		if (!slirp_glue_init(slirp_output_fd, host_domains)) {
			sprintf(str, "%s", GetString(STR_SLIRP_NO_DNS_FOUND_WARN));
			WarningAlert(str);
			slirp_close_pipes();
			close(fd);
			fd = -1;
			return false;
		}

		// Set up port redirects
		slirp_add_redirs();
	}
#endif

	// Open TUN/TAP device
	if (net_if_type != NET_IF_SLIRP) {
		const char *dev_name = "/dev/net/tun";
		fd = open(dev_name, O_RDWR | O_CLOEXEC);
		if (fd < 0) {
			sprintf(str, GetString(STR_NO_ETHER_DEVICE_WARN), dev_name, strerror(errno));
			WarningAlert(str);
			goto open_error;
		}
	}

#if ENABLE_TUNTAP
	// Open TUN/TAP interface
	if (net_if_type == NET_IF_TUNTAP || net_if_type == NET_IF_TAP) {
		struct ifreq ifr;
		memset(&ifr, 0, sizeof(ifr));
		ifr.ifr_flags = IFF_TAP | IFF_NO_PI;

		if (net_if_type == NET_IF_TAP) {
			// Attach to the existing device, never create one
			if (!tap_exists(net_if_name)) {
				snprintf(str, sizeof(str), GetString(STR_TAP_ATTACH_WARN), net_if_name, strerror(ENODEV), net_if_name);
				WarningAlert(str);
				goto open_error;
			}
			snprintf(ifr.ifr_name, sizeof(ifr.ifr_name), "%s", net_if_name);
			if (ioctl(fd, TUNSETIFF, (void *) &ifr) != 0) {
				snprintf(str, sizeof(str), GetString(STR_TAP_ATTACH_WARN), net_if_name, strerror(errno), net_if_name);
				WarningAlert(str);
				goto open_error;
			}
			if (!tap_is_up(net_if_name))
				printf("WARNING: %s is down, the Mac will have no network until you run: ip link set %s up\n", net_if_name, net_if_name);
		} else {
			snprintf(ifr.ifr_name, sizeof(ifr.ifr_name), "tun%%d");
			if (ioctl(fd, TUNSETIFF, (void *) &ifr) != 0) {
				sprintf(str, GetString(STR_ETHER_ATTACH_WARN), strerror(errno));
				WarningAlert(str);
				goto open_error;
			}

			// Get network config script file path
			net_if_script = PrefsFindString("etherconfig");
			if (net_if_script == NULL)
				net_if_script = ETHERCONFIG_FILE_NAME;

			// Start network script up
			net_if_name = strdup(ifr.ifr_name);
			net_if_script_run = true;
			char why[256];
			if (!execute_network_script("up", why, sizeof(why))) {
				snprintf(str, sizeof(str), GetString(STR_TUN_TAP_CONFIG_WARN), why);
				WarningAlert(str);
				goto open_error;
			}
		}
		D(bug("Connected to host network interface: %s\n", net_if_name));
	}
#endif

	// Set nonblocking I/O
	val = fcntl(fd, F_GETFL, 0);
	if (val < 0 || fcntl(fd, F_SETFL, val | O_NONBLOCK) < 0) {
		sprintf(str, GetString(STR_BLOCKING_NET_SOCKET_WARN), strerror(errno));
		WarningAlert(str);
		goto open_error;
	}

	// Get Ethernet address: the tapmac pref, or a new one each launch
	if (net_if_type == NET_IF_TUNTAP || net_if_type == NET_IF_TAP) {
		const char *mac = PrefsFindString("tapmac");
		if (!parse_tap_mac(mac, ether_addr)) {
			if (mac != NULL && mac[0] != 0)
				printf("WARNING: Invalid tapmac '%s', using a new address for this launch\n", mac);
			pid_t p = getpid();	// Lower 32 bits of the Ethernet address are our PID
			ether_addr[0] = 0xfe;
			ether_addr[1] = 0xfd;
			ether_addr[2] = p >> 24;
			ether_addr[3] = p >> 16;
			ether_addr[4] = p >> 8;
			ether_addr[5] = p;
		}
	}
#ifdef HAVE_SLIRP
	else if (net_if_type == NET_IF_SLIRP) {
		ether_addr[0] = 0x52;
		ether_addr[1] = 0x54;
		ether_addr[2] = 0x00;
		ether_addr[3] = 0x12;
		ether_addr[4] = 0x34;
		ether_addr[5] = 0x56;
	}
#endif
	D(bug("Ethernet address %02x %02x %02x %02x %02x %02x\n", ether_addr[0], ether_addr[1], ether_addr[2], ether_addr[3], ether_addr[4], ether_addr[5]));

	// Start packet reception thread
	if (!start_thread())
		goto open_error;

	// Everything OK
	return true;

open_error:
	stop_thread();
	slirp_close_pipes();

#if ENABLE_TUNTAP
	// Undo whatever a failed "up" may have configured
	if (net_if_script_run) {
		char why[256];
		if (!execute_network_script("down", why, sizeof(why)))
			printf("WARNING: %s\n", why);
		net_if_script_run = false;
	}
#endif
	free(net_if_name);
	net_if_name = NULL;

	if (fd >= 0) {
		close(fd);
		fd = -1;
	}
	return false;
}


/*
 *  Deinitialization
 */

void ether_exit(void)
{
	// Stop reception threads
	stop_thread();

#if ENABLE_TUNTAP
	// Shut down TUN/TAP interface
	if (net_if_script_run) {
		char why[256];
		if (!execute_network_script("down", why, sizeof(why)))
			printf("WARNING: %s\n", why);
		net_if_script_run = false;
	}
#endif

	// Free TUN/TAP device name
	free(net_if_name);
	net_if_name = NULL;

	// Close Ethernet device
	if (fd >= 0)
		close(fd);
	fd = -1;

	// Close slirp pipes
	slirp_close_pipes();

#if STATISTICS
	// Show statistics
	printf("%ld messages put on write queue\n", num_wput);
	printf("%ld error acks\n", num_error_acks);
	printf("%ld packets transmitted (%ld raw, %ld normal)\n", num_tx_packets, num_tx_raw_packets, num_tx_normal_packets);
	printf("%ld tx packets dropped because buffer full\n", num_tx_buffer_full);
	printf("%ld packets received\n", num_rx_packets);
	printf("%ld packets passed upstream (%ld Fast Path, %ld normal)\n", num_rx_fastpath + num_unitdata_ind, num_rx_fastpath, num_unitdata_ind);
	printf("EtherIRQ called %ld times\n", num_ether_irq);
	printf("%ld rx packets dropped due to low memory\n", num_rx_no_mem);
	printf("%ld rx packets dropped because no stream found\n", num_rx_dropped);
	printf("%ld rx packets dropped because stream not ready\n", num_rx_stream_not_ready);
	printf("%ld rx packets dropped because no memory for unitdata_ind\n", num_rx_no_unitdata_mem);
#endif
}


/*
 *  Glue around low-level implementation
 */

// Add multicast address
int16 ether_add_multicast(uint32 pb)
{
	return ether_do_add_multicast(Mac2HostAddr(pb + eMultiAddr));
}

// Disable multicast address
int16 ether_del_multicast(uint32 pb)
{
	return ether_do_del_multicast(Mac2HostAddr(pb + eMultiAddr));
}

// Transmit one packet
int16 ether_write(uint32 wds)
{
	return ether_do_write(wds);
}

// Copy packet data from WDS to linear buffer
static inline int ether_arg_to_buffer(uint32 wds, uint8 *p)
{
	return ether_wds_to_buffer(wds, p);
}

// Dispatch packet to protocol handler
static void ether_dispatch_packet(uint32 p, uint32 length)
{
	// Get packet type
	uint16 type = ReadMacInt16(p + 12);

	// Look for protocol
	uint16 search_type = (type <= 1500 ? 0 : type);
	if (net_protocols.find(search_type) == net_protocols.end())
		return;
	uint32 handler = net_protocols[search_type];

	// No default handler
	if (handler == 0)
		return;

	// Copy header to RHA
	Mac2Mac_memcpy(ether_data + ed_RHA, p, 14);
	D(bug(" header %08x%04x %08x%04x %04x\n", ReadMacInt32(ether_data + ed_RHA), ReadMacInt16(ether_data + ed_RHA + 4), ReadMacInt32(ether_data + ed_RHA + 6), ReadMacInt16(ether_data + ed_RHA + 10), ReadMacInt16(ether_data + ed_RHA + 12)));

	// Call protocol handler
	M68kRegisters r;
	r.d[0] = type;									// Packet type
	r.d[1] = length - 14;							// Remaining packet length (without header, for ReadPacket)
	r.a[0] = p + 14;								// Pointer to packet (Mac address, for ReadPacket)
	r.a[3] = ether_data + ed_RHA + 14;				// Pointer behind header in RHA
	r.a[4] = ether_data + ed_ReadPacket;			// Pointer to ReadPacket/ReadRest routines
	D(bug(" calling protocol handler %08x, type %08x, length %08x, data %08x, rha %08x, read_packet %08x\n", handler, r.d[0], r.d[1], r.a[0], r.a[3], r.a[4]));
	Execute68k(handler, &r);
}

// Ethernet interrupt
void EtherInterrupt(void)
{
	D(bug("EtherIRQ\n"));
	ether_do_interrupt();

	// Acknowledge interrupt to reception thread
	D(bug(" EtherIRQ done\n"));
	sem_post(&int_ack);
}


/*
 *  Reset
 */

void ether_reset(void)
{
	net_protocols.clear();
}


/*
 *  Add multicast address
 */

static int16 ether_do_add_multicast([[maybe_unused]] uint8 *addr)
{
	return noErr;
}


/*
 *  Delete multicast address
 */

static int16 ether_do_del_multicast([[maybe_unused]] uint8 *addr)
{
	return noErr;
}


/*
 *  Attach protocol handler
 */

int16 ether_attach_ph(uint16 type, uint32 handler)
{
	if (net_protocols.find(type) != net_protocols.end())
		return lapProtErr;
	net_protocols[type] = handler;
	return noErr;
}


/*
 *  Detach protocol handler
 */

int16 ether_detach_ph(uint16 type)
{
	if (net_protocols.erase(type) == 0)
		return lapProtErr;
	return noErr;
}


/*
 *  Transmit raw ethernet packet
 */

static int16 ether_do_write(uint32 arg)
{
	// Copy packet to buffer
	uint8 packet[1516], *p = packet;
	int len = 0;
	len += ether_arg_to_buffer(arg, p);

#if MONITOR
	bug("Sending Ethernet packet:\n");
	for (int i=0; i<len; i++) {
		bug("%02x ", packet[i]);
	}
	bug("\n");
#endif

	// Transmit packet
#ifdef HAVE_SLIRP
	if (net_if_type == NET_IF_SLIRP) {
		slirp_send_frame(packet, len);
		return noErr;
	} else
#endif
	if (write(fd, packet, len) < 0) {
		D(bug("WARNING: Couldn't transmit packet\n"));
		return excessCollsns;
	} else
		return noErr;
}


/*
 *  Start UDP packet reception thread
 */

bool ether_start_udp_thread(int socket_fd)
{
	// Ethernet device open too? Restart its thread to wait for both
	if (thread_active) {
		stop_thread();
	}
	udp_fd = socket_fd;
	return start_thread();
}


/*
 *  Stop UDP packet reception thread
 */

void ether_stop_udp_thread(void)
{
	stop_thread();
	udp_fd = -1;
}


/*
 *  SLIRP glue
 */

// Shut down slirp and close its pipes
static void slirp_close_pipes()
{
#ifdef HAVE_SLIRP
	slirp_glue_exit();
#endif
	if (slirp_input_fds[0] >= 0) {
		close(slirp_input_fds[0]);
		slirp_input_fds[0] = -1;
	}
	if (slirp_input_fds[1] >= 0) {
		close(slirp_input_fds[1]);
		slirp_input_fds[1] = -1;
	}
	if (slirp_output_fd >= 0) {
		close(slirp_output_fd);
		slirp_output_fd = -1;
	}
}

#ifdef HAVE_SLIRP
// Records on the slirp pipes are a native-endian uint32 length followed by the frame.
// A record is at most PIPE_BUF bytes, so one write() puts it on the pipe whole.
static void slirp_send_frame(const uint8 *packet, int len)
{
	if (len < SLIRP_FRAME_MIN || len > SLIRP_FRAME_MAX)
		return;
	uint8 rec[sizeof(uint32) + SLIRP_FRAME_MAX];
	uint32 l = len;
	memcpy(rec, &l, sizeof(l));
	memcpy(rec + sizeof(l), packet, len);
	// Any other error drops the frame, as a full NIC queue would.
	ssize_t n;
	do {
		n = write(slirp_input_fds[1], rec, sizeof(l) + len);
	} while (n < 0 && errno == EINTR);
}

// Pass the frames read from the slirp output pipe to the Ethernet driver
static void slirp_read_frames(uint32 packet)
{
	if (fd < 0)
		return;
	ssize_t n;
	while (slirp_rx_len < sizeof(slirp_rx_buf) &&
	       (n = read(fd, slirp_rx_buf + slirp_rx_len, sizeof(slirp_rx_buf) - slirp_rx_len)) > 0)
		slirp_rx_len += n;

	size_t pos = 0;
	while (slirp_rx_len - pos >= sizeof(uint32)) {
		uint32 l;
		memcpy(&l, slirp_rx_buf + pos, sizeof(l));
		if (l < (uint32)SLIRP_FRAME_MIN || l > 1514) {
			// Records cannot be resynchronized, so drop what is buffered
			pos = slirp_rx_len;
			break;
		}
		if (slirp_rx_len - pos - sizeof(l) < l)
			break;
		pos += sizeof(l);
		memcpy(Mac2HostAddr(packet), slirp_rx_buf + pos, l);
		pos += l;
		ether_dispatch_packet(packet, l);
	}
	memmove(slirp_rx_buf, slirp_rx_buf + pos, slirp_rx_len - pos);
	slirp_rx_len -= pos;
}

void *slirp_receive_func([[maybe_unused]] void *arg)
{
	slirp_glue_run(slirp_input_fds[0]);
	return NULL;
}
#endif


/*
 *  Packet reception thread
 */

static void *receive_func([[maybe_unused]] void *arg)
{
	for (;;) {

		// Wait for packets to arrive
		struct pollfd pf[2] = {{fd, POLLIN, 0}, {udp_fd, POLLIN, 0}};
		int res = poll(pf, 2, -1);
		if (res <= 0)
			break;

		if (ether_driver_opened) {
			// Trigger Ethernet interrupt
			D(bug(" packet received, triggering Ethernet interrupt\n"));
			SetInterruptFlag(INTFLAG_ETHER);
			TriggerInterrupt();

			// Wait for interrupt acknowledge by EtherInterrupt()
			sem_wait(&int_ack);
		} else
			Delay_usec(20000);
	}
	return NULL;
}


/*
 *  Ethernet interrupt - activate deferred tasks to call IODone or protocol handlers
 */

void ether_do_interrupt(void)
{
	// Call protocol handler for received packets
	EthernetPacket ether_packet;
	uint32 packet = ether_packet.addr();
	ssize_t length;

// Read packets from the UDP tunnel socket
	while (udp_fd >= 0) {
		struct sockaddr_in from;
		socklen_t from_len = sizeof(from);
		length = recvfrom(udp_fd, Mac2HostAddr(packet), 1514, 0, (struct sockaddr *)&from, &from_len);
		if (length < 14)
			break;
		ether_udp_read(packet, length, &from);
	}

#ifdef HAVE_SLIRP
	if (net_if_type == NET_IF_SLIRP) {
		slirp_read_frames(packet);
		return;
	}
#endif

	// Read packets from the Ethernet device
	if (fd < 0)
		return;
	for (;;) {

		{
			// Read packet from Ethernet device
			length = read(fd, Mac2HostAddr(packet), 1514);

			if (length < 14)
				break;

#if MONITOR
			bug("Receiving Ethernet packet:\n");
			for (int i=0; i<length; i++) {
				bug("%02x ", ReadMacInt8(packet + i));
			}
			bug("\n");
#endif

			// Pointer to packet data (Ethernet header)
			uint32 p = packet;

			// Dispatch packet
			ether_dispatch_packet(p, length);
		}
	}
}

// Helper function for port forwarding
static int get_str_sep(char *buf, int buf_size, const char **pp, int sep)
{
	const char *p, *p1;
	int len;
	p = *pp;
	p1 = strchr(p, sep);
	if (!p1)
		return -1;
	len = p1 - p;
	p1++;
	if (buf_size > 0) {
		if (len > buf_size - 1)
			len = buf_size - 1;
		memcpy(buf, p, len);
		buf[len] = '\0';
	}
	*pp = p1;
	return 0;
}

#ifdef HAVE_SLIRP
// Set up port forwarding for slirp
static void slirp_add_redirs()
{
	// Forwards listen on the loopback address unless redir_lan is set
	uint32_t host_addr_nbo = htonl(INADDR_LOOPBACK);
	if (PrefsFindBool("redir_lan")) {
		const char *addr_str = PrefsFindString("redir_lan_addr");
		struct in_addr addr;
		if (!addr_str || !inet_aton(addr_str, &addr)) {
			char str[256];
			snprintf(str, sizeof(str), "invalid redir_lan_addr '%s', port forwarding disabled", addr_str ? addr_str : "");
			WarningAlert(str);
			return;
		}
		host_addr_nbo = addr.s_addr;
	}

	int index = 0;
	const char *str;
	while ((str = PrefsFindString("redir", index++)) != NULL) {
		slirp_add_redir(str, host_addr_nbo);
	}
}

// Add a port forward/redirection for slirp
static int slirp_add_redir(const char *redir_str, uint32_t host_addr_nbo)
{
	// code adapted from qemu source
	struct in_addr guest_addr = {0};
	int host_port, guest_port;
	const char *p;
	char buf[256];
	int is_udp;
	char *end;
	char str[256];

	p = redir_str;
	if (!p || get_str_sep(buf, sizeof(buf), &p, ':') < 0) {
		goto fail_syntax;
	}
	if (!strcmp(buf, "tcp") || buf[0] == '\0') {
		is_udp = 0;
	} else if (!strcmp(buf, "udp")) {
		is_udp = 1;
	} else {
		goto fail_syntax;
	}

	if (get_str_sep(buf, sizeof(buf), &p, ':') < 0) {
		goto fail_syntax;
	}
	host_port = strtol(buf, &end, 0);
	if (*end != '\0' || host_port < 1 || host_port > 65535) {
		goto fail_syntax;
	}

	if (get_str_sep(buf, sizeof(buf), &p, ':') < 0) {
		goto fail_syntax;
	}
	// 0.0.0.0 doesn't seem to work, so default to a client address
	// if none is specified
	if (buf[0] == '\0' ?
			!inet_aton("10.0.2.15", &guest_addr) :
			!inet_aton(buf, &guest_addr)) {
		goto fail_syntax;
	}

	guest_port = strtol(p, &end, 0);
	if (*end != '\0' || guest_port < 1 || guest_port > 65535) {
		goto fail_syntax;
	}

	if (!slirp_glue_add_hostfwd(is_udp, host_addr_nbo, host_port, guest_addr.s_addr, guest_port)) {
		snprintf(str, sizeof(str), "could not set up host forwarding rule '%s'", redir_str);
		WarningAlert(str);
		return -1;
	}
	return 0;

 fail_syntax:
	snprintf(str, sizeof(str), "invalid host forwarding rule '%s'", redir_str);
	WarningAlert(str);
	return -1;
}
#endif
