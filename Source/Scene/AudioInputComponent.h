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
// MidiAudioSettings): the audio device of the program, the same on every system. The
// source of the audio recording (the audio device, or the built-in synthesizer), then the
// device setup of JUCE: device type, output (the built-in synthesizer plays on it; with a
// Test button), input (the sound of the piano comes from it for the audio recording, e.g.
// the USB audio interface of the piano), channels, sample rate, buffer size; the level of
// the left and right input, and the latencies the driver reports. The device belongs to
// the audio recorder (see AudioRecorder): the tab uses its input while it is shown, and
// its setup is saved in the settings.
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
	void resized() override;
	void childBoundsChanged(Component* child) override;

private:
	static const int NumMeters = 2; // left and right
	static const int Width = 520;
	static const int MeterRowHeight = 22;
	static const int MeterAreaHeight = 4 * MeterRowHeight; // two meters, latency, space

	Settings& settings;
	AudioRecorder& audioRecorder;
	AudioDeviceManager& deviceManager; // (of the audio recorder)
	std::unique_ptr<AudioDeviceSelectorComponent> selector;
	bool active = false;
	float levels[NumMeters] = {}; // the level shown, falling slowly
	bool recording = false;       // audio is being recorded: the device cannot be changed
	String latencyText;
	// The source of the recording, above the device setup: the audio device, or the
	// built-in synthesizer (see AudioRecorder::SetSynthSource). The row is there only
	// while the built-in synthesizer is the MIDI Out.
	Label sourceLabel;
	ComboBox sourceComboBox;
	bool sourceShown = false;
	bool synthSource = false;
	// The one button of the window, in the middle: closes it (the setup is in effect at once).
	TextButton okButton;
	static const int OkWidth = 100;

	bool ShouldShowSource() const;
	int RowHeight() const;     // of the source row and of the OK button
	int SourceArea() const;    // the height of the source row with its space (0: not shown)
	int OkArea() const;        // the height of the OK button with its space
	int ContentBottom() const; // where the device setup, the levels and the latency end
	void UpdateSource();
	void UpdateInputRows();
	// The Control Panel and the Reset Device buttons of the device setup do what the
	// program wants (see AudioRecorder::ShowControlPanel); JUCE makes the buttons anew
	// when the device changes, so this is done again and again.
	void TakeOverDeviceButtons();
	int timerTicks = 0;

	void changeListenerCallback(ChangeBroadcaster* source) override;
	void timerCallback() override;

	void LogDeviceTypes();
	void LogCurrentDevice();
	void UpdateLatency();
	int GetMeterTop() const;

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AudioInputComponent)
};
