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

#include "PdfScoreComponent.h"
#include "GuiHelper.h"
#include "LocalSongPlayer.h"

#include <cmath>

namespace
{
	const Colour BackgroundColour(0xff323e44); // as the main window
	const Colour PageBorderColour(0xff4e5b62);
	const Colour TextColour(167, 172, 176);
	const Colour ErrorColour(230, 120, 90);
	// The measure being played: small light blue corner marks around it, and the beat being
	// played: a line through the staves, the same as the position line of a MusicXML score
	// (orange, half transparent, 1 mm wide on the page). Nothing covers the score, so it
	// stays as readable as without them.
	const Colour MeasureMarkColour(0xff85b7eb);
	const Colour BeatLineColour(0x80eb5a0f);
	const float MeasureMarkThickness = 2.0f;
	const float MeasureMarkSideGap = 2.0f;
	const float BeatLineMillimetres = 1.0f;
	// Their sizes follow the height of the measure (the zoom), within limits: above and
	// below the staves the marks stand farther out, where notes on ledger lines may reach;
	// at the sides they stay near the bar lines, off the neighbouring measures.
	float MeasureMarkGap(float height) { return jlimit(6.0f, 28.0f, height * 0.15f); }
	float MeasureMarkLength(float height) { return jlimit(5.0f, 12.0f, height * 0.075f); }
	// Following the playback (zoomed in): the room left above and below the row of the
	// measure, in its height (see ShowPlayedMeasure): for the notes on ledger lines and the
	// fingering above, the pedal marks and the fingering below the staves
	const float ScrollRoomAbove = 0.5f;
	const float ScrollRoomBelow = 0.5f;
	// Scrolling (or turning, zooming) by hand while the song plays: the view returns to the
	// measure being played this long after the last wheel step or key (see ScrolledByHand)
	const int ReturnDelay = 1000; // ms
	const Colour MarkColour(0xff1d9e75);         // the A–B marks
	const Colour ScrollTrackColour(0xff4e5b62);  // zoomed in: where the view is in the score
	const Colour ScrollThumbColour(0xffa7acb0);

	bool Before(PianoController::Position a, PianoController::Position b)
	{
		return a.measure < b.measure || (a.measure == b.measure && a.beat < b.beat);
	}

	// the four corners of a measure, a little outside it (a short measure: shorter marks)
	void DrawMeasureCorners(Graphics& g, juce::Rectangle<float> area)
	{
		const juce::Rectangle<float> r = area.expanded(MeasureMarkSideGap, MeasureMarkGap(area.getHeight()));
		const float length = jmin(MeasureMarkLength(area.getHeight()), r.getWidth() / 3, r.getHeight() / 3);
		Path corners;
		corners.startNewSubPath(r.getX(), r.getY() + length);
		corners.lineTo(r.getX(), r.getY());
		corners.lineTo(r.getX() + length, r.getY());
		corners.startNewSubPath(r.getRight() - length, r.getY());
		corners.lineTo(r.getRight(), r.getY());
		corners.lineTo(r.getRight(), r.getY() + length);
		corners.startNewSubPath(r.getRight(), r.getBottom() - length);
		corners.lineTo(r.getRight(), r.getBottom());
		corners.lineTo(r.getRight() - length, r.getBottom());
		corners.startNewSubPath(r.getX() + length, r.getBottom());
		corners.lineTo(r.getX(), r.getBottom());
		corners.lineTo(r.getX(), r.getBottom() - length);
		g.setColour(MeasureMarkColour);
		g.strokePath(corners, PathStrokeType(MeasureMarkThickness, PathStrokeType::mitered, PathStrokeType::square));
	}
}

PdfScoreComponent::PdfScoreComponent(PianoController& pianoController) :
	m_pianoController(pianoController)
{
	setOpaque(true); // covers the hint text of the score view below it
	setWantsKeyboardFocus(true);
	addChildComponent(m_zoomIndicator);
	m_returnTimer.callback = [this]()
		{
			if (m_pianoController.GetPlaying() && !m_dragScroll && !m_pinch.IsActive())
			{
				ShowPlayedMeasure();
			}
		};
}

bool PdfScoreComponent::Open(const File& file)
{
	Close();
	if (!m_document.Open(file) || m_document.GetPageCount() == 0)
	{
		m_document.Close();
		m_error = TRANS("The PDF score could not be opened.");
		m_errorFile = file;
		repaint();
		return false;
	}
	// without the JSON file the score is only shown; the empty measures at the beginning of
	// the song are known from the song file beside it
	m_map.Load(file.withFileExtension(".json"), LocalSongPlayer::EmptyLeadMeasures(file.withFileExtension(".mid")));
	// the song is played up to the end of the score, as with a MusicXML score (the MIDI file
	// may go on with silence after it): a long press on the forward button goes to the last
	// measure of the score, not to a measure that has no place in it
	int endMeasure = 0, endBeats = 0;
	if (m_map.GetEnd(endMeasure, endBeats))
	{
		m_pianoController.SetScoreEnd({endMeasure, endBeats});
	}
	LayoutScrolled();
	ShowPage(0);
	UpdateSongState();
	return true;
}

