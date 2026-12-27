/*
 *  imgui_app.h - SDL3 window host for the Dear ImGui preferences editor
 *
 *  Modal dialogs are queued and drawn by imgui_modals_draw(), which the
 *  frame callback must call once per frame.
 */

#ifndef IMGUI_APP_H
#define IMGUI_APP_H

#include <functional>
#include <string>
#include <vector>

// Draws one frame. Return false to leave the loop.
typedef bool (*imgui_frame_fn)(void *user);

// Opens a window and runs the ImGui loop until frame() returns false or the
// window is closed. Returns false if the window could not be created.
bool imgui_app_run(const char *title, int width, int height, imgui_frame_fn frame, void *user);

// True once the window's close button has been used during imgui_app_run().
bool imgui_app_close_requested(void);

// Files dropped on the window since the last call.
std::vector<std::string> imgui_app_take_drops(void);

// Queues a modal popup. body() draws its contents and returns true to close.
void imgui_modal_open(const char *title, std::function<bool()> body);

// Draws the front modal, if any. Call once per frame from the frame callback.
void imgui_modals_draw(void);

// Number of queued or open modals.
int imgui_modal_count(void);

// Queues a modal with a text message and one button.
void imgui_message_box(const char *title, const char *text, const char *button);

// Human-readable size, such as "64.0 MiB".
std::string imgui_format_size(uint64_t bytes);

// Queues a modal file browser. on_accept receives the chosen path.
enum imgui_browse_mode {
	IMGUI_BROWSE_OPEN_FILE,
	IMGUI_BROWSE_SELECT_FOLDER,
	IMGUI_BROWSE_SAVE_FILE
};
// device_option: offer a "Show device files" checkbox that also lists block devices
// (disks, floppy and CD drives), for picking a drive rather than an image file.
// multiple: Ctrl+click and Shift+click pick several files (or folders), and on_accept
// is called once for each.
void imgui_browse_open(imgui_browse_mode mode, const char *title, const char *start_path,
                       const char *accept_label, std::function<void(const std::string &)> on_accept,
                       bool device_option = false, bool multiple = false);

#endif
