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

#include "LookAndFeel.h"
#include "GuiHelper.h"

void ::LookAndFeel::drawButtonBackground(Graphics& gr, Button& btn, const Colour& backgroundColour,
	bool isMouseOverButton, bool isButtonDown)
{
	bool toggle = btn.getProperties().contains("toggle");
	bool tab = btn.getProperties().contains("tab");
	bool live = btn.getProperties().contains("live"); // Mixer channel used for Live Play only
	bool enabled = btn.isEnabled();

	Colour outline = live && enabled ? Colours::white : Colour(toggle && enabled ? 0xFEEE6C0A : 0xff4e5b62);
	Colour fill = Colour(0x0);

	if (((isMouseOverButton || isButtonDown) && !toggle) || (btn.getToggleState() && (toggle || tab)))
	{
		fill = Colour(!enabled ? 0xff4e5b62 : toggle ? 0xFEEE6C0A : tab ? 0xff4e5b62 : 0xff3D484E);
	}

	Rectangle<int> r = buttonArea(btn);

	// a section of the style (Accompaniment window): filled, so that it stands out from the
	// other buttons; the only outline is the white one of the section that comes next
	if (btn.getProperties().contains("section"))
	{
		const float outlineWidth = 2.5f;
		const Rectangle<float> area = r.toFloat().reduced(outlineWidth / 2);
		const Colour sectionColour(0xff5a6a73);
		gr.setColour(!enabled ? Colour(0xff3D484E) : toggle ? Colour(0xFEEE6C0A) :
			isMouseOverButton || isButtonDown ? sectionColour.brighter(isButtonDown ? 0.3f : 0.15f) : sectionColour);
		gr.fillRoundedRectangle(area, 5.0f);
		if (live && enabled)
		{
			gr.setColour(outline);
			gr.drawRoundedRectangle(area, 5.0f, outlineWidth);
		}
		return;
	}

	gr.setColour(fill);
	if (tab)
	{
		gr.fillRect(r.getX(), r.getY(), r.getWidth(), r.getHeight());
		gr.setColour(outline);
		gr.drawRect(r.getX(), r.getY(), r.getWidth(), r.getHeight());
	}
	else
	{
		gr.fillRoundedRectangle(r.getX(), r.getY(), r.getWidth(), r.getHeight(), 5);
		gr.setColour(outline);
		gr.drawRoundedRectangle(r.getX(), r.getY(), r.getWidth(), r.getHeight(), 5, 2);
	}
}

// The - and + buttons of a slider are laid out by the slider itself, touching the value
// box and each other. They are drawn narrower instead, so that the elements of a row are
// at least 3 pixels apart: each button leaves 3 pixels free on the side of the value box.
Rectangle<int> (::LookAndFeel::buttonArea)(Button& button)
{
	Rectangle<int> area = button.getLocalBounds();
	if (auto* slider = dynamic_cast<Slider*>(button.getParentComponent()))
	{
		if (slider->getSliderStyle() == Slider::IncDecButtons)
		{
			const int gap = 3;
			if (slider->getTextBoxPosition() == Slider::TextBoxRight)
			{
				area.removeFromRight(gap);
			}
			else
			{
				area.removeFromLeft(gap);
			}
		}
	}
	return area;
}

void ::LookAndFeel::drawButtonText(Graphics& gr, TextButton& button,
	bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown)
{
	const Rectangle<int> area = buttonArea(button);
	if (area == button.getLocalBounds())
	{
		LookAndFeel_V4::drawButtonText(gr, button, shouldDrawButtonAsHighlighted, shouldDrawButtonAsDown);
		return;
	}
	// a narrowed button: the text in the middle of the drawn area
	gr.setFont(getTextButtonFont(button, button.getHeight()));
	gr.setColour(button.findColour(button.getToggleState() ? TextButton::textColourOnId : TextButton::textColourOffId)
		.withMultipliedAlpha(button.isEnabled() ? 1.0f : 0.5f));
	gr.drawFittedText(button.getButtonText(), area, Justification::centred, 1);
}

// A toggle button with the "push" property is drawn like a text button that is on or off
// (a row of them is a choice: iPad, the Playback and Live Play of the left panel).
void ::LookAndFeel::drawToggleButton(Graphics& gr, ToggleButton& button,
	bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown)
{
	if (!button.getProperties().contains("push"))
	{
		LookAndFeel_V4::drawToggleButton(gr, button, shouldDrawButtonAsHighlighted, shouldDrawButtonAsDown);
		return;
	}
	drawButtonBackground(gr, button, button.findColour(TextButton::buttonColourId),
		shouldDrawButtonAsHighlighted, shouldDrawButtonAsDown);
	gr.setFont(withDefaultMetrics(FontOptions(jmin(16.0f, (float)button.getHeight() * 0.6f))));
	gr.setColour(button.findColour(button.getToggleState() ? TextButton::textColourOnId : TextButton::textColourOffId)
		.withMultipliedAlpha(button.isEnabled() ? 1.0f : 0.5f));
	gr.drawFittedText(button.getButtonText(), button.getLocalBounds().reduced(4, 0), Justification::centred, 1);
}

