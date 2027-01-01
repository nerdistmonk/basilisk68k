/*
 *  filewriter.h - FileWriter printer, an ImageWriter II that prints to PNG files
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

#ifndef FILEWRITER_H
#define FILEWRITER_H

#include <stddef.h>
#include <string>
#include <vector>

// Serial port setting that selects the FileWriter printer
#define FILEWRITER_PORT_NAME "filewriter"

// Serial port setting that selects Print to CUPS: the FileWriter printer
// sending each job to a CUPS printer (pref "cupsprinter", empty = the default)
#define CUPS_PORT_NAME "cups"

struct FileWriter;

// A printer that saves its pages as PNG files in dir; NULL if out of memory.
// make_dir: create dir when the first page is saved (the default folder).
// job: the pages are for a print job. A page is saved only when it ends, with
// its rows stretched to 160 dpi so its dots are square, and the paths are
// handed back by FileWriterDelete.
extern FileWriter *FileWriterNew(const char *dir, bool make_dir, bool job = false);

// Prints one byte sent by the Mac. Bytes the printer sends back (the answer to
// ESC ?) are appended to reply.
extern void FileWriterPut(FileWriter *fw, unsigned char b, std::string &reply);

// Called after each whole second without a byte: after 1 s the page so far is
// saved (the same file is replaced as the page grows). Not for a job.
extern void FileWriterIdle(FileWriter *fw, int idle_seconds);

// Saves what is left and frees the printer. A job's page paths, in order, go in job_pages.
extern void FileWriterDelete(FileWriter *fw, std::vector<std::string> *job_pages = NULL);

// Writes a PNG file: h rows of row_bytes bytes each (rows, without filter bytes),
// bit depth depth, PNG color type color_type (0 gray, 2 RGB, 3 palette of pal_n
// RGB entries in pal). The image data is stored without compression.
extern bool fw_write_png(const char *path, int w, int h, int depth, int color_type,
                         const unsigned char *pal, int pal_n, const unsigned char *rows, size_t row_bytes);

// Default folder for the pages, "MacOS Printouts" in the home folder; NULL if there is no home folder
extern const char *filewriter_default_dir(void);

#endif
