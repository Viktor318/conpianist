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
	const Colour HeadingColour(0xff7cc4e0);
	const float FallFactor = 0.85f; // the level shown falls by this per timer call (30 Hz)
	const int RowHeight = 24;
	const int RowStep = 30; // (as on the MIDI tab)
	const int HeadingHeight = 24;
	const int MeterRowHeight = 22;
	const int TopSpace = 6;
	const int SectionSpace = 10;
	const int OkHeight = 26;
	const int LetterWidth = 19; // "L", "R" before the bars

	// "Input 1", "Input 2": "Input 1 + 2" (only what is after the last common space is
	// repeated: "Input 11 + 12")
	String PairName(const String& first, const String& second)
	{
		int common = 0;
		for (int i = 0; i < jmin(first.length(), second.length()) && first[i] == second[i]; i++)
		{
			if (CharacterFunctions::isWhitespace(first[i]))
			{
				common = i + 1;
			}
		}
		return first.trim() + " + " + second.substring(common).trim();
	}
}

AudioInputComponent::ChannelList::ChannelList()
{
	viewport.setViewedComponent(&content, false);
	viewport.setScrollBarsShown(true, false);
	addAndMakeVisible(viewport);
}

void AudioInputComponent::ChannelList::Fill(const StringArray& names, const BigInteger& channels)
{
	const int numPairs = (names.size() + 1) / 2;
	while (buttons.size() > numPairs)
	{
		buttons.removeLast();
	}
	while (buttons.size() < numPairs)
	{
		ToggleButton* button = buttons.add(new ToggleButton());
		button->onClick = [this, button, pair = buttons.size() - 1]
		{
			// (one pair is always ticked: a click on that one changes nothing)
			const bool ticked = button->getToggleState();
			button->setToggleState(true, NotificationType::dontSendNotification);
			if (ticked && onChosen)
			{
				onChosen(pair);
			}
		};
		content.addAndMakeVisible(button);
	}
	for (int i = 0; i < numPairs; i++)
	{
		const String& first = names[2 * i];
		buttons[i]->setButtonText(2 * i + 1 < names.size() ? PairName(first, names[2 * i + 1]) : first.trim());
		buttons[i]->setToggleState(channels[2 * i] || channels[2 * i + 1], NotificationType::dontSendNotification);
	}
	resized();
}

int AudioInputComponent::ChannelList::GetBestHeight() const
{
	const int rows = jlimit(1, (int)MaxRows, buttons.size());
	return rows * RowHeight + (rows - 1) * RowGap + 2;
}

void AudioInputComponent::ChannelList::paint(Graphics& g)
{
	g.fillAll(findColour(ListBox::backgroundColourId));
	g.setColour(findColour(ComboBox::outlineColourId));
	g.drawRect(getLocalBounds());
}

void AudioInputComponent::ChannelList::resized()
{
	viewport.setBounds(getLocalBounds().reduced(1));
	const int width = viewport.getWidth() - (buttons.size() > MaxRows ? viewport.getScrollBarThickness() : 0);
	content.setSize(width, jmax(1, buttons.size() * (RowHeight + RowGap) - RowGap));
	for (int i = 0; i < buttons.size(); i++)
	{
		buttons[i]->setBounds(0, i * (RowHeight + RowGap), width, RowHeight);
	}
}

