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

#include "AudioInputComponent.h"
#include "LocalMidiConnector.h"

namespace
{
	const Colour BackgroundColour(0xff323e44);
	const float FallFactor = 0.85f;   // the level shown falls by this per timer call (30 Hz)
	const int LevelRows = 3;          // "Level", left, right

	// The bottom of the lowest control (combo box, button, list) inside the component, in
	// its coordinates: the device setup leaves empty space under its controls.
	int LowestControlBottom(const Component& parent)
	{
		int bottom = 0;
		for (Component* child : parent.getChildren())
		{
			if (!child->isVisible())
			{
				continue;
			}
			const bool control = dynamic_cast<ComboBox*>(child) != nullptr || dynamic_cast<Button*>(child) != nullptr ||
				dynamic_cast<ListBox*>(child) != nullptr;
			bottom = jmax(bottom, control ? child->getBottom() : child->getY() + LowestControlBottom(*child));
		}
		return bottom;
	}
}

AudioInputComponent::AudioInputComponent(Settings& settings, AudioRecorder& audioRecorder) :
	settings(settings),
	audioRecorder(audioRecorder),
	deviceManager(audioRecorder.GetDeviceManager())
{
	// the output (two channels: the built-in synthesizer plays on it; with its Test button)
	// and the input (up to two channels: the piano sends stereo); no MIDI
	selector = std::make_unique<AudioDeviceSelectorComponent>(deviceManager, 1, NumMeters, 2, 2,
		false, false, true, false);
	if (GuiHelper::TouchUi())
	{
		selector->setItemHeight(GuiHelper::TouchMenuRowHeight); // iPad: for a finger (the window follows its height)
	}
	selector->setSize(Width, 200);
	addAndMakeVisible(selector.get());

	sourceLabel.setText(TRANS("Source"), NotificationType::dontSendNotification);
	sourceLabel.setJustificationType(Justification::centredRight);
	sourceLabel.setFont(Font(FontOptions(15.0f)));
	addChildComponent(sourceLabel);
	sourceComboBox.addItem(TRANS("Audio device"), 1);
	sourceComboBox.addItem(TRANS("Built-in synthesizer"), 2);
	sourceComboBox.setTooltip(TRANS("What the audio recording records: the audio device set up below (the piano, a microphone), or the sound of the built-in synthesizer, taken inside the program (the song it plays and what is played on a MIDI keyboard or on the virtual keyboard; nothing else is mixed to it)"));
	sourceComboBox.onChange = [this]
	{
		// (the audio recorder takes the new source at the next check of the main window, see UpdateSource)
		this->settings.audioSource = sourceComboBox.getSelectedId() == 2 ? String(Settings::SynthAudioSource) : String();
	};
	addChildComponent(sourceComboBox);

	okButton.setButtonText(TRANS("OK"));
	okButton.onClick = [this]
	{
		if (DocumentWindow* window = findParentComponentOfClass<DocumentWindow>())
		{
			window->closeButtonPressed();
		}
	};
	addAndMakeVisible(okButton);

	sourceShown = ShouldShowSource();
	sourceLabel.setVisible(sourceShown);
	sourceComboBox.setVisible(sourceShown);
	sourceComboBox.setSelectedId(settings.audioSource == Settings::SynthAudioSource ? 2 : 1, NotificationType::dontSendNotification);
	setSize(Width, SourceArea() + selector->getHeight() + MeterAreaHeight + OkArea());
}

bool AudioInputComponent::ShouldShowSource() const
{
	return settings.midiOut == MidiDeviceConnector::BuiltInSynthOutput;
}

int AudioInputComponent::RowHeight() const
{
	return GuiHelper::TouchUi() ? GuiHelper::TouchMenuRowHeight : 26;
}

int AudioInputComponent::SourceArea() const
{
	return sourceShown ? 8 + RowHeight() : 0;
}

