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

#include "PianoController.h"
#include "Playlist.h"
#include "SongConverter.h"
#include "AudioRecorder.h"
#include "Settings.h"
#include "GuiHelper.h"

// The player of the playlist: the piano (its own player, or the own player of the
// program) through PianoController. A MIDI file is loaded the way the Song Selector
// loads it (onLoadFile, set by the main window), with its score.
class PlaylistPianoPlayer : public Playlist::Player, public PianoController::Listener
{
public:
	PlaylistPianoPlayer(Settings& settings, PianoController& pianoController);
	~PlaylistPianoPlayer() override;

	String GetSongName() override { return pianoController.GetSongName(); }
	bool IsSongLoaded() override { return pianoController.IsSongLoaded(); }
	bool IsPlaying() override { return pianoController.GetPlaying(); }
	int GetMeasure() override { return pianoController.GetPosition().measure; }
	int GetLastMeasure() override { return pianoController.GetLastMeasure(); }
	bool IsPianoPlayer() override { return pianoController.GetPlaybackSource() == PianoController::psPiano; }
	bool LoadPresetSong(const String& presetPath) override { return pianoController.LoadPresetSong(presetPath); }
	void LoadFile(const File& file) override { if (onLoadFile) onLoadFile(file); }
	void Play() override { pianoController.Play(); }
	void Pause() override { pianoController.Pause(); }
	int GetLoadCount() override { return loadCount.load(); }
	// The score of this song is not shown when it is loaded (the path of its file);
	// empty: every song has its score again. For the converter of the songs: the songs
	// of the playlist are played with their scores.
	void SetSongWithoutScore(const String& songName) { settings.songWithoutScore = songName; }

	void PianoStateChanged(PianoController::Aspect aspect, PianoController::Channel channel) override;

	std::function<void(const File& file)> onLoadFile;
	// (message thread) what the songs can be loaded with, or the loaded song, has changed
	std::function<void()> onChanged;

private:
	Settings& settings;
	PianoController& pianoController;
	std::atomic<int> loadCount{0};

	JUCE_DECLARE_WEAK_REFERENCEABLE(PlaylistPianoPlayer)
	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PlaylistPianoPlayer)
};

// What the converter of the songs (SongConverter: the "Convert to FLAC" of the Playlist
// window) needs of the program: the own player on the piano through PianoController and
// the player of the playlist, and the audio input. The audio input is opened by Open and
// kept open until Close: Open is called before a run (it tells why a run cannot begin),
// Close when the run has ended or was not started.
class PlaylistConverterHost : public SongConverter::Host
{
public:
	PlaylistConverterHost(PianoController& pianoController, PlaylistPianoPlayer& player,
		std::function<AudioRecorder&()> getAudioRecorder);
	~PlaylistConverterHost() override;

	// (for the button) the piano can be played by the own player, and nothing is recorded now
	bool CanBegin();
	// Opens the audio input. False: a run cannot begin, "reason" tells why (translated);
	// "inSettings": it can be put right on the Audio tab of the MIDI and Audio Settings.
	bool Open(String& reason, bool& inSettings);
	void Close();
	// (between Open and Close) the name of the audio input, and whether it looks like that of the piano
	String GetInputName() { return getAudioRecorder().GetInputName(); }
	bool IsPianoInput() { return getAudioRecorder().IsPianoInput(); }
	// Shows the Audio tab of the MIDI and Audio Settings (set by the main window).
	std::function<void()> onShowAudioSettings;

	void BeginSession() override;
	void EndSession() override;
	bool IsSessionReady() override;
	bool IsSessionIntact() override;
	// The test note sounds on channel 1 of the song, with the voice that is there; the
	// volume of the channel is set for it, and set back.
	void PrepareTest() override;
	void TestNote(bool on) override;
	void EndTest() override;
	// (without its score: nothing but the playing is to happen during a recording)
	void LoadFile(const File& file) override;
	bool IsFileLoaded(const File& file) override;
	int GetLoadCount() override { return player.GetLoadCount(); }
	void PrepareSong() override;
	void GetPartsPresent(bool present[SongAudio::NumParts]) override;
	void SelectPart(int part) override;
	void Play() override { pianoController.Play(); }
	void Stop() override { pianoController.Stop(); }
	bool IsPlaying() override { return pianoController.GetPlaying(); }
	double GetSongStartMs() override { return pianoController.GetLocalSongStartMs(); }
	int GetMeasure() override { return pianoController.GetPosition().measure; }
	int GetLastMeasure() override { return pianoController.GetLastMeasure(); }
	AudioCapture& GetCapture() override { return getAudioRecorder().GetCapture(); }
	int GetLatencySamples() override { return getAudioRecorder().GetInputLatencySamples(); }
	String GetPianoModel() override { return pianoController.GetModel(); }

private:
	PianoController& pianoController;
	PlaylistPianoPlayer& player;
	std::function<AudioRecorder&()> getAudioRecorder;
	bool audioOpen = false;
	bool session = false;
	bool ready = false; // the own player was seen chosen in this session
	// what the run changes, given back when it ends
	PianoController::PlaybackSource oldSource = PianoController::psPiano;
	bool oldSourceAutomatic = false;
	int oldTranspose = 0;
	int oldTestVolume = -1; // of the channel of the test note; -1: not to be set back
	bool oldParts[SongAudio::NumParts] = {true, true, true}; // the parts (right, left, backing) that sounded before the session

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PlaylistConverterHost)
};

