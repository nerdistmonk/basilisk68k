/*
 *  slirp_glue.cpp - Glue between the Ethernet code and libslirp
 *
 *  Basilisk68k (C) nerdistmonk (R.Shaklfrd) and Claude
 *
 *  libslirp runs on the slirp thread (slirp_glue_run). Frames from the guest
 *  come in on the input pipe; frames for the guest go out on the output pipe.
 *  Each record is written with one write() so the reader can find boundaries.
 *
 *  DNS queries for host_domain names are answered here from the host resolver
 *  instead of being passed to libslirp.
 */

#include "slirp_glue.h"

#include "../libslirp/src/libslirp.h"

#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cerrno>
#include <climits>
#include <cstdio>
#include <cstring>
#include <ctime>

namespace {

Slirp *slirp = nullptr;
// libslirp keeps a pointer to this table for the life of the instance, so it cannot be a local.
SlirpCb slirp_callbacks;
int output_fd = -1;
std::atomic<bool> notify_pending{false};
std::vector<std::string> dns_suffixes;
std::vector<struct pollfd> pollfds;

const uint8_t kVirtualDns[4] = {10, 0, 2, 3};

uint16_t be16(const uint8_t *p)
{
	return (uint16_t)((p[0] << 8) | p[1]);
}

void put16(uint8_t *p, uint16_t v)
{
	p[0] = (uint8_t)(v >> 8);
	p[1] = (uint8_t)v;
}

void put32(uint8_t *p, uint32_t v)
{
	put16(p, (uint16_t)(v >> 16));
	put16(p + 2, (uint16_t)v);
}

uint32_t csum_add(const uint8_t *p, size_t n, uint32_t sum)
{
	for (size_t i = 0; i + 1 < n; i += 2)
		sum += be16(p + i);
	if (n & 1)
		sum += p[n - 1] << 8;
	return sum;
}

uint16_t csum_finish(uint32_t sum)
{
	while (sum >> 16)
		sum = (sum & 0xffff) + (sum >> 16);
	return (uint16_t)~sum;
}

bool read_full(int fd, void *buf, size_t n)
{
	uint8_t *p = static_cast<uint8_t *>(buf);
	while (n > 0) {
		ssize_t r = read(fd, p, n);
		if (r < 0 && errno == EINTR)
			continue;
		if (r <= 0)
			return false;
		p += r;
		n -= r;
	}
	return true;
}

bool write_full(int fd, const uint8_t *buf, size_t n)
{
	while (n > 0) {
		ssize_t w = write(fd, buf, n);
		if (w < 0 && errno == EINTR)
			continue;
		if (w <= 0)
			return false;
		buf += w;
		n -= w;
	}
	return true;
}

void emit_frame(const uint8_t *frame, size_t len)
{
	uint8_t rec[sizeof(uint32_t) + SLIRP_FRAME_MAX];
	uint32_t l = (uint32_t)len;
	memcpy(rec, &l, sizeof l);
	memcpy(rec + sizeof l, frame, len);
	write_full(output_fd, rec, sizeof l + len);
}

bool receive_frame(int fd, uint8_t *frame, size_t &len)
{
	uint32_t l;
	if (!read_full(fd, &l, sizeof l))
		return false;
	if (l < (uint32_t)SLIRP_FRAME_MIN || l > (uint32_t)SLIRP_FRAME_MAX) {
		fprintf(stderr, "slirp: bad frame length %u from emulator\n", l);
		return false;
	}
	len = l;
	return read_full(fd, frame, len);
}

bool have_nameserver()
{
	FILE *f = fopen("/etc/resolv.conf", "r");
	if (!f)
		return false;
	bool found = false;
	char line[512], addr[257];
	while (!found && fgets(line, sizeof line, f)) {
		struct in_addr a;
		if (sscanf(line, "nameserver%*[ \t]%256s", addr) == 1 && inet_aton(addr, &a))
			found = true;
	}
	fclose(f);
	return found;
}

slirp_ssize_t cb_send_packet(const void *pkt, size_t pkt_len, void *)
{
	if (pkt_len >= (size_t)SLIRP_FRAME_MIN && pkt_len <= (size_t)SLIRP_FRAME_MAX)
		emit_frame(static_cast<const uint8_t *>(pkt), pkt_len);
	return (slirp_ssize_t)pkt_len;
}

void cb_guest_error(const char *msg, void *)
{
	fprintf(stderr, "slirp: %s\n", msg);
}

int64_t cb_clock_get_ns(void *)
{
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (int64_t)ts.tv_sec * 1000000000 + ts.tv_nsec;
}

void cb_notify(void *)
{
	notify_pending = true;
}

// libslirp v6 falls back to the deprecated register_poll_fd when these are NULL and
// crashes. The poll set is rebuilt each pass via slirp_pollfds_fill_socket, so no-ops are correct.
void cb_register_poll_socket(slirp_os_socket, void *)
{
}

void cb_unregister_poll_socket(slirp_os_socket, void *)
{
}

int cb_add_pollfd(slirp_os_socket fd, int events, void *)
{
	short ev = 0;
	if (events & SLIRP_POLL_IN)
		ev |= POLLIN;
	if (events & SLIRP_POLL_OUT)
		ev |= POLLOUT;
	if (events & SLIRP_POLL_PRI)
		ev |= POLLPRI;
	struct pollfd pfd = {fd, ev, 0};
	pollfds.push_back(pfd);
	return (int)pollfds.size() - 1;
}

int cb_get_revents(int idx, void *)
{
	short r = pollfds[idx].revents;
	int ev = 0;
	if (r & POLLIN)
		ev |= SLIRP_POLL_IN;
	if (r & POLLOUT)
		ev |= SLIRP_POLL_OUT;
	if (r & POLLPRI)
		ev |= SLIRP_POLL_PRI;
	if (r & (POLLERR | POLLNVAL))
		ev |= SLIRP_POLL_ERR;
	if (r & POLLHUP)
		ev |= SLIRP_POLL_HUP;
	return ev;
}

bool name_matches_domain(const std::string &name)
{
	for (const std::string &sfx : dns_suffixes) {
		size_t sl = sfx.size();
		if (name.size() > sl && name.compare(name.size() - sl, sl, sfx) == 0)
			return true;
		if (name == sfx.substr(1))
			return true;
	}
	return false;
}

// Answers an A query for a host_domain name from the host resolver.
// Returns false when the frame is not such a query, so the caller forwards it to libslirp.
bool answer_host_domain_query(const uint8_t *frame, size_t len)
{
	if (dns_suffixes.empty() || len < 54)
		return false;
	if (be16(frame + 12) != 0x0800)
		return false;

	const uint8_t *ip = frame + 14;
	size_t ip_avail = len - 14;
	size_t ihl = (ip[0] & 0x0f) * 4;
	size_t total = be16(ip + 2);
	if ((ip[0] >> 4) != 4 || ihl < 20 || total < ihl || total > ip_avail)
		return false;
	if (ip[9] != 17 || (be16(ip + 6) & 0x3fff) || memcmp(ip + 16, kVirtualDns, 4) != 0)
		return false;

	const uint8_t *udp = ip + ihl;
	size_t udp_avail = total - ihl;
	if (udp_avail < 8)
		return false;
	size_t udp_len = be16(udp + 4);
	if (udp_len < 8 || udp_len > udp_avail || be16(udp + 2) != 53)
		return false;

	const uint8_t *dns = udp + 8;
	size_t dns_len = udp_len - 8;
	if (dns_len < 12 || (be16(dns + 2) & 0x8000) || be16(dns + 4) != 1 ||
	    be16(dns + 6) != 0 || be16(dns + 8) != 0 || be16(dns + 10) != 0)
		return false;

	std::string name;
	size_t off = 12;
	for (;;) {
		if (off >= dns_len)
			return false;
		size_t l = dns[off];
		if (l == 0) {
			off++;
			break;
		}
		if (l > 63 || off + 1 + l > dns_len)
			return false;
		const uint8_t *label = dns + off + 1;
		if (memchr(label, 0, l))
			return false;
		name.append(reinterpret_cast<const char *>(label), l);
		name.push_back('.');
		off += 1 + l;
	}
	size_t qname_len = off - 12;
	if (qname_len > 255 || off + 4 > dns_len)
		return false;
	if (be16(dns + off) != 1 || be16(dns + off + 2) != 1)
		return false;
	if (!name_matches_domain(name))
		return false;

	std::vector<uint32_t> addrs;
	struct addrinfo hints = {};
	hints.ai_family = AF_INET;
	hints.ai_socktype = SOCK_STREAM;
	struct addrinfo *res = nullptr;
	// The DNS name ends with a dot, but glibc's /etc/hosts lookup only matches without it.
	std::string host = name;
	if (!host.empty() && host.back() == '.')
		host.pop_back();
	if (getaddrinfo(host.c_str(), nullptr, &hints, &res) == 0) {
		for (struct addrinfo *ai = res; ai; ai = ai->ai_next)
			addrs.push_back(reinterpret_cast<const struct sockaddr_in *>(ai->ai_addr)->sin_addr.s_addr);
		freeaddrinfo(res);
	}

	const size_t qsize = qname_len + 4;
	const size_t rr_size = qname_len + 14;
	const size_t max_answers = (1472 - 12 - qsize) / rr_size;
	bool truncated = addrs.size() > max_answers;
	if (truncated)
		addrs.resize(max_answers);
	const size_t dns_out_len = 12 + qsize + addrs.size() * rr_size;

	uint8_t out[SLIRP_FRAME_MAX];
	memcpy(out, frame + 6, 6);
	memcpy(out + 6, frame, 6);
	put16(out + 12, 0x0800);

	uint8_t *ip_o = out + 14;
	ip_o[0] = 0x45;
	ip_o[1] = 0;
	put16(ip_o + 2, (uint16_t)(20 + 8 + dns_out_len));
	put16(ip_o + 4, 0);
	put16(ip_o + 6, 0x4000);
	ip_o[8] = 64;
	ip_o[9] = 17;
	put16(ip_o + 10, 0);
	memcpy(ip_o + 12, kVirtualDns, 4);
	memcpy(ip_o + 16, ip + 12, 4);
	put16(ip_o + 10, csum_finish(csum_add(ip_o, 20, 0)));

	uint8_t *udp_o = ip_o + 20;
	put16(udp_o, be16(udp + 2));
	put16(udp_o + 2, be16(udp));
	put16(udp_o + 4, (uint16_t)(8 + dns_out_len));
	put16(udp_o + 6, 0);

	uint8_t *d = udp_o + 8;
	memcpy(d, dns, 2);
	put16(d + 2, (uint16_t)(0x8000 | (be16(dns + 2) & 0x7900) | (truncated ? 0x0200 : 0)));
	put16(d + 4, 1);
	put16(d + 6, (uint16_t)addrs.size());
	put16(d + 8, 0);
	put16(d + 10, 0);
	memcpy(d + 12, dns + 12, qsize);
	uint8_t *rr = d + 12 + qsize;
	for (uint32_t a : addrs) {
		memcpy(rr, dns + 12, qname_len);
		uint8_t *f = rr + qname_len;
		put16(f, 1);
		put16(f + 2, 1);
		put32(f + 4, 60);
		put16(f + 8, 4);
		memcpy(f + 10, &a, 4);
		rr += rr_size;
	}

	uint8_t pseudo[12];
	memcpy(pseudo, ip_o + 12, 8);
	pseudo[8] = 0;
	pseudo[9] = 17;
	put16(pseudo + 10, (uint16_t)(8 + dns_out_len));
	uint16_t csum = csum_finish(csum_add(udp_o, 8 + dns_out_len, csum_add(pseudo, 12, 0)));
	put16(udp_o + 6, csum ? csum : 0xffff);

	emit_frame(out, 42 + dns_out_len);
	return true;
}

} // namespace

