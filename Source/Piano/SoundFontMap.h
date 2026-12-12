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

#include <map>

// The voice map of a SoundFont: which preset of the SoundFont plays a voice or a drum
// kit of a Yamaha instrument, and how the keys of its drum kits are laid out. A text
// file beside the SoundFont, with its name and the extension "map" (suggested by
// Tools/terkep_javaslat.py, corrected by hand):
//
//   [soundfont]
//   size = 356719466              ; the size of the SoundFont the map was made for
//   [voices]
//   8:0:1 = 0:25                  ; bank MSB:bank LSB:program = bank:program of the preset
//   [kits]
//   128:0 = xg                    ; a drum kit of the SoundFont: xg, gs or ? (see KitLayout)
//   [drums]
//   127:0:41 = 128:40             ; a drum kit of the instrument = a kit of the SoundFont
//
// What follows a semicolon is a comment, as a line that begins with "#". A voice or a kit
// without a line is chosen by the built-in rules (see XgMapper and SoundFontSynth).
//
// It does not change after Load: it can be read by any thread.
class SoundFontMap
{
public:
	struct Target
	{
		int bank = 0;    // of the SoundFont (128: the percussion bank)
		int program = 0;
	};
	// How the keys below 35 of a drum kit of the SoundFont are laid out.
	enum KitLayout
	{
		kGs,     // as General MIDI and GS kits: the keys of a kit of a Yamaha instrument are
		         // translated (XgMapper::GsDrumKey); also a kit the map does not list
		kXg,     // as the kits of a Yamaha instrument: played as they are
		kUnknown // "?": not known, played as they are
	};

	// The map file of a SoundFont (it may not exist).
	static File FileFor(const File& soundFont);
	// Reads the file. false: it cannot be read, or it has no line that can be used.
	// messages: what is wrong with it, for the log (the lines that are left out).
	bool Load(const File& file, StringArray& messages);
	bool Parse(const String& text, StringArray& messages);

	// voice, kit: 0x00MMLLPP as Voice::num (for a kit the bank LSB does not count)
	bool FindVoice(int voice, Target& target) const;
	bool FindKit(int kit, Target& target) const;
	KitLayout GetKitLayout(int bank, int program) const;

	int GetNumVoices() const { return (int)m_voices.size(); }
	int GetNumKits() const { return (int)m_kits.size(); }
	int GetNumKitLayouts() const { return (int)m_layouts.size(); }
	// The size of the SoundFont the map was made for; -1: not given.
	int64 GetSoundFontSize() const { return m_soundFontSize; }

private:
	std::map<int, Target> m_voices;
	std::map<int, Target> m_kits;       // by kitKey
	std::map<int, KitLayout> m_layouts; // by bank * 128 + program
	int64 m_soundFontSize = -1;

	static int kitKey(int kit) { return kit & 0x7f007f; }
};
