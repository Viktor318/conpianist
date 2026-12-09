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

#include "XgMapper.h"
#include "Presets.h"

namespace
{
	// The messages of the program's own: F0 7D 'C' 'P' type ... F7 (7D: not a manufacturer).
	const uint8 OwnId[] = {0x7D, 0x43, 0x50};
	const uint8 TypeSongStart = 0x00;
	const uint8 TypeSelection = 0x01;

	bool isOwn(const MidiMessage& message, uint8 type, int size)
	{
		if (!message.isSysEx() || message.getSysExDataSize() != size)
		{
			return false;
		}
		const uint8* data = message.getSysExData();
		return data[0] == OwnId[0] && data[1] == OwnId[1] && data[2] == OwnId[2] && data[3] == type;
	}

	// The XG kit a drum kit of the piano is played with (bank 127 of an XG SoundFont), and
	// the kit of the percussion bank (128: General MIDI and GS) where there is no such
	// SoundFont. Viktor's choice (December 2026): by the character of the kit.
	struct KitMap { int program; int xgKit; int gmKit; };
	const KitMap KitMaps[] =
	{
		{0, 0, 0},    // Standard Kit
		{1, 0, 0},    // Standard Kit 2
		{4, 0, 0},    // Hit Kit
		{8, 8, 8},    // Room Kit
		{16, 16, 16}, // Rock Kit
		{24, 24, 24}, // Electro Kit
		{25, 25, 25}, // Analog Kit
		{27, 24, 24}, // Dance Kit
		{32, 32, 32}, // Jazz Kit
		{40, 40, 40}, // Brush Kit
		{41, 41, 40}, // Real Brushes
		{48, 48, 48}, // Symphony Kit
		{56, 25, 25}, // Hip Hop Kit
		{57, 24, 24}, // Break Kit
		{58, 25, 25}, // Analog T8 Kit
		{59, 25, 25}, // Analog T9 Kit
		{60, 24, 24}, // House Kit
		{61, 24, 24}, // Drum Machine
		{86, 0, 0},   // Studio Kit
		{87, 16, 16}, // Power Kit 1
		{88, 16, 16}, // Power Kit 2
		{89, 0, 0},   // Acoustic Kit
		{90, 16, 16}, // Rock Kit (Live!)
		{91, 0, 0},   // Real Drums
	};

	int voiceNumber(int msb, int lsb, int program)
	{
		return (jmax(0, msb) << 16) | (jmax(0, lsb) << 8) | program;
	}
}

MidiMessage XgMapper::Encode(const Selection& selection)
{
	const uint8 data[] =
	{
		OwnId[0], OwnId[1], OwnId[2], TypeSelection,
		(uint8)selection.channel, (uint8)selection.kind,
		(uint8)((selection.drums ? 1 : 0) | (selection.bankMsb != NotSent ? 2 : 0) | (selection.bankLsb != NotSent ? 4 : 0)),
		(uint8)(jmax(0, selection.bankMsb) & 0x7f), (uint8)(jmax(0, selection.bankLsb) & 0x7f),
		(uint8)(selection.program & 0x7f), (uint8)(selection.first & 0x7f), (uint8)(selection.second & 0x7f)
	};
	return MidiMessage::createSysExMessage(data, sizeof(data));
}

bool XgMapper::Decode(const MidiMessage& message, Selection& selection)
{
	if (!isOwn(message, TypeSelection, 12))
	{
		return false;
	}
	const uint8* data = message.getSysExData();
	if (data[4] >= NumChannels || data[5] > Selection::kSfxKit)
	{
		return false;
	}
	selection.channel = data[4];
	selection.kind = (Selection::Kind)data[5];
	selection.drums = (data[6] & 1) != 0;
	selection.bankMsb = (data[6] & 2) != 0 ? data[7] : NotSent;
	selection.bankLsb = (data[6] & 4) != 0 ? data[8] : NotSent;
	selection.program = data[9];
	selection.first = data[10];
	selection.second = data[11];
	return true;
}

MidiMessage XgMapper::SongStartMessage()
{
	const uint8 data[] = {OwnId[0], OwnId[1], OwnId[2], TypeSongStart};
	return MidiMessage::createSysExMessage(data, sizeof(data));
}

