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

#include "MidiAudioSettings.h"
#include "LocalMidiConnector.h"

namespace
{
	const Colour BackgroundColour(0xff323e44);
	const int TopSpace = 12;
}

//==============================================================================
MidiSettingsComponent::MidiSettingsComponent(Settings& settings, AudioRecorder& audioRecorder) :
	settings(settings),
	audioRecorder(audioRecorder)
{
	auto setUp = [this](Label& label, const String& text, ComboBox& comboBox, const String& tooltip)
		{
			label.setText(text, NotificationType::dontSendNotification);
			label.setJustificationType(Justification::centredRight);
			label.setFont(Font(FontOptions(15.0f)));
			addAndMakeVisible(label);
			comboBox.setTooltip(tooltip);
			comboBox.onChange = [this] { apply(); };
			addAndMakeVisible(comboBox);
		};
	setUp(midiInLabel, TRANS("MIDI In"), midiInComboBox,
		TRANS("A MIDI keyboard beside the piano or instead of it: what is played on it sounds like the virtual keyboard (Live Play). The ports of the piano are not listed here: the piano is set in the Connection Settings"));
	setUp(midiOutLabel, TRANS("MIDI Out"), midiOutComboBox,
		TRANS("Where the own player plays when the piano is not available or MIDI Out is chosen: the built-in synthesizer, or a MIDI port of another program or device (e.g. loopMIDI to a software instrument)"));
	setUp(soundFontLabel, TRANS("SoundFont"), soundFontComboBox, GuiHelper::TouchUi() ?
		TRANS("The sounds of the built-in synthesizer: the SoundFont of the program, or an .sf2 or .sf3 file copied into the SoundFonts folder of ConPianist (Files app)") :
		TRANS("The sounds of the built-in synthesizer: the SoundFont of the program, or an .sf2 or .sf3 file copied into the SoundFonts folder of the data folder of ConPianist"));

	okButton.setButtonText(TRANS("OK"));
	okButton.onClick = [this]
	{
		if (DocumentWindow* window = findParentComponentOfClass<DocumentWindow>())
		{
			window->closeButtonPressed();
		}
	};
	addAndMakeVisible(okButton);

	fill();
	setSize(Width, contentHeight());
}

// (three rows, and the row of the message during a recording; 16 above the OK button and
// 12 below it)
int MidiSettingsComponent::contentHeight() const
{
	return TopSpace + 3 * RowStep() + (recording ? RowHeight() : 0) + 16 + OkHeight() + 12;
}

int MidiSettingsComponent::RowHeight()
{
	return GuiHelper::TouchUi() ? GuiHelper::TouchMenuRowHeight : 24;
}

// (as high as the OK button of the Audio tab)
int MidiSettingsComponent::OkHeight()
{
	return GuiHelper::TouchUi() ? GuiHelper::TouchMenuRowHeight : 26;
}

// (the rows are as far from each other as in the device setup of the Audio tab)
int MidiSettingsComponent::RowStep()
{
	return RowHeight() + RowHeight() / 4;
}

void MidiSettingsComponent::SetActive(bool shouldBeActive)
{
	if (shouldBeActive)
	{
		fill(); // (the devices and the files may have changed since the tab was shown)
		updateRecording();
		startTimer(250);
	}
	else
	{
		stopTimer();
	}
}

String MidiSettingsComponent::DeviceState()
{
	StringArray names;
	for (auto& device : MidiInput::getAvailableDevices()) names.add("in " + device.name);
	for (auto& device : MidiOutput::getAvailableDevices()) names.add("out " + device.name);
	return names.joinIntoString("\n");
}

void MidiSettingsComponent::timerCallback()
{
	updateRecording();
	// (the devices are looked at once a second)
	if (++timerTicks % 4 == 0 && DeviceState() != deviceState && !midiInComboBox.isPopupActive() && !midiOutComboBox.isPopupActive())
	{
		fill();
	}
}

