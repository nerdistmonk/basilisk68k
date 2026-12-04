// vptr: a virtual pointer for headless sway that lasts while it runs (swaymsg seat cursor
// gives the seat no pointer). Reads lines from stdin: "abs X Y" on 1280x1024, "down", "up".
// Built by cliprun.sh.
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <wayland-client.h>
#include "wlr-virtual-pointer-unstable-v1.h"
static struct zwlr_virtual_pointer_manager_v1 *mgr;
static struct wl_seat *seat;
static void reg_add(void *d, struct wl_registry *r, uint32_t n, const char *i, uint32_t v) {
	(void)d; (void)v;
	if (!strcmp(i, zwlr_virtual_pointer_manager_v1_interface.name)) mgr = wl_registry_bind(r, n, &zwlr_virtual_pointer_manager_v1_interface, 1);
	else if (!strcmp(i, wl_seat_interface.name) && !seat) seat = wl_registry_bind(r, n, &wl_seat_interface, 1);
}
static void reg_rm(void *d, struct wl_registry *r, uint32_t n) { (void)d; (void)r; (void)n; }
static const struct wl_registry_listener rl = { reg_add, reg_rm };
static uint32_t ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000 + t.tv_nsec / 1000000; }
int main(void) {
	struct wl_display *dpy = wl_display_connect(NULL);
	if (!dpy) { perror("connect"); return 1; }
	struct wl_registry *reg = wl_display_get_registry(dpy);
	wl_registry_add_listener(reg, &rl, NULL);
	wl_display_roundtrip(dpy);
	if (!mgr) { fprintf(stderr, "no virtual pointer manager\n"); return 1; }
	struct zwlr_virtual_pointer_v1 *p = zwlr_virtual_pointer_manager_v1_create_virtual_pointer(mgr, seat);
	wl_display_roundtrip(dpy);
	printf("ready\n"); fflush(stdout);
	char line[128]; unsigned x, y;
	while (fgets(line, sizeof line, stdin)) {
		if (sscanf(line, "abs %u %u", &x, &y) == 2) zwlr_virtual_pointer_v1_motion_absolute(p, ms(), x, y, 1280, 1024);
		else if (!strncmp(line, "down", 4)) zwlr_virtual_pointer_v1_button(p, ms(), 0x110, 1);
		else if (!strncmp(line, "up", 2)) zwlr_virtual_pointer_v1_button(p, ms(), 0x110, 0);
		else continue;
		zwlr_virtual_pointer_v1_frame(p);
		wl_display_roundtrip(dpy);
	}
	zwlr_virtual_pointer_v1_destroy(p);
	wl_display_roundtrip(dpy);
	return 0;
}