// F0 43 1n 4C hh mm ll data... F7 (n: the device number)
bool XgMapper::IsXgParameter(const MidiMessage& message)
{
	if (!message.isSysEx() || message.getSysExDataSize() < 7)
	{
		return false;
	}
	const uint8* data = message.getSysExData();
	return data[0] == 0x43 && (data[1] & 0xf0) == 0x10 && data[2] == 0x4C &&
		!(data[3] == 0x00 && data[4] == 0x00 && data[5] == 0x7E); // XG System On: a reset
}

// Multi Part: 08 pp 07 mode
bool XgMapper::GetPartMode(const MidiMessage& message, int& part, int& mode)
{
	if (!IsXgParameter(message))
	{
		return false;
	}
	const uint8* data = message.getSysExData();
	if (data[3] != 0x08 || data[4] >= NumChannels || data[5] != 0x07)
	{
		return false;
	}
	part = data[4];
	mode = data[6];
	return true;
}

bool XgMapper::IsReset(const MidiMessage& message)
{
	if (!message.isSysEx() || message.getSysExDataSize() < 4)
	{
		return false;
	}
	const uint8* data = message.getSysExData();
	const int size = message.getSysExDataSize();
	return (data[0] == 0x7E && data[2] == 0x09) ||
		(data[0] == 0x43 && size >= 7 && data[2] == 0x4C && data[3] == 0x00 && data[4] == 0x00 && data[5] == 0x7E) ||
		(data[0] == 0x41 && size >= 8 && data[3] == 0x12 && data[4] == 0x40 && data[5] == 0x00 && data[6] == 0x7F);
}

void XgMapper::Reset()
{
	for (Channel& channel : m_channels)
	{
		channel = {};
	}
	resetParts();
	m_gs = false;
}

void XgMapper::resetParts()
{
	for (int part = 0; part < NumChannels; part++)
	{
		m_partMode[part] = part == 9 ? 2 : 0; // part 10: drums
		m_partChannel[part] = part;
	}
}

bool XgMapper::IsDrumChannel(int channel) const
{
	for (int part = 0; part < NumChannels; part++)
	{
		if (m_partChannel[part] == channel && m_partMode[part] != 0)
		{
			return true;
		}
	}
	return false;
}

bool XgMapper::IsChannelPlayed(int channel) const
{
	for (int part = 0; part < NumChannels; part++)
	{
		if (m_partChannel[part] == channel)
		{
			return true;
		}
	}
	return false;
}

XgMapper::Selection XgMapper::select(int channel) const
{
	const Channel& state = m_channels[channel];
	Selection selection;
	selection.channel = channel;
	selection.bankMsb = state.bankMsb;
	selection.bankLsb = state.bankLsb;
	selection.program = state.program;
	selection.drums = IsDrumChannel(channel);
	selection.first = state.program;

	const int msb = jmax(0, state.bankMsb);
	const int lsb = jmax(0, state.bankLsb);
	const int number = voiceNumber(msb, lsb, state.program);

	if (m_gs)
	{
		return selection; // the bank numbers are GS variations
	}
	if (msb == 127)
	{
		// a drum kit asked for the way XG does (also on a part that is not a drum part)
		selection.kind = Selection::kDrumKit;
		selection.drums = true;
		selection.first = 0;
		selection.second = Presets::GmVoiceForYamahaVoice(number, true) & 0x7f;
		for (const KitMap& map : KitMaps)
		{
			if (map.program == state.program)
			{
				selection.first = map.xgKit;
				selection.second = map.gmKit;
				break;
			}
		}
		return selection;
	}
	if (msb == 126)
	{
		// SFX kits (General MIDI has one, the kit 56 of GS); the percussion kits of the
		// piano have other keys than any kit of a SoundFont: the standard kit for now
		selection.kind = Selection::kSfxKit;
		selection.drums = true;
		selection.second = state.program <= 8 ? 56 : 0;
		return selection;
	}
	if (selection.drums || (msb == 0 && lsb == 0))
	{
		return selection; // General MIDI: the program alone
	}
	if (msb == 64 && lsb == 0)
	{
		// XG SFX voices, in groups of 16; General MIDI has one sound effect for each group
		// (120: guitar fret noise ... 127: gunshot)
		selection.kind = Selection::kSfxVoice;
		selection.first = 120 + state.program / 16;
		return selection;
	}
	if (Presets::FindVoice(String(number)) != nullptr)
	{
		// a panel voice of the piano: the nearest General MIDI voice
		selection.kind = Selection::kVoice;
		selection.first = Presets::GmVoiceForYamahaVoice(number, false) & 0x7f;
		return selection;
	}
	if (msb == 0)
	{
		// an XG voice: a variation (bank LSB) of the General MIDI voice of the same
		// program. (In a SoundFont the bank of this number is something else: in GS
		// SoundFonts bank 64 has sound effects.)
		selection.kind = Selection::kVoice;
		return selection;
	}
	return selection; // not known: as the SoundFont has it (GS variation, GM2)
}

