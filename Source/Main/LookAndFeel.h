/*
 *  This file is part of ConPianist. See <https://github.com/Viktor318/conpianist>.
 *  Fork of the original project <https://github.com/hugbug/conpianist>.
 *
 *  Copyright (C) 2018 Andrey Prygunkov <hugbug@users.sourceforge.net>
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

class LookAndFeel : public juce::LookAndFeel_V4
{
public:
	void drawButtonBackground(Graphics&, Button&, const Colour& backgroundColour,
		bool isMouseOverButton, bool isButtonDown) override;

	void drawButtonText(Graphics&, TextButton&, bool shouldDrawButtonAsHighlighted,
		bool shouldDrawButtonAsDown) override;

	void drawToggleButton(Graphics&, ToggleButton&, bool shouldDrawButtonAsHighlighted,
		bool shouldDrawButtonAsDown) override;

	// The area a button is drawn in: its bounds, except for the - and + buttons of a
	// slider, which are drawn 3 pixels apart from the value box and from each other.
	static Rectangle<int> buttonArea(Button& button);

	void drawImageButton(Graphics&, Image*,
		int imageX, int imageY, int imageW, int imageH,
		const Colour& overlayColour, float imageOpacity, ImageButton&) override;

	void drawLinearSlider(Graphics&, int x, int y, int width, int height,
		float sliderPos, float minSliderPos, float maxSliderPos,
		const Slider::SliderStyle, Slider&) override;

	void drawRotarySlider(Graphics&, int x, int y, int width, int height,
		float sliderPosProportional, float rotaryStartAngle,
		float rotaryEndAngle, Slider&) override;

	void drawLabel(Graphics&, Label&) override;

	void drawTickBox(Graphics&, Component&, float x, float y, float w, float h,
		bool ticked, bool isEnabled, bool shouldDrawButtonAsHighlighted,
		bool shouldDrawButtonAsDown) override;

	// The title bar of a tool window shown inside the main window (iPad, see ToolWindow):
	// its name on the left in the size of the texts of the program, a line below it.
	void drawDocumentWindowTitleBar(DocumentWindow&, Graphics&, int w, int h,
		int titleSpaceX, int titleSpaceW, const Image* icon, bool drawTitleTextOnLeft) override;
	// Its close button (a white cross, the red one of JUCE is hardly seen on the dark bar)
	// and its frame (a light line: the window has the colour of the main window).
	Button* createDocumentWindowButton(int buttonType) override;
	void drawResizableWindowBorder(Graphics&, int w, int h, const BorderSize<int>& border,
		ResizableWindow&) override;

	// iPad (GuiHelper::TouchUi): the rows of the menus and of the lists of the combo
	// boxes are high enough for a finger, and the scroll bars are wider.
	void getIdealPopupMenuItemSize(const String& text, bool isSeparator, int standardMenuItemHeight,
		int& idealWidth, int& idealHeight) override;
	int getDefaultScrollbarWidth() override;

	// The message boxes and questions of the program (iPad: above the tool windows).
	std::unique_ptr<AlertWindow> createAlertWindowForOptions(const MessageBoxOptions&) override;
};