void PdfScoreComponent::Close()
{
	m_document.Close();
	if (m_map.IsLoaded())
	{
		m_pianoController.SetScoreEnd({0, 0});
	}
	m_map.Clear();
	m_cache.clear();
	m_scrolled.clear();
	m_error = String();
	m_errorFile = File();
	m_firstPage = 0;
	m_scrollY = 0;
	m_wheel = 0;
	m_position = {0, 0};
	m_dragMark = 0;
	m_dragScroll = false;
	repaint();
}

void PdfScoreComponent::SetMaxPages(int pages)
{
	pages = jlimit(1, 2, pages);
	if (pages != m_maxPages)
	{
		m_maxPages = pages;
		if (m_document.IsOpen())
		{
			ShowPage(m_firstPage);
		}
	}
}

//==============================================================================
// 100%: whole pages

int PdfScoreComponent::PagesPerView() const
{
	return LayoutPages(m_firstPage).size() > 1 ? 2 : 1;
}

// Every page is as high as the view allows; two pages are shown if both fit in the width
// (and two are allowed). A page that is too wide even alone is made smaller to fit.
Array<juce::Rectangle<int>> PdfScoreComponent::LayoutPages(int first) const
{
	Array<juce::Rectangle<int>> pages;
	const int count = m_document.GetPageCount();
	if (first < 0 || first >= count)
	{
		return pages;
	}
	const float availableWidth = float(getWidth() - 2 * Margin);
	const float availableHeight = float(getHeight() - Margin - FooterHeight);
	if (availableWidth <= 0 || availableHeight <= 0)
	{
		return pages;
	}
	auto widthAtHeight = [this](int page, float height)
	{
		const juce::Point<float> size = m_document.GetPageSize(page);
		return size.y > 0 ? height * size.x / size.y : 0.0f;
	};

	const float firstWidth = widthAtHeight(first, availableHeight);
	const bool two = m_maxPages > 1 && first + 1 < count &&
		firstWidth + PageGap + widthAtHeight(first + 1, availableHeight) <= availableWidth;
	if (two)
	{
		const float secondWidth = widthAtHeight(first + 1, availableHeight);
		float x = (float(getWidth()) - firstWidth - PageGap - secondWidth) / 2;
		pages.add(juce::Rectangle<float>(x, float(Margin), firstWidth, availableHeight).toNearestInt());
		x += firstWidth + PageGap;
		pages.add(juce::Rectangle<float>(x, float(Margin), secondWidth, availableHeight).toNearestInt());
	}
	else
	{
		float width = firstWidth;
		float height = availableHeight;
		if (width > availableWidth && width > 0)
		{
			height *= availableWidth / width;
			width = availableWidth;
		}
		pages.add(juce::Rectangle<float>((float(getWidth()) - width) / 2, float(Margin), width, height).toNearestInt());
	}
	return pages;
}

void PdfScoreComponent::ShowPage(int first)
{
	const int count = m_document.GetPageCount();
	first = jlimit(0, jmax(0, count - 1), first);
	if (IsScrolled())
	{
		if (first < (int)m_scrolled.size())
		{
			ScrollTo(float(m_scrolled[(size_t)first].getY() - Margin));
		}
		return;
	}
	m_firstPage = first;
	// two pages are shown in pairs (1–2, 3–4 ...), so a page keeps its side
	if (PagesPerView() == 2 || (first % 2 == 1 && LayoutPages(first - 1).size() > 1))
	{
		m_firstPage = first - first % 2;
	}
	repaint();
	PrefetchNextPages();
}

//==============================================================================
// zoomed in: pages one below the other

// The zoom at which the first page is as wide as the view (at 100% it is as high as the view).
int PdfScoreComponent::MaxZoom() const
{
	const juce::Point<float> size = m_document.GetPageSize(0);
	const float availableWidth = float(getWidth() - 2 * Margin);
	const float availableHeight = float(getHeight() - Margin - FooterHeight);
	if (size.x <= 0 || size.y <= 0 || availableWidth <= 0 || availableHeight <= 0)
	{
		return 100;
	}
	return jmax(100, (int)std::floor(availableWidth / (availableHeight * size.x / size.y) * 100.0f));
}

