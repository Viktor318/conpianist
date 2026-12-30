/*
 *  This file is part of ConPianist. See <https://github.com/Viktor318/conpianist>.
 *  Fork of the original project <https://github.com/hugbug/conpianist>.
 *
 *  Copyright (C) 2018-2020 Andrey Prygunkov <hugbug@users.sourceforge.net>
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

#include "Settings.h"
#include "GuiHelper.h"
#include "Presets.h"
#include "LocalMidiConnector.h"

Settings::Settings()
{
#if JUCE_IOS
	resourcesPath = File::getSpecialLocation(File::currentApplicationFile).getFullPathName();
#elif __APPLE__
	resourcesPath = File::getSpecialLocation(File::currentApplicationFile).getFullPathName() + "/Contents/Resources";
#elif JUCE_ANDROID
	PrepareResources();
	resourcesPath = File::getSpecialLocation(File::userApplicationDataDirectory).getChildFile("assets").getFullPathName();
#else
	resourcesPath = File::getSpecialLocation(File::currentApplicationFile).getParentDirectory().getFullPathName() + "/Resources";
#endif

	opt.storageFormat = PropertiesFile::StorageFormat::storeAsXML;
	opt.applicationName = "ConPianist";
	opt.osxLibrarySubFolder = "Application Support";
	opt.filenameSuffix = "settings";

	workingDirectory = GetSongsDirectory().getFullPathName();
	memoryDirectory = GetDataDirectory().getFullPathName();
}

String Settings::ConnectionModeName(ConnectionMode mode)
{
	return mode == cmUsbOnly ? "usb" : mode == cmNetworkOnly ? "network" : "usb-network";
}

void Settings::Save()
{
	PropertiesFile prop(opt);

	prop.setValue("PianoIp", pianoIp);
	prop.setValue("MidiPort", midiPort);
	prop.setValue("Connection", ConnectionModeName(connectionMode));
	prop.setValue("ZoomUi", zoomUi);
	if (GuiHelper::TouchUi())
	{
		prop.setValue("ZoomUi.TouchDefault", true); // see Load
	}
	prop.setValue("Window.X", windowPos.getX());
	prop.setValue("Window.Y", windowPos.getY());
	prop.setValue("Window.Width", windowPos.getWidth());
	prop.setValue("Window.Height", windowPos.getHeight());
	prop.setValue("Window.State", windowState);
	prop.setValue("Keyboard.Visible", keyboardVisible);
	prop.setValue("Keyboard.Channels", keyboardChannels);
	prop.setValue("Keyboard.Channel", FirstKeyboardChannel()); // for older versions
	prop.setValue("Keyboard.Height", keyboardHeight);
	prop.setValue("LivePlay.OnPiano", livePlayOnPiano);
	prop.setValue("Score.InstrumentNames", scoreInstrumentNames);
	prop.setValue("Score.Part", scorePart);
	prop.setValue("Score.ShowMidiChannel", scoreShowMidiChannel);
	prop.setValue("Score.Format", scoreFormat == sfPdf ? "pdf" : "musicxml");
	prop.setValue("Score.PdfPages", pdfPages);
	prop.setValue("Score.ZoomMusicXml", scoreZoomMusicXml);
	prop.setValue("Score.Spacing", scoreSpacing);
	prop.setValue("Score.ZoomPdf", scoreZoomPdf);
	prop.setValue("WorkingDirectory", workingDirectory);
	prop.setValue("WorkingDirectory.Version", 1);
	prop.setValue("MemoryDirectory", memoryDirectory);
	prop.setValue("MemoryDirectory.Version", 1);
	prop.setValue("Logging", logging);
	prop.setValue("RtpLogging", rtpLogging);
	prop.setValue("Language", language);
	prop.setValue("LastSong", lastSong);
	prop.setValue("MidiIn2", midiIn2);
	prop.setValue("MidiOut", midiOut);
	prop.setValue("SoundFont", soundFont);
	prop.setValue("AudioSource", audioSource);
	prop.setValue("PlaybackSource", playbackSource);
	prop.setValue("Recorder.Automatic", recorderAutomatic);
	prop.setValue("Recorder.Silence", recorderSilence);
	prop.setValue("Recorder.Style", recorderStyle);
	prop.setValue("Recorder.Playback", recorderPlayback);
	prop.setValue("Recorder.CountIn", recorderCountIn);
	prop.setValue("Recorder.Quantize", recorderQuantize);
	prop.setValue("Recorder.QuantizeTicks", recorderQuantizeTicks);
	prop.setValue("Recorder.QuantizeTripletTicks", recorderQuantizeTripletTicks);
	prop.setValue("Recorder.QuantizeEnds", recorderQuantizeEnds);
	prop.setValue("Recorder.QuantizeFill", recorderQuantizeFill);
	prop.setValue("Recorder.Name", recorderName);
	prop.setValue("Recorder.DateFolders", recorderDateFolders);
	prop.setValue("Recorder.Timestamp", recorderTimestamp);
	prop.setValue("Recorder.SeparateStyle", recorderSeparateStyle);
	prop.setValue("Recorder.Audio", recorderAudio);
	prop.setValue("Recorder.AudioFormat", recorderAudioFormat);
	prop.setValue("Recorder.AudioNormalize", recorderAudioNormalize);
	prop.setValue("Recorder.AudioContinue", recorderAudioContinue);
	prop.setValue("Accompaniment.AutoFill", accompanimentAutoFill);
	prop.setValue("Accompaniment.Key", accompanimentKey);
	prop.setValue("Accompaniment.KeyMinor", accompanimentMinor);
	prop.setValue("Recorder.Window.X", recorderWindowPos.x);
	prop.setValue("Recorder.Window.Y", recorderWindowPos.y);
	prop.setValue("Accompaniment.Window.X", accompanimentWindowPos.x);
	prop.setValue("Accompaniment.Window.Y", accompanimentWindowPos.y);
	prop.setValue("Ots.Window.X", otsWindowPos.x);
	prop.setValue("Ots.Window.Y", otsWindowPos.y);
	prop.setValue("StyleMixer.Window.X", styleMixerWindowPos.x);
	prop.setValue("StyleMixer.Window.Y", styleMixerWindowPos.y);
	prop.setValue("Balance.Window.X", balanceWindowPos.x);
	prop.setValue("Balance.Window.Y", balanceWindowPos.y);
	prop.setValue("PianoRoom.Window.X", pianoRoomWindowPos.x);
	prop.setValue("PianoRoom.Window.Y", pianoRoomWindowPos.y);
	prop.setValue("AudioInput.Window.X", audioInputWindowPos.x);
	prop.setValue("AudioInput.Window.Y", audioInputWindowPos.y);
	prop.setValue("Audio.State", audioState);
	prop.setValue("Audio.InputChannels", audioInputChannels);
#if JUCE_IOS
	prop.setValue("Audio.InputPort", audioInputPort);
	prop.setValue("Audio.InputPortName", audioInputPortName);
#endif
	prop.setValue("SongSelector.Window.X", songSelectorWindowBounds.getX());
	prop.setValue("SongSelector.Window.Y", songSelectorWindowBounds.getY());
	prop.setValue("SongSelector.Window.W", songSelectorWindowBounds.getWidth());
	prop.setValue("SongSelector.Window.H", songSelectorWindowBounds.getHeight());
	prop.setValue("Playlist.Window.X", playlistWindowBounds.getX());
	prop.setValue("Playlist.Window.Y", playlistWindowBounds.getY());
	prop.setValue("Playlist.Window.W", playlistWindowBounds.getWidth());
	prop.setValue("Playlist.Window.H", playlistWindowBounds.getHeight());

	prop.save();
	sendChangeMessage();
}

void Settings::Load()
{
	PropertiesFile prop(opt);

	pianoIp = prop.getValue("PianoIp", pianoIp);
	midiPort = prop.getValue("MidiPort", midiPort);
	const String connection = prop.getValue("Connection");
	if (connection == ConnectionModeName(cmUsbOnly))
	{
		connectionMode = cmUsbOnly;
	}
	else if (connection == ConnectionModeName(cmNetworkOnly))
	{
		connectionMode = cmNetworkOnly;
	}
	else if (connection == ConnectionModeName(cmUsbThenNetwork))
	{
		connectionMode = cmUsbThenNetwork;
	}
#if !JUCE_IOS
	else if (prop.containsKey("MidiPort"))
	{
		// settings of an older version: an empty port was the network connection, which
		// stays until it is changed; with a port, USB comes first and the network after it
		connectionMode = midiPort.isEmpty() ? cmNetworkOnly : cmUsbThenNetwork;
	}
#endif
	windowPos.setX(prop.getIntValue("Window.X", windowPos.getX()));
	windowPos.setY(prop.getIntValue("Window.Y", windowPos.getY()));
	windowPos.setWidth(prop.getIntValue("Window.Width", windowPos.getWidth()));
	windowPos.setHeight(prop.getIntValue("Window.Height", windowPos.getHeight()));
	windowState = prop.getValue("Window.State", windowState);
	zoomUi = prop.getDoubleValue("ZoomUi", zoomUi);
	// iPad: the default zoom is larger (for a finger). The versions before this default
	// always saved a zoom, 1.0 if it was never changed: a saved 1.0 is replaced once.
	if (GuiHelper::TouchUi() && !prop.getBoolValue("ZoomUi.TouchDefault", false) && zoomUi == 1.0f)
	{
		zoomUi = GuiHelper::TouchDefaultZoom;
	}
	keyboardVisible = prop.getIntValue("Keyboard.Visible", keyboardVisible);
	// older versions stored a single channel
	const int oldChannel = prop.getIntValue("Keyboard.Channel", 1);
	keyboardChannels = prop.getIntValue("Keyboard.Channels", 1 << (jlimit(1, 16, oldChannel) - 1)) & 0xFFFF;
	if (keyboardChannels == 0)
	{
		keyboardChannels = 1;
	}
	keyboardHeight = prop.getIntValue("Keyboard.Height", keyboardHeight);
	livePlayOnPiano = prop.getBoolValue("LivePlay.OnPiano", livePlayOnPiano);
	scoreInstrumentNames = (ScoreInstrumentNames)prop.getIntValue("Score.InstrumentNames", scoreInstrumentNames);
	scoreShowMidiChannel = prop.getIntValue("Score.ShowMidiChannel", scoreShowMidiChannel);
	scorePart = (ScorePart)prop.getIntValue("Score.Part", scorePart);
	scoreFormat = prop.getValue("Score.Format") == "pdf" ? sfPdf : sfMusicXml;
	pdfPages = jlimit(1, 2, prop.getIntValue("Score.PdfPages", pdfPages));
	scoreZoomMusicXml = jlimit(50, 300, prop.getIntValue("Score.ZoomMusicXml", scoreZoomMusicXml));
	scoreSpacing = jlimit(10, 30, prop.getIntValue("Score.Spacing", scoreSpacing));
	scoreZoomPdf = jlimit(100, 1000, prop.getIntValue("Score.ZoomPdf", scoreZoomPdf));
	// The folders used last: for songs and scores, and for the piano state (.conmem). The
	// songs start in the songs folder (the folder remembered by older versions, before 4.6,
	// is replaced once), the piano state in the data folder (a folder remembered before
	// this was so is replaced once too). If a folder does not exist any more, its default
	// is used.
	if (prop.getIntValue("WorkingDirectory.Version", 0) >= 1)
	{
		workingDirectory = prop.getValue("WorkingDirectory", workingDirectory);
	}
	if (prop.getIntValue("MemoryDirectory.Version", 0) >= 1)
	{
		memoryDirectory = prop.getValue("MemoryDirectory", memoryDirectory);
	}
	if (!File::isAbsolutePath(workingDirectory) || !File(workingDirectory).isDirectory())
	{
		const File songs = GetSongsDirectory();
		songs.createDirectory();
		workingDirectory = songs.getFullPathName();
	}
	if (!File::isAbsolutePath(memoryDirectory) || !File(memoryDirectory).isDirectory())
	{
		const File data = GetDataDirectory();
		data.createDirectory();
		memoryDirectory = data.getFullPathName();
	}
	logging = prop.getIntValue("Logging", logging);
	rtpLogging = prop.getIntValue("RtpLogging", rtpLogging);
	language = prop.getValue("Language", language);
	lastSong = prop.getValue("LastSong", lastSong);
	midiIn2 = prop.getValue("MidiIn2", midiIn2);
	midiOut = prop.getValue("MidiOut", midiOut);
	soundFont = prop.getValue("SoundFont", soundFont);
	audioSource = prop.getValue("AudioSource", audioSource);
	ApplyMidiDefaults();

	playbackSource = prop.getValue("PlaybackSource", playbackSource);
	recorderAutomatic = prop.getBoolValue("Recorder.Automatic", recorderAutomatic);
	recorderSilence = jlimit(MinRecorderSilence, MaxRecorderSilence, prop.getIntValue("Recorder.Silence", recorderSilence));
	recorderStyle = prop.getBoolValue("Recorder.Style", recorderStyle);
	recorderPlayback = prop.getBoolValue("Recorder.Playback", recorderPlayback);
	if (recorderPlayback)
	{
		recorderStyle = false; // only one of them (a saved file may have both)
	}
	recorderCountIn = jlimit(0, 2, prop.getIntValue("Recorder.CountIn", recorderCountIn));
	recorderQuantize = prop.getBoolValue("Recorder.Quantize", recorderQuantize);
	recorderQuantizeTicks = jlimit(1, 1920, prop.getIntValue("Recorder.QuantizeTicks", recorderQuantizeTicks));
	recorderQuantizeTripletTicks = jlimit(0, 1920, prop.getIntValue("Recorder.QuantizeTripletTicks", recorderQuantizeTripletTicks));
	recorderQuantizeEnds = prop.getBoolValue("Recorder.QuantizeEnds", recorderQuantizeEnds);
	recorderQuantizeFill = prop.getBoolValue("Recorder.QuantizeFill", recorderQuantizeFill);
	recorderName = prop.getValue("Recorder.Name", recorderName);
	recorderDateFolders = prop.getBoolValue("Recorder.DateFolders", recorderDateFolders);
	recorderTimestamp = prop.getBoolValue("Recorder.Timestamp", recorderTimestamp);
	recorderSeparateStyle = prop.getBoolValue("Recorder.SeparateStyle", recorderSeparateStyle);
	recorderAudio = prop.getBoolValue("Recorder.Audio", recorderAudio);
	recorderAudioFormat = jlimit(0, 3, prop.getIntValue("Recorder.AudioFormat", recorderAudioFormat));
	recorderAudioNormalize = prop.getBoolValue("Recorder.AudioNormalize", recorderAudioNormalize);
	recorderAudioContinue = prop.getBoolValue("Recorder.AudioContinue", recorderAudioContinue);
	accompanimentAutoFill = prop.getBoolValue("Accompaniment.AutoFill", accompanimentAutoFill);
	accompanimentKey = prop.getValue("Accompaniment.Key", accompanimentKey);
	accompanimentMinor = prop.getBoolValue("Accompaniment.KeyMinor", accompanimentMinor);
	recorderWindowPos.x = prop.getIntValue("Recorder.Window.X", recorderWindowPos.x);
	recorderWindowPos.y = prop.getIntValue("Recorder.Window.Y", recorderWindowPos.y);
	accompanimentWindowPos.x = prop.getIntValue("Accompaniment.Window.X", accompanimentWindowPos.x);
	accompanimentWindowPos.y = prop.getIntValue("Accompaniment.Window.Y", accompanimentWindowPos.y);
	otsWindowPos.x = prop.getIntValue("Ots.Window.X", otsWindowPos.x);
	otsWindowPos.y = prop.getIntValue("Ots.Window.Y", otsWindowPos.y);
	styleMixerWindowPos.x = prop.getIntValue("StyleMixer.Window.X", styleMixerWindowPos.x);
	styleMixerWindowPos.y = prop.getIntValue("StyleMixer.Window.Y", styleMixerWindowPos.y);
	balanceWindowPos.x = prop.getIntValue("Balance.Window.X", balanceWindowPos.x);
	balanceWindowPos.y = prop.getIntValue("Balance.Window.Y", balanceWindowPos.y);
	pianoRoomWindowPos.x = prop.getIntValue("PianoRoom.Window.X", pianoRoomWindowPos.x);
	pianoRoomWindowPos.y = prop.getIntValue("PianoRoom.Window.Y", pianoRoomWindowPos.y);
	audioInputWindowPos.x = prop.getIntValue("AudioInput.Window.X", audioInputWindowPos.x);
	audioInputWindowPos.y = prop.getIntValue("AudioInput.Window.Y", audioInputWindowPos.y);
	audioState = prop.getValue("Audio.State", audioState);
	audioInputChannels = prop.getValue("Audio.InputChannels", audioInputChannels);
#if JUCE_IOS
	audioInputPort = prop.getValue("Audio.InputPort", audioInputPort);
	audioInputPortName = prop.getValue("Audio.InputPortName", audioInputPortName);
#endif
	songSelectorWindowBounds.setBounds(
		prop.getIntValue("SongSelector.Window.X", songSelectorWindowBounds.getX()),
		prop.getIntValue("SongSelector.Window.Y", songSelectorWindowBounds.getY()),
		prop.getIntValue("SongSelector.Window.W", songSelectorWindowBounds.getWidth()),
		prop.getIntValue("SongSelector.Window.H", songSelectorWindowBounds.getHeight()));
	playlistWindowBounds.setBounds(
		prop.getIntValue("Playlist.Window.X", playlistWindowBounds.getX()),
		prop.getIntValue("Playlist.Window.Y", playlistWindowBounds.getY()),
		prop.getIntValue("Playlist.Window.W", playlistWindowBounds.getWidth()),
		prop.getIntValue("Playlist.Window.H", playlistWindowBounds.getHeight()));
}

const char* Settings::KeyName(int index, bool minor)
{
	static const char* const majorKeys[NumKeys] = {"C", "G", "D", "A", "E", "B", "F#", "F", "Bb", "Eb", "Ab", "Db", "Gb"};
	static const char* const minorKeys[NumKeys] = {"A", "E", "B", "F#", "C#", "G#", "D#", "D", "G", "C", "F", "Bb", "Eb"};
	return index >= 0 && index < NumKeys ? (minor ? minorKeys : majorKeys)[index] : "";
}

bool Settings::GetKeySignature(int& sharps) const
{
	for (int index = 0; index < NumKeys; index++)
	{
		if (accompanimentKey == KeyName(index, accompanimentMinor))
		{
			sharps = index <= 6 ? index : -(index - 6);
			return true;
		}
	}
	return false;
}

// The saved position is used only if the title bar of the window is on a screen (the
// screens may have changed since it was saved).
bool Settings::IsWindowPosUsable(Point<int> pos, int width)
{
	if (pos.x == NoWindowPos || pos.y == NoWindowPos)
	{
		return false;
	}
	const Rectangle<int> titleBar(pos.x + 20, pos.y, jmax(40, width - 40), 20);
	for (const auto& display : Desktop::getInstance().getDisplays().displays)
	{
		if (display.userArea.intersects(titleBar))
		{
			return true;
		}
	}
	return false;
}

// The state of the piano and the playback when the program was closed (a registration
// memory file), in the data folder (with the OTS and Styles folders next to it).
File Settings::GetLastStateFile() const
{
	return GetDataDirectory().getChildFile("LastState.conmem");
}

// The default folder for songs (and scores, registration memories), next to the settings
// file (Windows: %APPDATA%\ConPianist\Songs\Demo Midi Songs).
File Settings::GetDefaultSongDirectory() const
{
	return GetSongsDirectory().getChildFile("Demo Midi Songs");
}

File Settings::GetDataDirectory() const
{
#if JUCE_IOS
	// the app's own Documents folder: it can be reached in the Files app (On My iPad /
	// ConPianist), the settings file stays in the app's Library folder
	return File::getSpecialLocation(File::userDocumentsDirectory);
#else
	return opt.getDefaultFile().getParentDirectory();
#endif
}

// See the header. "<none>" was the port of the piano when a keyboard was chosen instead
// of it on the iPad (5.3 test builds).
void Settings::ApplyMidiDefaults()
{
	if (midiPort == "<none>" || MidiDeviceConnector::IsSecondPianoPort(midiPort))
	{
		midiPort = String(); // automatic
	}
	if (midiIn2 == MidiDeviceConnector::AutoInput || MidiDeviceConnector::IsPianoPort(midiIn2))
	{
		midiIn2 = String(); // none
	}
	if (midiOut.isEmpty() || MidiDeviceConnector::IsPianoPort(midiOut))
	{
		midiOut = MidiDeviceConnector::BuiltInSynthOutput;
	}
}

bool Settings::SynthIsAudioSource() const
{
	return audioSource == SynthAudioSource && midiOut == MidiDeviceConnector::BuiltInSynthOutput;
}

File Settings::GetSoundFontsDirectory() const
{
	return GetDataDirectory().getChildFile("SoundFonts");
}

File Settings::GetBuiltInSoundFont() const
{
	return File(resourcesPath).getChildFile("soundfonts").getChildFile("GeneralUser-GS.sf2");
}

File Settings::GetSoundFontFile() const
{
	return soundFont.isEmpty() ? GetBuiltInSoundFont() :
		GetSoundFontsDirectory().getChildFile(File::createLegalFileName(soundFont));
}

File Settings::GetSongsDirectory() const
{
	return GetDataDirectory().getChildFile("Songs");
}

File Settings::GetRecordingsDirectory() const
{
	return GetSongsDirectory().getChildFile("User Songs").getChildFile("Recorded Songs");
}

File Settings::GetTemporaryDirectory()
{
	return File::getSpecialLocation(File::tempDirectory).getChildFile("ConPianist");
}

bool Settings::IsTemporaryFile(const String& path)
{
	return File::isAbsolutePath(path) && File(path).isAChildOf(GetTemporaryDirectory());
}

void Settings::CreateSongFolders() const
{
	const File songs = GetSongsDirectory();
	for (const String& folder : Presets::SongFolders())
	{
		const File directory = songs.getChildFile(folder);
		if (!directory.isDirectory())
		{
			directory.createDirectory();
		}
	}
}

File Settings::GetSongScore(const Song& song, const std::function<bool(const File&)>& usable) const
{
	return FindSongFile(song, {".musicxml", ".xml", ".mxl"}, usable);
}

File Settings::GetSongPdf(const Song& song, const std::function<bool(const File&)>& usable) const
{
	return FindSongFile(song, {".pdf"}, usable);
}

File Settings::GetSongMidi(const Song& song, const std::function<bool(const File&)>& usable) const
{
	return FindSongFile(song, {".mid", ".midi"}, usable);
}

// The title as Windows allows it in a file name: without the characters < > : " / \ | ? *
// and without dots and spaces at the end (Windows drops them), e.g.
// Piano Sonate op.31-2 "Tempest" 3rd mov. -> Piano Sonate op.31-2 Tempest 3rd mov
String Settings::SongFileTitle(const Song& song)
{
	String title = song.title.removeCharacters("<>:\"/\\|?*").trim();
	while (title.endsWithChar('.') || title.endsWithChar(' '))
	{
		title = title.dropLastCharacters(1);
	}
	return title;
}

File Settings::GetNewSongMidi(const Song& song) const
{
	// with the short name first ("Pop01 Let It Go"), so the files are in the piano's order
	const String title = SongFileTitle(song);
	return GetSongsDirectory().getChildFile(song.folder).getChildFile(
		(title.isEmpty() ? song.key : song.key + " " + title) + ".mid");
}

File Settings::FindSongFile(const Song& song, const StringArray& extensions,
	const std::function<bool(const File&)>& usable) const
{
	const File folder = GetSongsDirectory().getChildFile(song.folder);
	const String title = SongFileTitle(song);
	// JUCE's rule removes commas, # @ ; too (Jesus Joy of Man's Desiring); also accepted
	const String juceTitle = File::createLegalFileName(song.title.trim());
	StringArray names = {title, song.key, song.key + " " + title};
	names.addIfNotAlreadyThere(juceTitle);
	names.addIfNotAlreadyThere(song.key + " " + juceTitle);
	for (const String& name : names)
	{
		for (const String& extension : extensions)
		{
			const File file = folder.getChildFile(name + extension);
			if (usable ? usable(file) : file.existsAsFile() && file.getSize() > 0)
			{
				return file;
			}
		}
	}
	return {};
}

int Settings::FirstKeyboardChannel() const
{
	for (int channel = 1; channel <= 16; channel++)
	{
		if (IsKeyboardChannel(channel)) return channel;
	}
	return 1;
}

// Returns the UI language actually in use: "hu" or "en".
// If no language was chosen yet, the system language decides.
String Settings::GetEffectiveLanguage() const
{
	String lang = language.isNotEmpty() ? language : SystemStats::getUserLanguage();
	return lang.startsWithIgnoreCase("hu") ? "hu" : "en";
}

// Installs the translation for the effective language. Must be called before
// the UI components are created, because TRANS() is evaluated in their constructors.
// English is the original language of the source code, so it needs no translation file.
void Settings::ApplyLanguage() const
{
	if (GetEffectiveLanguage() == "hu")
	{
		LocalisedStrings::setCurrentMappings(new LocalisedStrings(
			String::fromUTF8(BinaryData::translation_hu_txt, BinaryData::translation_hu_txtSize), false));
	}
	else
	{
		LocalisedStrings::setCurrentMappings(nullptr);
	}
}

// For Android:
// Copies the resource files into the app data directory upon first launch.
// Subsequent launches will only copy over new files, if there are any.
void Settings::PrepareResources()
{
	const File dataDirectory = File::getSpecialLocation(File::userApplicationDataDirectory);
	// Directory to store resource files
	if (!dataDirectory.exists())
	{
		dataDirectory.createDirectory();
	}
	// See if there are any files installed from previous launches of the app
	Array<File> installedData = dataDirectory.getChildFile("assets").findChildFiles(File::findFiles, true, "*");
	StringArray installedDataFilenames;
	for (auto data : installedData)
	{
		installedDataFilenames.add(data.getFileName());
	}
	// Extract entries from the APK file under the assets folder (generated by Projucer)
	ZipFile zip(File::getSpecialLocation(File::currentApplicationFile));
	for (int i = 0; i < zip.getNumEntries(); i++)
	{
		if (auto* entry = zip.getEntry(i))
		{
			// Will only copy resource over once
			if (entry->filename.startsWith("assets/") && !installedDataFilenames.contains(entry->filename))
			{
				// File not installed yet, unpack it.
				zip.uncompressEntry (i, dataDirectory, true);
			}
		}
	}
}
