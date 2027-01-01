/*
 *  extfs_desktop.cpp - Desktop database of a shared folder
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

/*
 *  File format, numbers big-endian:
 *    "B68KDT01"
 *    records, each starting with a tag byte:
 *      'I' creator(4) type(4) icon_type(1) size(2) data
 *      'A' creator(4) path_length(2) path
 *      'C' path_length(2) path size(1) text
 *      'E' (end)
 */

#include "extfs_desktop.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static const char MAGIC[] = "B68KDT01";
static const size_t MAGIC_SIZE = 8;
static const size_t MAX_FILE = 64 * 1024 * 1024;

void DesktopDB::clear()
{
	dirty = dirty || !icons.empty() || !apps.empty() || !comments.empty();
	icons.clear();
	apps.clear();
	comments.clear();
}

bool DesktopDB::remove_file()
{
	clear();
	dirty = false;
	found_file = false;
	saved_size = 0;
	return unlink(db_path.c_str()) == 0 || errno == ENOENT;
}

bool DesktopDB::add_icon(const IconKey &key, const uint8_t *data, size_t size)
{
	auto it = icons.find(key);
	if (it != icons.end()) {
		if (it->second.size() != size)
			return false;
		if (std::equal(data, data + size, it->second.begin()))
			return true;
		it->second.assign(data, data + size);
	} else
		icons.emplace(key, std::vector<uint8_t>(data, data + size));
	dirty = true;
	return true;
}

const std::vector<uint8_t> *DesktopDB::find_icon(const IconKey &key) const
{
	auto it = icons.find(key);
	return it == icons.end() ? nullptr : &it->second;
}

bool DesktopDB::nth_icon(uint32_t creator, int n, IconKey &key, size_t &size) const
{
	if (n < 1)
		return false;
	for (auto it = icons.lower_bound(IconKey{creator, 0, 0}); it != icons.end() && it->first.creator == creator; ++it) {
		if (--n == 0) {
			key = it->first;
			size = it->second.size();
			return true;
		}
	}
	return false;
}

void DesktopDB::add_appl(uint32_t creator, const std::string &path)
{
	if (apps.emplace(creator, path).second)
		dirty = true;
}

bool DesktopDB::remove_appl(uint32_t creator, const std::string &path)
{
	if (apps.erase({creator, path}) == 0)
		return false;
	dirty = true;
	return true;
}

std::vector<std::string> DesktopDB::appls(uint32_t creator) const
{
	std::vector<std::string> result;
	for (auto it = apps.lower_bound({creator, std::string()}); it != apps.end() && it->first == creator; ++it)
		result.push_back(it->second);
	return result;
}

void DesktopDB::set_comment(const std::string &path, const std::string &text)
{
	std::string &c = comments[path];
	const std::string cut = text.substr(0, MAX_COMMENT_SIZE);
	if (c != cut) {
		c = cut;
		dirty = true;
	}
}

bool DesktopDB::remove_comment(const std::string &path)
{
	if (comments.erase(path) == 0)
		return false;
	dirty = true;
	return true;
}

const std::string *DesktopDB::find_comment(const std::string &path) const
{
	auto it = comments.find(path);
	return it == comments.end() ? nullptr : &it->second;
}

// Is path the item itself or something inside it?
static bool is_below(const std::string &path, const std::string &item)
{
	return path.compare(0, item.size(), item) == 0 && (path.size() == item.size() || path[item.size()] == '/');
}

void DesktopDB::path_removed(const std::string &path)
{
	for (auto it = apps.begin(); it != apps.end(); ) {
		if (is_below(it->second, path)) {
			it = apps.erase(it);
			dirty = true;
		} else
			++it;
	}
	for (auto it = comments.begin(); it != comments.end(); ) {
		if (is_below(it->first, path)) {
			it = comments.erase(it);
			dirty = true;
		} else
			++it;
	}
}

void DesktopDB::path_renamed(const std::string &from, const std::string &to)
{
	if (from == to)
		return;

	std::vector<std::pair<uint32_t, std::string>> moved_apps;
	for (const auto &a : apps)
		if (is_below(a.second, from))
			moved_apps.emplace_back(a.first, to + a.second.substr(from.size()));
	std::vector<std::pair<std::string, std::string>> moved_comments;
	for (const auto &c : comments)
		if (is_below(c.first, from))
			moved_comments.emplace_back(to + c.first.substr(from.size()), c.second);

	// Whatever was remembered about the new name is out of date
	path_removed(to);
	path_removed(from);
	for (const auto &a : moved_apps)
		add_appl(a.first, a.second);
	for (const auto &c : moved_comments)
		set_comment(c.first, c.second);
}


/*
 *  Reading and writing
 */