// (from waiting for the first note to the end of the audio, as in the Audio tab)
void MidiSettingsComponent::updateRecording()
{
	const AudioCapture::State state = audioRecorder.GetCapture().GetState();
	const bool nowRecording = state == AudioCapture::stArmed || state == AudioCapture::stWriting || state == AudioCapture::stTail;
	if (nowRecording != recording)
	{
		recording = nowRecording;
		if (recording)
		{
			midiOutComboBox.hidePopup();
			soundFontComboBox.hidePopup();
		}
		updateEnabledFields();
		setSize(Width, contentHeight());
		repaint();
	}
}

// What is set is shown even if it is not there now (e.g. the keyboard is not plugged in,
// loopMIDI is not running), marked as not found, so that the setting is not lost.
void MidiSettingsComponent::fill()
{
	deviceState = DeviceState();
	const String notFound = " " + TRANS("(not found)");

	// MIDI In: "(none)", then the inputs of the system that are not ports of a piano (and
	// not the port of the program)
	StringArray inputs;
	for (auto& device : MidiInput::getAvailableDevices())
	{
		if (!MidiDeviceConnector::IsPianoPort(device.name) && device.name != MidiDeviceConnector::VirtualPortName)
		{
			inputs.addIfNotAlreadyThere(device.name);
		}
	}
	midiInNames = inputs;
	if (settings.midiIn2.isNotEmpty())
	{
		midiInNames.addIfNotAlreadyThere(settings.midiIn2);
	}
	midiInComboBox.clear(NotificationType::dontSendNotification);
	midiInComboBox.addItem(TRANS("(none)"), 1);
	for (int i = 0; i < midiInNames.size(); i++)
	{
		midiInComboBox.addItem(midiInNames[i] + (inputs.contains(midiInNames[i]) ? String() : notFound), i + 2);
	}
	midiInComboBox.setSelectedId(settings.midiIn2.isEmpty() ? 1 : midiInNames.indexOf(settings.midiIn2) + 2,
		NotificationType::dontSendNotification);

	// MIDI Out: the built-in synthesizer, the port of the program where the system has
	// such ports (iPad), then the outputs of the system that are not ports of a piano
	StringArray outputs;
	outputs.add(MidiDeviceConnector::BuiltInSynthOutput);
	if (GuiHelper::TouchUi() && MidiDeviceConnector::HasVirtualPorts())
	{
		outputs.add(MidiDeviceConnector::VirtualPortOutput);
	}
	for (auto& device : MidiOutput::getAvailableDevices())
	{
		// (the port of the program is seen by the system too: it is in the list already)
		if (!MidiDeviceConnector::IsPianoPort(device.name) &&
			!(GuiHelper::TouchUi() && device.name == MidiDeviceConnector::VirtualPortName))
		{
			outputs.addIfNotAlreadyThere(device.name);
		}
	}
	midiOutNames = outputs;
	midiOutNames.addIfNotAlreadyThere(settings.midiOut);
	midiOutComboBox.clear(NotificationType::dontSendNotification);
	for (int i = 0; i < midiOutNames.size(); i++)
	{
		midiOutComboBox.addItem(MidiDeviceConnector::GetDisplayName(midiOutNames[i]) +
			(outputs.contains(midiOutNames[i]) ? String() : notFound), i + 1);
	}
	midiOutComboBox.setSelectedId(midiOutNames.indexOf(settings.midiOut) + 1, NotificationType::dontSendNotification);

	fillSoundFonts();
	updateEnabledFields();
}

// Item 1 is the SoundFont of the program, then the files of the SoundFonts folder; the
// one that is set is shown even if its file is not there now.
void MidiSettingsComponent::fillSoundFonts()
{
	const File folder = settings.GetSoundFontsDirectory();
	StringArray names;
	for (const File& file : folder.findChildFiles(File::findFiles, false, "*.sf2;*.sf3"))
	{
		names.add(file.getFileName());
	}
	names.sortNatural();
	if (settings.soundFont.isNotEmpty())
	{
		names.addIfNotAlreadyThere(settings.soundFont);
	}
	soundFontComboBox.clear(NotificationType::dontSendNotification);
	soundFontComboBox.addItem(TRANS("NAME (built-in)").replace("NAME", Settings::BuiltInSoundFontName), 1);
	soundFontComboBox.addItemList(names, 2);
	const int index = names.indexOf(settings.soundFont);
	soundFontComboBox.setSelectedId(settings.soundFont.isEmpty() || index < 0 ? 1 : index + 2, NotificationType::dontSendNotification);
}

