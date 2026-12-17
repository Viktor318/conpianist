/*
 *  This file is part of ConPianist. See <https://github.com/Viktor318/conpianist>.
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

#include "StyleMixerComponent.h"
#include <map>
#include "GuiHelper.h"
#include "Presets.h"

StyleMixerComponent::StyleMixerComponent(Settings& settings, PianoController& pianoController) :
	settings(settings), pianoController(pianoController)
{
	auto initLabel = [this](Label& label, const String& text, float fontSize, Justification justification)
		{
			label.setText(text, dontSendNotification);
			label.setFont(Font(FontOptions(fontSize, Font::plain)));
			label.setJustificationType(justification);
			label.setColour(Label::textColourId, Colours::white);
			label.setMinimumHorizontalScale(0.6f);
			addAndMakeVisible(label);
		};

	for (int i = 0; i <= NumParts; i++)
	{
		Strip& strip = strips[i];
		const bool master = i == MasterStrip;
		const PianoController::Channel ch = master ? PianoController::chStyle : PianoController::StylePartChannel(i);
		strip.channel = ch;

		if (master)
		{
			initLabel(strip.nameLabel, "Master", 19.0f, Justification::centred);
			strip.nameLabel.setFont(Font(FontOptions(19.0f, Font::bold)));
		}
		else
		{
			strip.onButton.setButtonText(PianoController::StylePartName(i));
			strip.onButton.setTooltip(TRANS("Switches the part on and off"));
			strip.onButton.setWantsKeyboardFocus(false);
			strip.onButton.onClick = [this, ch]()
				{
					this->pianoController.SetActive(ch, !this->pianoController.GetActive(ch));
				};
			addAndMakeVisible(strip.onButton);
			initLabel(strip.voiceLabel, "", 14.0f, Justification::centred);
		}

		// the controls of the Balance window: knobs and a fader with their value boxes
		auto initSlider = [this](Slider& slider, Slider::SliderStyle style, int minimum, int maximum)
			{
				slider.setSliderStyle(style);
				slider.setTextBoxStyle(Slider::TextBoxAbove, false, 50, 20);
				slider.setRange(minimum, maximum, 1);
				slider.setColour(Slider::textBoxOutlineColourId, Colour(0x80939d9f));
				slider.setColour(Slider::textBoxHighlightColourId, Colour(0x6642a2c8));
				slider.setWantsKeyboardFocus(false);
				slider.addMouseListener(this, false); // double click: see mouseDoubleClick
				addAndMakeVisible(slider);
			};
		initSlider(strip.panSlider, Slider::RotaryHorizontalVerticalDrag, PianoController::MinPan, PianoController::MaxPan);
		strip.panSlider.onValueChange = [this, ch, slider = &strip.panSlider]()
			{
				const int value = roundToInt(slider->getValue());
				if (value != this->pianoController.GetPan(ch))
				{
					this->pianoController.SetPan(ch, value);
				}
			};

		initSlider(strip.reverbSlider, Slider::RotaryHorizontalVerticalDrag, PianoController::MinReverb, PianoController::MaxReverb);
		strip.reverbSlider.onValueChange = [this, ch, slider = &strip.reverbSlider]()
			{
				const int value = roundToInt(slider->getValue());
				if (value != this->pianoController.GetReverb(ch))
				{
					this->pianoController.SetReverb(ch, value);
				}
			};

		if (!master)
		{
			// the chorus of the part: set on the second MIDI port of the piano
			initSlider(strip.chorusSlider, Slider::RotaryHorizontalVerticalDrag, PianoController::MinChorus, PianoController::MaxChorus);
			strip.chorusSlider.onValueChange = [this, ch, slider = &strip.chorusSlider]()
				{
					const int value = roundToInt(slider->getValue());
					if (value != this->pianoController.GetChorus(ch))
					{
						this->pianoController.SetChorus(ch, value);
					}
				};
		}

		initSlider(strip.volumeSlider, Slider::LinearVertical, PianoController::MinVolume, PianoController::MaxVolume);
		strip.volumeSlider.onValueChange = [this, ch, slider = &strip.volumeSlider]()
			{
				const int value = roundToInt(slider->getValue());
				if (value != this->pianoController.GetVolume(ch))
				{
					this->pianoController.SetVolume(ch, value);
				}
			};
	}

	// the size of the labels of the Balance window
	initLabel(panCaption, TRANS("Pan"), 15.4f, Justification::centredLeft);
	initLabel(reverbCaption, TRANS("Reverb"), 15.4f, Justification::centredLeft);
	initLabel(chorusCaption, TRANS("Chorus"), 15.4f, Justification::centredLeft);
	initLabel(volumeCaption, TRANS("Volume"), 15.4f, Justification::centredLeft);

	for (ReverbEffect& effect : Presets::ReverbEffects())
	{
		reverbEffectCombo.addItem(effect.title, effect.num + ReverbEffectIdBase);
	}
	reverbEffectCombo.setTooltip(TRANS("The type of the reverb of the piano (the same setting as in the Balance window)"));
	reverbEffectCombo.setWantsKeyboardFocus(false);
	reverbEffectCombo.onChange = [this]()
		{
			const int effect = reverbEffectCombo.getSelectedId() - ReverbEffectIdBase;
			if (reverbEffectCombo.getSelectedId() > 0 && effect != this->pianoController.GetReverbEffect())
			{
				this->pianoController.SetReverbEffect(effect);
			}
		};
	addAndMakeVisible(reverbEffectCombo);

	initLabel(hintLabel, "", 15.0f, Justification::centredLeft);
	hintLabel.setColour(Label::textColourId, Colours::orange);

	// higher by the row of the chorus, so the Volume sliders are as long as they were; where
	// such a window does not fit (a low screen, the iPad), they are shorter
	setSize(798, ToolWindow::FitContentHeight(560 + ChorusRowHeight, 560));

	pianoController.AddListener(this);
	update();
}

StyleMixerComponent::~StyleMixerComponent()
{
	pianoController.RemoveListener(this);
}

// the layout: the strips of the parts, a line, the master strip
static const int StripLeft = 12;
static const int StripWidth = 84;
static const int MasterLeft = 12 + 8 * 84 + 14;
static const int MasterWidth = 88;

void StyleMixerComponent::paint(Graphics& g)
{
	g.fillAll(Colour(0xff323e44));
	g.setColour(Colours::white.withAlpha(0.25f));
	g.fillRect(MasterLeft - 8, 12, 1, getHeight() - 24); // before the master strip
}

void StyleMixerComponent::resized()
{
	for (int i = 0; i <= NumParts; i++)
	{
		Strip& strip = strips[i];
		const bool master = i == MasterStrip;
		const int x = master ? MasterLeft : StripLeft + i * StripWidth;
		const int width = master ? MasterWidth : StripWidth;
		const int sliderX = x + (width - 70) / 2; // the controls are 70 wide, as in the Balance window
		strip.onButton.setBounds(x + 2, 12, width - 4, 36);
		strip.nameLabel.setBounds(x, 12, width, 36);
		strip.voiceLabel.setBounds(x, 52, width, 22);
		strip.panSlider.setBounds(sliderX, 116, 70, 76);
		strip.reverbSlider.setBounds(sliderX, 228, 70, 76);
		strip.chorusSlider.setBounds(sliderX, 228 + ChorusRowHeight, 70, 76);
		const int volumeY = 340 + ChorusRowHeight;
		strip.volumeSlider.setBounds(sliderX, volumeY, 70, jmax(40, getHeight() - volumeY - 12));
	}
	// The labels as in the Balance window: their text starts where the value boxes of
	// the first strip do, 32 pixels above the boxes; the list of the reverb types is in
	// the row of its label, above the value box of the second strip, 176 wide.
	const int firstSliderX = StripLeft + (StripWidth - 70) / 2;
	const int labelX = firstSliderX + 10 - 5; // the box starts at 10, the text of a label at 5
	panCaption.setBounds(labelX, 84, StripWidth - 10, 24);
	reverbCaption.setBounds(labelX, 196, StripWidth - 10, 24);
	reverbEffectCombo.setBounds(firstSliderX + StripWidth + 10, 196, 176, 24);
	chorusCaption.setBounds(labelX, 196 + ChorusRowHeight, StripWidth - 10, 24);
	volumeCaption.setBounds(labelX, 308 + ChorusRowHeight, StripWidth - 10, 24);
	hintLabel.setBounds(firstSliderX + StripWidth + 10 + 176 + 12, 196, 260, 24); // after the list
}

// A double click on a control sets it back to the value the style came with (the whole
// accompaniment: volume 100, pan in the middle). Not on a greyed out control.
void StyleMixerComponent::mouseDoubleClick(const MouseEvent& event)
{
	if (event.eventComponent == nullptr || !event.eventComponent->isEnabled())
	{
		return;
	}
	for (Strip& strip : strips)
	{
		if (event.eventComponent == &strip.panSlider)
		{
			pianoController.ResetStyleValue(strip.channel, PianoController::apPan);
		}
		else if (event.eventComponent == &strip.reverbSlider)
		{
			pianoController.ResetStyleValue(strip.channel, PianoController::apReverb);
		}
		else if (event.eventComponent == &strip.volumeSlider)
		{
			pianoController.ResetStyleValue(strip.channel, PianoController::apVolume);
		}
		else if (event.eventComponent == &strip.chorusSlider)
		{
			pianoController.ResetChorus(strip.channel); // the chorus the style came with
		}
	}
}

bool StyleMixerComponent::isStripChannel(PianoController::Channel channel)
{
	return channel == PianoController::chStyle ||
		(channel >= PianoController::chStylePart1 && channel < PianoController::chStylePart1 + NumParts);
}

// Called from any thread.
void StyleMixerComponent::PianoStateChanged(PianoController::Aspect aspect, PianoController::Channel channel)
{
	const bool mixerValue = aspect == PianoController::apVolume || aspect == PianoController::apPan ||
		aspect == PianoController::apReverb || aspect == PianoController::apActive ||
		aspect == PianoController::apVoice || aspect == PianoController::apChorus;
	// (apPlaybackSource: the second port of the piano was opened or closed - the chorus)
	if ((mixerValue && isStripChannel(channel)) || aspect == PianoController::apReverbEffect ||
		aspect == PianoController::apConnection || aspect == PianoController::apPlaybackSource)
	{
		GuiHelper::CallAsync(this, [this]() { update(); });
	}
}

void StyleMixerComponent::update()
{
	const bool connected = pianoController.IsConnected();

	for (int i = 0; i <= NumParts; i++)
	{
		Strip& strip = strips[i];
		const bool master = i == MasterStrip;
		const PianoController::Channel ch = strip.channel;
		const bool active = master || pianoController.GetActive(ch);

		if (!master)
		{
			// drawn by the look and feel of the program: "toggle" - filled when on
			if (active && connected)
			{
				strip.onButton.getProperties().set("toggle", true);
			}
			else
			{
				strip.onButton.getProperties().remove("toggle");
			}
			strip.onButton.setToggleState(active && connected, dontSendNotification);
			strip.onButton.setEnabled(connected);
			strip.onButton.repaint();

			const String voice = pianoController.GetVoice(ch);
			String name = voice.isNotEmpty() ? Presets::VoiceName(voice.getIntValue()) : String();
			strip.voiceLabel.setText(connected && name.isNotEmpty() ? name : String("-"), dontSendNotification);
			strip.voiceLabel.setAlpha(active ? 1.0f : 0.45f);
		}

		if (!strip.panSlider.isMouseButtonDown(true))
		{
			strip.panSlider.setValue(pianoController.GetPan(ch), dontSendNotification);
		}
		if (!strip.reverbSlider.isMouseButtonDown(true))
		{
			strip.reverbSlider.setValue(pianoController.GetReverb(ch), dontSendNotification);
		}
		if (!strip.volumeSlider.isMouseButtonDown(true))
		{
			strip.volumeSlider.setValue(pianoController.GetVolume(ch), dontSendNotification);
		}
		for (Slider* slider : {&strip.panSlider, &strip.reverbSlider, &strip.volumeSlider})
		{
			slider->setEnabled(connected && active); // a part that is off cannot be set
		}
		if (!master)
		{
			// the chorus can be set while the piano can be asked for it (over USB), and it is known
			const int chorus = pianoController.GetChorus(ch);
			const bool available = pianoController.IsChorusAvailable(ch);
			if (!strip.chorusSlider.isMouseButtonDown(true))
			{
				strip.chorusSlider.setValue(jmax(0, chorus), dontSendNotification);
			}
			strip.chorusSlider.setEnabled(connected && active && available && chorus >= 0);
			strip.chorusSlider.setTooltip(available || !connected ?
				GuiHelper::TouchText(TRANS("The chorus of the part (double click: the value of the style)"),
					TRANS("The chorus of the part (double touch: the value of the style)")) :
				TRANS("The chorus can be set while the piano is connected over USB"));
		}
	}

	reverbEffectCombo.setEnabled(connected);
	reverbEffectCombo.setSelectedId(pianoController.GetReverbEffect() + ReverbEffectIdBase, dontSendNotification);

	hintLabel.setText(connected ? String() : TRANS("The piano is not connected."), dontSendNotification);
}

//==============================================================================

StyleMixerWindow::StyleMixerWindow(Settings& settings, PianoController& pianoController) :
	ToolWindow(TRANS("Accompaniment mixer"), Colour(0xff323e44)),
	settings(settings)
{
	setContentOwned(new StyleMixerComponent(settings, pianoController), true);
}

// The position is remembered (saved with the settings when the program exits).
void StyleMixerWindow::moved()
{
	DocumentWindow::moved();
	if (isShowing() && !isMinimised() && getX() > -10000 && getY() > -10000)
	{
		settings.styleMixerWindowPos = getPosition();
	}
}

bool StyleMixerWindow::RestorePosition()
{
	if (!Settings::IsWindowPosUsable(settings.styleMixerWindowPos, getWidth()))
	{
		return false;
	}
	setTopLeftPosition(settings.styleMixerWindowPos);
	return true;
}

//==============================================================================

// The head and the bottom rim, the shell and its three lugs.
void TopBarButton::drawDrum(Graphics& g, float left, float right, float top, float bottom,
	float rim, float shell, float lug, float lugInset)
{
	g.fillRect(left - 1.0f, top, right - left + 2.0f, rim);
	g.fillRect(left - 1.0f, bottom - rim, right - left + 2.0f, rim);
	g.fillRect(left, top, shell, bottom - top);
	g.fillRect(right - shell, top, shell, bottom - top);
	for (int i = 1; i <= 3; i++)
	{
		const float x = left + (right - left) * (float)i / 4.0f - lug / 2.0f;
		g.fillRect(x, top + lugInset, lug, bottom - top - 2.0f * lugInset);
	}
}

// The icons are drawn in the same size: the longer side of the drawn part of every icon
// is the glyph size of the top bar (GuiHelper::TopBarGlyphSize), in the middle of the
// button. (They were drawn on the grid as they are, so their sizes differed.)
void TopBarButton::paintButton(Graphics& g, bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown)
{
	const float alpha = !isEnabled() ? 0.4f : shouldDrawButtonAsHighlighted && !shouldDrawButtonAsDown ? 0.75f : 1.0f;
	g.setColour(Colours::white.withAlpha(alpha));

	const Rectangle<float> extent = iconExtent(m_icon);
	const float scale = GuiHelper::TopBarGlyphSize() / jmax(extent.getWidth(), extent.getHeight());
	const Rectangle<float> bounds = getLocalBounds().toFloat();
	g.addTransform(AffineTransform::translation(-extent.getCentreX(), -extent.getCentreY())
		.scaled(scale).translated(bounds.getCentreX(), bounds.getCentreY()));
	drawIcon(g, m_icon);
}

Rectangle<float> TopBarButton::iconExtent(Icon icon)
{
	static std::map<int, Rectangle<float>> extents;
	const auto found = extents.find(icon);
	if (found != extents.end())
	{
		return found->second;
	}

	// drawn 8 times larger, with a margin around the grid, and the drawn pixels are looked for
	const int Zoom = 8;
	const int Margin = 4; // in grid units
	const int side = (22 + 2 * Margin) * Zoom;
	Image image(Image::ARGB, side, side, true);
	{
		Graphics g(image);
		g.setColour(Colours::white);
		g.addTransform(AffineTransform::translation((float)Margin, (float)Margin).scaled((float)Zoom));
		drawIcon(g, icon);
	}
	int left = side, top = side, right = -1, bottom = -1;
	{
		const Image::BitmapData data(image, Image::BitmapData::readOnly);
		for (int y = 0; y < side; y++)
		{
			for (int x = 0; x < side; x++)
			{
				if (data.getPixelColour(x, y).getAlpha() > 64)
				{
					left = jmin(left, x);
					right = jmax(right, x);
					top = jmin(top, y);
					bottom = jmax(bottom, y);
				}
			}
		}
	}
	const Rectangle<float> extent = right < left ? Rectangle<float>(0.0f, 0.0f, 22.0f, 22.0f) :
		Rectangle<float>((float)left / Zoom - Margin, (float)top / Zoom - Margin,
			(float)(right - left + 1) / Zoom, (float)(bottom - top + 1) / Zoom);
	extents[icon] = extent;
	return extent;
}

void TopBarButton::drawIcon(Graphics& g, Icon icon)
{
	const Rectangle<float> area(0.0f, 0.0f, 22.0f, 22.0f);
	const float x0 = 0.0f;
	const float y0 = 0.0f;

	switch (icon)
	{
		case iconRecord:
			g.drawEllipse(x0 + 2.9f, y0 + 2.9f, 16.2f, 16.2f, 1.8f);
			g.fillEllipse(x0 + 6.4f, y0 + 6.4f, 9.2f, 9.2f);
			break;

		case iconAccompaniment:
			drawDrum(g, x0 + 3.0f, x0 + 19.0f, y0 + 9.0f, y0 + 21.0f, 2.5f, 2.0f, 1.5f, 4.0f);
			// the sticks, crossed above the head
			g.drawLine(x0 + 1.0f, y0 + 1.0f, x0 + 14.0f, y0 + 7.5f, 2.0f);
			g.drawLine(x0 + 21.0f, y0 + 1.0f, x0 + 8.0f, y0 + 7.5f, 2.0f);
			break;

		case iconStyleMixer:
		{
			// three faders with their knobs at different heights
			const float faderX[3] = { 5.0f, 11.0f, 17.0f };
			const float knobY[3] = { 3.0f, 6.0f, 2.0f };
			for (int i = 0; i < 3; i++)
			{
				g.fillRect(x0 + faderX[i] - 0.7f, y0 + 0.5f, 1.4f, 8.5f);
				g.fillRect(x0 + faderX[i] - 2.2f, y0 + knobY[i], 4.4f, 2.6f);
			}
			drawDrum(g, x0 + 3.0f, x0 + 19.0f, y0 + 12.0f, y0 + 21.0f, 2.2f, 1.8f, 1.4f, 3.4f);
			break;
		}

		case iconSongs:
		{
			// four lines of a list, an eighth note over their right end
			for (int i = 0; i < 4; i++)
			{
				g.fillRoundedRectangle(x0 + 1.5f, y0 + 3.0f + i * 4.6f, 10.5f, 1.8f, 0.6f);
			}
			const float r = 2.64f;
			g.fillEllipse(x0 + 15.5f - r, y0 + 17.5f - r, 2 * r, 2 * r);
			g.fillRect(x0 + 16.64f, y0 + 4.5f, 1.5f, 13.0f);
			Path flag;
			flag.startNewSubPath(x0 + 17.6f, y0 + 4.5f);
			flag.lineTo(x0 + 21.0f, y0 + 7.0f);
			flag.lineTo(x0 + 21.0f, y0 + 9.4f);
			flag.lineTo(x0 + 17.6f, y0 + 7.0f);
			flag.closeSubPath();
			g.fillPath(flag);
			break;
		}

		case iconPlaylist:
		{
			// three lines of a list; a play triangle in the place of the left part of the first
			Path triangle;
			triangle.addTriangle(x0 + 1.5f, y0 + 2.0f, x0 + 1.5f, y0 + 10.0f, x0 + 8.5f, y0 + 6.0f);
			g.fillPath(triangle);
			g.fillRoundedRectangle(x0 + 11.0f, y0 + 5.0f, 9.5f, 2.0f, 0.6f);
			g.fillRoundedRectangle(x0 + 1.5f, y0 + 12.5f, 19.0f, 2.0f, 0.6f);
			g.fillRoundedRectangle(x0 + 1.5f, y0 + 18.0f, 19.0f, 2.0f, 0.6f);
			break;
		}

		case iconOts:
			GuiHelper::DrawOtsIcon(g, area, 1.5f);
			break;
	}
}
