/*
 *  imgui_app.cpp - SDL3 window host for the Dear ImGui preferences editor
 */

#include "sysdeps.h"
#include <algorithm>
#include <dirent.h>
#include <limits.h>
#include <memory>
#include <set>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "my_sdl.h"
#include "imgui.h"
#include "imgui_impl_sdl3.h"
#include "imgui_impl_sdlrenderer3.h"
#include "imgui_app.h"

static bool window_close_requested = false;
static std::vector<std::string> dropped_files;

bool imgui_app_close_requested(void)
{
	return window_close_requested;
}

std::vector<std::string> imgui_app_take_drops(void)
{
	std::vector<std::string> out;
	out.swap(dropped_files);
	return out;
}

// Loads a scalable system font, falling back to ImGui's built-in font.
static void load_font(float pixel_size)
{
	ImGuiIO &io = ImGui::GetIO();
	const char *candidates[] = {
		"/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
		"/usr/share/fonts/TTF/DejaVuSans.ttf",
		NULL };
	for (int i = 0; candidates[i]; i++) {
		if (access(candidates[i], R_OK) == 0 && io.Fonts->AddFontFromFileTTF(candidates[i], pixel_size))
			return;
	}
	io.Fonts->AddFontDefault();
}

/*
 *  Window loop
 */

bool imgui_app_run(const char *title, int width, int height, imgui_frame_fn frame, void *user)
{
	window_close_requested = false;
	if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) {
		printf("ERROR: SDL video init failed: %s\n", SDL_GetError());
		return false;
	}

	SDL_Window *window = SDL_CreateWindow(title, width, height, SDL_WINDOW_RESIZABLE);
	if (!window) {
		printf("ERROR: cannot create settings window: %s\n", SDL_GetError());
		return false;
	}
	SDL_Renderer *renderer = SDL_CreateRenderer(window, NULL);
	if (!renderer) {
		printf("ERROR: cannot create renderer: %s\n", SDL_GetError());
		SDL_DestroyWindow(window);
		return false;
	}
	SDL_SetRenderVSync(renderer, 1);

	IMGUI_CHECKVERSION();
	ImGui::CreateContext();
	ImGuiIO &io = ImGui::GetIO();
	io.IniFilename = NULL;		// Do not write imgui.ini

	float scale = SDL_GetWindowDisplayScale(window);
	if (scale <= 0.0f)
		scale = 1.0f;
	ImGui::StyleColorsDark();
	ImGui::GetStyle().ScaleAllSizes(scale);
	load_font(15.0f * scale);

	ImGui_ImplSDL3_InitForSDLRenderer(window, renderer);
	ImGui_ImplSDLRenderer3_Init(renderer);

	bool keep_running = true;
	while (keep_running) {
		SDL_Event event;
		if (SDL_WaitEventTimeout(&event, 16)) {
			do {
				ImGui_ImplSDL3_ProcessEvent(&event);
				switch (event.type) {
				case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
					// Other windows (the extra screens' test patterns) do not close this one
					if (event.window.windowID != SDL_GetWindowID(window))
						break;
					[[fallthrough]];
				case SDL_EVENT_QUIT:
					window_close_requested = true;
					keep_running = false;
					break;
				case SDL_EVENT_DROP_FILE:
					if (event.drop.data)
						dropped_files.push_back(event.drop.data);
					break;
				}
			} while (SDL_PollEvent(&event));
		}
		if (!keep_running)
			break;

		ImGui_ImplSDLRenderer3_NewFrame();
		ImGui_ImplSDL3_NewFrame();
		ImGui::NewFrame();
		keep_running = frame(user);
		ImGui::Render();

		SDL_SetRenderDrawColor(renderer, 0x1e, 0x1e, 0x1e, 0xff);
		SDL_RenderClear(renderer);
		ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), renderer);
		SDL_RenderPresent(renderer);
	}

	ImGui_ImplSDLRenderer3_Shutdown();
	ImGui_ImplSDL3_Shutdown();
	ImGui::DestroyContext();
	SDL_DestroyRenderer(renderer);
	SDL_DestroyWindow(window);
	return true;
}

