/*
 *  extfs_desktop.h - Desktop database of a shared folder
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
 *  What the Mac's Desktop Manager keeps for a volume: icons, applications
 *  and Get Info comments. Without it the Finder falls back to a "Desktop"
 *  resource file, which cannot hold more than about 2700 resources and
 *  corrupts the Mac's memory when it grows past that.
 *
 *  Files are remembered by their host path below the shared folder, as the
 *  directory IDs the Mac sees change from one run to the next.
 */

#ifndef EXTFS_DESKTOP_H
#define EXTFS_DESKTOP_H

#include <stdint.h>
#include <map>
#include <set>
#include <string>
#include <tuple>
#include <vector>

class DesktopDB {
public:
	static const size_t MAX_ICON_SIZE = 4096;
	static const size_t MAX_COMMENT_SIZE = 200;

	struct IconKey {
		uint32_t creator, type;
		uint8_t icon_type;
		bool operator<(const IconKey &o) const { return std::tie(creator, type, icon_type) < std::tie(o.creator, o.type, o.icon_type); }
	};

	void load(const char *path);		// Starts empty if there is no usable file
	bool save();						// Writes the file if anything changed
	bool existed() const { return found_file; }
	size_t file_size() const { return saved_size; }
	void clear();
	bool remove_file();					// Empties the database and deletes its file

	// false if an icon of another size is already there
	bool add_icon(const IconKey &key, const uint8_t *data, size_t size);
	const std::vector<uint8_t> *find_icon(const IconKey &key) const;
	// The n'th (from 1) icon of a creator
	bool nth_icon(uint32_t creator, int n, IconKey &key, size_t &size) const;

	void add_appl(uint32_t creator, const std::string &path);
	bool remove_appl(uint32_t creator, const std::string &path);
	std::vector<std::string> appls(uint32_t creator) const;

	void set_comment(const std::string &path, const std::string &text);
	bool remove_comment(const std::string &path);
	const std::string *find_comment(const std::string &path) const;

	// The Mac renamed, moved or deleted a file or folder
	void path_renamed(const std::string &from, const std::string &to);
	void path_removed(const std::string &path);

private:
	std::string db_path;
	std::map<IconKey, std::vector<uint8_t>> icons;
	std::set<std::pair<uint32_t, std::string>> apps;
	std::map<std::string, std::string> comments;
	bool dirty = false;
	bool found_file = false;
	size_t saved_size = 0;

	bool parse(const std::vector<uint8_t> &in);
};

#endif