AudioInputComponent::AudioInputComponent(Settings& settings, AudioRecorder& audioRecorder) :
	settings(settings),
	audioRecorder(audioRecorder),
	deviceManager(audioRecorder.GetDeviceManager())
{
	auto setUp = [this](Label& label, const String& text)
		{
			label.setText(text, NotificationType::dontSendNotification);
			label.setJustificationType(Justification::centredRight);
			label.setFont(Font(FontOptions(15.0f)));
			addChildComponent(label);
		};
	setUp(typeLabel, TRANS("Device type"));
	setUp(outputLabel, TRANS("Output"));
	setUp(outputChannelsLabel, TRANS("Output channels"));
	setUp(rateLabel, TRANS("Sample rate"));
	setUp(bufferLabel, TRANS("Buffer size"));
	setUp(sourceLabel, TRANS("Source"));
	setUp(inputLabel, TRANS("Input"));
	setUp(inputChannelsLabel, TRANS("Input channels"));
	setUp(levelLabel, TRANS("Level"));

	typeComboBox.onChange = [this] { TypeChosen(); };
	outputComboBox.onChange = [this] { DeviceChosen(false); };
	inputComboBox.onChange = [this] { DeviceChosen(true); };
	outputChannelList.onChosen = [this](int pair) { ChannelsChosen(false, pair); };
	inputChannelList.onChosen = [this](int pair) { ChannelsChosen(true, pair); };
	addChildComponent(outputChannelList);
	addChildComponent(inputChannelList);
	rateComboBox.onChange = [this] { FormatChosen(); };
	bufferComboBox.onChange = [this] { FormatChosen(); };
	sourceComboBox.addItem(TRANS("Audio device"), 1);
	sourceComboBox.addItem(TRANS("Built-in synthesizer"), 2);
	sourceComboBox.setTooltip(TRANS("What the audio recording records: the audio device (the piano, a microphone), or the sound of the built-in synthesizer, taken inside the program (the song it plays and what is played on a MIDI keyboard or on the virtual keyboard; nothing else is mixed to it)"));
	sourceComboBox.onChange = [this]
	{
		// (the audio recorder takes the new source at the next check of the main window)
		this->settings.audioSource = sourceComboBox.getSelectedId() == 2 ? String(Settings::SynthAudioSource) : String();
		Refresh();
	};
	for (ComboBox* comboBox : {&typeComboBox, &outputComboBox, &rateComboBox, &bufferComboBox,
		&sourceComboBox, &inputComboBox})
	{
		addChildComponent(comboBox);
	}

	testButton.setButtonText(TRANS("Test"));
	testButton.setTooltip(TRANS("Plays a test tone"));
	testButton.onClick = [this] { deviceManager.playTestSound(); };
	controlPanelButton.setButtonText(TRANS("Control Panel"));
	controlPanelButton.setTooltip(TRANS("Opens the device's own control panel"));
	controlPanelButton.onClick = [this]
	{
		this->audioRecorder.ShowControlPanel();
		if (Component* window = getTopLevelComponent())
		{
			window->toFront(true);
		}
	};
	resetButton.setButtonText(TRANS("Reset Device"));
	resetButton.setTooltip(TRANS("Resets the audio interface - sometimes needed after changing a device's properties in its custom control panel"));
	resetButton.onClick = [this] { this->audioRecorder.RestartDevice(); };
	okButton.setButtonText(TRANS("OK"));
	okButton.onClick = [this]
	{
		if (DocumentWindow* window = findParentComponentOfClass<DocumentWindow>())
		{
			window->closeButtonPressed();
		}
	};
	for (TextButton* button : {&testButton, &controlPanelButton, &resetButton, &okButton})
	{
		addChildComponent(button);
	}
	okButton.setVisible(true);
	Refresh();
}

AudioInputComponent::~AudioInputComponent()
{
	SetActive(false);
}

bool AudioInputComponent::ShouldShowSource() const
{
	return settings.midiOut == MidiDeviceConnector::BuiltInSynthOutput;
}

AudioIODeviceType* AudioInputComponent::CurrentType() const
{
	return deviceManager.getCurrentDeviceTypeObject();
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
		Refresh();
		startTimerHz(30);
	}
	else
	{
		stopTimer();
		deviceManager.removeChangeListener(this);
		audioRecorder.Release(); // (closes the device if the recording does not use it)
		for (float& level : levels)
		{
			level = 0.0f;
		}
		repaint();
	}
}

// The devices of the type, and "none"; the chosen one is "none" too if it is not there.
void AudioInputComponent::FillDevices(ComboBox& comboBox, AudioIODeviceType& type, bool inputs, const String& chosen)
{
	const StringArray names = type.getDeviceNames(inputs);
	comboBox.clear(NotificationType::dontSendNotification);
	for (int i = 0; i < names.size(); i++)
	{
		comboBox.addItem(names[i], i + 1);
	}
	comboBox.addItem(TRANS("(none)"), NoDevice);
	const int index = names.indexOf(chosen);
	comboBox.setSelectedId(index < 0 ? NoDevice : index + 1, NotificationType::dontSendNotification);
}

