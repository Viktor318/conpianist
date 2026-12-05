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

namespace
{
	const Colour BackgroundColour(0xff323e44); // as the main window
	const Colour PageBorderColour(0xff4e5b62);
	const Colour TextColour(167, 172, 176);
	const Colour ErrorColour(230, 120, 90);
	const Colour MeasureFillColour(0x33378add);  // the measure being played
	const Colour MeasureLineColour(0x99185fa5);
	const Colour BeatLineColour(0xffd85a30);     // the beat being played
	const Colour MarkColour(0xff1d9e75);         // the A–B marks

	bool Before(PianoController::Position a, PianoController::Position b)
	{
		return a.measure < b.measure || (a.measure == b.measure && a.beat < b.beat);
	}
}

PdfScoreComponent::PdfScoreComponent(PianoController& pianoController) :
	m_pianoController(pianoController)
{
	setOpaque(true); // covers the hint text of the score view below it
	setWantsKeyboardFocus(true);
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
	m_map.Load(file.withFileExtension(".json")); // without it the score is only shown
	ShowPage(0);
	UpdateSongState();
	return true;
}

void PdfScoreComponent::Close()
{
	m_document.Close();
	m_map.Clear();
	m_cache.clear();
	m_error = String();
	m_errorFile = File();
	m_firstPage = 0;
	m_wheel = 0;
	m_position = {0, 0};
	m_dragMark = 0;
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
	m_firstPage = first;
	// two pages are shown in pairs (1–2, 3–4 ...), so a page keeps its side
	if (PagesPerView() == 2 || (first % 2 == 1 && LayoutPages(first - 1).size() > 1))
	{
		m_firstPage = first - first % 2;
	}
	repaint();
	PrefetchNextPages();
}

void PdfScoreComponent::TurnPage(int direction)
{
	const int perView = PagesPerView();
	const int first = m_firstPage + direction * perView;
	if (first >= 0 && first < m_document.GetPageCount() && first != m_firstPage)
	{
		ShowPage(first);
	}
}

bool PdfScoreComponent::IsPageShown(int page) const
{
	return page >= m_firstPage && page < m_firstPage + LayoutPages(m_firstPage).size();
}

juce::Rectangle<float> PdfScoreComponent::ToView(const PdfScoreMap::Place& place) const
{
	if (!IsPageShown(place.page))
	{
		return {};
	}
	const juce::Rectangle<float> page = LayoutPages(m_firstPage)[place.page - m_firstPage].toFloat();
	return {page.getX() + place.area.getX() * page.getWidth(), page.getY() + place.area.getY() * page.getHeight(),
		place.area.getWidth() * page.getWidth(), place.area.getHeight() * page.getHeight()};
}