bool slirp_glue_init(int fd, const std::vector<std::string> &host_domains)
{
	output_fd = fd;
	if (!have_nameserver())
		return false;

	dns_suffixes.clear();
	for (const std::string &d : host_domains) {
		std::string s;
		for (char c : d)
			s.push_back((char)tolower((unsigned char)c));
		if (s.empty())
			continue;
		if (s[0] != '.')
			s.insert(0, 1, '.');
		if (s.back() != '.')
			s.push_back('.');
		dns_suffixes.push_back(s);
	}

	SlirpConfig cfg;
	memset(&cfg, 0, sizeof cfg);
	cfg.version = 6;
	cfg.in_enabled = true;
	inet_aton("10.0.2.0", &cfg.vnetwork);
	inet_aton("255.255.255.0", &cfg.vnetmask);
	inet_aton("10.0.2.2", &cfg.vhost);
	inet_aton("10.0.2.15", &cfg.vdhcp_start);
	inet_aton("10.0.2.3", &cfg.vnameserver);

	memset(&slirp_callbacks, 0, sizeof slirp_callbacks);
	slirp_callbacks.send_packet = cb_send_packet;
	slirp_callbacks.guest_error = cb_guest_error;
	slirp_callbacks.clock_get_ns = cb_clock_get_ns;
	slirp_callbacks.notify = cb_notify;
	slirp_callbacks.register_poll_socket = cb_register_poll_socket;
	slirp_callbacks.unregister_poll_socket = cb_unregister_poll_socket;

	slirp = slirp_new(&cfg, &slirp_callbacks, nullptr);
	if (!slirp)
		fprintf(stderr, "slirp: slirp_new failed\n");
	return slirp != nullptr;
}

