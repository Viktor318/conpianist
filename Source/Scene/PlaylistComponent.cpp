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


#include "PlaylistComponent.h"

namespace
{
	// (the colours of the Song Selector)
	const Colour BackgroundColour(0xff323e44);
	const Colour ListColour(0xff263238);
	const Colour OutlineColour(0xff8e989a);
	const Colour SelectedColour(0xff42555d);
	const Colour OrangeColour(0xffee6c0a);
	const Colour GreyTextColour(0xffaab4ba);
	const Colour DimTextColour(0xff69737a);

	const int Margin = 10;
	const int RowHeight = 26;
	const int ButtonHeight = 30;
	const int ButtonGap = 8;
	const int InfoHeight = 20;
}

//==============================================================================
PlaylistPianoPlayer::PlaylistPianoPlayer(Settings& settings, PianoController& pianoController) :
	settings(settings), pianoController(pianoController)
{
	pianoController.AddListener(this);
}

PlaylistPianoPlayer::~PlaylistPianoPlayer()
{
	pianoController.RemoveListener(this);
	settings.songWithoutScore = String();
}

// (may come from any thread)
void PlaylistPianoPlayer::PianoStateChanged(PianoController::Aspect aspect, PianoController::Channel)
{
	if (aspect == PianoController::apSongLoaded)
	{
		loadCount++;
	}
	if (aspect == PianoController::apSongLoaded || aspect == PianoController::apSongName ||
		aspect == PianoController::apPlaybackSource || aspect == PianoController::apConnection)
	{
		MessageManager::callAsync([weak = WeakReference<PlaylistPianoPlayer>(this)]()
			{
				if (weak != nullptr && weak->onChanged)
				{
					weak->onChanged();
				}
			});
	}
}

//==============================================================================
PlaylistConverterHost::PlaylistConverterHost(PianoController& pianoController, PlaylistPianoPlayer& player,
	std::function<AudioRecorder&()> getAudioRecorder) :
	pianoController(pianoController), player(player), getAudioRecorder(std::move(getAudioRecorder))
{
}

PlaylistConverterHost::~PlaylistConverterHost()
{
	Close();
}

bool PlaylistConverterHost::CanBegin()
{
	return pianoController.IsLocalPlaybackAvailable() &&
		pianoController.GetRecorder().GetState() == LiveRecorder::stIdle;
}

bool PlaylistConverterHost::Open(String& reason, bool& inSettings)
{
	inSettings = false;
	if (!pianoController.IsLocalPlaybackAvailable())
	{
		reason = TRANS("The piano is not connected over USB: the songs are played by ConPianist's own player on the piano.");
		return false;
	}
	AudioRecorder& audioRecorder = getAudioRecorder();
	if (pianoController.GetRecorder().GetState() != LiveRecorder::stIdle ||
		audioRecorder.GetCapture().GetState() != AudioCapture::stIdle)
	{
		// (a recording that is not saved yet would be lost)
		reason = TRANS("The Recording window is recording, or has a sound recording that is not saved yet. Finish it first.");
		return false;
	}
	if (audioRecorder.IsSynthSource())
	{
		inSettings = true;
		reason = TRANS("The source of the sound recording is the built-in synthesizer. Choose the audio input of the piano in the MIDI and Audio Settings.");
		return false;
	}
	if (!audioOpen)
	{
		audioRecorder.Acquire();
		audioOpen = true;
	}
	if (!audioRecorder.IsOpen())
	{
		Close();
		inSettings = true;
		reason = TRANS("The audio input cannot be opened. Choose the audio input of the piano on the Audio tab of the MIDI and Audio Settings.");
		return false;
	}
	return true;
}

void PlaylistConverterHost::Close()
{
	if (audioOpen)
	{
		audioOpen = false;
		getAudioRecorder().Release();
	}
}

static PianoController::Part ControllerPart(int part)
{
	return part == SongAudio::ptRight ? PianoController::paRight :
		part == SongAudio::ptLeft ? PianoController::paLeft : PianoController::paBacking;
}

void PlaylistConverterHost::BeginSession()
{
	session = true;
	ready = false;
	oldSource = pianoController.GetPlaybackSource();
	oldSourceAutomatic = pianoController.IsPlaybackSourceAutomatic();
	oldTranspose = pianoController.GetTranspose();
	for (int part = 0; part < SongAudio::NumParts; part++)
	{
		oldParts[part] = pianoController.GetPart(ControllerPart(part));
	}
	if (pianoController.GetPlaying())
	{
		pianoController.Stop(); // (a playing song would delay the switch of the player)
	}
	// chosen by the program: the left panel shows it, the settings keep the choice of the user;
	// held until the session ends (no other player is chosen for a song meanwhile)
	pianoController.SetSourceHeld(true);
	pianoController.SetPlaybackSource(PianoController::psLocal, true);
}

