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


#include "SoundFontMap.h"

namespace
{
	// "8:0:1" or "128:40": numbers with colons between them; false: not such a text.
	bool parseNumbers(const String& text, int count, int* numbers, const int* limits)
	{
		StringArray parts;
		parts.addTokens(text, ":", "");
		if (parts.size() != count)
		{
			return false;
		}
		for (int i = 0; i < count; i++)
		{
			const String part = parts[i].trim();
			if (part.isEmpty() || !part.containsOnly("0123456789") || part.length() > 3)
			{
				return false;
			}
			numbers[i] = part.getIntValue();
			if (numbers[i] > limits[i])
			{
				return false;
			}
		}
		return true;
	}
}

File SoundFontMap::FileFor(const File& soundFont)
{
	return soundFont.withFileExtension("map");
}

bool SoundFontMap::Load(const File& file, StringArray& messages)
{
	if (!file.existsAsFile())
	{
		return false;
	}
	return Parse(file.loadFileAsString(), messages);
}

bool SoundFontMap::Parse(const String& text, StringArray& messages)
{
	m_voices.clear();
	m_kits.clear();
	m_layouts.clear();
	m_soundFontSize = -1;

	static const int voiceLimits[] = {127, 127, 127};
	static const int presetLimits[] = {128, 127};
	enum Section { kNone, kSoundFont, kVoices, kKits, kDrums, kOther };
	Section section = kNone;
	const StringArray lines = StringArray::fromLines(text);
	int wrong = 0;
	for (int i = 0; i < lines.size(); i++)
	{
		String line = lines[i].upToFirstOccurrenceOf(";", false, false).trim();
		if (line.isEmpty() || line.startsWithChar('#'))
		{
			continue;
		}
		if (line.startsWithChar('['))
		{
			const String name = line.fromFirstOccurrenceOf("[", false, false).upToFirstOccurrenceOf("]", false, false).trim().toLowerCase();
			section = name == "soundfont" ? kSoundFont : name == "voices" ? kVoices : name == "kits" ? kKits :
				name == "drums" ? kDrums : kOther; // (a section of a later version is left out)
			continue;
		}
		const String key = line.upToFirstOccurrenceOf("=", false, false).trim();
		const String value = line.fromFirstOccurrenceOf("=", false, false).trim();
		bool ok = line.containsChar('=');
		if (ok && section == kSoundFont)
		{
			if (key.equalsIgnoreCase("size"))
			{
				ok = value.isNotEmpty() && value.containsOnly("0123456789");
				if (ok)
				{
					m_soundFontSize = value.getLargeIntValue();
				}
			}
		}
		else if (ok && (section == kVoices || section == kDrums))
		{
			int voice[3], preset[2];
			ok = parseNumbers(key, 3, voice, voiceLimits);
			if (ok && value != "-") // ("-": no preset for it, the built-in rules choose)
			{
				ok = parseNumbers(value, 2, preset, presetLimits);
				if (ok)
				{
					Target target;
					target.bank = preset[0];
					target.program = preset[1];
					const int number = (voice[0] << 16) | (voice[1] << 8) | voice[2];
					if (section == kVoices)
					{
						m_voices[number] = target;
					}
					else
					{
						m_kits[kitKey(number)] = target;
					}
				}
			}
		}
		else if (ok && section == kKits)
		{
			int preset[2];
			const String layout = value.toLowerCase();
			ok = parseNumbers(key, 2, preset, presetLimits) && (layout == "xg" || layout == "gs" || layout == "?");
			if (ok)
			{
				m_layouts[preset[0] * 128 + preset[1]] = layout == "xg" ? kXg : layout == "gs" ? kGs : kUnknown;
			}
		}
		else if (section == kNone)
		{
			ok = false; // a line before the first section
		}
		if (!ok && section != kOther)
		{
			if (++wrong <= 10)
			{
				messages.add("line " + String(i + 1) + " is left out: " + lines[i].trim().substring(0, 60));
			}
		}
	}
	if (wrong > 10)
	{
		messages.add(String(wrong - 10) + " more lines are left out");
	}
	return !m_voices.empty() || !m_kits.empty() || !m_layouts.empty();
}

bool SoundFontMap::FindVoice(int voice, Target& target) const
{
	const auto it = m_voices.find(voice);
	if (it == m_voices.end())
	{
		return false;
	}
	target = it->second;
	return true;
}

bool SoundFontMap::FindKit(int kit, Target& target) const
{
	const auto it = m_kits.find(kitKey(kit));
	if (it == m_kits.end())
	{
		return false;
	}
	target = it->second;
	return true;
}

SoundFontMap::KitLayout SoundFontMap::GetKitLayout(int bank, int program) const
{
	const auto it = m_layouts.find(bank * 128 + program);
	return it != m_layouts.end() ? it->second : kGs;
}