void slirp_glue_exit()
{
	if (slirp)
		slirp_cleanup(slirp);
	slirp = nullptr;
	output_fd = -1;
	dns_suffixes.clear();
	pollfds.clear();
	notify_pending = false;
}

bool slirp_glue_add_hostfwd(bool is_udp, uint32_t host_addr_nbo, uint16_t host_port, uint32_t guest_addr_nbo, uint16_t guest_port)
{
	if (!slirp)
		return false;
	struct in_addr host_addr;
	host_addr.s_addr = host_addr_nbo;
	struct in_addr guest_addr;
	guest_addr.s_addr = guest_addr_nbo;
	return slirp_add_hostfwd(slirp, is_udp, host_addr, host_port, guest_addr, guest_port) == 0;
}

void slirp_glue_run(int input_fd)
{
	if (!slirp)
		return;

	uint8_t frame[SLIRP_FRAME_MAX];
	for (;;) {
		struct pollfd in = {input_fd, POLLIN, 0};
		pollfds.assign(1, in);

		uint32_t timeout = UINT32_MAX;
		slirp_pollfds_fill_socket(slirp, &timeout, cb_add_pollfd, nullptr);
		if (notify_pending.exchange(false))
			timeout = 0;
		int ms = timeout == UINT32_MAX ? -1 : (int)std::min<uint32_t>(timeout, INT_MAX);

		int n = poll(pollfds.data(), pollfds.size(), ms);
		if (n < 0 && errno == EINTR)
			continue;
		bool select_error = n < 0;

		if (!select_error) {
			short ev = pollfds[0].revents;
			if (ev & POLLIN) {
				size_t len;
				if (!receive_frame(input_fd, frame, len))
					return;
				if (!answer_host_domain_query(frame, len))
					slirp_input(slirp, frame, (int)len);
			} else if (ev & (POLLHUP | POLLERR | POLLNVAL)) {
				return;
			}
		}

		slirp_pollfds_poll(slirp, select_error, cb_get_revents, nullptr);
	}
}