void PlaylistConverterHost::EndSession()
{
	if (!session)
	{
		return;
	}
	session = false;
	player.SetSongWithoutScore(String()); // the next song loaded has its score again
	pianoController.SetSourceHeld(false);
	// the parts sound as before the session
	for (int part = 0; part < SongAudio::NumParts; part++)
	{
		if (pianoController.GetPart(ControllerPart(part)) != oldParts[part])
		{
			pianoController.SetPart(ControllerPart(part), oldParts[part]);
		}
	}
	if (pianoController.GetTranspose() != oldTranspose)
	{
		pianoController.SetTranspose(oldTranspose);
	}
	if (pianoController.GetPlaybackSource() == PianoController::psLocal && oldSource != PianoController::psLocal)
	{
		// (if the user has chosen another player meanwhile, that one stays)
		pianoController.SetPlaybackSource(oldSource, oldSourceAutomatic);
	}
}

void PlaylistConverterHost::LoadFile(const File& file)
{
	player.SetSongWithoutScore(file.getFullPathName());
	player.LoadFile(file);
}

bool PlaylistConverterHost::IsSessionReady()
{
	ready = ready || (pianoController.GetPlaybackSource() == PianoController::psLocal && pianoController.IsLocalPlayback());
	return ready;
}

bool PlaylistConverterHost::IsSessionIntact()
{
	return pianoController.GetPlaybackSource() == PianoController::psLocal && pianoController.IsLocalPlaybackAvailable();
}

static const int TestNoteNumber = 60; // middle C
static const int TestNoteVelocity = 60;
static const int TestNoteVolume = 100;

void PlaylistConverterHost::PrepareTest()
{
	// (the last song may have faded out, or its channel 1 may be turned down)
	oldTestVolume = pianoController.GetEnabled(PianoController::chMidi1) ? pianoController.GetVolume(PianoController::chMidi1) : -1;
	pianoController.SetVolume(PianoController::chMidi1, TestNoteVolume);
	pianoController.SendMidiMessage(MidiMessage::controllerEvent(1, 11, 127)); // expression
}

void PlaylistConverterHost::TestNote(bool on)
{
	pianoController.SendMidiMessage(on ? MidiMessage::noteOn(1, TestNoteNumber, (uint8)TestNoteVelocity) :
		MidiMessage::noteOff(1, TestNoteNumber));
}

void PlaylistConverterHost::EndTest()
{
	if (oldTestVolume >= 0)
	{
		pianoController.SetVolume(PianoController::chMidi1, oldTestVolume);
		oldTestVolume = -1;
	}
}

bool PlaylistConverterHost::IsFileLoaded(const File& file)
{
	return pianoController.IsLocalPlayback() && pianoController.IsSongLoaded() &&
		pianoController.GetSongName() == file.getFullPathName();
}

void PlaylistConverterHost::GetPartsPresent(bool present[SongAudio::NumParts])
{
	for (int part = 0; part < SongAudio::NumParts; part++)
	{
		present[part] = pianoController.HasPartNotes(ControllerPart(part));
	}
}

void PlaylistConverterHost::SelectPart(int selected)
{
	for (int part = 0; part < SongAudio::NumParts; part++)
	{
		const bool on = selected < 0 || part == selected;
		if (pianoController.GetPart(ControllerPart(part)) != on)
		{
			pianoController.SetPart(ControllerPart(part), on);
		}
	}
}

void PlaylistConverterHost::PrepareSong()
{
	if (pianoController.GetTranspose() != 0)
	{
		pianoController.SetTranspose(0);
	}
	if (pianoController.GetSpeed() != 100)
	{
		pianoController.SetSpeed(100);
	}
	for (PianoController::Part part : {PianoController::paRight, PianoController::paLeft, PianoController::paBacking})
	{
		if (!pianoController.GetPart(part))
		{
			pianoController.SetPart(part, true);
		}
	}
}

//==============================================================================
void PlaylistComponent::RepeatButton::SetMode(Playlist::RepeatMode mode)
{
	m_mode = mode;
	// (a button that is on is orange, one that is off looks like the other buttons: see LookAndFeel)
	if (mode == Playlist::rmOff)
	{
		getProperties().remove("toggle");
	}
	else
	{
		getProperties().set("toggle", true);
	}
	setToggleState(mode != Playlist::rmOff, dontSendNotification);
	setTooltip(mode == Playlist::rmAll ? TRANS("Repeat: the whole list (click to change)") :
		mode == Playlist::rmOne ? TRANS("Repeat: one song (click to change)") : TRANS("Repeat: off (click to change)"));
	repaint();
}

