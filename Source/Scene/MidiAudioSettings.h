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
#include "AudioInputComponent.h"
#include "AudioPortsComponent.h"

// The MIDI tab of the MIDI and Audio Settings window, the same on every system: the MIDI
// In (a MIDI keyboard beside or instead of the piano; "(none)" by default), the MIDI Out
// (where the own player plays when the piano is not available or MIDI Out is chosen; the
// built-in synthesizer by default, there is always one) and the SoundFont of the built-in
// synthesizer. The ports of a piano are in none of the lists: they are chosen in the
// Connection Settings. A setting is in effect and saved as soon as it is chosen.
class MidiSettingsComponent : public Component,
	private Timer
{
public:
	MidiSettingsComponent(Settings& settings, AudioRecorder& audioRecorder);

	static const int Width = 440; // (as wide as the Audio tab, with the rows at the same place)
	static const int ControlsX = 150;
	static const int ControlsWidth = 274;
	// The lists follow the devices of the system while the tab is shown.
	void SetActive(bool shouldBeActive);

	void paint(Graphics& g) override;
	void resized() override;

private:
	Settings& settings;
	AudioRecorder& audioRecorder;
	// Audio is being recorded: the MIDI Out and the SoundFont cannot be changed (the audio
	// device would be opened again, and that breaks the recording). Said in a row under
	// the lists, the tab is higher by that row meanwhile.
	bool recording = false;
	int timerTicks = 0;
	Label midiInLabel, midiOutLabel, soundFontLabel;
	ComboBox midiInComboBox, midiOutComboBox, soundFontComboBox;
	// The one button of the tab, in the middle: closes the window.
	TextButton okButton;
	static const int OkWidth = 100;
	// The ports of the lists by the names they are saved by: the MIDI In from item 2
	// (item 1 is "(none)"), the MIDI Out from item 1 (the built-in synthesizer and the
	// port of the program are shown by other names).
	StringArray midiInNames, midiOutNames;
	String deviceState; // the devices of the system as they were when the lists were filled

	static int RowHeight();
	static int RowStep();
	static int OkHeight();
	static String DeviceState();
	void fill();
	void fillSoundFonts();
	void apply();
	void updateEnabledFields();
	void updateRecording();
	int contentHeight() const;
	void timerCallback() override;

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MidiSettingsComponent)
};

// The content of the MIDI and Audio Settings window: two tabs, MIDI (above) and Audio
// (the audio input for the audio recording, see AudioInputComponent). The window is as
// high as the tab that is shown. The audio device is used (its input is open) while the
// window is shown, whichever tab is seen: going from one tab to the other does not
// restart the device.
class MidiAudioSettingsComponent : public Component
{
public:
	MidiAudioSettingsComponent(Settings& settings, AudioRecorder& audioRecorder);

	enum Tab { tabMidi, tabAudio };
	void ShowTab(Tab tab);
	// The window is shown or hidden.
	void SetActive(bool shouldBeActive);

	void paint(Graphics& g) override;
	void resized() override;
	void childBoundsChanged(Component* child) override;

private:
	TextButton midiTabButton, audioTabButton;
	MidiSettingsComponent midiPage;
#if CONPIANIST_AUDIO_PORTS
	AudioPortsComponent audioPage; // iPad
#else
	AudioInputComponent audioPage;
#endif
	Tab currentTab = tabMidi;
	bool active = false;

	static int TabBarHeight();
	Component& currentPage();
	void updateSize();
	void updateActive();

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MidiAudioSettingsComponent)
};

// The MIDI and Audio Settings window (Main menu, Tools): not modal and always on top,
// like the other windows. Closing only hides it (and closes the audio device).
class MidiAudioSettingsWindow : public ToolWindow
{
public:
	MidiAudioSettingsWindow(Settings& settings, AudioRecorder& audioRecorder);
	void visibilityChanged() override;
	void moved() override;
	void ShowAudioTab();
	// Moves the window where it was the last time; false if that is not known (or not
	// on a screen any more).
	bool RestorePosition();

private:
	Settings& settings;
	MidiAudioSettingsComponent* content = nullptr; // owned by the window
};