void AudioInputComponent::Refresh()
{
	const AudioDeviceManager::AudioDeviceSetup setup = deviceManager.getAudioDeviceSetup();
	AudioIODevice* device = deviceManager.getCurrentAudioDevice();
	AudioIODeviceType* type = CurrentType();
	const bool separate = type == nullptr || type->hasSeparateInputsAndOutputs();
	const bool synth = settings.SynthIsAudioSource();
	synthSource = audioRecorder.IsSynthSource();
	sourceShown = ShouldShowSource();

	const OwnedArray<AudioIODeviceType>& types = deviceManager.getAvailableDeviceTypes();
	typeComboBox.clear(NotificationType::dontSendNotification);
	for (int i = 0; i < types.size(); i++)
	{
		typeComboBox.addItem(types[i]->getTypeName(), i + 1);
		if (types[i] == type)
		{
			typeComboBox.setSelectedId(i + 1, NotificationType::dontSendNotification);
		}
	}
	if (type != nullptr)
	{
		FillDevices(outputComboBox, *type, false, setup.outputDeviceName.isNotEmpty() || separate ? setup.outputDeviceName : setup.inputDeviceName);
		FillDevices(inputComboBox, *type, true, setup.inputDeviceName);
	}
	outputLabel.setText(separate ? TRANS("Output") : TRANS("Device"), NotificationType::dontSendNotification);
	testButton.setEnabled(!recording && outputComboBox.getSelectedId() > 0);

	// (there is a choice of the output channels only if there are more than two)
	const StringArray outputNames = device != nullptr ? device->getOutputChannelNames() : StringArray();
	const StringArray inputNames = device != nullptr ? device->getInputChannelNames() : StringArray();
	const bool outputChannels = outputNames.size() > 2;
	const bool inputChannels = inputNames.size() > 1 && !synth;
	outputChannelList.Fill(outputNames, setup.outputChannels);
	inputChannelList.Fill(inputNames, setup.inputChannels);
	rateComboBox.clear(NotificationType::dontSendNotification);
	bufferComboBox.clear(NotificationType::dontSendNotification);
	if (device != nullptr)
	{
		const double sampleRate = device->getCurrentSampleRate() > 0.0 ? device->getCurrentSampleRate() : 48000.0;
		for (double rate : device->getAvailableSampleRates())
		{
			rateComboBox.addItem(String(roundToInt(rate)) + " Hz", roundToInt(rate));
		}
		rateComboBox.setText(String(roundToInt(sampleRate)) + " Hz", NotificationType::dontSendNotification);
		auto bufferText = [sampleRate](int size)
			{
				return TRANS("NUMBER samples (TIME ms)").replace("NUMBER", String(size)).replace("TIME", String(size * 1000.0 / sampleRate, 1));
			};
		for (int size : device->getAvailableBufferSizes())
		{
			bufferComboBox.addItem(bufferText(size), size);
		}
		bufferComboBox.setText(bufferText(device->getCurrentBufferSizeSamples()), NotificationType::dontSendNotification);
	}
	sourceComboBox.setSelectedId(synth ? 2 : 1, NotificationType::dontSendNotification);
	UpdateLatency();

	auto show = [this](bool shown, Label& label, Component& control)
		{
			label.setVisible(shown);
			control.setVisible(shown);
			control.setEnabled(!recording);
		};
	show(types.size() > 1, typeLabel, typeComboBox);
	show(type != nullptr, outputLabel, outputComboBox);
	testButton.setVisible(type != nullptr);
	show(outputChannels, outputChannelsLabel, outputChannelList);
	show(device != nullptr, rateLabel, rateComboBox);
	show(device != nullptr, bufferLabel, bufferComboBox);
	for (TextButton* button : {&controlPanelButton, &resetButton})
	{
		button->setVisible(device != nullptr && device->hasControlPanel());
		button->setEnabled(!recording);
	}
	show(sourceShown, sourceLabel, sourceComboBox);
	show(type != nullptr && separate && !synth, inputLabel, inputComboBox);
	show(inputChannels, inputChannelsLabel, inputChannelList);
	levelLabel.setVisible(true);
	Layout();
	repaint();
}