void PlaylistComponent::RepeatButton::paintButton(Graphics& g, bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown)
{
	TextButton::paintButton(g, shouldDrawButtonAsHighlighted, shouldDrawButtonAsDown); // (the frame; it has no text)

	// the icon on a 22 x 22 grid, in the middle of the button
	Path arrows;
	arrows.startNewSubPath(4.0f, 11.0f);
	arrows.lineTo(4.0f, 9.0f);
	arrows.quadraticTo(4.0f, 6.0f, 7.0f, 6.0f);
	arrows.lineTo(17.0f, 6.0f);
	arrows.startNewSubPath(14.5f, 3.5f);
	arrows.lineTo(17.0f, 6.0f);
	arrows.lineTo(14.5f, 8.5f);
	arrows.startNewSubPath(18.0f, 11.0f);
	arrows.lineTo(18.0f, 13.0f);
	arrows.quadraticTo(18.0f, 16.0f, 15.0f, 16.0f);
	arrows.lineTo(5.0f, 16.0f);
	arrows.startNewSubPath(7.5f, 13.5f);
	arrows.lineTo(5.0f, 16.0f);
	arrows.lineTo(7.5f, 18.5f);

	const Rectangle<float> bounds = getLocalBounds().toFloat();
	const float scale = jmin(bounds.getWidth(), bounds.getHeight()) * 0.72f / 22.0f;
	const AffineTransform transform = AffineTransform::translation(-11.0f, -11.0f).scaled(scale)
		.translated(bounds.getCentreX(), bounds.getCentreY());
	const float alpha = !isEnabled() ? 0.4f : m_mode == Playlist::rmOff ? 0.55f : 1.0f;
	g.setColour(Colours::white.withAlpha(alpha));
	g.strokePath(arrows, PathStrokeType(1.7f, PathStrokeType::curved, PathStrokeType::rounded), transform);
	if (m_mode == Playlist::rmOne)
	{
		Path one;
		one.startNewSubPath(10.0f, 10.0f);
		one.lineTo(11.5f, 9.0f);
		one.lineTo(11.5f, 13.3f);
		g.strokePath(one, PathStrokeType(1.5f, PathStrokeType::mitered, PathStrokeType::rounded), transform);
	}
}