int PdfScoreComponent::PageAt(juce::Point<int> point, juce::Point<float>& onPage) const
{
	const Array<juce::Rectangle<int>> pages = LayoutPages(m_firstPage);
	for (int i = 0; i < pages.size(); i++)
	{
		if (pages[i].contains(point))
		{
			onPage = {float(point.x - pages[i].getX()) / float(pages[i].getWidth()),
				float(point.y - pages[i].getY()) / float(pages[i].getHeight())};
			return m_firstPage + i;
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

// Turns to the page of the beat being played (or of its measure), if it is not shown.
void PdfScoreComponent::ShowPlayedMeasure()
{
	if (!m_map.IsLoaded())
	{
		return;
	}
	const PdfScoreMap::Highlight highlight = m_map.GetHighlight(m_position.measure, m_position.beat);
	const int page = highlight.beatLine.page >= 0 ? highlight.beatLine.page :
		!highlight.measures.isEmpty() ? highlight.measures.getFirst().page : -1;
	if (page >= 0 && !IsPageShown(page))
	{
		ShowPage(page);
	}
}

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

juce::Image PdfScoreComponent::GetPageImage(int page, juce::Rectangle<int> area)
{
	const float scale = Component::getApproximateScaleFactorForComponent(this);
	const int width = roundToInt(float(area.getWidth()) * scale);
	const int height = roundToInt(float(area.getHeight()) * scale);
	auto cached = m_cache.find(page);
	if (cached != m_cache.end() && cached->second.getWidth() == width && cached->second.getHeight() == height)
	{
		return cached->second;
	}
	juce::Image image = m_document.RenderPage(page, width, height);
	m_cache[page] = image;
	return image;
}

// The pages of the next view are drawn after the current ones have been shown, so turning
// forward does not wait for the drawing. The cache keeps the pages around the current ones.
void PdfScoreComponent::PrefetchNextPages()
{
	GuiHelper::CallAsync(this, [this]()
	{
		const int perView = PagesPerView();
		const int next = m_firstPage + perView;
		const Array<juce::Rectangle<int>> pages = LayoutPages(next);
		for (int i = 0; i < pages.size(); i++)
		{
			GetPageImage(next + i, pages[i]);
		}
		for (auto it = m_cache.begin(); it != m_cache.end();)
		{
			const bool keep = it->first >= m_firstPage - perView && it->first < next + perView;
			it = keep ? std::next(it) : m_cache.erase(it);
		}
	});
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

	const Array<juce::Rectangle<int>> pages = LayoutPages(m_firstPage);
	g.setImageResamplingQuality(Graphics::highResamplingQuality);
	for (int i = 0; i < pages.size(); i++)
	{
		const juce::Image image = GetPageImage(m_firstPage + i, pages[i]);
		if (image.isValid())
		{
			g.drawImage(image, pages[i].toFloat());
		}
		else
		{
			g.setColour(Colours::white);
			g.fillRect(pages[i]);
		}
		g.setColour(PageBorderColour);
		g.drawRect(pages[i].expanded(1), 1);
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
				g.setColour(MeasureFillColour);
				g.fillRect(area);
				g.setColour(MeasureLineColour);
				g.drawRect(area, 1.0f);
			}
		}
		const juce::Rectangle<float> beat = ToView(highlight.beatLine);
		if (beat.getHeight() > 0)
		{
			g.setColour(BeatLineColour);
			g.fillRect(beat.getX() - 1.0f, beat.getY(), 2.0f, beat.getHeight());
		}
	}
	if (m_map.IsLoaded())
	{
		DrawMark(g, 1, "A");
		DrawMark(g, 2, "B");
	}

	// the page numbers: "1–2 / 6" or "3 / 6"
	const int count = m_document.GetPageCount();
	String text(m_firstPage + 1);
	if (pages.size() > 1)
	{
		text << String::fromUTF8("\xe2\x80\x93") << (m_firstPage + 2);
	}
	text << " / " << count;
	g.setColour(TextColour);
	g.setFont(14);
	g.drawText(text, 0, getHeight() - FooterHeight + 3, getWidth(), FooterHeight - 6, Justification::centred);
}

void PdfScoreComponent::resized()
{
	if (m_document.IsOpen())
	{
		ShowPage(m_firstPage); // the number of pages side by side may change
		ShowPlayedMeasure();
	}
}

void PdfScoreComponent::mouseDown(const MouseEvent& event)
{
	grabKeyboardFocus(); // for the page turning keys
	m_dragMark = 0;
	if (!m_map.IsLoaded() || !event.mods.isLeftButtonDown())
	{
		return;
	}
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
	}
}

void PdfScoreComponent::mouseDrag(const MouseEvent& event)
{
	if (m_dragMark > 0)
	{
		PianoController::Position pos{0, 0};
		if (PositionAt(event.getPosition(), pos))
		{
			m_dragPos = pos;
			repaint();
		}
	}
}

void PdfScoreComponent::mouseUp(const MouseEvent& event)
{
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
	if (PageAt(event.getPosition(), onPage) < 0 && event.y < getHeight() - FooterHeight)
	{
		TurnPage(event.x < getWidth() / 2 ? -1 : 1);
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

// One step of a mouse wheel turns one page (or pair of pages); the small steps of a touchpad
// are added up first.
void PdfScoreComponent::mouseWheelMove(const MouseEvent&, const MouseWheelDetails& details)
{
	if (details.isInertial)
	{
		return;
	}
	m_wheel += details.deltaY;
	if (m_wheel <= -0.1f)
	{
		m_wheel = 0;
		TurnPage(1);
	}
	else if (m_wheel >= 0.1f)
	{
		m_wheel = 0;
		TurnPage(-1);
	}
}

bool PdfScoreComponent::keyPressed(const KeyPress& key)
{
	if (!m_document.IsOpen())
	{
		return false;
	}
	if (key == KeyPress::pageDownKey || key == KeyPress::rightKey || key == KeyPress::downKey)
	{
		TurnPage(1);
		return true;
	}
	if (key == KeyPress::pageUpKey || key == KeyPress::leftKey || key == KeyPress::upKey)
	{
		TurnPage(-1);
		return true;
	}
	if (key == KeyPress::homeKey)
	{
		ShowPage(0);
		return true;
	}
	if (key == KeyPress::endKey)
	{
		ShowPage(m_document.GetPageCount() - 1);
		return true;
	}
	return false;
}