// The places of the rows from the top down; the tab is as high as they need (the window
// follows it).
void AudioInputComponent::Layout()
{
	const int controlsX = ControlsX;
	const int controlsWidth = ControlsWidth;
	int y = TopSpace + HeadingHeight;
	auto place = [&](Label& label, Component& control, int width, int height = RowHeight)
		{
			if (control.isVisible())
			{
				label.setBounds(0, y, controlsX - 4, RowHeight);
				control.setBounds(controlsX, y, width, height);
				y += height + RowStep - RowHeight;
			}
		};
	place(typeLabel, typeComboBox, controlsWidth);
	testButton.changeWidthToFitText(RowHeight);
	testButton.setTopLeftPosition(controlsX + controlsWidth - testButton.getWidth(), y);
	place(outputLabel, outputComboBox, controlsWidth - testButton.getWidth() - 6);
	place(outputChannelsLabel, outputChannelList, controlsWidth, outputChannelList.GetBestHeight());
	place(rateLabel, rateComboBox, controlsWidth);
	place(bufferLabel, bufferComboBox, controlsWidth);
	if (controlPanelButton.isVisible())
	{
		controlPanelButton.changeWidthToFitText(RowHeight);
		resetButton.changeWidthToFitText(RowHeight);
		controlPanelButton.setTopLeftPosition(controlsX, y);
		resetButton.setTopLeftPosition(controlPanelButton.getRight() + 6, y);
		y += RowStep;
	}
	latencyTop = y;
	y += MeterRowHeight + SectionSpace;
	recordingTop = y;
	y += SectionSpace + HeadingHeight;
	place(sourceLabel, sourceComboBox, controlsWidth);
	place(inputLabel, inputComboBox, controlsWidth);
	place(inputChannelsLabel, inputChannelList, controlsWidth, inputChannelList.GetBestHeight());
	meterTop = y;
	levelLabel.setBounds(0, y, controlsX - 4, MeterRowHeight);
	y += NumMeters * MeterRowHeight + 10;
	okButton.setBounds((Width - OkWidth) / 2, y, OkWidth, OkHeight);
	setSize(Width, y + OkHeight + 12);
}

void AudioInputComponent::TypeChosen()
{
	const OwnedArray<AudioIODeviceType>& types = deviceManager.getAvailableDeviceTypes();
	if (AudioIODeviceType* type = types[typeComboBox.getSelectedId() - 1])
	{
		type->scanForDevices();
		deviceManager.setCurrentAudioDeviceType(type->getTypeName(), true);
	}
	Refresh();
}

void AudioInputComponent::DeviceChosen(bool input)
{
	AudioDeviceManager::AudioDeviceSetup setup = deviceManager.getAudioDeviceSetup();
	auto chosen = [](ComboBox& comboBox) { return comboBox.getSelectedId() > 0 ? comboBox.getText() : String(); };
	if (input)
	{
		setup.inputDeviceName = chosen(inputComboBox);
		setup.useDefaultInputChannels = true;
	}
	else
	{
		setup.outputDeviceName = chosen(outputComboBox);
		setup.useDefaultOutputChannels = true;
	}
	if (CurrentType() != nullptr && !CurrentType()->hasSeparateInputsAndOutputs())
	{
		setup.inputDeviceName = setup.outputDeviceName;
	}
	Apply(setup);
}

void AudioInputComponent::ChannelsChosen(bool input, int pair)
{
	AudioDeviceManager::AudioDeviceSetup setup = deviceManager.getAudioDeviceSetup();
	BigInteger channels;
	channels.setRange(2 * pair, 2, true);
	if (input)
	{
		setup.useDefaultInputChannels = false;
		setup.inputChannels = channels;
	}
	else
	{
		setup.useDefaultOutputChannels = false;
		setup.outputChannels = channels;
	}
	Apply(setup);
}

