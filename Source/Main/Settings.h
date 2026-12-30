/*
 *  This file is part of ConPianist. See <https://github.com/Viktor318/conpianist>.
 *  Fork of the original project <https://github.com/hugbug/conpianist>.
 *
 *  Copyright (C) 2018 Andrey Prygunkov <hugbug@users.sourceforge.net>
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

struct Song;

class Settings : public ChangeBroadcaster
{
public:
	Settings();
	void Save();
	void Load();
	String GetEffectiveLanguage() const;
	File GetLastStateFile() const;
	File GetDefaultSongDirectory() const;
	// The songs folder (Windows: %APPDATA%\ConPianist\Songs), with the folders of the song
	// selector; they are created at start if they do not exist.
	File GetSongsDirectory() const;
	// The folder of the recordings of the Recording window (User Songs/Recorded Songs in the
	// songs folder, as in Smart Pianist).
	File GetRecordingsDirectory() const;
	// The folder of the temporary files of the program (e.g. the recording listened back in
	// the Recording window). A song loaded from it is not a song of the user: it is not
	// saved as the song of a registration memory or of the last state.
	static File GetTemporaryDirectory();
	static bool IsTemporaryFile(const String& path);
	void CreateSongFolders() const;
	// The score of a song of the piano in the folder of its category: named after the
	// title of the song (without the characters a file name cannot have), its short name
	// (e.g. Pop01) or both ("Pop01 Let It Go"); .musicxml, .xml or .mxl. A non-existing
	// file if there is none.
	// usable: whether a file found can be used; by default it must exist and not be empty
	// (the Song Selector looks in its list of the folder instead of asking the file system).
	File GetSongScore(const Song& song, const std::function<bool(const File&)>& usable = nullptr) const;
	// The PDF score of a song of the piano: named like the score, with the extension .pdf
	// (as in Songs › PDF Score, next to its JSON file). A non-existing file if there is none.
	File GetSongPdf(const Song& song, const std::function<bool(const File&)>& usable = nullptr) const;
	// The MIDI file of a song of the piano, for playback via USB or MIDI device: named
	// like the score, with the extension .mid or .midi. A non-existing file if there is none.
	File GetSongMidi(const Song& song, const std::function<bool(const File&)>& usable = nullptr) const;
	// The MIDI file to create for a song of the piano (e.g. saved from the piano): in the
	// folder of its category, named after its short name and title ("Pop01 Let It Go"), as
	// GetSongMidi finds it.
	File GetNewSongMidi(const Song& song) const;
	void ApplyLanguage() const;

	enum ScoreInstrumentNames
	{
		siHidden,
		siShort,
		siMixed,
		siFull
	};

	enum ScorePart
	{
		spAll,
		spRightAndLeft,
		spRight,
		spLeft
	};

	// The score shown in the Score tab when a song has both a MusicXML and a PDF score
	enum ScoreFormat
	{
		sfMusicXml,
		sfPdf
	};

	String pianoIp = "192.168.0.79";
	// The piano's MIDI port (USB); empty: found automatically by its name ("CSP-...").
	String midiPort;
	// The MIDI settings as they are since 5.3, the same on every system (after loading):
	// there is always a MIDI Out (the built-in synthesizer if none is set), the ports of a
	// piano are not a MIDI In or a MIDI Out, and the marks of the earlier iPad settings (a
	// keyboard instead of the piano, the automatic keyboard input) are cleared.
	void ApplyMidiDefaults();
	// How the piano is reached: over USB, and over the network if USB is not available
	// (the default; on the iPad only USB, as the network is too slow there), only over USB,
	// or only over the network (e.g. while the Smart Pianist uses the piano's USB).
	enum ConnectionMode { cmUsbThenNetwork, cmUsbOnly, cmNetworkOnly };
#if JUCE_IOS
	ConnectionMode connectionMode = cmUsbOnly;
#else
	ConnectionMode connectionMode = cmUsbThenNetwork;
#endif
	static String ConnectionModeName(ConnectionMode mode);
	float zoomUi = 1.0;
	Rectangle<int> windowPos;
	// the state of the main window as JUCE saves it (position, size, maximised); when it is
	// known, it is used instead of windowPos (which is kept for older versions)
	String windowState;
	// the position of the Recording and the Accompaniment window (NoWindowPos: not known,
	// the window is centred on the main window)
	static const int NoWindowPos = -100000;
	Point<int> recorderWindowPos{NoWindowPos, NoWindowPos};
	Point<int> accompanimentWindowPos{NoWindowPos, NoWindowPos};
	Point<int> otsWindowPos{NoWindowPos, NoWindowPos};
	// OTS Link of the factory OTS (see OneTouchSettings): off at every start, not saved
	// (like on the Yamaha instruments), so the voices restored at the start stay
	bool otsLink = false;
	Point<int> styleMixerWindowPos{NoWindowPos, NoWindowPos};
	Point<int> balanceWindowPos{NoWindowPos, NoWindowPos};
	Point<int> pianoRoomWindowPos{NoWindowPos, NoWindowPos};
	Point<int> audioInputWindowPos{NoWindowPos, NoWindowPos};
	// the Song Selector window can be resized: its position and size
	Rectangle<int> songSelectorWindowBounds{NoWindowPos, NoWindowPos, 0, 0};
	// the Playlist window likewise
	Rectangle<int> playlistWindowBounds{NoWindowPos, NoWindowPos, 0, 0};
	// true if a window of this size at this (saved) position can be reached on a screen
	static bool IsWindowPosUsable(Point<int> pos, int width);
	bool keyboardVisible = false;
	// Live Play channels (virtual keyboard, MIDI In): bit 0 = MIDI channel 1 etc.
	int keyboardChannels = 1;
	// Live Play (virtual keyboard, MIDI In) on the piano's own keyboard parts (Voice tab,
	// the piano's second MIDI port) instead of the Mixer channels, when possible
	bool livePlayOnPiano = true;
	bool IsKeyboardChannel(int channel) const { return channel >= 1 && channel <= 16 && (keyboardChannels & (1 << (channel - 1))) != 0; }
	int FirstKeyboardChannel() const;
	int keyboardHeight = 67; // height of the virtual keyboard panel, in pixels
	String resourcesPath;
	ScoreInstrumentNames scoreInstrumentNames = siMixed;
	ScorePart scorePart = spRightAndLeft;
	bool scoreShowMidiChannel = true;
	ScoreFormat scoreFormat = sfMusicXml;
	int pdfPages = 2; // PDF score: at most this many pages side by side (1 or 2)
	// The zoom of the score views in percent, independent of the zoom of the user interface:
	// MusicXML (50..300, multiplied by the zoom of the user interface) and PDF (100: whole
	// pages, at most until a page is as wide as the view)
	int scoreZoomMusicXml = 100;
	int scoreZoomPdf = 100;
	// The horizontal spacing of the notes in the MusicXML score, in tenths (10..30, see
	// LomseScoreComponent::ApplySpacing): 14 is the default of Lomse, 18 the default here
	int scoreSpacing = 18;
	// The folder used last for opening songs (MIDI files) and scores, and the one for
	// saving and loading the piano state (.conmem); both are remembered across restarts.
	String workingDirectory;
	String memoryDirectory;
	// The data folder of the program (Windows: %APPDATA%\ConPianist, next to the settings
	// file; iOS: the app's Documents folder): the default folder of the piano state files.
	File GetDataDirectory() const;
	bool logging = false;
	bool rtpLogging = false;
	String language; // UI language: "en", "hu" or empty (use the system language)
	String lastSong; // full path of the last loaded song, reloaded at start with USB playback
	// Not saved: the song the playlist is loading or playing (its name as the piano
	// controller gives it); the score of this song is not shown when it is loaded (see
	// Playlist). Empty: none.
	String songWithoutScore;
	String midiIn2;  // MIDI In (a MIDI keyboard beside or instead of the piano; "MidiIn2" in the file); empty: none
	String midiOut;  // MIDI Out: used when the piano is not available (or chosen); never empty after loading
	                 // (or the built-in synthesizer, or the port of the program: see MidiDeviceConnector)
	// The SoundFont of the built-in synthesizer: the name of a file in the SoundFonts folder
	// of the data folder; empty: the one that comes with the program.
	String soundFont;
	// The source of the audio recording: the audio input (empty), or the sound of the
	// built-in synthesizer (used only while it is the MIDI Out).
	String audioSource;
	static constexpr const char* SynthAudioSource = "synth";
	bool SynthIsAudioSource() const;
	File GetSoundFontsDirectory() const;
	File GetBuiltInSoundFont() const;
	File GetSoundFontFile() const; // the file by soundFont
	static constexpr const char* BuiltInSoundFontName = "GeneralUser GS";
	// the playback output chosen by the user, used again at the next start:
	// "network" (the piano's own player), "usb" (own player over USB) or "device" (MIDI Out)
	String playbackSource = "network";
	// Recording window: automatic start and stop (first note, silence) or by the buttons;
	// the silence that stops an automatic recording (seconds); the accompaniment is saved too
	static const int MinRecorderSilence = 2;
	static const int MaxRecorderSilence = 60;
	bool recorderAutomatic = true;
	static const int DefaultRecorderSilence = 3;
	int recorderSilence = DefaultRecorderSilence;
	bool recorderStyle = true;
	bool recorderPlayback = false; // the playback of the own player is recorded too
	int recorderCountIn = 1; // count-in measures of a manual recording (0: none)
	// quantization of the saved recording: the grid in ticks (480 per quarter note), the
	// triplet grid recognized too (ticks, 0: none), and whether the ends of the notes are
	// moved to the grid
	bool recorderQuantize = false;
	int recorderQuantizeTicks = 120;
	int recorderQuantizeTripletTicks = 0;
	bool recorderQuantizeFill = false; // notes are lengthened to the next note
	// the file name of the recordings (empty: "Recording" in the language of the program);
	// the date of the recording is the name of a subfolder (recorderDateFolders), and the
	// time (without subfolders: the date and the time) is added to the name (recorderTimestamp)
	String recorderName;
	bool recorderDateFolders = false;
	bool recorderTimestamp = true;
	// with the accompaniment: the playing and the accompaniment are saved into two files
	bool recorderSeparateStyle = false;
	bool recorderAudio = false; // the sound of the piano is recorded too (an audio file beside the MIDI file)
	int recorderAudioFormat = 0; // 0: WAV, 1: FLAC, 2: MP3, 3: Ogg Vorbis (see AudioCapture::Format)
	bool recorderAudioNormalize = false; // the saved audio is normalized
	bool recorderAudioContinue = false; // the audio goes on until the song or the accompaniment ends
	// Accompaniment window: a fill in is played when the main section is changed
	bool accompanimentAutoFill = false;
	// the (major) key of the music, for the names of the chords: empty - as the piano
	// sends them; a key with sharps (e.g. "E") or with flats (e.g. "Eb")
	String accompanimentKey;
	bool accompanimentMinor = false; // the key is a minor key (e.g. "A" is A minor)
	// The keys that can be chosen, by the number of their sharps (0..6) and then of their
	// flats (1..6); the major and the minor key at the same index have the same key
	// signature (C major and A minor etc.).
	static const int NumKeys = 13;
	static const char* KeyName(int index, bool minor);
	// The key signature of the chosen key: the number of sharps (positive) or flats
	// (negative); false if no key is chosen.
	bool GetKeySignature(int& sharps) const;
	bool recorderQuantizeEnds = false;
	// the audio input chosen on the Audio tab of the MIDI and Audio Settings (the device setup of JUCE, as XML;
	// empty: not chosen yet, the default input of the system)
	String audioState;
	// The input channels ticked the last time on each audio input device ("device type/
	// device name=channels in binary", separated by ";;"): chosen again when the device is.
	String audioInputChannels;
	// iPad: the input the audio is recorded from (see AudioInputPorts), by the id the system
	// gives it, and by its name (the id may change with the socket); empty: the piano.
	String audioInputPort;
	String audioInputPortName;

private:
	PropertiesFile::Options opt;

	void PrepareResources();
	// a song's file with one of the extensions in the folder of its category (see GetSongScore)
	File FindSongFile(const Song& song, const StringArray& extensions,
		const std::function<bool(const File&)>& usable) const;
	// the title as Windows allows it in a file name
	static String SongFileTitle(const Song& song);
};
