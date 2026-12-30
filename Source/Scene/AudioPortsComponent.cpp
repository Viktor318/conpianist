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

#include "AudioPortsComponent.h"

#if CONPIANIST_AUDIO_PORTS

#include "LocalMidiConnector.h"

namespace
{
	const Colour BackgroundColour(0xff323e44);
	const Colour HeadingColour(0xff7cc4e0);
	const float FallFactor = 0.85f; // the level shown falls by this per timer call (30 Hz)
	const int RowHeight = GuiHelper::TouchMenuRowHeight;
	const int RowStep = RowHeight + 6;
	const int HeadingHeight = 24;
	const int TextRowHeight = 22;
	const int TopSpace = 6;
	const int SectionSpace = 10;
	const int LetterWidth = 19; // "L", "R" before the bars
}

AudioPortsComponent::AudioPortsComponent(Settings& settings, AudioRecorder& audioRecorder) :
	settings(settings),
	audioRecorder(audioRecorder)
{
	auto setUp = [this](Label& label, const String& text)
		{
			label.setText(text, NotificationType::dontSendNotification);
			label.setJustificationType(Justification::centredRight);
			label.setFont(Font(FontOptions(15.0f)));
			addAndMakeVisible(label);
		};
	setUp(sourceLabel, TRANS("Source"));
	setUp(channelsLabel, TRANS("Channels"));
	setUp(levelLabel, TRANS("Level"));
	setUp(outputLabel, TRANS("Output"));
	setUp(rateLabel, TRANS("Sample rate"));
	setUp(bufferLabel, TRANS("Buffer size"));
	outputName.setFont(Font(FontOptions(15.0f)));
	addAndMakeVisible(outputName);

	sourceComboBox.setTooltip(TRANS("What the audio recording records: the piano, the built-in synthesizer (its sound is taken inside the program), or another input that is connected to the iPad"));
	sourceComboBox.onChange = [this] { SourceChosen(); };
	channelsComboBox.onChange = [this]
	{
		const AudioInputPorts::Port port = this->audioRecorder.GetInputState().chosen;
		if (port.IsValid() && channelsComboBox.getSelectedId() > 0)
		{
			this->audioRecorder.SetFirstChannel(port, (channelsComboBox.getSelectedId() - 1) * AudioRecorder::NumChannels);
			Update();
		}
	};
	rateComboBox.onChange = [this] { this->audioRecorder.SetFormat(rateComboBox.getSelectedId(), 0); Update(); };
	bufferComboBox.onChange = [this] { this->audioRecorder.SetFormat(0.0, bufferComboBox.getSelectedId()); Update(); };
	for (ComboBox* comboBox : {&sourceComboBox, &channelsComboBox, &rateComboBox, &bufferComboBox})
	{
		addAndMakeVisible(comboBox);
	}

	testButton.setButtonText(TRANS("Test"));
	testButton.setTooltip(TRANS("Plays a test tone"));
	testButton.onClick = [this] { this->audioRecorder.GetDeviceManager().playTestSound(); };
	addAndMakeVisible(testButton);
	okButton.setButtonText(TRANS("OK"));
	okButton.onClick = [this]
	{
		if (DocumentWindow* window = findParentComponentOfClass<DocumentWindow>())
		{
			window->closeButtonPressed();
		}
	};
	addAndMakeVisible(okButton);
	FillSources();
	Layout();
}

AudioPortsComponent::~AudioPortsComponent()
{
	SetActive(false);
}

void AudioPortsComponent::SetActive(bool shouldBeActive)
{
	if (shouldBeActive == active)
	{
		return;
	}
	active = shouldBeActive;
	audioRecorder.SetListInputs(active);
	if (active)
	{
		audioRecorder.Acquire();
		Update();
		startTimerHz(30);
	}
	else
	{
		stopTimer();
		audioRecorder.Release();
		for (float& level : levels)
		{
			level = 0.0f;
		}
		repaint();
	}
}

String AudioPortsComponent::PortName(const AudioInputPorts::Port& port)
{
	return port.microphone ? TRANS("iPad microphone") : port.name;
}