//==============================================================================
PlaylistComponent::PlaylistComponent(Playlist& playlist, SongConverter& converter, PlaylistConverterHost& converterHost) :
	playlist(playlist), converter(converter), converterHost(converterHost)
{
	previousButton.setButtonText(TRANS("Previous"));
	previousButton.setTooltip(TRANS("Plays the previous song of the playlist"));
	previousButton.onClick = [this]() { this->playlist.Previous(); };
	addAndMakeVisible(previousButton);

	playButton.getProperties().set("toggle", true); // (orange while the series runs)
	playButton.setTooltip(TRANS("Plays the songs of the playlist one after the other, from the current song; stops the series"));
	playButton.onClick = [this]()
		{
			if (this->playlist.IsRunning())
			{
				this->playlist.Stop();
			}
			else
			{
				this->playlist.Start();
			}
		};
	addAndMakeVisible(playButton);

	nextButton.setButtonText(TRANS("Next"));
	nextButton.setTooltip(TRANS("Plays the next song of the playlist"));
	nextButton.onClick = [this]() { this->playlist.Next(); };
	addAndMakeVisible(nextButton);

	// a click goes to the next repeat mode: off, the whole list, one song
	repeatButton.onClick = [this]()
		{
			const Playlist::RepeatMode mode = this->playlist.GetRepeat();
			this->playlist.SetRepeat(mode == Playlist::rmOff ? Playlist::rmAll :
				mode == Playlist::rmAll ? Playlist::rmOne : Playlist::rmOff);
		};
	addAndMakeVisible(repeatButton);

	counterLabel.setFont(Font(14.0f));
	counterLabel.setColour(Label::textColourId, GreyTextColour);
	counterLabel.setJustificationType(Justification::centredRight);
	addAndMakeVisible(counterLabel);

	// (the columns can be resized by dragging the line between them, as in the Song Selector)
	TableHeaderComponent& header = songTable.getHeader();
	header.addColumn("#", colNumber, 40, 30, 60, TableHeaderComponent::notSortable);
	header.addColumn(TRANS("Title"), colTitle, 280, 100, -1, TableHeaderComponent::notSortable);
	header.addColumn(TRANS("Composer"), colComposer, 150, 60, -1, TableHeaderComponent::notSortable);
	header.setStretchToFitActive(true);
	header.setPopupMenuActive(false);
	header.setColour(TableHeaderComponent::backgroundColourId, ListColour);
	header.setColour(TableHeaderComponent::textColourId, GreyTextColour);
	header.setColour(TableHeaderComponent::outlineColourId, BackgroundColour.interpolatedWith(Colours::white, 0.25f));
	songTable.setHeaderHeight(24);
	songTable.setRowHeight(GuiHelper::TouchUi() ? (int)GuiHelper::TouchListRowHeight : RowHeight); // iPad: for a finger
	songTable.setColour(ListBox::backgroundColourId, ListColour);
	songTable.setColour(ListBox::outlineColourId, OutlineColour);
	songTable.setOutlineThickness(1);
	songTable.setMultipleSelectionEnabled(false);
	addAndMakeVisible(songTable);

	upButton.setButtonText(TRANS("Up"));
	upButton.setTooltip(TRANS("Moves the selected song up in the playlist"));
	upButton.onClick = [this]()
		{
			const int row = songTable.getSelectedRow();
			songTable.selectRow(this->playlist.Move(row, -1));
		};
	addAndMakeVisible(upButton);

	downButton.setButtonText(TRANS("Down"));
	downButton.setTooltip(TRANS("Moves the selected song down in the playlist"));
	downButton.onClick = [this]()
		{
			const int row = songTable.getSelectedRow();
			songTable.selectRow(this->playlist.Move(row, 1));
		};
	addAndMakeVisible(downButton);

	removeButton.setButtonText(TRANS("Remove"));
	removeButton.setTooltip(TRANS("Removes the selected song from the playlist (the file is not deleted)"));
	removeButton.onClick = [this]() { deleteKeyPressed(songTable.getSelectedRow()); };
	addAndMakeVisible(removeButton);

	clearButton.setButtonText(TRANS("Clear List"));
	clearButton.setTooltip(TRANS("Removes every song from the playlist (the files are not deleted)"));
	clearButton.onClick = [this]() { ClearList(); };
	addAndMakeVisible(clearButton);

	closeButton.setButtonText(TRANS("Close Window"));
	closeButton.onClick = [this]()
		{
			if (auto* window = findParentComponentOfClass<PlaylistWindow>())
			{
				window->closeButtonPressed();
			}
		};
	addAndMakeVisible(closeButton);

	convertButton.getProperties().set("toggle", true); // (orange while the converter runs)
	convertButton.setTooltip(TRANS("Records the sound of the songs of the playlist: ConPianist's own player plays them on the piano one after the other, and the sound of each is written into a FLAC file beside its MIDI file. The songs that have a recording already are left out. A second click stops it."));
	convertButton.onClick = [this]() { ConvertClicked(); };
	addAndMakeVisible(convertButton);

	separateButton.setButtonText(TRANS("Backing and right/left hand separately"));
	separateButton.setTooltip(TRANS("The backing, the right and the left hand are recorded in a file each, so that they can be switched during playback: the song is played once for each of them. Without it the whole song is recorded in one file. A song may have both recordings."));
	addAndMakeVisible(separateButton);

	infoLabel.setFont(Font(13.0f));
	infoLabel.setColour(Label::textColourId, GreyTextColour);
	infoLabel.setJustificationType(Justification::centredLeft);
	infoLabel.setMinimumHorizontalScale(0.8f);
	addAndMakeVisible(infoLabel);

	playlist.AddListener(this);
	converter.AddListener(this);
	setSize(DefaultWidth, DefaultHeight);
	PlaylistChanged();
	if (converter.IsRunning())
	{
		startTimer(500);
	}
}

PlaylistComponent::~PlaylistComponent()
{
	converter.RemoveListener(this);
	playlist.RemoveListener(this);
}

void PlaylistComponent::paint(Graphics& g)
{
	g.fillAll(BackgroundColour);
}