int PdfScoreComponent::EffectiveZoom() const
{
	return jlimit(100, MaxZoom(), m_zoom);
}

void PdfScoreComponent::LayoutScrolled()
{
	m_scrolled.clear();
	const int count = m_document.GetPageCount();
	const float availableWidth = float(getWidth() - 2 * Margin);
	const float availableHeight = float(getHeight() - Margin - FooterHeight);
	if (count == 0 || availableWidth <= 0 || availableHeight <= 0)
	{
		return;
	}
	const float zoom = float(EffectiveZoom()) / 100.0f;
	float y = float(Margin);
	for (int page = 0; page < count; page++)
	{
		const juce::Point<float> size = m_document.GetPageSize(page);
		const float aspect = size.y > 0 ? size.x / size.y : 0.7f;
		const float width = jmin(availableWidth, availableHeight * zoom * aspect);
		const float height = width / aspect;
		m_scrolled.push_back(juce::Rectangle<float>((float(getWidth()) - width) / 2, y, width, height).toNearestInt());
		y += height + PageGap;
	}
}

int PdfScoreComponent::ContentHeight() const
{
	return m_scrolled.empty() ? 0 : m_scrolled.back().getBottom() + Margin;
}

void PdfScoreComponent::ScrollTo(float y)
{
	const float scroll = jlimit(0.0f, float(jmax(0, ContentHeight() - ViewHeight())), y);
	if (scroll != m_scrollY)
	{
		m_scrollY = scroll;
		repaint();
		PrefetchNextPages();
	}
}

void PdfScoreComponent::SetZoom(int zoom)
{
	m_zoom = jmax(100, zoom);
	if (m_document.IsOpen())
	{
		LayoutScrolled();
		ShowPage(m_firstPage);
		repaint();
	}
}

void PdfScoreComponent::ZoomBy(int steps, juce::Point<float> anchor)
{
	if (steps == 0 || !m_document.IsOpen())
	{
		return;
	}
	// from a zoom between the steps (after a pinch) to the next step
	const int current = EffectiveZoom();
	int zoom = steps > 0 ? (current / ScoreZoom::Step + steps) * ScoreZoom::Step :
		((current + ScoreZoom::Step - 1) / ScoreZoom::Step + steps) * ScoreZoom::Step;
	ApplyZoom(jlimit(100, MaxZoom(), zoom), anchor);
}

void PdfScoreComponent::ResetZoom()
{
	ApplyZoom(100, getLocalBounds().getCentre().toFloat());
}

void PdfScoreComponent::ApplyZoom(int zoom, juce::Point<float> anchor)
{
	if (!m_document.IsOpen())
	{
		return;
	}
	zoom = jlimit(100, MaxZoom(), zoom);
	m_zoomIndicator.Show(zoom);
	if (zoom == EffectiveZoom())
	{
		return;
	}

	// the place of the score under the anchor: a page and a point on it
	juce::Point<float> onPage(0.5f, 0.0f);
	int page = PageAt(anchor.toInt(), onPage);
	if (page < 0)
	{
		const Array<int> shown = ShownPages();
		page = shown.isEmpty() ? 0 : shown.getFirst();
		onPage = {0.5f, 0.0f};
	}

	m_zoom = zoom;
	LayoutScrolled();
	if (IsScrolled() && page < (int)m_scrolled.size())
	{
		const juce::Rectangle<int> rect = m_scrolled[(size_t)page];
		m_scrollY = -1; // (ScrollTo repaints)
		ScrollTo(float(rect.getY()) + onPage.y * float(rect.getHeight()) - anchor.y);
	}
	else
	{
		ShowPage(page);
	}

	// the pages are drawn in the new size when the zooming stops
	m_zooming = true;
	startTimer(200);
	ScrolledByHand();
	repaint();
	if (onZoomChanged)
	{
		onZoomChanged(m_zoom);
	}
}

void PdfScoreComponent::timerCallback()
{
	stopTimer();
	m_zooming = false;
	repaint();
	PrefetchNextPages();
}

//==============================================================================
// both

void PdfScoreComponent::TurnPage(int direction)
{
	if (IsScrolled())
	{
		ScrollTo(m_scrollY + float(direction) * float(ViewHeight()) * 0.9f);
		return;
	}
	const int perView = PagesPerView();
	const int first = m_firstPage + direction * perView;
	if (first >= 0 && first < m_document.GetPageCount() && first != m_firstPage)
	{
		ShowPage(first);
	}
}

