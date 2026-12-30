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
#include "AudioInputPorts.h"

#if CONPIANIST_AUDIO_PORTS

#include "AudioRecorder.h"
#include "GuiHelper.h"
#include "Settings.h"

// The Audio tab of the MIDI and Audio Settings window on the iPad (in the place of
// AudioInputComponent). Above, the playback: the output the system uses (with a Test
// button), the sample rate and the buffer size. Below, the recording: one list with
// everything the audio can be recorded from (the piano, the built-in synthesizer while it
// is the MIDI Out, the inputs of the iPad), the pair of channels of an input that has more
// than two, and the levels.
class AudioPortsComponent : public Component,
	private Timer
{
public:
	AudioPortsComponent(Settings& settings, AudioRecorder& audioRecorder);
	~AudioPortsComponent() override;

	// The tab is shown (the audio device is used) or hidden.
	void SetActive(bool shouldBeActive);

	void paint(Graphics& g) override;
	void resized() override;

private:
	static const int NumMeters = 2; // left and right
	static const int Width = 440;
	static const int ControlsX = 150;     // where the lists begin (after the labels)
	static const int ControlsWidth = 274;
	static const int OkWidth = 100;

	enum { itemPiano = 1, itemSynth, itemMissing, itemPorts }; // of the list of the sources

	Settings& settings;
	AudioRecorder& audioRecorder;
	Label sourceLabel, channelsLabel, levelLabel, outputLabel, outputName, rateLabel, bufferLabel;
	ComboBox sourceComboBox, channelsComboBox, rateComboBox, bufferComboBox;
	TextButton testButton, okButton;
	Array<AudioInputPorts::Port> listed; // the inputs of the list, from itemPorts
	String shown;                        // what the lists were filled from
	String note, latencyText;
	bool active = false;
	bool recording = false; // audio is being recorded: nothing can be changed
	float levels[NumMeters] = {};
	int timerTicks = 0;
	int meterTop = 0, noteTop = 0, recordingTop = 0, latencyTop = 0;

	void timerCallback() override;
	void Update();
	void FillSources();
	void FillFormat();
	void SourceChosen();
	void Layout();
	String FindNote() const;
	static String PortName(const AudioInputPorts::Port& port);

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AudioPortsComponent)
};

#endif