/*
 *  Modal popups
 */

struct modal_t {
	std::string id;
	std::function<bool()> body;
	bool opened;
};

static std::vector<modal_t> modals;
static int modal_serial = 0;

void imgui_modal_open(const char *title, std::function<bool()> body)
{
	modal_t m;
	m.id = std::string(title) + "###modal" + std::to_string(modal_serial++);
	m.body = body;
	m.opened = false;
	modals.push_back(m);
}

int imgui_modal_count(void)
{
	return (int)modals.size();
}

void imgui_modals_draw(void)
{
	if (modals.empty())
		return;
	std::string id = modals.front().id;
	if (!modals.front().opened) {
		ImGui::OpenPopup(id.c_str());
		modals.front().opened = true;
	}
	ImVec2 centre = ImGui::GetMainViewport()->GetCenter();
	ImGui::SetNextWindowPos(centre, ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
	bool open = true;
	bool done = false;
	if (ImGui::BeginPopupModal(id.c_str(), &open, ImGuiWindowFlags_AlwaysAutoResize)) {
		std::function<bool()> body = modals.front().body;
		done = body();
		if (done || !open)
			ImGui::CloseCurrentPopup();
		ImGui::EndPopup();
	}
	// Closed with the title bar's X, ImGui closes the popup itself and BeginPopupModal
	// returns false, so drop it here too, or it blocks every modal queued after it
	if (done || !open || !ImGui::IsPopupOpen(id.c_str())) {
		for (size_t i = 0; i < modals.size(); i++) {
			if (modals[i].id == id) {
				modals.erase(modals.begin() + i);
				break;
			}
		}
	}
}

void imgui_message_box(const char *title, const char *text, const char *button)
{
	std::string msg = text;
	std::string label = button;
	imgui_modal_open(title, [msg, label]() {
		ImGui::PushTextWrapPos(ImGui::GetFontSize() * 30.0f);
		ImGui::TextWrapped("%s", msg.c_str());
		ImGui::PopTextWrapPos();
		ImGui::Spacing();
		bool closed = false;
		if (ImGui::Button(label.c_str(), ImVec2(120, 0)))
			closed = true;
		if (ImGui::IsKeyPressed(ImGuiKey_Escape) || ImGui::IsKeyPressed(ImGuiKey_Enter))
			closed = true;
		return closed;
	});
}

/*
 *  File browser
 */

namespace {

struct entry_t {
	std::string name;
	bool is_dir;
	bool is_device;		// block device (only listed with show_devices)
	uint64_t size;
};

struct browse_t {
	imgui_browse_mode mode;
	std::string dir;
	std::string selected;		// full path of the highlighted entry
	bool multiple;				// Ctrl+click and Shift+click pick several entries
	std::set<std::string> picked;	// their full paths, when multiple
	size_t anchor;				// entry a Shift+click range starts from
	std::string name;			// file name typed for save mode
	std::string accept_label;
	std::function<void(const std::string &)> on_accept;
	std::vector<entry_t> entries;
	bool dirty;
	bool device_option;			// offer "Show device files"
	bool show_devices;			// list block devices too
	std::string dir_before_devices;	// folder to go back to when show_devices is cleared
	char path_buf[1024];
	char name_buf[256];
};

std::string join_path(const std::string &dir, const std::string &name)
{
	if (!dir.empty() && dir[dir.size() - 1] == '/')
		return dir + name;
	return dir + "/" + name;
}

std::string parent_path(const std::string &dir)
{
	size_t slash = dir.find_last_of('/');
	if (slash == std::string::npos || slash == 0)
		return "/";
	return dir.substr(0, slash);
}

void read_directory(browse_t *b)
{
	b->entries.clear();
	b->picked.clear();
	b->anchor = 0;
	b->dirty = false;
	DIR *d = opendir(b->dir.c_str());
	if (!d)
		return;
	struct dirent *de;
	while ((de = readdir(d)) != NULL) {
		if (strcmp(de->d_name, ".") == 0 || strcmp(de->d_name, "..") == 0)
			continue;
		entry_t e;
		e.name = de->d_name;
		struct stat st;
		std::string full = join_path(b->dir, e.name);
		if (stat(full.c_str(), &st) != 0)
			continue;
		e.is_dir = S_ISDIR(st.st_mode);
		e.is_device = S_ISBLK(st.st_mode);
		e.size = (uint64_t)st.st_size;
		if (e.is_dir || S_ISREG(st.st_mode) || (e.is_device && b->show_devices))
			b->entries.push_back(e);
	}
	closedir(d);
	std::sort(b->entries.begin(), b->entries.end(), [](const entry_t &a, const entry_t &c) {
		if (a.is_dir != c.is_dir)
			return a.is_dir;
		return a.name < c.name;
	});
}

} // namespace

std::string imgui_format_size(uint64_t bytes)
{
	char buf[64];
	const char *units[] = { "bytes", "KiB", "MiB", "GiB", "TiB" };
	double v = (double)bytes;
	int u = 0;
	while (v >= 1024.0 && u < 4) {
		v /= 1024.0;
		u++;
	}
	if (u == 0)
		snprintf(buf, sizeof buf, "%llu bytes", (unsigned long long)bytes);
	else
		snprintf(buf, sizeof buf, "%.1f %s", v, units[u]);
	return buf;
}

namespace {

// Whether an entry can be one of several picks: files when opening, folders when selecting folders
static bool pickable(const browse_t *b, const entry_t &e)
{
	return e.is_dir == (b->mode == IMGUI_BROWSE_SELECT_FOLDER);
}

// Updates the picks for a click on entry i
static void pick_entry(browse_t *b, size_t i)
{
	bool ctrl = ImGui::GetIO().KeyCtrl, shift = ImGui::GetIO().KeyShift;
	if (!ctrl)
		b->picked.clear();
	if (shift) {
		for (size_t j = std::min(i, b->anchor); j <= std::max(i, b->anchor); j++)
			if (pickable(b, b->entries[j]))
				b->picked.insert(join_path(b->dir, b->entries[j].name));
		return;
	}
	b->anchor = i;
	if (!pickable(b, b->entries[i]))
		return;
	std::string full = join_path(b->dir, b->entries[i].name);
	if (!b->picked.erase(full))
		b->picked.insert(full);
}

// Draws the browser contents. Returns true when the dialog closes.
bool draw_browser(browse_t *b)
{
	if (b->dirty)
		read_directory(b);

	ImGui::SetNextItemWidth(520);
	if (ImGui::InputText("Folder", b->path_buf, sizeof b->path_buf, ImGuiInputTextFlags_EnterReturnsTrue)) {
		struct stat st;
		if (stat(b->path_buf, &st) == 0 && S_ISDIR(st.st_mode)) {
			b->dir = b->path_buf;
			b->selected.clear();
			b->dirty = true;
		}
	}
	if (ImGui::Button("Up")) {
		b->dir = parent_path(b->dir);
		strncpy(b->path_buf, b->dir.c_str(), sizeof b->path_buf - 1);
		b->selected.clear();
		b->dirty = true;
	}
	if (b->device_option) {
		ImGui::SameLine();
		if (ImGui::Checkbox("Show device files", &b->show_devices)) {
			// Drives are best picked by their stable /dev/disk/by-id name, so go there
			if (b->show_devices) {
				b->dir_before_devices = b->dir;
				struct stat st;
				b->dir = (stat("/dev/disk/by-id", &st) == 0 && S_ISDIR(st.st_mode)) ? "/dev/disk/by-id" : "/dev";
			} else if (!b->dir_before_devices.empty())
				b->dir = b->dir_before_devices;
			strncpy(b->path_buf, b->dir.c_str(), sizeof b->path_buf - 1);
			b->selected.clear();
			b->dirty = true;
		}
	}

	if (ImGui::BeginChild("browse-list", ImVec2(520, 320), ImGuiChildFlags_Borders)) {
		for (size_t i = 0; i < b->entries.size(); i++) {
			const entry_t &e = b->entries[i];
			std::string full = join_path(b->dir, e.name);
			std::string label = e.is_dir ? e.name + "/" : e.name;
			if (e.is_device)
				label += "    device";
			else if (!e.is_dir)
				label += "    " + imgui_format_size(e.size);
			label += "###" + full;
			bool is_selected = b->multiple ? b->picked.count(full) != 0 : b->selected == full;
			if (ImGui::Selectable(label.c_str(), is_selected, ImGuiSelectableFlags_AllowDoubleClick)) {
				bool modified = b->multiple && (ImGui::GetIO().KeyCtrl || ImGui::GetIO().KeyShift);
				bool double_clicked = !modified && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left);
				if (b->multiple)
					pick_entry(b, i);
				if (e.is_dir && double_clicked) {
					b->dir = full;
					strncpy(b->path_buf, full.c_str(), sizeof b->path_buf - 1);
					b->selected.clear();
					b->dirty = true;
				} else {
					b->selected = full;
					b->name = e.name;
					strncpy(b->name_buf, e.name.c_str(), sizeof b->name_buf - 1);
					if (!e.is_dir && double_clicked && b->mode == IMGUI_BROWSE_OPEN_FILE) {
						b->on_accept(full);
						ImGui::EndChild();
						return true;
					}
				}
			}
		}
	}
	ImGui::EndChild();

	if (b->mode == IMGUI_BROWSE_SAVE_FILE) {
		ImGui::SetNextItemWidth(520);
		if (ImGui::InputText("File name", b->name_buf, sizeof b->name_buf))
			b->name = b->name_buf;
	}

	bool can_accept = false;
	std::string result;
	switch (b->mode) {
	case IMGUI_BROWSE_OPEN_FILE:
		can_accept = b->multiple ? !b->picked.empty() : !b->selected.empty() && !b->name.empty();
		result = b->selected;
		break;
	case IMGUI_BROWSE_SELECT_FOLDER:
		can_accept = true;
		result = b->selected.empty() ? b->dir : b->selected;
		break;
	case IMGUI_BROWSE_SAVE_FILE:
		can_accept = !b->name.empty();
		result = join_path(b->dir, b->name);
		break;
	}

	ImGui::BeginDisabled(!can_accept);
	bool accepted = ImGui::Button(b->accept_label.c_str(), ImVec2(120, 0));
	ImGui::EndDisabled();
	ImGui::SameLine();
	bool cancelled = ImGui::Button("Cancel", ImVec2(120, 0));

	if (accepted && can_accept) {
		// Several picks go one at a time, in the order listed. No folder picked means this one.
		if (b->multiple && !b->picked.empty()) {
			for (const entry_t &e : b->entries) {
				std::string full = join_path(b->dir, e.name);
				if (b->picked.count(full))
					b->on_accept(full);
			}
		} else
			b->on_accept(b->multiple ? b->dir : result);
		return true;
	}
	return cancelled;
}

} // namespace