// A list was changed: the settings take it and are saved (the main window follows them).
void MidiSettingsComponent::apply()
{
	const String oldMidiIn = settings.midiIn2;
	const String oldMidiOut = settings.midiOut;
	const String oldSoundFont = settings.soundFont;

	if (midiInComboBox.getSelectedId() >= 1)
	{
		settings.midiIn2 = midiInComboBox.getSelectedId() == 1 ? String() : midiInNames[midiInComboBox.getSelectedId() - 2];
	}
	if (midiOutComboBox.getSelectedId() >= 1)
	{
		settings.midiOut = midiOutNames[midiOutComboBox.getSelectedId() - 1];
	}
	if (soundFontComboBox.getSelectedId() >= 1)
	{
		settings.soundFont = soundFontComboBox.getSelectedId() == 1 ? String() : soundFontComboBox.getText();
	}
	updateEnabledFields();

	if (oldMidiIn != settings.midiIn2 || oldMidiOut != settings.midiOut || oldSoundFont != settings.soundFont)
	{
		settings.Save();
	}
}

// The SoundFont belongs to the built-in synthesizer.
void MidiSettingsComponent::updateEnabledFields()
{
	const bool synth = settings.midiOut == MidiDeviceConnector::BuiltInSynthOutput;
	midiOutComboBox.setEnabled(!recording);
	midiOutLabel.setEnabled(!recording);
	soundFontComboBox.setEnabled(synth && !recording);
	soundFontLabel.setEnabled(synth && !recording);
}

void MidiSettingsComponent::paint(Graphics& g)
{
	g.fillAll(BackgroundColour);
	if (recording)
	{
		const int controlsX = proportionOfWidth(0.35f);
		g.setFont(Font(FontOptions(15.0f)));
		g.setColour(Colours::orange);
		g.drawFittedText(TRANS("The device cannot be changed during a recording"), controlsX, TopSpace + 3 * RowStep(),
			proportionOfWidth(0.6f), RowHeight(), Justification::centredLeft, 1, 0.8f);
	}
}

void MidiSettingsComponent::resized()
{
	// the rows have the place and the size of the rows of the device setup of the Audio tab
	const int controlsX = proportionOfWidth(0.35f);
	const int controlsWidth = proportionOfWidth(0.6f);
	int y = TopSpace;
	Label* labels[] = {&midiInLabel, &midiOutLabel, &soundFontLabel};
	ComboBox* comboBoxes[] = {&midiInComboBox, &midiOutComboBox, &soundFontComboBox};
	for (int i = 0; i < 3; i++)
	{
		comboBoxes[i]->setBounds(controlsX, y, controlsWidth, RowHeight());
		labels[i]->setBounds(0, y, controlsX - 4, RowHeight());
		y += RowStep();
	}
	okButton.setBounds((getWidth() - OkWidth) / 2, getHeight() - 12 - OkHeight(), OkWidth, OkHeight());
}

//==============================================================================
MidiAudioSettingsComponent::MidiAudioSettingsComponent(Settings& settings, AudioRecorder& audioRecorder) :
	midiPage(settings, audioRecorder),
	audioPage(settings, audioRecorder)
{
	midiTabButton.setButtonText(TRANS("MIDI"));
	audioTabButton.setButtonText(TRANS("Audio"));
	// (drawn like the tab buttons of the main window: square, grey when it is the one shown)
	midiTabButton.getProperties().set("tab", true);
	audioTabButton.getProperties().set("tab", true);
	midiTabButton.onClick = [this] { ShowTab(tabMidi); };
	audioTabButton.onClick = [this] { ShowTab(tabAudio); };
	addAndMakeVisible(midiTabButton);
	addAndMakeVisible(audioTabButton);
	addChildComponent(midiPage);
	addChildComponent(audioPage);
	ShowTab(tabMidi);
}