int AudioInputComponent::OkArea() const
{
	return 4 + RowHeight() + 12;
}

int AudioInputComponent::ContentBottom() const
{
	return getHeight() - OkArea();
}

// Follows the MIDI Out (the source row is there only with the built-in synthesizer) and
// the source the audio recorder uses (the device setup is not for the synthesizer).
void AudioInputComponent::UpdateSource()
{
	const bool show = ShouldShowSource();
	if (show != sourceShown)
	{
		sourceShown = show;
		sourceLabel.setVisible(show);
		sourceComboBox.setVisible(show);
		sourceComboBox.setSelectedId(settings.audioSource == Settings::SynthAudioSource ? 2 : 1, NotificationType::dontSendNotification);
		childBoundsChanged(selector.get()); // (the height of the window)
		resized();
	}
	const bool synth = audioRecorder.IsSynthSource();
	if (synth != synthSource)
	{
		synthSource = synth;
		UpdateLatency();
		repaint();
	}
	UpdateInputRows();
}

// With the synthesizer as the source the input is not used: its rows of the device setup
// are disabled (the output stays: the synthesizer plays on it). The device setup makes its
// rows again when the device changes, so this is checked again and again. The rows are
// found by their labels.
void AudioInputComponent::TakeOverDeviceButtons()
{
	const String controlPanel = TRANS("Control Panel"), resetDevice = TRANS("Reset Device");
	std::function<void(Component&)> visit = [&](Component& parent)
		{
			for (Component* child : parent.getChildren())
			{
				if (TextButton* button = dynamic_cast<TextButton*>(child))
				{
					if (button->getButtonText() == controlPanel)
					{
						button->onClick = [this]
							{
								audioRecorder.ShowControlPanel();
								if (Component* window = getTopLevelComponent())
								{
									window->toFront(true);
								}
							};
					}
					else if (button->getButtonText() == resetDevice)
					{
						button->onClick = [this] { audioRecorder.RestartDevice(); };
					}
				}
				visit(*child);
			}
		};
	visit(*selector);
}

void AudioInputComponent::UpdateInputRows()
{
	const String inputLabels[] = {TRANS("Input:"), TRANS("Active input channels:")};
	std::function<void(Component&)> visit = [&](Component& parent)
		{
			for (Component* child : parent.getChildren())
			{
				if (Label* label = dynamic_cast<Label*>(child))
				{
					if (label->getText() == inputLabels[0] || label->getText() == inputLabels[1])
					{
						label->setEnabled(!synthSource);
						if (Component* row = label->getAttachedComponent())
						{
							row->setEnabled(!synthSource);
						}
					}
				}
				visit(*child);
			}
		};
	visit(*selector);
}

AudioInputComponent::~AudioInputComponent()
{
	SetActive(false);
	selector = nullptr; // before the device manager
}

void AudioInputComponent::SetActive(bool shouldBeActive)
{
	if (shouldBeActive == active)
	{
		return;
	}
	active = shouldBeActive;

	if (active)
	{
		LogDeviceTypes();
		audioRecorder.Acquire();
		deviceManager.addChangeListener(this);
		LogCurrentDevice();
		UpdateLatency();
		TakeOverDeviceButtons();
		startTimerHz(30);
	}
	else
	{
		stopTimer();
		deviceManager.removeChangeListener(this);
		audioRecorder.Release(); // (closes the device if the recording does not use it)
		for (int ch = 0; ch < NumMeters; ch++)
		{
			levels[ch] = 0.0f;
		}
		repaint();
	}
}

// The top of the level rows ("Level", left, right): in the middle between the lowest
// control of the device setup (its buttons, if it has any) and the latency row.
int AudioInputComponent::GetMeterTop() const
{
	const int contentBottom = selector->getY() + LowestControlBottom(*selector);
	const int latencyTop = ContentBottom() - MeterRowHeight * 3 / 2;
	return jmax(contentBottom + 4, contentBottom + (latencyTop - contentBottom - LevelRows * MeterRowHeight) / 2);
}

