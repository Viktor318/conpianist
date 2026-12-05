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
#include "PdfScoreMap.h"
#include "PianoController.h"

#include <map>

// A PDF score in the Score tab: whole pages fitted to the height of the view, two pages side
// by side (like on a music stand) when they fit and are allowed, otherwise one.
//
// With the JSON file of the score next to the PDF (see PdfScoreMap) it follows the playback:
// the measure being played is highlighted, a line shows the beat, and the pages are turned
// when the measure is on another page. A double click on a measure starts the playback
// there; Ctrl+click sets the A mark, Ctrl+Shift+click the B mark, and the marks can be
// dragged (as in the MusicXML score).
//
// The pages are turned by hand with the mouse wheel, the PageUp/PageDown, arrow, Home and End
// keys, or by clicking beside the pages; the page numbers are shown at the bottom.
class PdfScoreComponent : public Component
{
public:
	explicit PdfScoreComponent(PianoController& pianoController);

	// Shows the file from its first page. If it cannot be opened, the view shows the reason
	// and false is returned.
	bool Open(const File& file);
	void Close();
	const File& GetFile() const { return m_document.GetFile(); }
	// Whether the measures are followed (the JSON file of the score was found).
	bool HasMap() const { return m_map.IsLoaded(); }

	// At most this many pages side by side (1 or 2).
	void SetMaxPages(int pages);
	// The playback position or the A–B loop has changed.
	void UpdateSongState();

	void paint(Graphics& g) override;
	void resized() override;
	void mouseDown(const MouseEvent& event) override;
	void mouseDrag(const MouseEvent& event) override;
	void mouseUp(const MouseEvent& event) override;
	void mouseMove(const MouseEvent& event) override;
	void mouseDoubleClick(const MouseEvent& event) override;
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
	bool IsPageShown(int page) const;
	// A place on a page (fractions of the page) in the coordinates of this component; empty
	// if the page is not shown.
	juce::Rectangle<float> ToView(const PdfScoreMap::Place& place) const;
	// The page shown at a point of the view (-1 if none) and the point in fractions of it.
	int PageAt(juce::Point<int> point, juce::Point<float>& onPage) const;
	bool PositionAt(juce::Point<int> point, PianoController::Position& position) const;
	void ShowPlayedMeasure();

	// A–B marks: the position of mark 1 (A) or 2 (B), shown where it is dragged
	PianoController::Position MarkPosition(int mark) const;
	juce::Rectangle<float> MarkLine(int mark) const;
	int MarkAt(juce::Point<int> point) const;
	void SetMarkAt(juce::Point<int> point, bool end);
	void DrawMark(Graphics& g, int mark, const String& label) const;

	// The page drawn in the size of the area (in physical pixels), from the cache if it has
	// been drawn in that size already.
	juce::Image GetPageImage(int page, juce::Rectangle<int> area);
	void PrefetchNextPages();

	PianoController& m_pianoController;
	PdfDocument m_document;
	PdfScoreMap m_map;
	String m_error;
	File m_errorFile;
	int m_firstPage = 0;
	int m_maxPages = 2;
	float m_wheel = 0; // the wheel movement not used for turning yet
	std::map<int, juce::Image> m_cache;

	PianoController::Position m_position{0, 0};
	PianoController::Loop m_loop{{0, 0}, {0, 0}};
	PianoController::Position m_loopStart{0, 0};
	int m_dragMark = 0; // the mark being dragged (1: A, 2: B)
	PianoController::Position m_dragPos{0, 0};
	PianoController::Loop m_dragLoop{{0, 0}, {0, 0}};
	PianoController::Position m_dragLoopStart{0, 0};

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PdfScoreComponent)
};