juce::Rectangle<int> PdfScoreComponent::PageRect(int page) const
{
	if (IsScrolled())
	{
		if (page < 0 || page >= (int)m_scrolled.size())
		{
			return {};
		}
		const juce::Rectangle<int> rect = m_scrolled[(size_t)page].translated(0, -roundToInt(m_scrollY));
		return rect.getBottom() > 0 && rect.getY() < ViewHeight() ? rect : juce::Rectangle<int>();
	}
	const Array<juce::Rectangle<int>> pages = LayoutPages(m_firstPage);
	return page >= m_firstPage && page < m_firstPage + pages.size() ? pages[page - m_firstPage] : juce::Rectangle<int>();
}

Array<int> PdfScoreComponent::ShownPages() const
{
	Array<int> shown;
	const int count = m_document.GetPageCount();
	for (int page = 0; page < count; page++)
	{
		if (!PageRect(page).isEmpty())
		{
			shown.add(page);
		}
	}
	return shown;
}

bool PdfScoreComponent::IsPageShown(int page) const
{
	return !PageRect(page).isEmpty();
}

juce::Rectangle<float> PdfScoreComponent::ToView(const PdfScoreMap::Place& place) const
{
	const juce::Rectangle<float> page = PageRect(place.page).toFloat();
	if (page.isEmpty())
	{
		return {};
	}
	return {page.getX() + place.area.getX() * page.getWidth(), page.getY() + place.area.getY() * page.getHeight(),
		place.area.getWidth() * page.getWidth(), place.area.getHeight() * page.getHeight()};
}

int PdfScoreComponent::PageAt(juce::Point<int> point, juce::Point<float>& onPage) const
{
	for (int page : ShownPages())
	{
		const juce::Rectangle<int> rect = PageRect(page);
		if (rect.contains(point))
		{
			onPage = {float(point.x - rect.getX()) / float(rect.getWidth()),
				float(point.y - rect.getY()) / float(rect.getHeight())};
			return page;
		}
	}
	return -1;
}

bool PdfScoreComponent::PositionAt(juce::Point<int> point, PianoController::Position& position) const
{
	juce::Point<float> onPage;
	const int page = PageAt(point, onPage);
	return page >= 0 && m_map.GetPositionAt(page, onPage, m_pianoController.GetPosition().measure,
		position.measure, position.beat);
}

void PdfScoreComponent::UpdateSongState()
{
	if (!m_document.IsOpen())
	{
		return;
	}
	m_loop = m_pianoController.GetLoop();
	m_loopStart = m_pianoController.GetLoopStart();
	const PianoController::Position position = m_pianoController.GetPosition();
	if (!(position == m_position))
	{
		m_position = position;
		ShowPlayedMeasure();
	}
	repaint();
}

// Brings the measure being played into view: at 100% the page of its beat (or of the
// measure) is turned to; zoomed in, the view is scrolled if the measure is not wholly in it.
void PdfScoreComponent::ShowPlayedMeasure()
{
	if (!m_map.IsLoaded() || m_returnTimer.isTimerRunning())
	{
		return; // (scrolled by hand a moment ago: see ScrolledByHand)
	}
	const PdfScoreMap::Highlight highlight = m_map.GetHighlight(m_position.measure, m_position.beat);
	const PdfScoreMap::Place place = highlight.beatLine.page >= 0 ? highlight.beatLine :
		!highlight.measures.isEmpty() ? highlight.measures.getFirst() : PdfScoreMap::Place();
	if (place.page < 0)
	{
		return;
	}
	if (IsScrolled())
	{
		if (place.page >= (int)m_scrolled.size() || m_pinch.IsActive() || m_dragScroll)
		{
			return;
		}
		// The row of the measure is shown with some room above it (for notes on ledger lines
		// and the corner marks) and below it. If the row is the bottom one and any part of
		// it is shown (it can be clicked), it is moved up just so far that it is shown with
		// the room below it; otherwise (and if it is higher than the view) it goes to the top
		// of the view.
		const juce::Rectangle<int> page = m_scrolled[(size_t)place.page];
		const float top = float(page.getY()) + place.area.getY() * float(page.getHeight());
		const float height = place.area.getHeight() * float(page.getHeight());
		const float bottom = top + height;
		const float roomAbove = height * ScrollRoomAbove;
		const float roomBelow = height * ScrollRoomBelow;
		const float viewHeight = float(ViewHeight());
		const float viewTop = m_scrollY;
		const float viewBottom = m_scrollY + viewHeight;
		if (top - roomAbove >= viewTop && bottom + roomBelow <= viewBottom)
		{
			return; // shown with its room
		}
		const bool fits = roomAbove + height + roomBelow <= viewHeight;
		if (fits && top >= viewTop && top < viewBottom)
		{
			ScrollTo(bottom + roomBelow - viewHeight);
		}
		else
		{
			ScrollTo(top - roomAbove);
		}
		return;
	}
	if (!IsPageShown(place.page))
	{
		ShowPage(place.page);
	}
}