void PlaylistComponent::resized()
{
	// the buttons of the series at the top, the counter at the right
	previousButton.setBounds(Margin, Margin, 96, ButtonHeight);
	playButton.setBounds(previousButton.getRight() + ButtonGap, Margin, 120, ButtonHeight);
	nextButton.setBounds(playButton.getRight() + ButtonGap, Margin, 104, ButtonHeight);
	repeatButton.setBounds(nextButton.getRight() + ButtonGap, Margin, 40, ButtonHeight);
	counterLabel.setBounds(repeatButton.getRight() + ButtonGap, Margin, getWidth() - Margin - (repeatButton.getRight() + ButtonGap), ButtonHeight);

	// from the bottom: the info line, above it the buttons of the list
	const int infoY = getHeight() - Margin - InfoHeight;
	const int buttonY = infoY - 4 - ButtonHeight;
	infoLabel.setBounds(Margin - 4, infoY, getWidth() - 2 * Margin + 8, InfoHeight);
	upButton.setBounds(Margin, buttonY, 60, ButtonHeight);
	downButton.setBounds(upButton.getRight() + ButtonGap, buttonY, 60, ButtonHeight);
	removeButton.setBounds(downButton.getRight() + ButtonGap, buttonY, 104, ButtonHeight);
	clearButton.setBounds(removeButton.getRight() + ButtonGap, buttonY, 112, ButtonHeight);
	// (at the right edge, but never over the Clear List button)
	closeButton.setBounds(jmax(getWidth() - Margin - 108, clearButton.getRight() + ButtonGap), buttonY, 108, ButtonHeight);

	// above them: the converter
	const int convertY = buttonY - ButtonGap - ButtonHeight;
	convertButton.setBounds(Margin, convertY, 176, ButtonHeight);
	separateButton.setBounds(convertButton.getRight() + ButtonGap, convertY,
		getWidth() - Margin - (convertButton.getRight() + ButtonGap), ButtonHeight);

	const int tableY = Margin + ButtonHeight + ButtonGap;
	songTable.setBounds(Margin, tableY, getWidth() - 2 * Margin, convertY - ButtonGap - tableY);
}

void PlaylistComponent::PlaylistChanged()
{
	songTable.updateContent();
	if (songTable.getSelectedRow() >= playlist.GetNumItems())
	{
		songTable.selectRow(playlist.GetNumItems() - 1);
	}
	songTable.repaint();
	UpdateButtons();
	UpdateInfo();
}

void PlaylistComponent::UpdateButtons()
{
	const int count = playlist.GetNumItems();
	const int row = songTable.getSelectedRow();
	const bool running = playlist.IsRunning();
	// while the converter runs the list is not played and not changed
	const bool converting = converter.IsRunning();
	playButton.setButtonText(running ? TRANS("Stop playing") : TRANS("Play"));
	playButton.setToggleState(running, dontSendNotification);
	playButton.setEnabled(!converting && (running || count > 0));
	previousButton.setEnabled(!converting && count > 0);
	nextButton.setEnabled(!converting && count > 0);
	repeatButton.setEnabled(!converting);
	upButton.setEnabled(!converting && row > 0 && row < count);
	downButton.setEnabled(!converting && row >= 0 && row < count - 1);
	removeButton.setEnabled(!converting && row >= 0 && row < count);
	clearButton.setEnabled(!converting && count > 0);
	repeatButton.SetMode(playlist.GetRepeat());
	convertButton.setButtonText(converting ? TRANS("Stop converting") : TRANS("Convert to FLAC"));
	convertButton.setToggleState(converting, dontSendNotification);
	convertButton.setEnabled(converting || (count > 0 && converterHost.CanBegin()));
	separateButton.setEnabled(!converting);
	if (converting)
	{
		separateButton.setToggleState(converter.IsSeparate(), dontSendNotification); // (the kind of the run going on)
	}
}

