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

#pragma once

#include "../JuceLibraryCode/JuceHeader.h"
#include "Settings.h"
#include "GuiHelper.h"
#include "AudioRecorder.h"

// The Audio tab of the MIDI and Audio Settings window (Main menu, Tools; see
// MidiAudioSettings): the audio device of the program. (The iPad has its own tab, see
// AudioPortsComponent; the order of the two is the same.) Above, the device and the
// playback: device type, output (the built-in synthesizer plays on it; with a Test
// button), its channels, sample rate, buffer size, and the latencies the driver reports.
// Below, the recording: its source (the audio device, or the built-in synthesizer), the
// input (the sound of the piano comes from it, e.g. the USB audio interface of the piano)
// and its channels, and the level of the left and right side. With the synthesizer as the
// source the rows of the input are not there. The device belongs to the audio recorder
// (see AudioRecorder): the tab uses its input while it is shown, and its setup is saved
// in the settings.
class AudioInputComponent : public Component,
	private ChangeListener,
	private Timer
{
public:
	AudioInputComponent(Settings& settings, AudioRecorder& audioRecorder);
	~AudioInputComponent() override;

	// Uses the chosen device (the tab is shown) or lets it go (it is hidden).
	void SetActive(bool shouldBeActive);

	void paint(Graphics& g) override;

private:
	// The channels of the device in pairs, one of them ticked; it scrolls if there are many.
	class ChannelList : public Component
	{
	public:
		ChannelList();
		std::function<void(int)> onChosen; // the pair
		void Fill(const StringArray& names, const BigInteger& channels);
		int GetBestHeight() const;
		void paint(Graphics& g) override;
		void resized() override;

	private:
		static const int RowHeight = 22;
		static const int RowGap = 2;
		static const int MaxRows = 4; // that are seen
		Component content;
		OwnedArray<ToggleButton> buttons;
		Viewport viewport;
	};

	static const int NumMeters = 2; // left and right
	static const int Width = 440;
	static const int ControlsX = 150;     // where the lists begin (after the labels)
	static const int ControlsWidth = 274;
	static const int OkWidth = 100;
	static const int NoDevice = -1; // "none" in the lists of the devices

	Settings& settings;
	AudioRecorder& audioRecorder;
	AudioDeviceManager& deviceManager; // (of the audio recorder)
	Label typeLabel, outputLabel, outputChannelsLabel, rateLabel, bufferLabel;
	ComboBox typeComboBox, outputComboBox, rateComboBox, bufferComboBox;
	// The Control Panel and the Reset Device buttons do what the program wants (see
	// AudioRecorder::ShowControlPanel): there only if the device has a control panel (ASIO).
	TextButton testButton, controlPanelButton, resetButton;
	// The source of the recording: the audio device, or the built-in synthesizer (see
	// AudioRecorder::SetSynthSource). The row is there only while the built-in
	// synthesizer is the MIDI Out.
	Label sourceLabel, inputLabel, inputChannelsLabel, levelLabel;
	ComboBox sourceComboBox, inputComboBox;
	ChannelList outputChannelList, inputChannelList;
	// The one button of the window, in the middle: closes it (the setup is in effect at once).
	TextButton okButton;

	bool active = false;
	float levels[NumMeters] = {}; // the level shown, falling slowly
	bool recording = false;       // audio is being recorded: the device cannot be changed
	bool sourceShown = false;
	bool synthSource = false;
	String latencyText;
	int recordingTop = 0, meterTop = 0, latencyTop = 0;

	bool ShouldShowSource() const;
	AudioIODeviceType* CurrentType() const;
	void Refresh(); // the rows and what is in them, by the device as it is now
	void Layout();
	static void FillDevices(ComboBox& comboBox, AudioIODeviceType& type, bool inputs, const String& chosen);
	void TypeChosen();
	void DeviceChosen(bool input);
	void ChannelsChosen(bool input, int pair);
	void FormatChosen();
	void Apply(const AudioDeviceManager::AudioDeviceSetup& setup);

	void changeListenerCallback(ChangeBroadcaster* source) override;
	void timerCallback() override;

	void LogDeviceTypes();
	void LogCurrentDevice();
	void UpdateLatency();

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AudioInputComponent)
};