void AudioInputComponent::paint(Graphics& g)
{
	g.fillAll(BackgroundColour);

	// Every row begins where the controls of the device setup begin (as JUCE places them);
	// the bars are as wide as they were beside the dBFS values.
	const int controlsX = proportionOfWidth(0.35f);
	const int right = proportionOfWidth(0.95f);
	const int channelWidth = 16;
	const int barLeft = controlsX + channelWidth + 3;
	const int barRight = right - 86;
	int y = GetMeterTop();

	g.setFont(Font(FontOptions(15.0f)));
	g.setColour(Colours::white);
	g.drawText(TRANS("Level"), controlsX, y, right - controlsX, MeterRowHeight, Justification::centredLeft);
	if (recording)
	{
		// (in the row of the label, after it: the window keeps its height)
		const int x = controlsX + GlyphArrangement::getStringWidthInt(g.getCurrentFont(), TRANS("Level")) + 12;
		g.setColour(Colours::orange);
		g.drawFittedText(TRANS("The device cannot be changed during a recording"), x, y, right - x, MeterRowHeight,
			Justification::centredLeft, 1, 0.8f);
		g.setColour(Colours::white);
	}
	y += MeterRowHeight;
	const String channelNames[NumMeters] = {TRANS("L"), TRANS("R")};
	for (int ch = 0; ch < NumMeters; ch++)
	{
		g.setColour(Colours::white);
		g.drawText(channelNames[ch], controlsX, y, channelWidth, MeterRowHeight, Justification::centredLeft);
		const Rectangle<float> bar((float)barLeft, (float)(y + 6), (float)(barRight - barLeft), (float)(MeterRowHeight - 12));
		AudioRecorder::DrawLevelBar(g, bar, levels[ch]);
		y += MeterRowHeight;
	}

	g.setColour(Colours::white);
	g.drawText(TRANS("Latency") + ": " + latencyText, controlsX, ContentBottom() - MeterRowHeight * 3 / 2, right - controlsX,
		MeterRowHeight, Justification::centredLeft);
}

void AudioInputComponent::resized()
{
	// the source row has the place and the size of the rows of the device setup
	const int controlsX = proportionOfWidth(0.35f);
	sourceComboBox.setBounds(controlsX, 8, proportionOfWidth(0.6f), RowHeight());
	sourceLabel.setBounds(0, 8, controlsX - 4, RowHeight());
	selector->setBounds(0, SourceArea(), getWidth(), selector->getHeight());
	okButton.setBounds((getWidth() - OkWidth) / 2, getHeight() - 12 - RowHeight(), OkWidth, RowHeight());
}

// The device setup changes its height (e.g. when the device type changes): the window
// follows it.
void AudioInputComponent::childBoundsChanged(Component* child)
{
	if (child == selector.get())
	{
		// (taller if the level rows would not fit between the controls and the latency row)
		const int rowsBottom = SourceArea() + LowestControlBottom(*selector) + 4 + LevelRows * MeterRowHeight + 4;
		setSize(Width, jmax(SourceArea() + selector->getHeight() + MeterAreaHeight, rowsBottom + MeterRowHeight * 3 / 2) + OkArea());
	}
}

// (message thread) another device or setup was chosen
void AudioInputComponent::changeListenerCallback(ChangeBroadcaster*)
{
	LogCurrentDevice();
	UpdateLatency();
	audioRecorder.SaveState();
	repaint();
}

