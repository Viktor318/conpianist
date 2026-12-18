/*
 *  This file is part of ConPianist. See <https://github.com/Viktor318/conpianist>.
 *  Fork of the original project <https://github.com/hugbug/conpianist>.
 *
 *  Copyright (C) 2020 Andrey Prygunkov <hugbug@users.sourceforge.net>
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
#include "Settings.h"

class RegistrationMemory
{
public:
	struct Options
	{
		bool songname = true;
		bool voices = true;
		bool mixer = true;
		bool balance = true;
		bool playback = true;
		bool practice = true;     // with "playback": tempo, speed, transposition, the parts and their channels
		bool pianoroom = true;
		bool settings = true;
		bool livechannels = true; // Live Play octaves, channels used for Live Play only
		bool style = true;        // the accompaniment: style, tempo, chord detection, mixer
		bool key = true;          // the key of the Accompaniment window (a program setting; with "style")
	};

	RegistrationMemory(PianoController& pianoController, Settings& settings, const Options options, const File file) :
		pianoController(pianoController), settings(settings), options(options), file(file) {}
	bool Save(); // false: the file could not be written
	void Load();
	std::unique_ptr<XmlElement> CreateXml(); // the state to save
	static String GetSongName(const File& file); // the song saved in a file, or empty

private:
	PianoController& pianoController;
	Settings& settings;
	Options options;
	File file;
	XmlElement* root = nullptr;

	// the master tune in the Piano Room window: 414.0..466.0 Hz (tenths of Hz from 440 Hz)
	static const int MinMasterTune = -260;
	static const int MaxMasterTune = 260;

	// reading and writing the elements (see the .cpp)
	static XmlElement* GetOrCreate(XmlElement* parent, const String& name);
	static bool ReadInt(XmlElement* parent, const String& name, int min, int max, bool clamp, int& value);
	static void LogOutOfRange(const String& name, const String& text, const String& range, bool clamp);
	static void LoadInt(XmlElement* parent, const String& name, int min, int max,
		const std::function<void(int)>& set, bool clamp = true);
	static void LoadYes(XmlElement* parent, const String& name, const std::function<void(bool)>& set);
	static void LoadText(XmlElement* parent, const String& name, const std::function<void(const String&)>& set);

	static bool IsSongChannel(PianoController::Channel channel)
		{ return PianoController::chMidi1 <= channel && channel <= PianoController::chMidi16; }
	void SaveChannel(PianoController::Channel channel, String name);
	void LoadChannel(PianoController::Channel channel, String name);
	void SaveVoice(PianoController::Channel channel, String name);
	void LoadVoice(PianoController::Channel channel, String name);
	void SaveSplitPoint();
	void LoadSplitPoint();
	void SaveReverbEffect();
	void LoadReverbEffect();
	void SavePlayback();
	void LoadPlayback();
	void SavePianoRoom();
	void LoadPianoRoom();
	void SaveSettings();
	void LoadSettings();
	void SaveLiveChannels();
	void LoadLiveChannels();
	void SaveStyle();
	void LoadStyle();
	void SaveSongName();
};