void PlaylistComponent::UpdateInfo()
{
	const int count = playlist.GetNumItems();
	const int current = playlist.GetCurrent();
	if (converter.IsRunning())
	{
		// the song of the converter and what is done with it
		const int index = converter.GetCurrentIndex();
		counterLabel.setText((index >= 0 ? String(index + 1) : String("-")) + " / " + String(converter.GetNumSongs()), dontSendNotification);
		const SongConverter::State state = converter.GetState();
		// the song, and the part and the pass when the parts are recorded separately
		String song = converter.GetCurrentTitle();
		const int part = converter.GetPassPart();
		if (part >= 0)
		{
			const String partName = part == SongAudio::ptRight ? TRANS("right hand") :
				part == SongAudio::ptLeft ? TRANS("left hand") : TRANS("backing");
			song << " - " << TRANS("PARTNAME, pass NUMBER of COUNT").replace("PARTNAME", partName)
				.replace("NUMBER", String(converter.GetPassNumber())).replace("COUNT", String(converter.GetNumPasses()));
		}
		String text;
		if (state == SongConverter::stPlaying)
		{
			const int seconds = (int)converter.GetElapsedSeconds();
			text = TRANS("Recording: SONGNAME - TIME").replace("SONGNAME", song)
				.replace("TIME", String(seconds / 60) + ":" + String(seconds % 60).paddedLeft('0', 2));
		}
		else if (state == SongConverter::stTail)
		{
			text = TRANS("Recording: SONGNAME - until the sound fades").replace("SONGNAME", song);
		}
		else if (state == SongConverter::stSaving)
		{
			text = TRANS("Writing the file: SONGNAME").replace("SONGNAME", song);
		}
		else if (state == SongConverter::stGap && index >= 0)
		{
			text = TRANS("Converting: the next song follows");
		}
		else if (state == SongConverter::stPassGap)
		{
			text = TRANS("Converting: the next part follows");
		}
		else if (state == SongConverter::stTesting)
		{
			text = TRANS("Converting: testing the sound of the piano");
		}
		else if (index >= 0)
		{
			text = TRANS("Loading: SONGNAME").replace("SONGNAME", song);
		}
		else
		{
			text = TRANS("Converting: choosing ConPianist's own player on the piano");
		}
		infoLabel.setText(text, dontSendNotification);
		return;
	}
	counterLabel.setText((current >= 0 ? String(current + 1) : String("-")) + " / " + String(count), dontSendNotification);

	String text;
	if (count == 0)
	{
		text = TRANS("The playlist is empty: add songs to it in the Song Selector.");
	}
	else if (playlist.IsRunning() && current >= 0)
	{
		text = TRANS("Playing: SONGNAME").replace("SONGNAME", playlist.GetItem(current).title);
	}
	else
	{
		text = TRANS("Double click: plays the song at once. The grey songs cannot be loaded now.");
	}
	infoLabel.setText(text, dontSendNotification);
}

void PlaylistComponent::ClearList()
{
	AlertWindow::showAsync(MessageBoxOptions()
			.withIconType(MessageBoxIconType::QuestionIcon)
			.withTitle(TRANS("Playlist"))
			.withMessage(TRANS("Every song is removed from the playlist. Continue?"))
			.withButton(TRANS("Yes"), 1)
			.withButton(TRANS("Cancel"), 0)
			.withAssociatedComponent(this),
		[this, self = Component::SafePointer<Component>(this)](int button)
		{
			if (self != nullptr && button == 1)
			{
				playlist.Clear();
			}
		});
}

void PlaylistComponent::ConverterChanged()
{
	if (converter.IsRunning())
	{
		startTimer(500);
		// the song being recorded is shown selected (the list given to the converter is the
		// playlist as it was when the run began; it cannot be changed meanwhile)
		const int index = converter.GetCurrentIndex();
		if (index >= 0 && index < playlist.GetNumItems() && index != songTable.getSelectedRow())
		{
			songTable.selectRow(index);
		}
	}
	else
	{
		stopTimer();
	}
	UpdateButtons();
	UpdateInfo();
}

void PlaylistComponent::timerCallback()
{
	UpdateInfo();
}

void PlaylistComponent::ConvertClicked()
{
	if (converter.IsRunning())
	{
		converter.Cancel();
		return;
	}
	String reason;
	bool inSettings = false;
	if (!converterHost.Open(reason, inSettings))
	{
		if (inSettings)
		{
			ShowInputWarning(reason, converterHost, this);
			return;
		}
		AlertWindow::showAsync(MessageBoxOptions()
				.withIconType(MessageBoxIconType::WarningIcon)
				.withTitle(TRANS("Convert to FLAC"))
				.withMessage(reason)
				.withButton(TRANS("OK"), 1)
				.withAssociatedComponent(this),
			nullptr);
		return;
	}
	if (converterHost.IsPianoInput())
	{
		AskToConvert();
		return;
	}
	// another input (e.g. a microphone) was left chosen; the piano may also be connected to
	// it by a cable, so it can be used
	AlertWindow::showAsync(MessageBoxOptions()
			.withIconType(MessageBoxIconType::WarningIcon)
			.withTitle(TRANS("Convert to FLAC"))
			.withMessage(TRANS("The audio input does not look like that of the piano:") + "\n\n" +
				converterHost.GetInputName() + "\n\n" +
				TRANS("If the sound of the piano does not come in there, the recordings will not hold it."))
			.withButton(TRANS("Settings"), 2)
			.withButton(TRANS("Use this one"), 1)
			.withButton(TRANS("Cancel"), 0)
			.withAssociatedComponent(this),
		[this, self = Component::SafePointer<Component>(this), host = &converterHost](int button)
		{
			if (self != nullptr && button == 1)
			{
				AskToConvert();
				return;
			}
			host->Close();
			if (button == 2 && host->onShowAudioSettings)
			{
				host->onShowAudioSettings();
			}
		});
}