void ::LookAndFeel::drawImageButton(Graphics& gr, Image* im,
	int imageX, int imageY, int imageW, int imageH,
	const Colour& overlayColour, float imageOpacity, ImageButton& btn)
{
	bool enabled = btn.isEnabled();

	Rectangle<int> r = btn.getLocalBounds();
	gr.setColour(Colour(enabled ? 0xFEEE6C0A : 0xff4e5b62));

	if (btn.getToggleState())
	{
		gr.fillRoundedRectangle(r.getX(), r.getY(), r.getWidth(), r.getHeight(), 5);
		gr.drawRoundedRectangle(r.getX(), r.getY(), r.getWidth(), r.getHeight(), 5, 2);
	}

	LookAndFeel_V4::drawImageButton(gr, im, imageX, imageY, imageW, imageH, overlayColour, imageOpacity, btn);
}

void ::LookAndFeel::drawLinearSlider(Graphics& g, int x, int y, int width, int height,
	float sliderPos, float minSliderPos, float maxSliderPos,
	const Slider::SliderStyle style, Slider& slider)
{
	Colour thumbColor = Colour(slider.isEnabled() ? 0xFF42A2C8 : 0xFF48626D);
	if (slider.findColour(Slider::thumbColourId) != thumbColor)
	{
		slider.setColour(Slider::thumbColourId, thumbColor);
	}

	LookAndFeel_V4::drawLinearSlider(g, x, y, width, height, sliderPos, minSliderPos, maxSliderPos, style, slider);
}

void ::LookAndFeel::drawRotarySlider(Graphics& g, int x, int y, int width, int height,
	float sliderPosProportional, float rotaryStartAngle,
	float rotaryEndAngle, Slider& slider)
{
	Colour thumbColor = Colour(slider.isEnabled() ? 0xFF42A2C8 : 0xFF48626D);
	if (slider.findColour(Slider::thumbColourId) != thumbColor)
	{
		slider.setColour(Slider::thumbColourId, thumbColor);
	}

	LookAndFeel_V4::drawRotarySlider(g, x, y, width, height, sliderPosProportional, rotaryStartAngle, rotaryEndAngle, slider);
}

void ::LookAndFeel::drawLabel(Graphics& gr, Label& label)
{
	bool bgstatus = label.getProperties().contains("bg-status");

	if (bgstatus)
	{
		if (label.findColour(Label::backgroundColourId) != Colours::transparentBlack)
		{
			label.setColour(Label::backgroundColourId, Colours::transparentBlack);
		}

		gr.setColour(Colour(label.isEnabled() ? 0xFF42A2C8 : 0xFF48626D));
		Rectangle<int> r = label.getLocalBounds();
		gr.fillRoundedRectangle(r.getX(), r.getY(), r.getWidth(), r.getHeight(), 5);
		gr.drawRoundedRectangle(r.getX(), r.getY(), r.getWidth(), r.getHeight(), 5, 2);
	}

	LookAndFeel_V4::drawLabel(gr, label);
}

// Toggle buttons in a radio group are drawn as round radio buttons.
void ::LookAndFeel::drawTickBox(Graphics& gr, Component& component, float x, float y, float w, float h,
	bool ticked, bool isEnabled, bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown)
{
	Button* button = dynamic_cast<Button*>(&component);
	if (button == nullptr || button->getRadioGroupId() == 0)
	{
		LookAndFeel_V4::drawTickBox(gr, component, x, y, w, h, ticked, isEnabled,
			shouldDrawButtonAsHighlighted, shouldDrawButtonAsDown);
		return;
	}

	Colour colour(isEnabled ? 0xFEEE6C0A : 0xff4e5b62);
	Rectangle<float> r(x, y, w, h);
	gr.setColour(colour);
	gr.drawEllipse(r.reduced(1.0f), 2.0f);

	if (ticked)
	{
		gr.fillEllipse(r.reduced(w * 0.28f));
	}
}

