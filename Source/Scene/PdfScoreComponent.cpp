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
}

PdfScoreComponent::PdfScoreComponent()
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
	ShowPage(0);
	return true;
}

void PdfScoreComponent::Close()
{
	m_document.Close();
	m_cache.clear();
	m_error = String();
	m_errorFile = File();
	m_firstPage = 0;
	m_wheel = 0;
	repaint();
}

int PdfScoreComponent::PagesPerView() const
{
	return LayoutPages(m_firstPage).size() > 1 ? 2 : 1;
}

// Every page is as high as the view allows; two pages are shown if both fit in the width.
// A page that is too wide even alone is made smaller to fit in the width.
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
	const bool two = first + 1 < count &&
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
	}
}

void PdfScoreComponent::mouseDown(const MouseEvent&)
{
	grabKeyboardFocus(); // for the page turning keys
}

// A click in the left or right quarter of the view turns the page back or forward.
void PdfScoreComponent::mouseUp(const MouseEvent& event)
{
	if (event.mouseWasDraggedSinceMouseDown() || !event.mods.isLeftButtonDown())
	{
		return;
	}
	if (event.x < getWidth() / 4)
	{
		TurnPage(-1);
	}
	else if (event.x > getWidth() * 3 / 4)
	{
		TurnPage(1);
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