void PlaylistComponent::ShowInputWarning(const String& message, PlaylistConverterHost& host, Component* component)
{
	AlertWindow::showAsync(MessageBoxOptions()
			.withIconType(MessageBoxIconType::WarningIcon)
			.withTitle(TRANS("Convert to FLAC"))
			.withMessage(message)
			.withButton(TRANS("Settings"), 1)
			.withButton(TRANS("Cancel"), 0)
			.withAssociatedComponent(component),
		[host = &host](int button)
		{
			if (button == 1 && host->onShowAudioSettings)
			{
				host->onShowAudioSettings();
			}
		});
}

void PlaylistComponent::AskToConvert()
{
	// the warning: nothing else may sound while the songs are recorded
	AlertWindow::showAsync(MessageBoxOptions()
			.withIconType(MessageBoxIconType::WarningIcon)
			.withTitle(TRANS("Convert to FLAC"))
			.withMessage((separateButton.getToggleState() ?
					TRANS("The songs of the playlist are played on the piano one after the other, without repeating, and their sound is recorded: each song once for each of its parts (right hand, left hand, backing). It takes about three times as long as the songs last.") :
					TRANS("The songs of the playlist are played on the piano one after the other, once each, without repeating, and their sound is recorded. It takes as long as the songs last.")) + "\n\n" +
				TRANS("Do not play the piano meanwhile, and keep the microphone and the Aux In silent: everything that sounds gets into the recording.") + "\n\n" +
				TRANS("Audio input: INPUTNAME").replace("INPUTNAME", converterHost.GetInputName()) + "\n" +
				TRANS("First a quiet test note sounds on the piano.") + "\n\n" +
				TRANS("Can the conversion begin?"))
			.withButton(TRANS("OK"), 1)
			.withButton(TRANS("Cancel"), 0)
			.withAssociatedComponent(this),
		[this, self = Component::SafePointer<Component>(this), host = &converterHost](int button)
		{
			if (self == nullptr || button != 1)
			{
				host->Close(); // (the host belongs to the main window: it is there if the window is not)
				return;
			}
			StartConverting();
		});
}

void PlaylistComponent::StartConverting()
{
	if (converter.IsRunning())
	{
		return;
	}
	playlist.Stop(); // (the series of the playlist does not run meanwhile)
	std::vector<SongConverter::Song> songs;
	for (int i = 0; i < playlist.GetNumItems(); i++)
	{
		const Playlist::Item& item = playlist.GetItem(i);
		songs.push_back({item.file, item.title});
	}
	converter.Start(songs, separateButton.getToggleState()); // (when it has ended, the main window closes the host and shows the report)
}

String PlaylistComponent::ReportText(const SongConverter::Report& report)
{
	StringArray lines;
	if (report.cancelled)
	{
		lines.add(TRANS("The conversion was stopped."));
	}
	else if (report.aborted.isNotEmpty())
	{
		lines.add(TRANS("The conversion has ended before the end of the list: REASON.").replace("REASON", TRANS(report.aborted)));
	}
	else
	{
		lines.add(TRANS("The conversion has finished."));
	}
	lines.add(String());
	lines.add(TRANS("Recorded: COUNT").replace("COUNT", String(report.converted.size())));
	if (!report.skippedExisting.isEmpty())
	{
		lines.add(TRANS("Left out, recorded already: COUNT").replace("COUNT", String(report.skippedExisting.size())));
	}
	// (the names of the songs: the first few)
	auto names = [](const StringArray& titles)
		{
			StringArray shown = titles;
			const int MaxShown = 8;
			if (shown.size() > MaxShown)
			{
				shown.removeRange(MaxShown, shown.size() - MaxShown);
				shown.add("...");
			}
			return shown.joinIntoString(", ");
		};
	if (!report.skippedNoFile.isEmpty())
	{
		lines.add(TRANS("Left out, no MIDI file: COUNT").replace("COUNT", String(report.skippedNoFile.size())) +
			" (" + names(report.skippedNoFile) + ")");
	}
	if (!report.failed.isEmpty())
	{
		lines.add(TRANS("Not recorded: COUNT").replace("COUNT", String(report.failed.size())));
		for (int i = 0; i < jmin(8, report.failed.size()); i++)
		{
			lines.add("  " + report.failed[i] + ": " + TRANS(report.failedReasons[i]));
		}
	}
	return lines.joinIntoString("\n");
}

int PlaylistComponent::getNumRows()
{
	return playlist.GetNumItems();
}