// Scrolled, turned or zoomed by hand: while the song plays, the view returns to the
// measure being played ReturnDelay later (after dragging: when the dragging ends).
void PdfScoreComponent::ScrolledByHand()
{
	if (m_pianoController.GetPlaying())
	{
		m_returnTimer.startTimer(ReturnDelay);
	}
}

void PdfScoreComponent::PlaybackStarted()
{
	if (!m_document.IsOpen())
	{
		return;
	}
	m_returnTimer.stopTimer();
	m_position = m_pianoController.GetPosition();
	if (!m_dragScroll && !m_pinch.IsActive())
	{
		ShowPlayedMeasure();
	}
	repaint();
}

//==============================================================================
// A–B marks

PianoController::Position PdfScoreComponent::MarkPosition(int mark) const
{
	if (m_dragMark == mark)
	{
		return m_dragPos;
	}
	if (mark == 1)
	{
		return m_loop.begin.measure > 0 ? m_loop.begin : m_loopStart;
	}
	return m_loop.end;
}

juce::Rectangle<float> PdfScoreComponent::MarkLine(int mark) const
{
	const PianoController::Position position = MarkPosition(mark);
	PdfScoreMap::Place place;
	if (position.measure <= 0 || !m_map.GetMarkPlace(position.measure, position.beat, place))
	{
		return {};
	}
	return ToView(place);
}

// The mark (1: A, 2: B) at a point: near its line or on its label above it.
int PdfScoreComponent::MarkAt(juce::Point<int> point) const
{
	for (int mark : {2, 1})
	{
		const juce::Rectangle<float> line = MarkLine(mark);
		if (line.getHeight() > 0 && std::abs(float(point.x) - line.getX()) <= 6.0f &&
			float(point.y) >= line.getY() - 15.0f && float(point.y) <= line.getBottom())
		{
			return mark;
		}
	}
	return 0;
}

// Ctrl+click: the A mark (end: the B mark) at the beat under the point, as in the MusicXML score.
void PdfScoreComponent::SetMarkAt(juce::Point<int> point, bool end)
{
	PianoController::Position pos{0, 0};
	if (!PositionAt(point, pos))
	{
		return;
	}
	const PianoController::Position begin = m_loop.begin.measure > 0 ? m_loop.begin : m_loopStart;
	if (!end)
	{
		if (m_loop.end.measure > 0 && Before(pos, m_loop.end))
		{
			m_pianoController.SetLoop({pos, m_loop.end});
		}
		else
		{
			if (m_loop.begin.measure > 0)
			{
				m_pianoController.ResetLoop();
			}
			m_pianoController.SetLoopStart(pos);
		}
	}
	else if (begin.measure <= 0)
	{
		if (Before(PianoController::Position{1, 1}, pos))
		{
			m_pianoController.SetLoop({{1, 1}, pos});
		}
	}
	else if (Before(begin, pos))
	{
		m_pianoController.SetLoop({begin, pos});
	}
}

void PdfScoreComponent::DrawMark(Graphics& g, int mark, const String& label) const
{
	const juce::Rectangle<float> line = MarkLine(mark);
	if (line.getHeight() <= 0)
	{
		return;
	}
	g.setColour(MarkColour);
	g.fillRect(line.getX() - 1.0f, line.getY(), 2.0f, line.getHeight());
	const juce::Rectangle<float> box(line.getX() - (mark == 1 ? 0.0f : 14.0f), line.getY() - 14.0f, 14.0f, 13.0f);
	g.fillRoundedRectangle(box, 2.0f);
	g.setColour(Colours::white);
	g.setFont(11.0f);
	g.drawText(label, box, Justification::centred);
}

//==============================================================================
// drawing

juce::Image PdfScoreComponent::GetPageImage(int page, juce::Rectangle<int> area)
{
	const float scale = Component::getApproximateScaleFactorForComponent(this);
	const int width = roundToInt(float(area.getWidth()) * scale);
	const int height = roundToInt(float(area.getHeight()) * scale);
	auto cached = m_cache.find(page);
	if (cached != m_cache.end() && cached->second.isValid() &&
		(m_zooming || (cached->second.getWidth() == width && cached->second.getHeight() == height)))
	{
		return cached->second;
	}
	juce::Image image = m_document.RenderPage(page, width, height);
	m_cache[page] = image;
	return image;
}