// The piano (always there: it is the default), the synthesizer, the other inputs, and the
// chosen one if it is not connected.
void AudioPortsComponent::FillSources()
{
	const AudioRecorder::InputState& state = audioRecorder.GetInputState();
	const String missing = " " + TRANS("(not connected)");
	AudioInputPorts::Port piano;
	listed.clear();
	for (const AudioInputPorts::Port& port : state.ports)
	{
		if (port.piano && !piano.IsValid())
		{
			piano = port;
		}
		else
		{
			listed.add(port);
		}
	}
	sourceComboBox.clear(NotificationType::dontSendNotification);
	sourceComboBox.addItem(TRANS("Piano") + (piano.IsValid() ? " (" + piano.name + ")" : missing), itemPiano);
	if (settings.midiOut == MidiDeviceConnector::BuiltInSynthOutput)
	{
		sourceComboBox.addItem(TRANS("Built-in synthesizer"), itemSynth);
	}
	int selected = settings.SynthIsAudioSource() ? itemSynth : audioRecorder.IsPianoChosen() ? itemPiano : itemMissing;
	for (int i = 0; i < listed.size(); i++)
	{
		sourceComboBox.addItem(PortName(listed[i]), itemPorts + i);
		if (selected == itemMissing && listed[i].id == state.chosen.id)
		{
			selected = itemPorts + i;
		}
	}
	if (!audioRecorder.IsPianoChosen() && !state.chosen.IsValid())
	{
		sourceComboBox.addItem(settings.audioInputPortName + missing, itemMissing);
	}
	sourceComboBox.setSelectedId(selected, NotificationType::dontSendNotification);

	channelsComboBox.clear(NotificationType::dontSendNotification);
	if (state.chosen.IsValid())
	{
		for (int first = 0; first < state.chosen.numChannels; first += AudioRecorder::NumChannels)
		{
			channelsComboBox.addItem(first + 1 < state.chosen.numChannels ? String(first + 1) + " + " + String(first + 2) : String(first + 1),
				first / AudioRecorder::NumChannels + 1);
		}
		channelsComboBox.setSelectedId(audioRecorder.GetFirstChannel(state.chosen) / AudioRecorder::NumChannels + 1,
			NotificationType::dontSendNotification);
	}
	const bool withChannels = !settings.SynthIsAudioSource() && state.chosen.numChannels > AudioRecorder::NumChannels && !state.chosen.piano;
	channelsLabel.setVisible(withChannels);
	channelsComboBox.setVisible(withChannels);
}

// The sample rate, the buffer size, the output and the latencies of the open device.
void AudioPortsComponent::FillFormat()
{
	AudioIODevice* device = audioRecorder.GetDeviceManager().getCurrentAudioDevice();
	rateComboBox.clear(NotificationType::dontSendNotification);
	bufferComboBox.clear(NotificationType::dontSendNotification);
	bool speaker = false;
	const String output = AudioInputPorts::GetOutputName(speaker);
	outputName.setText(speaker ? TRANS("iPad speaker") : output, NotificationType::dontSendNotification);
	latencyText = TRANS("no device is open");
	if (device == nullptr)
	{
		return;
	}
	const double sampleRate = device->getCurrentSampleRate();
	for (double rate : device->getAvailableSampleRates())
	{
		rateComboBox.addItem(String(roundToInt(rate)) + " Hz", roundToInt(rate));
	}
	rateComboBox.setSelectedId(roundToInt(sampleRate), NotificationType::dontSendNotification);
	for (int size : device->getAvailableBufferSizes())
	{
		bufferComboBox.addItem(sampleRate > 0.0 ? TRANS("NUMBER samples (TIME ms)").replace("NUMBER", String(size))
			.replace("TIME", String(size * 1000.0 / sampleRate, 1)) : String(size), size);
	}
	bufferComboBox.setSelectedId(device->getCurrentBufferSizeSamples(), NotificationType::dontSendNotification);
	if (sampleRate > 0.0)
	{
		auto milliseconds = [sampleRate](int samples) { return String(roundToInt(samples * 1000.0 / sampleRate)); };
		StringArray parts;
		if (audioRecorder.IsOpen() && !audioRecorder.IsSynthSource())
		{
			parts.add(TRANS("input NUMBER ms").replace("NUMBER", milliseconds(device->getInputLatencyInSamples())));
		}
		parts.add(TRANS("output NUMBER ms").replace("NUMBER", milliseconds(device->getOutputLatencyInSamples())));
		latencyText = parts.joinIntoString(", ");
	}
}