void PlaylistComponent::paintRowBackground(Graphics& g, int rowNumber, int width, int height, bool rowIsSelected)
{
	if (rowIsSelected && rowNumber >= 0 && rowNumber < playlist.GetNumItems())
	{
		g.setColour(playlist.IsAvailable(rowNumber) ? SelectedColour : SelectedColour.withAlpha(0.5f));
		g.fillRoundedRectangle(2.0f, 1.0f, width - 4.0f, height - 2.0f, 3.0f);
	}
}

void PlaylistComponent::paintCell(Graphics& g, int rowNumber, int columnId, int width, int height, bool)
{
	if (rowNumber < 0 || rowNumber >= playlist.GetNumItems())
	{
		return;
	}
	const Playlist::Item& item = playlist.GetItem(rowNumber);
	const bool available = playlist.IsAvailable(rowNumber);
	const bool current = rowNumber == playlist.GetCurrent();
	const Colour mainColour = !available ? DimTextColour : current ? OrangeColour : Colours::white;
	const Colour sideColour = !available ? DimTextColour : current ? OrangeColour : GreyTextColour;

	switch (columnId)
	{
		case colNumber:
			g.setColour(sideColour);
			g.setFont(Font(14.0f, current ? Font::bold : Font::plain));
			g.drawText(String(rowNumber + 1), 6, 0, width - 8, height, Justification::centredLeft, true);
			break;
		case colTitle:
			g.setColour(mainColour);
			g.setFont(Font(14.0f, current ? Font::bold : Font::plain));
			g.drawText(item.title, 3, 0, width - 6, height, Justification::centredLeft, true);
			break;
		case colComposer:
			g.setColour(!available ? DimTextColour : GreyTextColour);
			g.setFont(Font(13.0f));
			g.drawText(item.composer, 3, 0, width - 6, height, Justification::centredLeft, true);
			break;
	}
}

void PlaylistComponent::cellDoubleClicked(int rowNumber, int, const MouseEvent&)
{
	if (!converter.IsRunning() && playlist.IsAvailable(rowNumber))
	{
		playlist.PlayFrom(rowNumber);
	}
}

void PlaylistComponent::returnKeyPressed(int lastRowSelected)
{
	if (!converter.IsRunning() && playlist.IsAvailable(lastRowSelected))
	{
		playlist.PlayFrom(lastRowSelected);
	}
}

void PlaylistComponent::deleteKeyPressed(int lastRowSelected)
{
	if (!converter.IsRunning() && lastRowSelected >= 0 && lastRowSelected < playlist.GetNumItems())
	{
		playlist.Remove(lastRowSelected);
		// (the song that came into its place is selected: several can be removed in a row)
		songTable.selectRow(jmin(lastRowSelected, playlist.GetNumItems() - 1));
	}
}

void PlaylistComponent::selectedRowsChanged(int)
{
	UpdateButtons();
}

//==============================================================================
PlaylistWindow::PlaylistWindow(Settings& settings, Playlist& playlist, SongConverter& converter, PlaylistConverterHost& converterHost) :
	ToolWindow(TRANS("Playlist"), Colour(0xff323e44)),
	settings(settings)
{
	setContentOwned(new PlaylistComponent(playlist, converter, converterHost), true);
	setResizable(true, !isUsingNativeTitleBar());
	// (the limits are those of the window with its frame and title bar, which the system
	// draws: with the allowance the content is not smaller than its minimum size)
	setResizeLimits(PlaylistComponent::MinimumWidth + FrameWidthAllowance, PlaylistComponent::MinimumHeight + FrameHeightAllowance, 10000, 10000);
}

// The position and the size are remembered (saved with the settings when the program exits).
void PlaylistWindow::StoreBounds()
{
	if (isShowing() && !isMinimised() && getX() > -10000 && getY() > -10000)
	{
		settings.playlistWindowBounds = getBounds();
	}
}

void PlaylistWindow::moved()
{
	DocumentWindow::moved();
	StoreBounds();
}

void PlaylistWindow::resized()
{
	DocumentWindow::resized();
	StoreBounds();
}

bool PlaylistWindow::RestoreBounds()
{
	const Rectangle<int> bounds = settings.playlistWindowBounds;
	if (!Settings::IsWindowPosUsable(bounds.getPosition(), bounds.getWidth()) ||
		bounds.getWidth() < PlaylistComponent::MinimumWidth / 2 || bounds.getHeight() < PlaylistComponent::MinimumHeight / 2)
	{
		return false;
	}
	setBounds(bounds);
	return true;
}
