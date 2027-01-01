/*
 *  slirp_glue.h - Glue between the Ethernet code and libslirp
 *
 *  Basilisk68k (C) nerdistmonk (R.Shaklfrd) and Claude
 */

#ifndef SLIRP_GLUE_H
#define SLIRP_GLUE_H

#include <cstdint>
#include <string>
#include <vector>

// Records on the slirp pipes are a native-endian uint32 length followed by the frame.
const int SLIRP_FRAME_MIN = 14;
const int SLIRP_FRAME_MAX = 1516;

bool slirp_glue_init(int output_fd, const std::vector<std::string> &host_domains);
bool slirp_glue_add_hostfwd(bool is_udp, uint32_t host_addr_nbo, uint16_t host_port, uint32_t guest_addr_nbo, uint16_t guest_port);
void slirp_glue_run(int input_fd);
void slirp_glue_exit();

#endif