void AudioPortsComponent::SourceChosen()
{
	const int id = sourceComboBox.getSelectedId();
	if (id == itemSynth)
	{
		// (the audio recorder takes it at the next check of the main window, as on the other systems)
		settings.audioSource = Settings::SynthAudioSource;
	}
	else if (id == itemPiano || id >= itemPorts)
	{
		settings.audioSource = String();
		const AudioInputPorts::Port port = listed[id - itemPorts];
		audioRecorder.ChooseInput(id == itemPiano ? nullptr : &port);
	}
	else if (id == itemMissing)
	{
		settings.audioSource = String();
	}
	Update();
}

String AudioPortsComponent::FindNote() const
{
	if (recording)
	{
		return TRANS("The device cannot be changed during a recording");
	}
	const AudioRecorder::InputState& state = audioRecorder.GetInputState();
	if (settings.SynthIsAudioSource() || audioRecorder.IsSynthSource() || state.open)
	{
		return String();
	}
	if (!state.chosen.IsValid())
	{
		return audioRecorder.IsPianoChosen() ? TRANS("Connect the piano with a USB cable, and switch it on") :
			TRANS("Connect this device, or choose another source");
	}
	return TRANS("The iPad uses another input (NAME): choose this one in the Control Center")
		.replace("NAME", state.current.IsValid() ? PortName(state.current) : String("-"));
}

// The lists are filled again when something has changed (not while one of them is open).
void AudioPortsComponent::Update()
{
	const AudioRecorder::InputState& state = audioRecorder.GetInputState();
	AudioIODevice* device = audioRecorder.GetDeviceManager().getCurrentAudioDevice();
	bool speaker = false;
	StringArray now;
	for (const AudioInputPorts::Port& port : state.ports)
	{
		now.add(port.id + "/" + port.name + "/" + String(port.numChannels));
	}
	now.add(state.chosen.id);
	now.add(state.current.id);
	now.add(String((int)state.open) + String((int)recording) + String((int)audioRecorder.IsSynthSource()));
	now.add(settings.audioSource + "/" + settings.midiOut + "/" + settings.audioInputPort);
	now.add(state.chosen.IsValid() ? String(audioRecorder.GetFirstChannel(state.chosen)) : String());
	now.add(AudioInputPorts::GetOutputName(speaker));
	if (device != nullptr)
	{
		now.add(String(device->getCurrentSampleRate()) + "/" + String(device->getCurrentBufferSizeSamples()) + "/" +
			String(device->getAvailableSampleRates().size()) + "/" + String(device->getAvailableBufferSizes().size()));
	}
	const String all = now.joinIntoString("\n");
	if (all == shown)
	{
		return;
	}
	for (ComboBox* comboBox : {&sourceComboBox, &channelsComboBox, &rateComboBox, &bufferComboBox})
	{
		if (comboBox->isPopupActive())
		{
			return;
		}
	}
	shown = all;
	FillSources();
	FillFormat();
	note = FindNote();
	for (ComboBox* comboBox : {&sourceComboBox, &channelsComboBox, &rateComboBox, &bufferComboBox})
	{
		comboBox->setEnabled(!recording);
	}
	testButton.setEnabled(!recording && device != nullptr);
	Layout();
	repaint();
}