void XgMapper::partsChanged(const bool* wasDrums, const bool* wasPlayed, std::vector<MidiMessage>& out)
{
	for (int channel = 0; channel < NumChannels; channel++)
	{
		const bool played = IsChannelPlayed(channel);
		if (wasPlayed[channel] && !played)
		{
			out.push_back(MidiMessage::allSoundOff(channel + 1));
		}
		if (wasDrums[channel] != IsDrumChannel(channel))
		{
			out.push_back(MidiMessage::allSoundOff(channel + 1));
			out.push_back(Encode(select(channel)));
		}
	}
}

void XgMapper::Process(const MidiMessage& message, std::vector<MidiMessage>& out)
{
	if (message.isSysEx())
	{
		if (IsReset(message))
		{
			Reset();
			const uint8* data = message.getSysExData();
			m_gs = data[0] == 0x41;
			out.push_back(message);
			return;
		}

		bool wasDrums[NumChannels], wasPlayed[NumChannels];
		for (int channel = 0; channel < NumChannels; channel++)
		{
			wasDrums[channel] = IsDrumChannel(channel);
			wasPlayed[channel] = IsChannelPlayed(channel);
		}

		if (isOwn(message, TypeSongStart, 4))
		{
			// (the bank numbers of the last song do not count for the programs of this
			// one; what the channels play now stays until they get a program)
			resetParts();
			for (Channel& channel : m_channels)
			{
				channel.bankMsb = NotSent;
				channel.bankLsb = NotSent;
			}
			m_gs = false;
			for (int channel = 0; channel < NumChannels; channel++)
			{
				if (wasDrums[channel] && !IsDrumChannel(channel))
				{
					m_channels[channel].program = 0; // (it was the number of a drum kit)
				}
			}
		}
		else if (IsXgParameter(message))
		{
			const uint8* data = message.getSysExData();
			const bool part = data[3] == 0x08 && data[4] < NumChannels;
			if (part && data[5] == 0x07)
			{
				m_partMode[data[4]] = data[6];
			}
			else if (part && data[5] == 0x04)
			{
				// the channel the part receives; 7F: none (and 10..1F: the other ports)
				m_partChannel[data[4]] = data[6] < NumChannels ? data[6] : -1;
			}
			else
			{
				m_ignored++;
				return;
			}
		}
		else
		{
			return; // nothing for the synthesizer
		}
		partsChanged(wasDrums, wasPlayed, out);
		return;
	}

	const int channel = message.getChannel() - 1;
	if (channel < 0 || channel >= NumChannels)
	{
		return;
	}
	if (message.isControllerOfType(0))
	{
		m_channels[channel].bankMsb = message.getControllerValue();
	}
	else if (message.isControllerOfType(32))
	{
		m_channels[channel].bankLsb = message.getControllerValue();
	}
	else if (message.isProgramChange())
	{
		m_channels[channel].program = message.getProgramChangeNumber();
		out.push_back(Encode(select(channel)));
	}
	else if (message.isNoteOn() && !IsChannelPlayed(channel))
	{
		// no part receives the channel: its notes are not played
	}
	else
	{
		out.push_back(message);
	}
}
