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
#include "ScoreZoom.h"

#include <map>
#include <vector>

// A PDF score in the Score tab.
//
// At 100% zoom whole pages are shown, fitted to the height of the view: two pages side by
// side (like on a music stand) when they fit and are allowed, otherwise one; the pages are
// turned. Zoomed in (Ctrl+mouse wheel, Ctrl+"+"/"-"/0, the pinch of two fingers, or the Zoom
// menu of the score) the pages are larger, at most as wide as the view, one below the other,
// and they are scrolled.
//
// With the JSON file of the score next to the PDF (see PdfScoreMap) it follows the playback:
// the measure being played is highlighted, a line shows the beat, and the pages are turned
// (or scrolled) to keep the measure in view. A double click on a measure starts the playback
// there; Ctrl+click sets the A mark, Ctrl+Shift+click the B mark, and the marks can be
// dragged (as in the MusicXML score).
//
// Turning or scrolling by hand: the mouse wheel, the PageUp/PageDown, arrow, Home and End
// keys, clicking beside the pages, and when zoomed in also dragging the pages. While the
// song plays, the view returns to the measure being played a second after the last wheel
// step or key (after dragging: when it ends), and when the playback starts. The page
// numbers are shown at the bottom.
class PdfScoreComponent : public Component, private Timer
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
	// The playback has started: the measure being played is shown, even if it was scrolled
	// away only a little.
	void PlaybackStarted();

	// The zoom in percent: 100 shows whole pages; at most until a page is as wide as the
	// view. The zoom set is kept; in a narrower view the zoom used can be smaller.
	void SetZoom(int zoom);
	int GetZoom() const { return EffectiveZoom(); }
	// Zooms in (+) or out (-) by steps of ScoreZoom::Step, keeping the point of the view in place.
	void ZoomBy(int steps, juce::Point<float> anchor);
	void ResetZoom();
	bool CanZoomIn() const { return EffectiveZoom() < MaxZoom(); }
	bool CanZoomOut() const { return EffectiveZoom() > 100; }
	// Called when the zoom is changed in the view (to remember it).
	std::function<void(int zoom)> onZoomChanged;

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

	// 100% (whole pages, turned)
	// The places of the pages shown from the page first (0-based): one or two rectangles.
	Array<juce::Rectangle<int>> LayoutPages(int first) const;
	int PagesPerView() const;
	void ShowPage(int first);

	// zoomed in (pages one below the other, scrolled)
	bool IsScrolled() const { return EffectiveZoom() > 100; }
	int EffectiveZoom() const;
	int MaxZoom() const;
	void LayoutScrolled();
	int ContentHeight() const;
	int ViewHeight() const { return getHeight() - FooterHeight; }
	void ScrollTo(float y);
	// Sets the zoom; the point of the view (anchor) stays on the same place of the score.
	void ApplyZoom(int zoom, juce::Point<float> anchor);

	// both
	void TurnPage(int direction);
	// The place of a page in the view; empty if the page is not shown.
	juce::Rectangle<int> PageRect(int page) const;
	Array<int> ShownPages() const;
	bool IsPageShown(int page) const;
	// A place on a page (fractions of the page) in the coordinates of this component; empty
	// if the page is not shown.
	juce::Rectangle<float> ToView(const PdfScoreMap::Place& place) const;
	// The page shown at a point of the view (-1 if none) and the point in fractions of it.
	int PageAt(juce::Point<int> point, juce::Point<float>& onPage) const;
	bool PositionAt(juce::Point<int> point, PianoController::Position& position) const;
	void ShowPlayedMeasure();
	void ScrolledByHand();

	// A–B marks: the position of mark 1 (A) or 2 (B), shown where it is dragged
	PianoController::Position MarkPosition(int mark) const;
	juce::Rectangle<float> MarkLine(int mark) const;
	int MarkAt(juce::Point<int> point) const;
	void SetMarkAt(juce::Point<int> point, bool end);
	void DrawMark(Graphics& g, int mark, const String& label) const;

	// The page drawn in the size of the area (in physical pixels), from the cache if it has
	// been drawn in that size already. While zooming, a page drawn in another size is used
	// (enlarged or reduced), and the pages are drawn again when the zooming stops.
	juce::Image GetPageImage(int page, juce::Rectangle<int> area);
	void PrefetchNextPages();
	void timerCallback() override;

	PianoController& m_pianoController;
	PdfDocument m_document;
	PdfScoreMap m_map;
	String m_error;
	File m_errorFile;
	int m_firstPage = 0;
	int m_maxPages = 2;
	float m_wheel = 0; // the wheel movement not used for turning yet
	std::map<int, juce::Image> m_cache;

	int m_zoom = 100;
	float m_zoomWheel = 0;
	bool m_zooming = false;                         // the zoom changed a moment ago
	std::vector<juce::Rectangle<int>> m_scrolled;   // zoomed in: the pages in the scrolled content
	float m_scrollY = 0;
	bool m_dragScroll = false;
	float m_dragStartY = 0;
	float m_dragStartScroll = 0;
	ScoreZoom::Pinch m_pinch;
	float m_pinchScale = 1;                         // during a pinch: the view is shown enlarged
	juce::Point<float> m_pinchCentre;
	ScoreZoom::Indicator m_zoomIndicator;
	struct ReturnTimer : public Timer                // see ScrolledByHand
	{
		std::function<void()> callback;
		void timerCallback() override { stopTimer(); if (callback) callback(); }
	} m_returnTimer;

	PianoController::Position m_position{0, 0};
	PianoController::Loop m_loop{{0, 0}, {0, 0}};
	PianoController::Position m_loopStart{0, 0};
	int m_dragMark = 0; // the mark being dragged (1: A, 2: B)
	PianoController::Position m_dragPos{0, 0};
	PianoController::Loop m_dragLoop{{0, 0}, {0, 0}};
	PianoController::Position m_dragLoopStart{0, 0};

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PdfScoreComponent)
};
