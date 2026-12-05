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

#include <map>

// The zoom of the score views (MusicXML and PDF), independent of the zoom of the user
// interface: in percent, 100 is the default size. What both views share: the zoom steps of
// the mouse wheel with Ctrl and of the keys Ctrl+"+", Ctrl+"-" and Ctrl+0, the pinch of two
// fingers on the iPad, the "Zoom" submenu and the percent shown for a moment while zooming.
namespace ScoreZoom
{
	constexpr int Step = 10;

	// Ctrl+mouse wheel (on a Windows touchpad the pinch also comes like this): the steps to
	// zoom in (+) or out (-); the small steps of a touchpad are added up in "rest". 0 if the
	// event is not a zoom or the movement is not a whole step yet.
	bool IsZoomWheel(const MouseEvent& event);
	int WheelSteps(const MouseWheelDetails& details, float& rest);

	// Ctrl+"+" (or "="), Ctrl+"-", Ctrl+0, also on the number pad
	enum class Key { none, zoomIn, zoomOut, reset };
	Key KeyOf(const KeyPress& key);

	// The "Zoom" submenu: the current zoom (not selectable), Larger, Smaller and Original size.
	// The items have the ids firstId (larger), firstId + 1 (smaller) and firstId + 2 (original).
	PopupMenu Menu(int zoom, int firstId, bool canZoomIn, bool canZoomOut);

	// The pinch of two fingers on a touch screen: the touches of a view are passed here. While
	// two fingers are down, Update gives the scale since the pinch started and the point in the
	// middle of the fingers (in the coordinates of the view).
	class Pinch
	{
	public:
		void Down(const MouseEvent& event);
		bool Update(const MouseEvent& event, float& scale, juce::Point<float>& centre);
		// true if the pinch has ended with this touch (the zoom can be applied then)
		bool Up(const MouseEvent& event);
		bool IsActive() const { return m_active; }

	private:
		std::map<int, juce::Point<float>> m_touches; // the fingers down, by their index
		float m_startDistance = 0;
		bool m_active = false;
	};

	// The percent shown in the middle at the top of a view while zooming; it disappears about
	// a second after the last change.
	class Indicator : public Component, private Timer
	{
	public:
		Indicator();
		// Shows the zoom over the parent (the view), at its top.
		void Show(int zoom);
		void paint(Graphics& g) override;

	private:
		void timerCallback() override;
		int m_zoom = 100;
	};
}