void AudioInputComponent::FormatChosen()
{
	AudioDeviceManager::AudioDeviceSetup setup = deviceManager.getAudioDeviceSetup();
	if (rateComboBox.getSelectedId() > 0)
	{
		setup.sampleRate = rateComboBox.getSelectedId();
	}
	if (bufferComboBox.getSelectedId() > 0)
	{
		setup.bufferSize = bufferComboBox.getSelectedId();
	}
	Apply(setup);
}

void AudioInputComponent::Apply(const AudioDeviceManager::AudioDeviceSetup& setup)
{
	const String error = deviceManager.setAudioDeviceSetup(setup, true);
	if (error.isNotEmpty())
	{
		AlertWindow::showAsync(MessageBoxOptions()
				.withIconType(MessageBoxIconType::WarningIcon)
				.withTitle(TRANS("Error when trying to open audio device!"))
				.withMessage(error)
				.withButton(TRANS("OK"), 1)
				.withAssociatedComponent(this),
			nullptr);
	}
	Refresh();
}

void AudioInputComponent::paint(Graphics& g)
{
	g.fillAll(BackgroundColour);
	const int controlsX = ControlsX;
	const int right = ControlsX + ControlsWidth;

	g.setColour(HeadingColour);
	g.setFont(Font(FontOptions(15.0f, Font::bold)));
	g.drawText(TRANS("Device and playback"), 16, TopSpace - 2, right - 16, HeadingHeight, Justification::centredLeft);
	g.drawText(TRANS("Recording"), 16, recordingTop + SectionSpace - 4, right - 16, HeadingHeight, Justification::centredLeft);
	g.setColour(Colour(0xff56646b));
	g.fillRect(16, recordingTop, Width - 32, 1);

	g.setFont(Font(FontOptions(15.0f)));
	if (recording)
	{
		g.setColour(Colours::orange);
		g.drawFittedText(TRANS("The device cannot be changed during a recording"), controlsX, recordingTop + SectionSpace - 4,
			right - controlsX, HeadingHeight, Justification::centredLeft, 1, 0.8f);
	}
	const String channelNames[NumMeters] = {TRANS("L"), TRANS("R")};
	for (int ch = 0; ch < NumMeters; ch++)
	{
		const int y = meterTop + ch * MeterRowHeight;
		g.setColour(Colours::white);
		g.drawText(channelNames[ch], controlsX, y, LetterWidth - 3, MeterRowHeight, Justification::centredLeft);
		AudioRecorder::DrawLevelBar(g, juce::Rectangle<float>(float(controlsX + LetterWidth), float(y + 6),
			float(right - controlsX - LetterWidth), float(MeterRowHeight - 12)), levels[ch]);
	}
	g.setColour(Colours::white);
	g.drawText(TRANS("Latency") + ": " + latencyText, controlsX, latencyTop, right - controlsX, MeterRowHeight, Justification::centredLeft);
}

// (message thread) another device or setup was chosen
void AudioInputComponent::changeListenerCallback(ChangeBroadcaster*)
{
	LogCurrentDevice();
	audioRecorder.SaveState();
	Refresh();
}

void AudioInputComponent::timerCallback()
{
	// While audio is recorded (from waiting for the first note to the end of the audio),
	// the device setup is disabled: changing it would break the recording. The source row
	// follows the MIDI Out, the rest the source the audio recorder uses.
	const AudioCapture::State state = audioRecorder.GetCapture().GetState();
	const bool nowRecording = state == AudioCapture::stArmed || state == AudioCapture::stWriting || state == AudioCapture::stTail;
	if (nowRecording != recording || ShouldShowSource() != sourceShown || audioRecorder.IsSynthSource() != synthSource)
	{
		recording = nowRecording;
		Refresh();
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
		repaint(0, meterTop, getWidth(), NumMeters * MeterRowHeight);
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
