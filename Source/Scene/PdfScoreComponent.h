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
#include "PdfDocument.h"

#include <map>

// A PDF score in the Score tab: whole pages fitted to the height of the view, two pages side
// by side (like on a music stand) when they fit, otherwise one. The pages are turned with the
// mouse wheel, the PageUp/PageDown, arrow, Home and End keys, or by clicking near the left
// or right edge; the page numbers are shown at the bottom.
class PdfScoreComponent : public Component
{
public:
	PdfScoreComponent();

	// Shows the file from its first page. If it cannot be opened, the view shows the reason
	// and false is returned.
	bool Open(const File& file);
	void Close();
	const File& GetFile() const { return m_document.GetFile(); }

	void paint(Graphics& g) override;
	void resized() override;
	void mouseDown(const MouseEvent& event) override;
	void mouseUp(const MouseEvent& event) override;
	void mouseWheelMove(const MouseEvent& event, const MouseWheelDetails& details) override;
	bool keyPressed(const KeyPress& key) override;

private:
	static constexpr int Margin = 8;        // around the pages
	static constexpr int PageGap = 8;       // between two pages
	static constexpr int FooterHeight = 26; // the page numbers below the pages

	// The places of the pages shown from the page first (0-based): one or two rectangles.
	Array<juce::Rectangle<int>> LayoutPages(int first) const;
	int PagesPerView() const;
	void ShowPage(int first);
	void TurnPage(int direction);
	// The page drawn in the size of the area (in physical pixels), from the cache if it has
	// been drawn in that size already.
	juce::Image GetPageImage(int page, juce::Rectangle<int> area);
	void PrefetchNextPages();

	PdfDocument m_document;
	String m_error;
	File m_errorFile;
	int m_firstPage = 0;
	float m_wheel = 0; // the wheel movement not used for turning yet
	std::map<int, juce::Image> m_cache;

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PdfScoreComponent)
};