namespace {

struct Reader {
	const std::vector<uint8_t> &in;
	size_t pos;
	bool ok = true;

	const uint8_t *bytes(size_t n)
	{
		if (!ok || n > in.size() - pos) {
			ok = false;
			return nullptr;
		}
		const uint8_t *p = in.data() + pos;
		pos += n;
		return p;
	}
	uint32_t number(int n)
	{
		const uint8_t *p = bytes(n);
		uint32_t v = 0;
		for (int i = 0; p && i < n; i++)
			v = (v << 8) | p[i];
		return v;
	}
	std::string string(size_t n)
	{
		const uint8_t *p = bytes(n);
		return p ? std::string(reinterpret_cast<const char *>(p), n) : std::string();
	}
};

void put(std::vector<uint8_t> &out, uint32_t v, int n)
{
	while (n--)
		out.push_back(uint8_t(v >> (n * 8)));
}

void put(std::vector<uint8_t> &out, const std::string &s)
{
	out.insert(out.end(), s.begin(), s.end());
}

}

bool DesktopDB::parse(const std::vector<uint8_t> &in)
{
	if (in.size() < MAGIC_SIZE || memcmp(in.data(), MAGIC, MAGIC_SIZE) != 0)
		return false;
	Reader r{in, MAGIC_SIZE};
	while (r.ok) {
		switch (r.number(1)) {
			case 'I': {
				IconKey key;
				key.creator = r.number(4);
				key.type = r.number(4);
				key.icon_type = uint8_t(r.number(1));
				size_t size = r.number(2);
				const uint8_t *data = r.bytes(size);
				if (!r.ok || size > MAX_ICON_SIZE)
					return false;
				icons[key].assign(data, data + size);
				break;
			}
			case 'A': {
				uint32_t creator = r.number(4);
				std::string path = r.string(r.number(2));
				if (r.ok)
					apps.emplace(creator, path);
				break;
			}
			case 'C': {
				std::string path = r.string(r.number(2));
				std::string text = r.string(r.number(1));
				if (r.ok)
					comments[path] = text.substr(0, MAX_COMMENT_SIZE);
				break;
			}
			case 'E':
				return r.ok && r.pos == in.size();
			default:
				return false;
		}
	}
	return false;
}

void DesktopDB::load(const char *path)
{
	db_path = path;
	icons.clear();
	apps.clear();
	comments.clear();
	dirty = false;
	found_file = false;
	saved_size = 0;

	FILE *f = fopen(path, "rb");
	if (f == nullptr)
		return;
	std::vector<uint8_t> in;
	uint8_t buf[65536];
	size_t n;
	while (in.size() <= MAX_FILE && (n = fread(buf, 1, sizeof(buf), f)) > 0)
		in.insert(in.end(), buf, buf + n);
	fclose(f);

	if (in.size() <= MAX_FILE && parse(in)) {
		found_file = true;
		saved_size = in.size();
	} else {
		fprintf(stderr, "WARNING: Desktop database %s is damaged, starting a new one\n", path);
		icons.clear();
		apps.clear();
		comments.clear();
	}
}

bool DesktopDB::save()
{
	if (!dirty)
		return true;

	std::vector<uint8_t> out(MAGIC, MAGIC + MAGIC_SIZE);
	for (const auto &i : icons) {
		put(out, 'I', 1);
		put(out, i.first.creator, 4);
		put(out, i.first.type, 4);
		put(out, i.first.icon_type, 1);
		put(out, uint32_t(i.second.size()), 2);
		out.insert(out.end(), i.second.begin(), i.second.end());
	}
	for (const auto &a : apps) {
		if (a.second.size() > 0xffff)
			continue;
		put(out, 'A', 1);
		put(out, a.first, 4);
		put(out, uint32_t(a.second.size()), 2);
		put(out, a.second);
	}
	for (const auto &c : comments) {
		if (c.first.size() > 0xffff)
			continue;
		put(out, 'C', 1);
		put(out, uint32_t(c.first.size()), 2);
		put(out, c.first);
		put(out, uint32_t(c.second.size()), 1);
		put(out, c.second);
	}
	put(out, 'E', 1);

	// Never leave a half-written database behind
	const std::string tmp = db_path + ".new";
	FILE *f = fopen(tmp.c_str(), "wb");
	if (f == nullptr)
		return false;
	bool ok = fwrite(out.data(), 1, out.size(), f) == out.size();
	ok = fclose(f) == 0 && ok;
	if (!ok || rename(tmp.c_str(), db_path.c_str()) != 0) {
		unlink(tmp.c_str());
		return false;
	}
	dirty = false;
	found_file = true;
	saved_size = out.size();
	return true;
}