void imgui_browse_open(imgui_browse_mode mode, const char *title, const char *start_path,
                       const char *accept_label, std::function<void(const std::string &)> on_accept,
                       bool device_option, bool multiple)
{
	std::shared_ptr<browse_t> b = std::make_shared<browse_t>();
	b->mode = mode;
	b->multiple = multiple;
	b->anchor = 0;
	b->accept_label = accept_label;
	b->on_accept = on_accept;
	b->dirty = true;
	b->device_option = device_option;
	b->show_devices = false;
	b->name_buf[0] = 0;
	b->path_buf[0] = 0;

	std::string start = start_path ? start_path : "";
	struct stat st;
	if (!start.empty() && stat(start.c_str(), &st) == 0) {
		if (S_ISDIR(st.st_mode)) {
			b->dir = start;
		} else {
			b->dir = parent_path(start);
			b->selected = start;
			b->name = start.substr(start.find_last_of('/') + 1);
			strncpy(b->name_buf, b->name.c_str(), sizeof b->name_buf - 1);
		}
	} else {
		char cwd[PATH_MAX];
		b->dir = getcwd(cwd, sizeof cwd) ? cwd : "/";
	}
	strncpy(b->path_buf, b->dir.c_str(), sizeof b->path_buf - 1);

	imgui_modal_open(title, [b]() { return draw_browser(b.get()); });
}