void AudioPortsComponent::timerCallback()
{
	const AudioCapture::State state = audioRecorder.GetCapture().GetState();
	recording = state == AudioCapture::stArmed || state == AudioCapture::stWriting || state == AudioCapture::stTail;
	if (timerTicks++ % 8 == 0)
	{
		Update();
	}
	bool changed = false;
	for (int ch = 0; ch < NumMeters; ch++)
	{
		float level = jmax(audioRecorder.TakePeak(AudioRecorder::meterInterfaceWindow, ch), levels[ch] * FallFactor);
		if (level < 0.0001f)
		{
			level = 0.0f;
		}
		changed = changed || std::abs(level - levels[ch]) > 0.0001f;
		levels[ch] = level;
	}
	if (changed)
	{
		repaint(0, meterTop, getWidth(), NumMeters * TextRowHeight);
	}
}

// The places of the rows from the top down; the tab is as high as they need (the window
// follows it).
void AudioPortsComponent::Layout()
{
	const int controlsX = ControlsX;
	const int controlsWidth = ControlsWidth;
	int y = TopSpace + HeadingHeight;
	auto place = [&](Label& label, Component& control)
		{
			label.setBounds(0, y, controlsX - 4, RowHeight);
			control.setBounds(controlsX, y, controlsWidth, RowHeight);
			y += RowStep;
		};
	testButton.changeWidthToFitText(RowHeight);
	testButton.setTopLeftPosition(controlsX + controlsWidth - testButton.getWidth(), y);
	outputLabel.setBounds(0, y, controlsX - 4, RowHeight);
	outputName.setBounds(controlsX - 5, y, controlsWidth - testButton.getWidth(), RowHeight);
	y += RowStep;
	place(rateLabel, rateComboBox);
	place(bufferLabel, bufferComboBox);
	latencyTop = y;
	y += TextRowHeight + SectionSpace;
	recordingTop = y;
	y += SectionSpace + HeadingHeight;
	place(sourceLabel, sourceComboBox);
	if (channelsComboBox.isVisible())
	{
		place(channelsLabel, channelsComboBox);
	}
	noteTop = y;
	y += note.isNotEmpty() ? 2 * TextRowHeight - 6 : 0;
	meterTop = y;
	levelLabel.setBounds(0, y, controlsX - 4, TextRowHeight);
	y += NumMeters * TextRowHeight + 10;
	okButton.setBounds((Width - OkWidth) / 2, y, OkWidth, RowHeight);
	setSize(Width, y + RowHeight + 12);
}

void AudioPortsComponent::resized()
{
}

void AudioPortsComponent::paint(Graphics& g)
{
	g.fillAll(BackgroundColour);
	const int controlsX = ControlsX;
	const int right = ControlsX + ControlsWidth;

	g.setColour(HeadingColour);
	g.setFont(Font(FontOptions(15.0f, Font::bold)));
	g.drawText(TRANS("Playback"), 16, TopSpace - 2, right - 16, HeadingHeight, Justification::centredLeft);
	g.drawText(TRANS("Recording"), 16, recordingTop + SectionSpace - 4, right - 16, HeadingHeight, Justification::centredLeft);
	g.setColour(Colour(0xff56646b));
	g.fillRect(16, recordingTop, Width - 32, 1);

	g.setFont(Font(FontOptions(15.0f)));
	if (note.isNotEmpty())
	{
		g.setColour(Colours::orange);
		g.drawFittedText(note, controlsX, noteTop - 2, right - controlsX, 2 * TextRowHeight - 6, Justification::centredLeft, 2, 0.8f);
	}
	const String channelNames[NumMeters] = {TRANS("L"), TRANS("R")};
	for (int ch = 0; ch < NumMeters; ch++)
	{
		const int y = meterTop + ch * TextRowHeight;
		g.setColour(Colours::white);
		g.drawText(channelNames[ch], controlsX, y, LetterWidth - 3, TextRowHeight, Justification::centredLeft);
		AudioRecorder::DrawLevelBar(g, juce::Rectangle<float>(float(controlsX + LetterWidth), float(y + 6),
			float(right - controlsX - LetterWidth), float(TextRowHeight - 12)), levels[ch]);
	}
	g.setColour(Colours::white);
	g.drawText(TRANS("Latency") + ": " + latencyText, controlsX, latencyTop, right - controlsX, TextRowHeight, Justification::centredLeft);
}

#endif