// On the iPad the tool windows (OTS, Accompaniment, Recording...) are always on top, which
// puts them above every other window there: a message box or question would be hidden
// behind them, and the program would look frozen (it waits for the answer). The message
// boxes are put on the same level then, above the windows already open. It is done once the
// box is shown: right after this function JUCE sets the level again from
// WindowUtils::areThereAnyAlwaysOnTopWindows(), which is always false on iOS.
auto ::LookAndFeel::createAlertWindowForOptions(const MessageBoxOptions& options) -> std::unique_ptr<AlertWindow>
{
	std::unique_ptr<AlertWindow> window = LookAndFeel_V4::createAlertWindowForOptions(options);
#if JUCE_IOS
	MessageManager::callAsync([alert = Component::SafePointer<AlertWindow>(window.get())]
	{
		if (alert != nullptr)
		{
			alert->setAlwaysOnTop(true);
			alert->toFront(true);
		}
	});
#endif
	return window;
}

// The title bar JUCE draws is used by the windows that have no title bar of the system.
// For a tool window shown inside the main window the bar is high (for a finger), and the
// text JUCE draws would grow with it: the name is drawn in a fixed size, on the left.
void ::LookAndFeel::drawDocumentWindowTitleBar(DocumentWindow& window, Graphics& g, int w, int h,
	int titleSpaceX, int titleSpaceW, const Image* icon, bool drawTitleTextOnLeft)
{
	if (!ToolWindow::HasTouchTitleBar(window))
	{
		LookAndFeel_V4::drawDocumentWindowTitleBar(window, g, w, h, titleSpaceX, titleSpaceW, icon, drawTitleTextOnLeft);
		return;
	}
	if (w * h == 0)
	{
		return;
	}
	g.setColour(getCurrentColourScheme().getUIColour(ColourScheme::widgetBackground));
	g.fillAll();
	g.setColour(Colours::white.withAlpha(0.25f));
	g.fillRect(0, h - 1, w, 1);
	g.setColour(Colours::white);
	g.setFont(withDefaultMetrics(FontOptions(18.0f, Font::bold)));
	const int left = jmax(14, titleSpaceX);
	g.drawText(window.getName(), left, 0, jmax(0, titleSpaceX + titleSpaceW - left), h,
		Justification::centredLeft, true);
}

namespace
{
	// The close button of the title bars drawn by the program on the iPad.
	class TitleBarCloseButton : public Button
	{
	public:
		TitleBarCloseButton() : Button("close") {}

		void paintButton(Graphics& g, bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override
		{
			if (shouldDrawButtonAsDown || shouldDrawButtonAsHighlighted)
			{
				g.fillAll(Colours::white.withAlpha(shouldDrawButtonAsDown ? 0.25f : 0.12f));
			}
			const Rectangle<float> cross = getLocalBounds().toFloat().withSizeKeepingCentre(16.0f, 16.0f);
			g.setColour(Colours::white);
			g.drawLine(cross.getX(), cross.getY(), cross.getRight(), cross.getBottom(), 2.0f);
			g.drawLine(cross.getX(), cross.getBottom(), cross.getRight(), cross.getY(), 2.0f);
		}
	};
}

Button* ::LookAndFeel::createDocumentWindowButton(int buttonType)
{
	if (ToolWindow::Embedded() && buttonType == DocumentWindow::closeButton)
	{
		return new TitleBarCloseButton();
	}
	return LookAndFeel_V4::createDocumentWindowButton(buttonType);
}

void ::LookAndFeel::drawResizableWindowBorder(Graphics& g, int w, int h, const BorderSize<int>& border,
	ResizableWindow& window)
{
	if (ToolWindow::HasTouchTitleBar(window))
	{
		g.setColour(Colours::white.withAlpha(0.35f));
		g.drawRect(0, 0, w, h, 1);
		return;
	}
	LookAndFeel_V4::drawResizableWindowBorder(g, w, h, border, window);
}

// The height of a row is the one JUCE gives (from the font of the menu, or from the
// height of the combo box), but not less than the height for a finger; the width JUCE
// derived from the height is kept.
void ::LookAndFeel::getIdealPopupMenuItemSize(const String& text, bool isSeparator, int standardMenuItemHeight,
	int& idealWidth, int& idealHeight)
{
	LookAndFeel_V4::getIdealPopupMenuItemSize(text, isSeparator, standardMenuItemHeight, idealWidth, idealHeight);
	if (GuiHelper::TouchUi() && !isSeparator)
	{
		idealHeight = jmax(idealHeight, (int)GuiHelper::TouchMenuRowHeight);
	}
}

int ::LookAndFeel::getDefaultScrollbarWidth()
{
	return GuiHelper::TouchUi() ? (int)GuiHelper::TouchScrollBarWidth : LookAndFeel_V4::getDefaultScrollbarWidth();
}