// The pages after the ones shown are drawn after the current ones have been shown, so turning
// or scrolling forward does not wait for the drawing. The cache keeps the pages around the
// ones shown.
void PdfScoreComponent::PrefetchNextPages()
{
	GuiHelper::CallAsync(this, [this]()
	{
		if (m_zooming)
		{
			return;
		}
		const Array<int> shown = ShownPages();
		if (shown.isEmpty())
		{
			return;
		}
		const int first = shown.getFirst();
		const int last = shown.getLast();
		const int count = m_document.GetPageCount();
		if (IsScrolled())
		{
			if (last + 1 < count)
			{
				GetPageImage(last + 1, m_scrolled[(size_t)(last + 1)]);
			}
		}
		else
		{
			const int next = m_firstPage + PagesPerView();
			const Array<juce::Rectangle<int>> pages = LayoutPages(next);
			for (int i = 0; i < pages.size(); i++)
			{
				GetPageImage(next + i, pages[i]);
			}
		}
		const int keepFrom = first - shown.size();
		const int keepTo = last + shown.size() + 1;
		for (auto it = m_cache.begin(); it != m_cache.end();)
		{
			const bool keep = it->first >= keepFrom && it->first <= keepTo;
			it = keep ? std::next(it) : m_cache.erase(it);
		}
	});
}

void PdfScoreComponent::paint(Graphics& g)
{
	g.fillAll(BackgroundColour);

	if (m_error.isNotEmpty())
	{
		g.setColour(ErrorColour);
		g.setFont(16);
		g.drawFittedText(m_error + "\n" + m_errorFile.getFileName(),
			juce::Rectangle<int>(20, 80, getWidth() - 40, getHeight() - 100), Justification::centredTop, 100, 1);
		return;
	}
	if (!m_document.IsOpen())
	{
		return;
	}

	{
		Graphics::ScopedSaveState state(g);
		g.reduceClipRegion(0, 0, getWidth(), ViewHeight());
		// during a pinch the view is shown enlarged (or reduced) around the fingers
		if (m_pinchScale != 1.0f)
		{
			g.addTransform(AffineTransform::scale(m_pinchScale, m_pinchScale, m_pinchCentre.x, m_pinchCentre.y));
		}

		const Array<int> shown = ShownPages();
		g.setImageResamplingQuality(Graphics::highResamplingQuality);
		for (int page : shown)
		{
			const juce::Rectangle<int> rect = PageRect(page);
			const juce::Image image = GetPageImage(page, rect);
			if (image.isValid())
			{
				g.drawImage(image, rect.toFloat());
			}
			else
			{
				g.setColour(Colours::white);
				g.fillRect(rect);
			}
			g.setColour(PageBorderColour);
			g.drawRect(rect.expanded(1), 1);
		}

		// the measure and the beat being played, and the A–B marks
		if (m_map.IsLoaded() && m_position.measure > 0)
		{
			const PdfScoreMap::Highlight highlight = m_map.GetHighlight(m_position.measure, m_position.beat);
			for (const PdfScoreMap::Place& measure : highlight.measures)
			{
				const juce::Rectangle<float> area = ToView(measure);
				if (!area.isEmpty())
				{
					DrawMeasureCorners(g, area);
				}
			}
			const juce::Rectangle<float> beat = ToView(highlight.beatLine);
			if (beat.getHeight() > 0)
			{
				// from the upper corner marks to the lower ones; its width: 1 mm on the page
				const float gap = MeasureMarkGap(beat.getHeight());
				const juce::Point<float> pageSize = m_document.GetPageSize(highlight.beatLine.page);
				const float pageWidth = float(PageRect(highlight.beatLine.page).getWidth());
				const float width = pageSize.x > 0.0f ?
					jmax(1.0f, BeatLineMillimetres * 72.0f / 25.4f * pageWidth / pageSize.x) : 3.0f;
				g.setColour(BeatLineColour);
				g.fillRect(beat.getX() - width / 2, beat.getY() - gap, width, beat.getHeight() + 2 * gap);
			}
		}
		if (m_map.IsLoaded())
		{
			DrawMark(g, 1, "A");
			DrawMark(g, 2, "B");
		}
	}

	// zoomed in: where the view is in the whole score
	if (IsScrolled() && ContentHeight() > ViewHeight())
	{
		const juce::Rectangle<float> track(float(getWidth() - 7), float(Margin), 4.0f, float(ViewHeight() - 2 * Margin));
		const float content = float(ContentHeight());
		const float thumbTop = track.getY() + track.getHeight() * m_scrollY / content;
		const float thumbHeight = jmax(12.0f, track.getHeight() * float(ViewHeight()) / content);
		g.setColour(ScrollTrackColour);
		g.fillRoundedRectangle(track, 2.0f);
		g.setColour(ScrollThumbColour);
		g.fillRoundedRectangle(track.getX(), thumbTop, track.getWidth(), jmin(thumbHeight, track.getBottom() - thumbTop), 2.0f);
	}

	// the page numbers: "1–2 / 6" or "3 / 6"
	const Array<int> shown = ShownPages();
	if (!shown.isEmpty())
	{
		String text(shown.getFirst() + 1);
		if (shown.size() > 1)
		{
			text << String::fromUTF8("\xe2\x80\x93") << (shown.getLast() + 1);
		}
		text << " / " << m_document.GetPageCount();
		g.setColour(TextColour);
		g.setFont(14);
		g.drawText(text, 0, getHeight() - FooterHeight + 3, getWidth(), FooterHeight - 6, Justification::centred);
	}
}