void AudioInputComponent::timerCallback()
{
	// While audio is recorded (from waiting for the first note to the end of the audio),
	// the device setup is disabled: changing it would break the recording.
	const AudioCapture::State state = audioRecorder.GetCapture().GetState();
	const bool nowRecording = state == AudioCapture::stArmed || state == AudioCapture::stWriting || state == AudioCapture::stTail;
	if (nowRecording != recording)
	{
		recording = nowRecording;
		selector->setEnabled(!recording);
		sourceComboBox.setEnabled(!recording);
		repaint();
	}
	UpdateSource();
	if (timerTicks++ % 8 == 0)
	{
		TakeOverDeviceButtons();
	}

	bool changed = false;
	for (int ch = 0; ch < NumMeters; ch++)
	{
		const float peak = audioRecorder.TakePeak(AudioRecorder::meterInterfaceWindow, ch);
		float level = jmax(peak, levels[ch] * FallFactor);
		if (level < 0.0001f)
		{
			level = 0.0f;
		}
		changed = changed || std::abs(level - levels[ch]) > 0.0001f;
		levels[ch] = level;
	}
	if (changed)
	{
		repaint(0, GetMeterTop(), getWidth(), LevelRows * MeterRowHeight);
	}
}

// The latency the driver reports: for the input (for placing the audio recording beside
// the MIDI recording), and for the output (how late the built-in synthesizer is heard).
void AudioInputComponent::UpdateLatency()
{
	AudioIODevice* device = deviceManager.getCurrentAudioDevice();
	const double sampleRate = device != nullptr ? device->getCurrentSampleRate() : 0.0;
	if (sampleRate <= 0.0)
	{
		latencyText = audioRecorder.IsSynthSource() ? TRANS("none (the sound is taken inside the program)") : TRANS("no device is open");
		return;
	}
	auto milliseconds = [sampleRate](int samples) { return String(roundToInt(samples * 1000.0 / sampleRate)); };
	StringArray parts;
	if (audioRecorder.IsSynthSource())
	{
		parts.add(TRANS("input none"));
	}
	else if (device->getActiveInputChannels().countNumberOfSetBits() > 0)
	{
		parts.add(TRANS("input NUMBER ms").replace("NUMBER", milliseconds(device->getInputLatencyInSamples())));
	}
	const int outputSamples = audioRecorder.GetOutputLatencySamples();
	if (outputSamples >= 0)
	{
		parts.add(TRANS("output NUMBER ms").replace("NUMBER", milliseconds(outputSamples)));
	}
	latencyText = parts.isEmpty() ? TRANS("no device is open") : parts.joinIntoString(", ");
}

// The device types and their input devices, in the log (which driver sees the piano).
void AudioInputComponent::LogDeviceTypes()
{
	for (AudioIODeviceType* type : deviceManager.getAvailableDeviceTypes())
	{
		type->scanForDevices();
		const StringArray names = type->getDeviceNames(true);
		const StringArray outputs = type->getDeviceNames(false);
		Logger::writeToLog("Audio devices: " + type->getTypeName() + ": inputs: " +
			(names.isEmpty() ? String("(none)") : names.joinIntoString(", ")) + "; outputs: " +
			(outputs.isEmpty() ? String("(none)") : outputs.joinIntoString(", ")));
	}
}

void AudioInputComponent::LogCurrentDevice()
{
	AudioIODevice* device = deviceManager.getCurrentAudioDevice();
	if (device == nullptr)
	{
		Logger::writeToLog("Audio input: no device is open");
		return;
	}
	const double sampleRate = device->getCurrentSampleRate();
	const int latency = device->getInputLatencyInSamples();
	Logger::writeToLog("Audio device: " + device->getTypeName() + ", " + device->getName() +
		", " + String(device->getActiveInputChannels().countNumberOfSetBits()) + " input channels, " +
		String(device->getActiveOutputChannels().countNumberOfSetBits()) + " output channels, " +
		String(sampleRate, 0) + " Hz, buffer " + String(device->getCurrentBufferSizeSamples()) +
		" samples, input latency " + String(latency) + " samples (" +
		String(sampleRate > 0.0 ? latency * 1000.0 / sampleRate : 0.0, 1) + " ms), output latency " +
		String(device->getOutputLatencyInSamples()) + " samples");
}