int MidiAudioSettingsComponent::TabBarHeight()
{
	return 10 + (GuiHelper::TouchUi() ? GuiHelper::TouchMenuRowHeight : 26) + 2;
}

Component& MidiAudioSettingsComponent::currentPage()
{
	return currentTab == tabMidi ? static_cast<Component&>(midiPage) : static_cast<Component&>(audioPage);
}

void MidiAudioSettingsComponent::ShowTab(Tab tab)
{
	currentTab = tab;
	midiTabButton.setToggleState(tab == tabMidi, NotificationType::dontSendNotification);
	audioTabButton.setToggleState(tab == tabAudio, NotificationType::dontSendNotification);
	midiPage.setVisible(tab == tabMidi);
	audioPage.setVisible(tab == tabAudio);
	updateActive();
	updateSize();
}

void MidiAudioSettingsComponent::SetActive(bool shouldBeActive)
{
	active = shouldBeActive;
	updateActive();
}

// The lists of the MIDI tab follow the devices only while the tab is seen. The audio
// device is used (its input is open) while the window is shown, whichever tab is seen:
// going from one tab to the other must not restart the device.
void MidiAudioSettingsComponent::updateActive()
{
	midiPage.SetActive(active && currentTab == tabMidi);
	audioPage.SetActive(active);
}

void MidiAudioSettingsComponent::updateSize()
{
	setSize(MidiSettingsComponent::Width, TabBarHeight() + currentPage().getHeight());
	resized();
}

// The Audio tab changes its height (e.g. when the device type changes): the window follows it.
void MidiAudioSettingsComponent::childBoundsChanged(Component* child)
{
	if (child == &currentPage() && getHeight() != TabBarHeight() + child->getHeight())
	{
		updateSize();
	}
}

void MidiAudioSettingsComponent::paint(Graphics& g)
{
	g.fillAll(BackgroundColour);
}

void MidiAudioSettingsComponent::resized()
{
	const int tabHeight = TabBarHeight() - 12;
	const int tabWidth = 120;
	midiTabButton.setBounds(getWidth() / 2 - tabWidth, 10, tabWidth, tabHeight);
	audioTabButton.setBounds(getWidth() / 2, 10, tabWidth, tabHeight);
	midiPage.setTopLeftPosition(0, TabBarHeight());
	audioPage.setTopLeftPosition(0, TabBarHeight());
}

//==============================================================================
MidiAudioSettingsWindow::MidiAudioSettingsWindow(Settings& settings, AudioRecorder& audioRecorder) :
	ToolWindow(TRANS("MIDI and Audio Settings"), BackgroundColour),
	settings(settings)
{
	content = new MidiAudioSettingsComponent(settings, audioRecorder);
	setContentOwned(content, true);
}

// the audio device is open only while the window is shown (with its Audio tab)
void MidiAudioSettingsWindow::visibilityChanged()
{
	ToolWindow::visibilityChanged();
	if (content != nullptr)
	{
		content->SetActive(isVisible());
	}
}

void MidiAudioSettingsWindow::ShowAudioTab()
{
	content->ShowTab(MidiAudioSettingsComponent::tabAudio);
}

// The position is remembered (saved with the settings when the program exits).
void MidiAudioSettingsWindow::moved()
{
	DocumentWindow::moved();
	if (isShowing() && !isMinimised() && getX() > -10000 && getY() > -10000)
	{
		settings.audioInputWindowPos = getPosition();
	}
}

bool MidiAudioSettingsWindow::RestorePosition()
{
	if (!Settings::IsWindowPosUsable(settings.audioInputWindowPos, getWidth()))
	{
		return false;
	}
	setTopLeftPosition(settings.audioInputWindowPos);
	return true;
}