void PdfScoreComponent::resized()
{
	if (m_document.IsOpen())
	{
		// the zoom that fits may change, and with it the layout
		const Array<int> shown = ShownPages();
		const int top = shown.isEmpty() ? m_firstPage : shown.getFirst();
		LayoutScrolled();
		m_scrollY = 0;
		ShowPage(top);
		ShowPlayedMeasure();
	}
}

//==============================================================================
// mouse and keys

void PdfScoreComponent::mouseDown(const MouseEvent& event)
{
	grabKeyboardFocus(); // for the page turning and zoom keys
	m_pinch.Down(event);
	if (m_pinch.IsActive())
	{
		// the second finger: a pinch, not dragging
		m_dragMark = 0;
		m_dragScroll = false;
		m_pinchScale = 1.0f;
		return;
	}
	m_dragMark = 0;
	m_dragScroll = false;
	if (!event.mods.isLeftButtonDown())
	{
		return;
	}
	if (m_map.IsLoaded())
	{
		// Ctrl+click: the A mark there, Ctrl+Shift+click: the B mark there
		if (event.mods.isCtrlDown())
		{
			SetMarkAt(event.getPosition(), event.mods.isShiftDown());
			return;
		}
		// pressed on an A–B mark: it is dragged
		m_dragMark = MarkAt(event.getPosition());
		if (m_dragMark > 0)
		{
			m_dragLoop = m_loop;
			m_dragLoopStart = m_loopStart;
			m_dragPos = m_dragMark == 1 ? (m_loop.begin.measure > 0 ? m_loop.begin : m_loopStart) : m_loop.end;
			return;
		}
	}
	// zoomed in: the pages are dragged (scrolled)
	if (IsScrolled() && !event.mods.isCtrlDown())
	{
		m_dragScroll = true;
		m_dragStartY = event.position.y;
		m_dragStartScroll = m_scrollY;
	}
}

void PdfScoreComponent::mouseDrag(const MouseEvent& event)
{
	float scale = 1.0f;
	juce::Point<float> centre;
	if (m_pinch.Update(event, scale, centre))
	{
		// the zoom is applied when the pinch ends; until then the view is shown enlarged
		const int zoom = jlimit(100, MaxZoom(), roundToInt(float(EffectiveZoom()) * scale));
		m_pinchScale = float(zoom) / float(EffectiveZoom());
		m_pinchCentre = centre;
		m_zoomIndicator.Show(zoom);
		repaint();
		return;
	}
	if (m_pinch.IsActive())
	{
		return;
	}
	if (m_dragMark > 0)
	{
		PianoController::Position pos{0, 0};
		if (PositionAt(event.getPosition(), pos))
		{
			m_dragPos = pos;
			repaint();
		}
		return;
	}
	if (m_dragScroll)
	{
		ScrollTo(m_dragStartScroll - (event.position.y - m_dragStartY));
	}
}

void PdfScoreComponent::mouseUp(const MouseEvent& event)
{
	if (m_pinch.Up(event))
	{
		// the pinch has ended: the zoom it shows is applied around its centre
		const int zoom = roundToInt(float(EffectiveZoom()) * m_pinchScale);
		const juce::Point<float> centre = m_pinchCentre;
		m_pinchScale = 1.0f;
		ApplyZoom(zoom, centre);
		repaint();
		return;
	}
	if (m_dragScroll)
	{
		m_dragScroll = false;
		if (event.mouseWasDraggedSinceMouseDown())
		{
			// the dragging has ended: while the song plays, back to the measure being played
			if (m_pianoController.GetPlaying())
			{
				m_returnTimer.stopTimer();
				ShowPlayedMeasure();
			}
			return;
		}
	}
	if (m_dragMark > 0)
	{
		// the mark dropped: the new A–B loop (nothing if the loop changed meanwhile)
		const int mark = m_dragMark;
		const PianoController::Position pos = m_dragPos;
		m_dragMark = 0;
		const bool loopChanged = !(m_loop.begin == m_dragLoop.begin) || !(m_loop.end == m_dragLoop.end) ||
			!(m_loopStart == m_dragLoopStart);
		if (loopChanged)
		{
			// changed meanwhile: the loop as it is now stays
		}
		else if (mark == 1 && m_loop.begin.measure > 0 && !(pos == m_loop.begin) &&
			(m_loop.end.measure <= 0 || Before(pos, m_loop.end)))
		{
			m_pianoController.SetLoop({pos, m_loop.end});
		}
		else if (mark == 1 && m_loop.begin.measure <= 0 && !(pos == m_loopStart))
		{
			m_pianoController.SetLoopStart(pos);
		}
		else if (mark == 2 && !(pos == m_loop.end) && Before(m_loop.begin, pos))
		{
			m_pianoController.SetLoop({m_loop.begin, pos});
		}
		repaint();
		return;
	}
	if (event.mods.isCtrlDown() || event.mouseWasDraggedSinceMouseDown() || !event.mods.isLeftButtonDown())
	{
		return;
	}
	// a click beside the pages turns them back (left half) or forward (right half)
	juce::Point<float> onPage;
	if (PageAt(event.getPosition(), onPage) < 0 && event.y < ViewHeight())
	{
		TurnPage(event.x < getWidth() / 2 ? -1 : 1);
		ScrolledByHand();
	}
}

