/*
 *  gdb_stub.cpp - GDB remote serial protocol stub over localhost TCP
 *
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

#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include <algorithm>
#include <atomic>
#include <deque>
#include <set>
#include <string>

#include "cpu_emulation.h"
#include "main.h"
#include "prefs.h"
#include "gdb_stub.h"
#include "newcpu.h"

// Register order matches the g/G packets: d0-d7, a0-a7 (a7 = regs.regs[15],
// the active stack pointer), ps, pc. GDB's m68k-core feature requires these names.
static const char kTargetXml[] =
	"<?xml version=\"1.0\"?>\n"
	"<!DOCTYPE target SYSTEM \"gdb-target.dtd\">\n"
	"<target version=\"1.0\">\n"
	"<architecture>m68k</architecture>\n"
	"<feature name=\"org.gnu.gdb.m68k.core\">\n"
	"<reg name=\"d0\" bitsize=\"32\"/>\n"
	"<reg name=\"d1\" bitsize=\"32\"/>\n"
	"<reg name=\"d2\" bitsize=\"32\"/>\n"
	"<reg name=\"d3\" bitsize=\"32\"/>\n"
	"<reg name=\"d4\" bitsize=\"32\"/>\n"
	"<reg name=\"d5\" bitsize=\"32\"/>\n"
	"<reg name=\"d6\" bitsize=\"32\"/>\n"
	"<reg name=\"d7\" bitsize=\"32\"/>\n"
	"<reg name=\"a0\" bitsize=\"32\" type=\"data_ptr\"/>\n"
	"<reg name=\"a1\" bitsize=\"32\" type=\"data_ptr\"/>\n"
	"<reg name=\"a2\" bitsize=\"32\" type=\"data_ptr\"/>\n"
	"<reg name=\"a3\" bitsize=\"32\" type=\"data_ptr\"/>\n"
	"<reg name=\"a4\" bitsize=\"32\" type=\"data_ptr\"/>\n"
	"<reg name=\"a5\" bitsize=\"32\" type=\"data_ptr\"/>\n"
	"<reg name=\"fp\" bitsize=\"32\" type=\"data_ptr\"/>\n"
	"<reg name=\"sp\" bitsize=\"32\" type=\"data_ptr\"/>\n"
	"<reg name=\"ps\" bitsize=\"32\"/>\n"
	"<reg name=\"pc\" bitsize=\"32\" type=\"code_ptr\"/>\n"
	"</feature>\n"
	"</target>\n";

namespace {

pthread_mutex_t state_lock = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t state_cond = PTHREAD_COND_INITIALIZER;

// Guarded by state_lock
bool active = false;
bool shutting_down = false;
bool killed = false;
bool connection_closed = false;
bool reader_started = false;
int listen_fd = -1;
int conn_fd = -1;
pthread_t reader_thread;
std::deque<std::string> packets;
std::string last_reply;

// Set by the reader thread on Ctrl-C, consumed by the CPU thread
std::atomic<bool> interrupt_pending(false);

// CPU thread only
std::set<uae_u32> breakpoints;
// Z1 breakpoints are kept apart from Z0 so clearing a z0 does not drop them
std::set<uae_u32> hw_breakpoints;
bool step_pending = false;
uint8 last_sig = 5;

// Parked threads never return to the CPU, so QuitEmulator() on another thread can exit
void park(void)
{
	for (;;)
		pause();
}

int hexval(int c)
{
	if (c >= '0' && c <= '9') return c - '0';
	if (c >= 'a' && c <= 'f') return c - 'a' + 10;
	if (c >= 'A' && c <= 'F') return c - 'A' + 10;
	return -1;
}

void append_hex(std::string &s, uint32 v, int digits)
{
	static const char kDigits[] = "0123456789abcdef";
	for (int i = digits - 1; i >= 0; i--)
		s.push_back(kDigits[(v >> (4 * i)) & 0xf]);
}

// Reads at most 8 hex digits at s[pos]
bool parse_hex(const std::string &s, size_t &pos, uint32 &out)
{
	uint32 v = 0;
	size_t start = pos;
	while (pos < s.size() && pos - start < 8 && hexval(s[pos]) >= 0) {
		v = (v << 4) | (uint32)hexval(s[pos]);
		pos++;
	}
	if (pos == start)
		return false;
	out = v;
	return true;
}

bool parse_addr_len(const std::string &s, size_t &pos, uint32 &addr, uint32 &len)
{
	if (!parse_hex(s, pos, addr) || pos >= s.size() || s[pos] != ',')
		return false;
	pos++;
	return parse_hex(s, pos, len);
}

// Host pointer for a guest address in RAM (or ROM unless ram_only).
// avail receives the bytes from addr to the end of that region. NULL if unmapped.
uint8 *guest_ptr(uint32 addr, bool ram_only, uint64 &avail)
{
	uint64 a = addr;
	if (a >= RAMBaseMac && a < (uint64)RAMBaseMac + RAMSize) {
		avail = (uint64)RAMBaseMac + RAMSize - a;
		return RAMBaseHost + (a - RAMBaseMac);
	}
	if (!ram_only && a >= ROMBaseMac && a < (uint64)ROMBaseMac + ROMSize) {
		avail = (uint64)ROMBaseMac + ROMSize - a;
		return ROMBaseHost + (a - ROMBaseMac);
	}
	avail = 0;
	return NULL;
}

std::string stop_reply(uint8 sig)
{
	std::string s = "S";
	append_hex(s, sig, 2);
	return s;
}

// Callers hold state_lock
void send_raw_locked(const std::string &data)
{
	if (conn_fd < 0)
		return;
	size_t off = 0;
	while (off < data.size()) {
		ssize_t n = send(conn_fd, data.data() + off, data.size() - off, MSG_NOSIGNAL);
		if (n < 0) {
			if (errno == EINTR)
				continue;
			return;	// Reader thread sees the broken connection and closes it
		}
		off += (size_t)n;
	}
}

void send_packet_locked(const std::string &body)
{
	uint8 sum = 0;
	for (size_t i = 0; i < body.size(); i++)
		sum += (uint8)body[i];
	last_reply = "$" + body + "#";
	append_hex(last_reply, sum, 2);
	send_raw_locked(last_reply);
}

void reply(const std::string &body)
{
	pthread_mutex_lock(&state_lock);
	send_packet_locked(body);
	pthread_mutex_unlock(&state_lock);
}

// Callers hold state_lock. CPU thread only.
void update_flags_locked(void)
{
	if (connection_closed) {
		breakpoints.clear();
		hw_breakpoints.clear();
		step_pending = false;
		interrupt_pending = false;
	}
	if (!breakpoints.empty() || !hw_breakpoints.empty() || step_pending || interrupt_pending)
		SPCFLAGS_SET(SPCFLAG_GDB);
	else
		SPCFLAGS_CLEAR(SPCFLAG_GDB);
}

std::string read_regs(void)
{
	MakeSR();
	std::string s;
	for (int i = 0; i < 16; i++)
		append_hex(s, regs.regs[i], 8);
	append_hex(s, regs.sr, 8);
	append_hex(s, m68k_getpc(), 8);
	return s;
}

// s is the g packet body without the leading 'G'
bool write_regs(const std::string &s)
{
	const int kCount = 18;	// d0-d7, a0-a7, ps, pc
	if (s.size() != kCount * 8)
		return false;
	uint32 v[kCount];
	for (int i = 0; i < kCount; i++) {
		size_t pos = i * 8;
		if (!parse_hex(s, pos, v[i]) || pos != (size_t)(i + 1) * 8)
			return false;
	}
	uint64 avail;
	if (!guest_ptr(v[17], false, avail))
		return false;

	// a7 is the active stack pointer of the mode it was read in. Set it before MakeFromSR()
	// saves it to that mode's slot and loads the slot for the new mode.
	for (int i = 0; i < 16; i++)
		regs.regs[i] = v[i];
	regs.sr = (uae_u16)v[16];
	MakeFromSR();
	m68k_setpc(v[17]);
	return true;
}

// Pn=r: n indexes the g/G register order, r is 8 hex digits in target byte order.
// Rewrites the g image and goes through write_regs() so the a7 and SR handling is shared.
std::string write_reg(const std::string &p)
{
	size_t eq = p.find('=');
	if (eq == std::string::npos || p.size() != eq + 9)
		return "E01";
	size_t pos = 1;
	uint32 n, v;
	if (!parse_hex(p, pos, n) || pos != eq || n >= 18)
		return "E01";
	pos = eq + 1;
	if (!parse_hex(p, pos, v) || pos != p.size())
		return "E01";
	std::string image = read_regs();
	std::string hex;
	append_hex(hex, v, 8);
	image.replace(n * 8, 8, hex);
	return write_regs(image) ? "OK" : "E01";
}

std::string read_mem(const std::string &p)
{
	uint32 addr, len;
	size_t pos = 1;
	if (!parse_addr_len(p, pos, addr, len) || pos != p.size())
		return "E01";
	uint64 avail = 0;
	uint8 *host = guest_ptr(addr, false, avail);
	if (!host && len)
		return "E01";
	uint64 n = std::min<uint64>(len, 256);
	n = std::min(n, avail);
	std::string s;
	for (uint64 i = 0; i < n; i++)
		append_hex(s, host[i], 2);
	return s;
}

std::string write_mem(const std::string &p)
{
	uint32 addr, len;
	size_t pos = 1;
	if (!parse_addr_len(p, pos, addr, len) || pos >= p.size() || p[pos] != ':')
		return "E01";
	pos++;
	if (p.size() - pos != (size_t)len * 2)
		return "E01";
	std::string data;
	for (uint32 i = 0; i < len; i++) {
		int hi = hexval(p[pos + 2 * i]), lo = hexval(p[pos + 2 * i + 1]);
		if (hi < 0 || lo < 0)
			return "E01";
		data.push_back((char)((hi << 4) | lo));
	}
	if (len == 0)
		return "OK";
	uint64 avail = 0;
	uint8 *host = guest_ptr(addr, true, avail);
	if (!host || avail < len)
		return "E01";
	memcpy(host, data.data(), len);
	return "OK";
}

// Z0/z0 and Z1/z1 are PC breakpoints; watchpoint types Z2-Z4 get an empty reply
std::string breakpoint_cmd(const std::string &p)
{
	if (p.size() < 2 || (p[1] != '0' && p[1] != '1'))
		return "";
	std::set<uae_u32> &bps = p[1] == '0' ? breakpoints : hw_breakpoints;
	size_t pos = 2;
	uint32 addr;
	if (pos >= p.size() || p[pos] != ',')
		return "E01";
	pos++;
	if (!parse_hex(p, pos, addr) || pos >= p.size() || p[pos] != ',')
		return "E01";
	uint64 avail;
	if (!guest_ptr(addr, false, avail))
		return "E01";
	if (p[0] == 'Z')
		bps.insert(addr);
	else
		bps.erase(addr);
	return "OK";
}

// Returns true when the CPU should resume
bool resume_cmd(const std::string &p, bool step)
{
	if (step && regs.stopped) {
		reply("S05");
		return false;
	}
	if (p.size() > 1) {
		size_t pos = 1;
		uint32 addr;
		uint64 avail;
		if (!parse_hex(p, pos, addr) || pos != p.size() || !guest_ptr(addr, false, avail)) {
			reply("E01");
			return false;
		}
		m68k_setpc(addr);
	}
	step_pending = step;
	return true;
}

std::string xfer_features(const std::string &p)
{
	const std::string prefix = "qXfer:features:read:target.xml:";
	if (p.compare(0, prefix.size(), prefix) != 0)
		return "";
	size_t pos = prefix.size();
	uint32 off, len;
	if (!parse_addr_len(p, pos, off, len) || pos != p.size())
		return "E01";
	size_t total = sizeof(kTargetXml) - 1;
	if (off >= total)
		return "l";
	// Keep replies under PacketSize=1000
	size_t n = std::min<size_t>(len, 900);
	n = std::min(n, total - off);
	bool last = off + n >= total;
	return std::string(last ? "l" : "m") + std::string(kTargetXml + off, n);
}

void detach(void)
{
	reply("OK");
	pthread_mutex_lock(&state_lock);
	connection_closed = true;
	packets.clear();
	if (conn_fd >= 0)
		shutdown(conn_fd, SHUT_RDWR);
	pthread_cond_broadcast(&state_cond);
	pthread_mutex_unlock(&state_lock);
}

void kill_emulator(void)
{
	pthread_mutex_lock(&state_lock);
	killed = true;
	pthread_mutex_unlock(&state_lock);
	QuitEmulator();
}

// Returns true when the CPU should resume
bool handle_packet(const std::string &p)
{
	char cmd = p.empty() ? '\0' : p[0];
	switch (cmd) {
	case '?':
		reply(stop_reply(last_sig));
		return false;
	case 'g':
		reply(read_regs());
		return false;
	case 'G':
		reply(write_regs(p.substr(1)) ? "OK" : "E01");
		return false;
	case 'P':
		reply(write_reg(p));
		return false;
	case 'm':
		reply(read_mem(p));
		return false;
	case 'M':
		reply(write_mem(p));
		return false;
	case 'Z':
	case 'z':
		reply(breakpoint_cmd(p));
		return false;
	case 'H':
	case 'T':
		reply("OK");
		return false;
	case 'c':
	case 's':
		return resume_cmd(p, cmd == 's');
	case 'D':
		detach();
		return true;
	case 'k':
		kill_emulator();
		return false;
	}

	if (p == "qC")
		reply("QC1");
	else if (p == "qAttached")
		reply("1");
	else if (p == "qfThreadInfo")
		reply("m1");
	else if (p == "qsThreadInfo")
		reply("l");
	else if (p.compare(0, 10, "qSupported") == 0)
		reply("PacketSize=1000;qXfer:features:read+");
	else if (p.compare(0, 14, "qXfer:features") == 0)
		reply(xfer_features(p));
	else
		reply("");	// Unsupported; gdb falls back to g/G/m/M/c/s
	return false;
}

// Blocks until a packet is queued or the connection is gone.
// Returns false when the connection is gone and nothing is queued.
bool next_packet(std::string &out)
{
	pthread_mutex_lock(&state_lock);
	while (packets.empty() && !connection_closed && !shutting_down)
		pthread_cond_wait(&state_cond, &state_lock);
	if (shutting_down) {
		pthread_mutex_unlock(&state_lock);
		park();
	}
	if (packets.empty()) {
		pthread_mutex_unlock(&state_lock);
		return false;
	}
	out = packets.front();
	packets.pop_front();
	// Ctrl-C while halted is ignored
	interrupt_pending = false;
	pthread_mutex_unlock(&state_lock);
	return true;
}

// Processes packets until a resume command or disconnect
void serve(void)
{
	std::string p;
	while (next_packet(p)) {
		if (handle_packet(p))
			return;
	}
}

// CPU thread only
bool at_breakpoint(void)
{
	uae_u32 pc = m68k_getpc();
	return breakpoints.count(pc) || hw_breakpoints.count(pc);
}

// CPU thread only
void halt(uint8 sig)
{
	last_sig = sig;
	reply(stop_reply(sig));
	serve();
	pthread_mutex_lock(&state_lock);
	update_flags_locked();
	pthread_mutex_unlock(&state_lock);
}

std::string unescape(const std::string &raw)
{
	std::string out;
	out.reserve(raw.size());
	for (size_t i = 0; i < raw.size(); i++) {
		if (raw[i] == '}' && i + 1 < raw.size())
			out.push_back((char)(raw[++i] ^ 0x20));
		else
			out.push_back(raw[i]);
	}
	return out;
}

void resend_last_reply(void)
{
	pthread_mutex_lock(&state_lock);
	send_raw_locked(last_reply);
	pthread_mutex_unlock(&state_lock);
}

void interrupt_from_client(void)
{
	pthread_mutex_lock(&state_lock);
	if (conn_fd >= 0 && !connection_closed) {
		interrupt_pending = true;
		SPCFLAGS_SET(SPCFLAG_GDB);
	}
	pthread_mutex_unlock(&state_lock);
}

void finish_packet(const std::string &body, uint8 sum, int hi_c, int lo_c)
{
	int hi = hexval(hi_c), lo = hexval(lo_c);
	pthread_mutex_lock(&state_lock);
	if (hi < 0 || lo < 0 || ((hi << 4) | lo) != sum) {
		send_raw_locked("-");
	} else {
		send_raw_locked("+");
		packets.push_back(unescape(body));
		pthread_cond_broadcast(&state_cond);
	}
	pthread_mutex_unlock(&state_lock);
}

// Only thread that reads the socket. It owns conn_fd's lifetime and never touches
// breakpoints or step state, which belong to the CPU thread.
void *reader_main(void *arg)
{
	int fd = (int)(intptr_t)arg;
	enum { IDLE, BODY, CSUM_HI, CSUM_LO } state = IDLE;
	std::string body;
	uint8 sum = 0;
	int csum_hi = 0;
	unsigned char buf[1024];
	const size_t kMaxPacketBody = 64 * 1024;

	for (;;) {
		ssize_t n = recv(fd, buf, sizeof(buf), 0);
		if (n < 0 && errno == EINTR)
			continue;
		if (n <= 0)
			break;
		for (ssize_t i = 0; i < n; i++) {
			unsigned char c = buf[i];
			switch (state) {
			case IDLE:
				if (c == '$') {
					body.clear();
					sum = 0;
					state = BODY;
				} else if (c == 0x03) {
					interrupt_from_client();
				} else if (c == '-') {
					resend_last_reply();
				}
				break;
			case BODY:
				if (c == '$') {
					body.clear();
					sum = 0;
				} else if (c == '#') {
					state = CSUM_HI;
				} else if (body.size() >= kMaxPacketBody) {
					// Abandon the oversized packet and NAK it, so the body cannot grow without limit
					body.clear();
					state = IDLE;
					pthread_mutex_lock(&state_lock);
					send_raw_locked("-");
					pthread_mutex_unlock(&state_lock);
				} else {
					body.push_back((char)c);
					sum += c;
				}
				break;
			case CSUM_HI:
				csum_hi = c;
				state = CSUM_LO;
				break;
			case CSUM_LO:
				state = IDLE;
				finish_packet(body, sum, csum_hi, c);
				break;
			}
		}
	}

	pthread_mutex_lock(&state_lock);
	close(fd);
	conn_fd = -1;
	connection_closed = true;
	SPCFLAGS_CLEAR(SPCFLAG_GDB);
	pthread_cond_broadcast(&state_cond);
	pthread_mutex_unlock(&state_lock);
	return NULL;
}

}	// namespace

void gdb_stub_start(void)
{
	int32 port = PrefsFindInt32("gdb-port");
	if (port == 0)
		return;
	if (port < 0 || port > 65535) {
		ErrorAlert("gdb-port must be 0 (off) or 1-65535");
		QuitEmulator();
	}

	char msg[256];
	int lfd = socket(AF_INET, SOCK_STREAM, 0);
	if (lfd < 0) {
		snprintf(msg, sizeof(msg), "gdb stub: cannot create socket: %s", strerror(errno));
		ErrorAlert(msg);
		QuitEmulator();
	}
	int one = 1;
	setsockopt(lfd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));

	struct sockaddr_in sa;
	memset(&sa, 0, sizeof(sa));
	sa.sin_family = AF_INET;
	sa.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	sa.sin_port = htons((uint16)port);
	if (bind(lfd, (struct sockaddr *)&sa, sizeof(sa)) < 0 || listen(lfd, 1) < 0) {
		int err = errno;
		close(lfd);
		snprintf(msg, sizeof(msg), "gdb stub: cannot listen on 127.0.0.1:%d: %s", (int)port, strerror(err));
		ErrorAlert(msg);
		QuitEmulator();
	}

	pthread_mutex_lock(&state_lock);
	listen_fd = lfd;
	active = true;
	pthread_mutex_unlock(&state_lock);
	fprintf(stderr, "gdb stub: waiting for gdb on 127.0.0.1:%d\n", (int)port);

	int fd;
	for (;;) {
		fd = accept(lfd, NULL, NULL);
		if (fd >= 0)
			break;
		if (errno == EINTR || errno == ECONNABORTED)
			continue;
		pthread_mutex_lock(&state_lock);
		bool stopping = shutting_down;
		pthread_mutex_unlock(&state_lock);
		if (stopping)
			park();
		snprintf(msg, sizeof(msg), "gdb stub: accept failed: %s", strerror(errno));
		ErrorAlert(msg);
		QuitEmulator();
	}

	pthread_mutex_lock(&state_lock);
	listen_fd = -1;
	close(lfd);
	bool stopping = shutting_down;
	if (!stopping)
		conn_fd = fd;
	pthread_mutex_unlock(&state_lock);
	if (stopping) {
		close(fd);
		park();
	}

	setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one));
	if (pthread_create(&reader_thread, NULL, reader_main, (void *)(intptr_t)fd) != 0) {
		ErrorAlert("gdb stub: cannot start reader thread");
		QuitEmulator();
	}
	pthread_mutex_lock(&state_lock);
	reader_started = true;
	pthread_mutex_unlock(&state_lock);

	// Halted at reset until gdb resumes the CPU
	serve();
	// gdb_stub_check only runs after an instruction, so a breakpoint at the
	// entry PC would be missed; report it before the first instruction runs.
	pthread_mutex_lock(&state_lock);
	bool hit = !connection_closed && !step_pending && at_breakpoint();
	pthread_mutex_unlock(&state_lock);
	if (hit)
		halt(5);
	pthread_mutex_lock(&state_lock);
	update_flags_locked();
	pthread_mutex_unlock(&state_lock);
}

void gdb_stub_check(void)
{
	if (interrupt_pending.exchange(false)) {
		halt(2);	// SIGINT
	} else if (step_pending) {
		step_pending = false;
		halt(5);	// SIGTRAP
	} else if (at_breakpoint()) {
		halt(5);
	}
}

void gdb_stub_poll_interrupt(void)
{
	if (interrupt_pending.exchange(false))
		halt(2);
}

void gdb_stub_shutdown(void)
{
	pthread_mutex_lock(&state_lock);
	if (!active || shutting_down) {
		pthread_mutex_unlock(&state_lock);
		return;
	}
	shutting_down = true;
	if (listen_fd >= 0)
		shutdown(listen_fd, SHUT_RDWR);
	if (conn_fd >= 0) {
		if (!killed && !connection_closed)
			send_packet_locked("W00");
		shutdown(conn_fd, SHUT_RDWR);
	}
	bool join = reader_started;
	reader_started = false;
	pthread_cond_broadcast(&state_cond);
	pthread_mutex_unlock(&state_lock);
	if (join)
		pthread_join(reader_thread, NULL);
}