// The Playlist window: the songs of the playlist (see Playlist), the buttons of the
// series (Previous, Play / Stop, Next, and the repeat mode) above them, the buttons of the list (Up, Down,
// Remove, Clear List) below, and an info line at the bottom. The song of the series is
// shown in orange, as the loaded song in the Song Selector; a song that cannot be loaded
// now is grey. A double click plays a song at once.
// Between the list and its buttons: "Convert to FLAC", which records the sound of the
// songs of the list (see SongConverter; the run belongs to the main window, it goes on
// while this window is closed), and the choice of recording the parts (backing, right
// and left hand) in a file each. While it runs the button stops it, the other buttons
// are greyed, and the info line tells what it is doing.
class PlaylistComponent : public Component,
	public Playlist::Listener,
	public SongConverter::Listener,
	public TableListBoxModel,
	private Timer
{
public:
	PlaylistComponent(Playlist& playlist, SongConverter& converter, PlaylistConverterHost& converterHost);
	~PlaylistComponent() override;

	void paint(Graphics& g) override;
	void resized() override;
	void PlaylistChanged() override;
	void ConverterChanged() override;
	// What a run of the converter did, as shown when it has ended (translated).
	static String ReportText(const SongConverter::Report& report);
	// A warning about the audio input, with a button that opens its settings.
	static void ShowInputWarning(const String& message, PlaylistConverterHost& host, Component* component);

	// TableListBoxModel
	int getNumRows() override;
	void paintRowBackground(Graphics& g, int rowNumber, int width, int height, bool rowIsSelected) override;
	void paintCell(Graphics& g, int rowNumber, int columnId, int width, int height, bool rowIsSelected) override;
	void cellDoubleClicked(int rowNumber, int columnId, const MouseEvent& event) override;
	void returnKeyPressed(int lastRowSelected) override;
	void deleteKeyPressed(int lastRowSelected) override;
	void selectedRowsChanged(int lastRowSelected) override;

	static const int DefaultWidth = 500;
	static const int DefaultHeight = 488;
	// (the smallest width: the buttons at the bottom fit in a row, with the same gap
	// before the Close button as between the others)
	static const int MinimumWidth = 496;
	static const int MinimumHeight = 488;

private:
	enum Column { colNumber = 1, colTitle, colComposer };

	// The button of the repeat mode: two arrows going round (faint: no repeat; on an orange
	// button: the whole list; with a "1" between them: one song). A click goes to the next mode.
	class RepeatButton : public TextButton
	{
	public:
		void SetMode(Playlist::RepeatMode mode);
		void paintButton(Graphics& g, bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override;

	private:
		Playlist::RepeatMode m_mode = Playlist::rmOff;
	};

	void UpdateButtons();
	void UpdateInfo();
	void ClearList();
	void ConvertClicked();
	void AskToConvert(); // the last question before it begins
	void StartConverting();
	void timerCallback() override; // (while the converter runs: the time in the info line)

	Playlist& playlist;
	SongConverter& converter;
	PlaylistConverterHost& converterHost;

	TextButton previousButton;
	TextButton playButton;
	TextButton nextButton;
	RepeatButton repeatButton;
	Label counterLabel;
	TableListBox songTable{ {}, this };
	TextButton upButton;
	TextButton downButton;
	TextButton removeButton;
	TextButton clearButton;
	TextButton closeButton;
	TextButton convertButton;
	ToggleButton separateButton; // the parts in a file each
	Label infoLabel;

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PlaylistComponent)
};

// The window of the playlist: it can be resized and minimised, its position and size are
// remembered. The playlist itself belongs to the main window: the series goes on while
// this window is closed.
class PlaylistWindow : public ToolWindow
{
public:
	PlaylistWindow(Settings& settings, Playlist& playlist, SongConverter& converter, PlaylistConverterHost& converterHost);
	void moved() override;
	void resized() override;
	// Puts the window where it was the last time, with its size; false if that is not known
	// (or not on a screen any more).
	bool RestoreBounds();

private:
	void StoreBounds();
	// what the frame and the title bar of the window may take of its size
	static const int FrameWidthAllowance = 12;
	static const int FrameHeightAllowance = 40;

	Settings& settings;
};