void PdfScoreComponent::mouseMove(const MouseEvent& event)
{
	// over an A–B mark: it can be dragged
	setMouseCursor(m_map.IsLoaded() && MarkAt(event.getPosition()) > 0 ?
		MouseCursor::LeftRightResizeCursor : MouseCursor::NormalCursor);
}

// A double click on a measure: the playback goes there (to its first beat).
void PdfScoreComponent::mouseDoubleClick(const MouseEvent& event)
{
	if (!m_map.IsLoaded() || event.mods.isCtrlDown() || MarkAt(event.getPosition()) > 0)
	{
		return;
	}
	PianoController::Position pos{0, 0};
	if (PositionAt(event.getPosition(), pos))
	{
		m_pianoController.SetPosition({pos.measure, 1});
	}
}

// Ctrl+wheel zooms. Otherwise at 100% one step of a mouse wheel turns one page (or pair of
// pages; the small steps of a touchpad are added up first); zoomed in, the wheel scrolls.
void PdfScoreComponent::mouseWheelMove(const MouseEvent& event, const MouseWheelDetails& details)
{
	if (ScoreZoom::IsZoomWheel(event))
	{
		ZoomBy(ScoreZoom::WheelSteps(details, m_zoomWheel), event.position);
		return;
	}
	if (IsScrolled())
	{
		ScrollTo(m_scrollY - details.deltaY * 300.0f);
		ScrolledByHand();
		return;
	}
	if (details.isInertial)
	{
		return;
	}
	m_wheel += details.deltaY;
	if (m_wheel <= -0.1f)
	{
		m_wheel = 0;
		TurnPage(1);
		ScrolledByHand();
	}
	else if (m_wheel >= 0.1f)
	{
		m_wheel = 0;
		TurnPage(-1);
		ScrolledByHand();
	}
}

bool PdfScoreComponent::keyPressed(const KeyPress& key)
{
	if (!m_document.IsOpen())
	{
		return false;
	}
	switch (ScoreZoom::KeyOf(key))
	{
		case ScoreZoom::Key::zoomIn:
			ZoomBy(1, getLocalBounds().getCentre().toFloat());
			return true;
		case ScoreZoom::Key::zoomOut:
			ZoomBy(-1, getLocalBounds().getCentre().toFloat());
			return true;
		case ScoreZoom::Key::reset:
			ResetZoom();
			return true;
		case ScoreZoom::Key::none:
			break;
	}
	if (key == KeyPress::pageDownKey || key == KeyPress::rightKey)
	{
		TurnPage(1);
		ScrolledByHand();
		return true;
	}
	if (key == KeyPress::pageUpKey || key == KeyPress::leftKey)
	{
		TurnPage(-1);
		ScrolledByHand();
		return true;
	}
	if (key == KeyPress::downKey || key == KeyPress::upKey)
	{
		const int direction = key == KeyPress::downKey ? 1 : -1;
		if (IsScrolled())
		{
			ScrollTo(m_scrollY + float(direction) * 60.0f);
		}
		else
		{
			TurnPage(direction);
		}
		ScrolledByHand();
		return true;
	}
	if (key == KeyPress::homeKey)
	{
		IsScrolled() ? ScrollTo(0) : ShowPage(0);
		ScrolledByHand();
		return true;
	}
	if (key == KeyPress::endKey)
	{
		IsScrolled() ? ScrollTo(float(ContentHeight())) : ShowPage(m_document.GetPageCount() - 1);
		ScrolledByHand();
		return true;
	}
	return false;
}
