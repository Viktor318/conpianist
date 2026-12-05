/*
 *  This file is part of ConPianist. See <https://github.com/Viktor318/conpianist>.
 *  Fork of the original project <https://github.com/hugbug/conpianist>.
 *
 *  Copyright (C) 2026 Viktor Oszkó <oszko.viktor@gmail.com>
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 3 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#pragma once

#include "../JuceLibraryCode/JuceHeader.h"

// A PDF file opened with PDFium (Library/pdfium), whose pages are drawn into images. PDFium
// is built in only where CONPIANIST_PDFIUM is defined (Windows and iOS); elsewhere
// IsAvailable() is false and Open() fails. PDFium is not thread-safe: the documents are used
// on the message thread only.
class PdfDocument
{
public:
	PdfDocument();
	~PdfDocument();

	static bool IsAvailable();

	// Opens the file (the previous one is closed). The file is read into memory first, so
	// its path may contain any characters (and on iOS the file may be in the sandbox).
	bool Open(const File& file);
	void Close();
	bool IsOpen() const;
	const File& GetFile() const { return m_file; }

	int GetPageCount() const;
	// The size of a page (0-based) in points (1/72 inch); 0 x 0 if the page cannot be read.
	juce::Point<float> GetPageSize(int page) const;
	// The page drawn on a white background into an image of the given size in pixels; an
	// invalid image if the page cannot be drawn.
	juce::Image RenderPage(int page, int width, int height) const;

private:
	struct Impl;
	std::unique_ptr<Impl> m_impl;
	File m_file;

	JUCE_DECLARE_NON_COPYABLE(PdfDocument)
};
