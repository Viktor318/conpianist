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

#include "ScoreZoom.h"

#include <cmath>

namespace ScoreZoom
{

bool IsZoomWheel(const MouseEvent& event)
{
	return event.mods.isCommandDown(); // Ctrl on Windows, Cmd on the Mac
}

int WheelSteps(const MouseWheelDetails& details, float& rest)
{
	if (details.isInertial)
	{
		return 0;
	}
	// One step a notch of a mouse wheel. On Windows JUCE gives the same delta for a notch
	// whatever the number of lines set in Windows (120 / 2 / 256); a touchpad sends smaller
	// deltas: they are added up, a notch's worth makes a step.
	const float Notch = 120.0f * 0.5f / 256.0f;
	rest += details.deltaY;
	const int steps = (int)(rest / Notch);
	rest -= (float)steps * Notch;
	return jlimit(-3, 3, steps);
}

Key KeyOf(const KeyPress& key)
{
	if (!key.getModifiers().isCommandDown())
	{
		return Key::none;
	}
	const int code = key.getKeyCode();
	const juce_wchar c = key.getTextCharacter();
	if (c == '+' || c == '=' || code == '+' || code == '=' || code == KeyPress::numberPadAdd)
	{
		return Key::zoomIn;
	}
	if (c == '-' || code == '-' || code == KeyPress::numberPadSubtract)
	{
		return Key::zoomOut;
	}
	if (c == '0' || code == '0' || code == KeyPress::numberPad0)
	{
		return Key::reset;
	}
	return Key::none;
}

PopupMenu Menu(int zoom, int firstId, bool canZoomIn, bool canZoomOut)
{
	PopupMenu menu;
	menu.addItem(PopupMenu::Item(TRANS("Now: PERCENT%").replace("PERCENT", String(zoom))).setEnabled(false));
	menu.addSeparator();
	auto item = [&](int id, const String& text, bool enabled, const char* shortcut)
	{
		PopupMenu::Item i(text);
		i.itemID = id;
		i.isEnabled = enabled;
#if !JUCE_IOS
		i.shortcutKeyDescription = String::fromUTF8(shortcut);
#else
		ignoreUnused(shortcut);
#endif
		menu.addItem(i);
	};
	item(firstId, TRANS("Larger"), canZoomIn, "Ctrl +");
	item(firstId + 1, TRANS("Smaller"), canZoomOut, "Ctrl \xe2\x88\x92");
	item(firstId + 2, TRANS("Original size (100%)"), zoom != 100, "Ctrl 0");
	return menu;
}

//==============================================================================
void Pinch::Down(const MouseEvent& event)
{
	m_touches[event.source.getIndex()] = event.position;
	if (m_touches.size() == 2)
	{
		const juce::Point<float> a = m_touches.begin()->second;
		const juce::Point<float> b = std::next(m_touches.begin())->second;
		m_startDistance = a.getDistanceFrom(b);
		m_active = m_startDistance > 10.0f;
	}
}

bool Pinch::Update(const MouseEvent& event, float& scale, juce::Point<float>& centre)
{
	auto touch = m_touches.find(event.source.getIndex());
	if (touch == m_touches.end())
	{
		return false;
	}
	touch->second = event.position;
	if (!m_active || m_touches.size() != 2)
	{
		return false;
	}
	const juce::Point<float> a = m_touches.begin()->second;
	const juce::Point<float> b = std::next(m_touches.begin())->second;
	scale = a.getDistanceFrom(b) / m_startDistance;
	centre = (a + b) / 2.0f;
	return true;
}

bool Pinch::Up(const MouseEvent& event)
{
	m_touches.erase(event.source.getIndex());
	const bool ended = m_active;
	m_active = false; // a pinch ends when one of the fingers is lifted
	return ended;
}

//==============================================================================
Indicator::Indicator()
{
	setInterceptsMouseClicks(false, false);
	setVisible(false);
}

void Indicator::Show(int zoom)
{
	m_zoom = zoom;
	if (auto* parent = getParentComponent())
	{
		setBounds(parent->getWidth() / 2 - 32, 12, 64, 26);
	}
	setVisible(true);
	toFront(false);
	repaint();
	startTimer(1000);
}

void Indicator::paint(Graphics& g)
{
	g.setColour(Colours::black.withAlpha(0.65f));
	g.fillRoundedRectangle(getLocalBounds().toFloat(), 13.0f);
	g.setColour(Colours::white);
	g.setFont(FontOptions(14.0f));
	g.drawText(String(m_zoom) + "%", getLocalBounds(), Justification::centred);
}

void Indicator::timerCallback()
{
	stopTimer();
	setVisible(false);
}

}
