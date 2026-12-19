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
	const uint8 TypeDrumLevel = 0x02;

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

	// Mega Voices ("Mega Voice Map" in the Data List of the CSP-170, pages 18-21). A band:
	// the velocities up to "last" (from the one after the band before) are one way of
	// playing; such a note is played with a velocity from "low" (at the bottom of the band)
	// to "high" (at its top). The loudness is a first approximation by the names of the
	// bands (p, mf, f; a dead or a muted note is soft), to be tuned by ear.
	struct Band { uint8 last; uint8 low; uint8 high; XgMapper::Articulation articulation; };
	typedef XgMapper A;
	#define SOFT(last)   {last, 45, 60, A::arNormal}
	#define MED(last)    {last, 70, 88, A::arNormal}
	#define HARD(last)   {last, 95, 112, A::arNormal}
	#define TAIL_GUITAR  {105, 80, 80, A::arHammer}, {120, 80, 80, A::arSlide}, {127, 80, 80, A::arHarmonics}

	// nylon, steel, solid 2, single coil, finger, finger slap, vintage pick, vintage slap
	const Band Guitar[] = {SOFT(20), MED(40), HARD(60), {75, 38, 38, A::arDead}, {90, 55, 55, A::arMute}, TAIL_GUITAR};
	// jazz: two dead bands
	const Band JazzGuitar[] = {SOFT(20), MED(40), HARD(60), {75, 35, 35, A::arDead}, {90, 42, 42, A::arDead}, TAIL_GUITAR};
	// clean, solid 1: open soft, open hard, slap
	const Band CleanGuitar[] = {SOFT(20), HARD(40), {60, 95, 110, A::arSlap}, {75, 38, 38, A::arDead}, {90, 55, 55, A::arMute}, TAIL_GUITAR};
	const Band SlapAmpGuitar[] = {SOFT(20), MED(30), HARD(40), {50, 95, 95, A::arSlap}, {60, 100, 100, A::arSlap},
		{67, 35, 35, A::arDead}, {75, 42, 42, A::arDead}, {82, 50, 50, A::arMute}, {90, 60, 60, A::arMute}, TAIL_GUITAR};
	const Band HiStringGuitar[] = {{89, 50, 85, A::arNormal}, {127, 95, 120, A::arNormal}};
	const Band TwelveStringGuitar[] = {{71, 50, 70, A::arNormal}, {115, 72, 95, A::arNormal}, {127, 100, 118, A::arNormal}};
	const Band DriveGuitar[] = {{55, 70, 105, A::arNormal}, {120, 60, 60, A::arMute}, {127, 80, 80, A::arHarmonics}};
	// steel acoustic, the twin guitars (their first element)
	const Band PickGuitar[] = {SOFT(20), MED(40), HARD(60), {67, 35, 35, A::arDead}, {75, 42, 42, A::arDead},
		{83, 50, 50, A::arMute}, {90, 60, 60, A::arMute}, TAIL_GUITAR};
	const Band PickSlapGuitar[] = {SOFT(20), MED(40), {50, 80, 80, A::arSlap}, {60, 100, 100, A::arSlap},
		{67, 35, 35, A::arDead}, {75, 42, 42, A::arDead}, {83, 50, 50, A::arMute}, {90, 60, 60, A::arMute}, TAIL_GUITAR};
	const Band FlamencoGuitar[] = {SOFT(20), {40, 60, 75, A::arNormal}, {60, 75, 90, A::arNormal}, {80, 95, 112, A::arNormal},
		{90, 55, 55, A::arMute}, {100, 80, 80, A::arHammer}, {110, 80, 80, A::arSlide}, {120, 80, 80, A::arSlide},
		{127, 0, 0, A::arNoise}}; // (the noise of the key released)
	const Band SpanishMediumGuitar[] = {SOFT(20), {40, 60, 75, A::arNormal}, {60, 75, 90, A::arNormal},
		{75, 38, 38, A::arDead}, {90, 55, 55, A::arMute}, TAIL_GUITAR};
	const Band SpanishHardGuitar[] = {{20, 60, 75, A::arNormal}, {40, 75, 90, A::arNormal}, HARD(60),
		{75, 38, 38, A::arDead}, {90, 55, 55, A::arMute}, TAIL_GUITAR};
	// acoustic, electric (its last band is slap), vintage round, vintage flat
	const Band Bass[] = {{60, 60, 90, A::arNormal}, {80, 95, 115, A::arNormal}, {120, 40, 40, A::arDead}, {127, 85, 85, A::arHarmonics}};
	const Band PickBass[] = {{40, 70, 100, A::arNormal}, {80, 60, 60, A::arMute}, {120, 40, 40, A::arDead}, {127, 80, 80, A::arHarmonics}};
	const Band FretlessBass[] = {{80, 60, 105, A::arNormal}, {120, 40, 40, A::arDead}, {127, 80, 80, A::arHarmonics}};
	const Band Strings[] = {SOFT(20), MED(40), HARD(60), {80, 75, 88, A::arLegato}, {95, 95, 95, A::arSpiccato},
		{110, 112, 112, A::arSpiccato}, {120, 85, 85, A::arTremolo}, {127, 80, 80, A::arEffect}};
	// male voice choir: Ooh and Aah, p and mf, each also legato
	const Band Choir[] = {{15, 55, 55, A::arNormal}, {30, 55, 55, A::arLegato}, {45, 85, 85, A::arNormal}, {60, 85, 85, A::arLegato},
		{75, 55, 55, A::arNormal}, {90, 55, 55, A::arLegato}, {105, 85, 85, A::arNormal}, {127, 85, 85, A::arLegato}};
	const Band GospelChoir[] = {{15, 80, 80, A::arNormal}, {30, 80, 80, A::arLegato}, {45, 80, 80, A::arNormal}, {60, 80, 80, A::arLegato},
		{75, 80, 80, A::arNormal}, {90, 80, 80, A::arLegato}, {105, 80, 80, A::arNormal}, {127, 80, 80, A::arLegato}};
	const Band Brass[] = {{20, 50, 50, A::arNormal}, {40, 80, 80, A::arNormal}, {60, 105, 105, A::arNormal}, {80, 105, 105, A::arAttack},
		{90, 85, 85, A::arEffect}, {100, 85, 85, A::arEffect}, {110, 80, 80, A::arEffect}, {120, 100, 100, A::arEffect}, {127, 85, 85, A::arEffect}};
	const Band Trumpet[] = {{20, 80, 80, A::arNormal}, {40, 100, 100, A::arNormal}, {60, 115, 115, A::arNormal}, {80, 85, 85, A::arLegato},
		{100, 85, 85, A::arNormal}, {110, 85, 85, A::arEffect}, {120, 85, 85, A::arEffect}, {127, 85, 85, A::arEffect}};
	const Band TenorSax[] = {{20, 62, 62, A::arNormal}, {40, 80, 80, A::arNormal}, {60, 100, 100, A::arNormal}, {80, 80, 80, A::arLegato},
		{100, 100, 100, A::arEffect}, {127, 80, 80, A::arEffect}};
	const Band PopHorns1[] = {{20, 50, 50, A::arNormal}, {40, 64, 64, A::arNormal}, {60, 80, 80, A::arNormal}, {80, 100, 100, A::arAttack},
		{90, 85, 85, A::arEffect}, {100, 85, 85, A::arEffect}, {110, 80, 80, A::arEffect}, {120, 100, 100, A::arEffect}, {127, 85, 85, A::arEffect}};
	const Band PopHorns2[] = {{20, 50, 50, A::arNormal}, {40, 64, 64, A::arNormal}, {60, 80, 80, A::arNormal}, {70, 115, 115, A::arNormal},
		{80, 52, 52, A::arLegato}, {90, 64, 64, A::arLegato}, {100, 80, 80, A::arLegato}, {110, 85, 85, A::arEffect},
		{120, 85, 85, A::arEffect}, {127, 85, 85, A::arEffect}};
	// the pop vocals (Haa, Daa, Baa, Hoo, Doo, Shoo, Hee, Bee): p and f, plain and legato, with and without vibrato
	const Band Vocal[] = {{10, 58, 58, A::arNormal}, {20, 58, 58, A::arLegato}, {30, 58, 58, A::arNormal}, {40, 58, 58, A::arLegato},
		{50, 98, 98, A::arNormal}, {60, 98, 98, A::arLegato}, {70, 98, 98, A::arNormal}, {80, 98, 98, A::arLegato},
		{90, 58, 58, A::arNormal}, {100, 58, 58, A::arNormal}, {110, 98, 98, A::arNormal}, {127, 98, 98, A::arNormal}};
	#undef SOFT
	#undef MED
	#undef HARD
	#undef TAIL_GUITAR

	struct MegaVoice { int lsb; int program; const Band* bands; int numBands; };
	#define MEGA(lsb, program, bands) {lsb, program, bands, (int)(sizeof(bands) / sizeof(bands[0]))}
	// (bank MSB 8; the programs from 0, one less than in the Data List)
	const MegaVoice MegaVoices[] =
	{
		MEGA(0, 0, Guitar), MEGA(0, 1, Guitar), MEGA(0, 2, HiStringGuitar), MEGA(1, 2, TwelveStringGuitar),
		MEGA(0, 3, CleanGuitar), MEGA(1, 3, CleanGuitar), MEGA(2, 3, Guitar), MEGA(3, 3, Guitar), MEGA(4, 3, Guitar),
		MEGA(5, 3, Guitar), MEGA(6, 3, Guitar), MEGA(7, 3, Guitar), MEGA(8, 3, SlapAmpGuitar),
		MEGA(0, 4, DriveGuitar), MEGA(0, 5, DriveGuitar), MEGA(0, 6, JazzGuitar),
		MEGA(0, 16, Bass), MEGA(0, 17, Bass), MEGA(1, 17, Bass), MEGA(2, 17, Bass),
		MEGA(0, 18, PickBass), MEGA(1, 18, PickBass), MEGA(0, 19, FretlessBass),
		MEGA(0, 48, Strings), MEGA(1, 48, Strings), MEGA(0, 49, Strings), MEGA(1, 49, Strings),
		MEGA(0, 51, Choir), MEGA(0, 54, GospelChoir),
		MEGA(0, 56, Brass), MEGA(1, 56, PopHorns1), MEGA(2, 56, PopHorns2), MEGA(0, 64, Trumpet), MEGA(0, 82, TenorSax),
		MEGA(0, 100, Vocal), MEGA(0, 101, Vocal), MEGA(0, 102, Vocal), MEGA(0, 103, Vocal), MEGA(0, 105, Vocal),
		MEGA(0, 106, Vocal), MEGA(0, 107, Vocal), MEGA(0, 110, Vocal), MEGA(0, 115, Vocal), MEGA(0, 120, Vocal), MEGA(0, 125, Vocal),
		MEGA(1, 1, PickGuitar), MEGA(2, 1, PickSlapGuitar), MEGA(3, 0, FlamencoGuitar), MEGA(4, 0, SpanishMediumGuitar),
		MEGA(5, 0, SpanishHardGuitar), MEGA(5, 1, PickGuitar), MEGA(6, 1, PickGuitar), MEGA(7, 1, PickGuitar), MEGA(8, 1, PickGuitar),
	};
	#undef MEGA

	const MegaVoice* findMegaVoice(int voiceNumber)
	{
		if ((voiceNumber >> 16) != 8)
		{
			return nullptr;
		}
		for (const MegaVoice& voice : MegaVoices)
		{
			if (voice.lsb == ((voiceNumber >> 8) & 0x7f) && voice.program == (voiceNumber & 0x7f))
			{
				return &voice;
			}
		}
		return nullptr;
	}
}

int XgMapper::GsDrumKey(int key, int yamahaKit, int gsKit, float& gain)
{
	gain = 1.0f;
	if (key < 13 || key > 34)
	{
		return key; // (35..81 are the keys of General MIDI; no kit has sounds below 13)
	}
	const int kick = 36, snare = 38, snare2 = 40, clap = 39;
	const bool brushKit = gsKit == 40;

	// The electronic kits of the piano have kicks, snares and claps on the keys from 19,
	// where the standard kit has clicks and brush sounds.
	if ((yamahaKit == 58 || yamahaKit == 59) && key >= 19) // Analog T8, Analog T9
	{
		static const int keys[] = {snare, kick, snare2, kick, kick, kick, snare, snare2, clap, snare, snare, snare2, snare, snare2, kick, snare, 35};
		return key == 29 && yamahaKit == 58 ? 45 : keys[key - 19]; // (T8: a tom)
	}
	if (yamahaKit == 61 && key >= 19) // Drum Machine: snares and kicks, then bass drums
	{
		return key == 19 || key == 21 ? snare : kick;
	}
	if (yamahaKit == 60) // House Kit: noises from 14 to 23
	{
		static const int keys[] = {kick, 37, snare, clap, snare2, -1, snare, snare2, snare, kick, snare, 35};
		return key == 13 ? kick : key < 24 ? -1 : keys[key - 24];
	}
	if (yamahaKit == 57 && key >= 20) // Break Kit
	{
		static const int keys[] = {snare, snare2, 42, 42, kick, snare, snare2, snare, snare2, snare, snare, snare2, snare, kick, 37, 35};
		return keys[key - 20];
	}
	if (yamahaKit == 56 && key >= 19) // Hip Hop Kit
	{
		static const int keys[] = {42, 45, 46, 47, 49, 80, 81, 84, 54, 54, kick, 42, kick, 46, kick, 46, 35};
		return keys[key - 19];
	}
	if (yamahaKit == 41 && key >= 23 && key <= 31) // Real Brushes: tip, swirls and slaps
	{
		static const int brush[] = {38, 40, 39, 40, 39, 40, 40, 40, 39};
		if (brushKit)
		{
			return brush[key - 23];
		}
		if (brush[key - 23] == 40)
		{
			return -1; // a swirl: only the brush kit has one
		}
		gain = 0.6f;
		return snare;
	}

	// the standard kit and the kits that are the same on these keys
	switch (key)
	{
		case 13: return 86; // surdo mute
		case 14: return 87; // surdo open
		case 15: return 27; // hi Q
		case 16: return 28; // whip slap: slap
		case 17: return 29; // scratch H: scratch push
		case 18: return 30; // scratch L: scratch pull
		case 19: return 37; // finger snap: side stick (the nearest short sound)
		case 20: return 32; // click noise: square click
		case 21: return 33; // metronome click
		case 22: return 34; // metronome bell
		case 23: return 32; // sequencer click L: square click
		case 24: return 32; // sequencer click H
		case 25: gain = brushKit ? 1.0f : 0.6f; return snare; // brush tap (the snare of the brush kit is one)
		case 26: return brushKit ? 40 : -1; // brush swirl
		case 27: gain = brushKit ? 1.0f : 0.6f; return brushKit ? 39 : snare; // brush slap
		case 28: return brushKit ? 40 : -1; // brush tap swirl
		case 29: return snare; // snare roll: one snare
		case 30: return 85; // castanet
		case 31: return snare; // snare soft
		case 32: return 31; // sticks
		case 33: return 35; // kick soft
		default: return snare2; // 34, open rim shot: the second snare
	}
}

bool XgMapper::IsMegaVoice(int voiceNumber)
{
	return findMegaVoice(voiceNumber) != nullptr;
}

bool XgMapper::GetMegaNote(int voiceNumber, int note, int velocity, int& playedVelocity, Articulation& articulation)
{
	const MegaVoice* voice = findMegaVoice(voiceNumber);
	if (voice == nullptr || note >= FirstMegaNoiseKey)
	{
		return false;
	}
	int first = 1;
	for (int i = 0; i < voice->numBands; i++)
	{
		const Band& band = voice->bands[i];
		if (velocity <= band.last)
		{
			articulation = band.articulation;
			playedVelocity = band.last > first ? band.low + (velocity - first) * (band.high - band.low) / (band.last - first) : band.high;
			return articulation != arNoise;
		}
		first = band.last + 1;
	}
	return false;
}

MidiMessage XgMapper::Encode(const Selection& selection)
{
	const uint8 data[] =
	{
		OwnId[0], OwnId[1], OwnId[2], TypeSelection,
		(uint8)selection.channel, (uint8)selection.kind,
		(uint8)((selection.drums ? 1 : 0) | (selection.bankMsb != NotSent ? 2 : 0) | (selection.bankLsb != NotSent ? 4 : 0) |
			(selection.yamaha ? 8 : 0)),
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
	selection.yamaha = (data[6] & 8) != 0;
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

bool XgMapper::IsSongStart(const MidiMessage& message)
{
	return isOwn(message, TypeSongStart, 4);
}

MidiMessage XgMapper::DrumLevelMessage(int channel, int key, int level)
{
	const uint8 data[] = {OwnId[0], OwnId[1], OwnId[2], TypeDrumLevel, (uint8)channel, (uint8)(key & 0x7f), (uint8)(level & 0x7f)};
	return MidiMessage::createSysExMessage(data, sizeof(data));
}

bool XgMapper::GetDrumLevel(const MidiMessage& message, int& channel, int& key, int& level)
{
	if (!isOwn(message, TypeDrumLevel, 7) || message.getSysExData()[4] >= NumChannels)
	{
		return false;
	}
	const uint8* data = message.getSysExData();
	channel = data[4];
	key = jmin(127, (int)data[5]);   // (the tables of the levels have 128 keys)
	level = jmin(127, (int)data[6]);
	return true;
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

// Effect 1: 02 01 00 msb lsb (reverb type), 02 01 20 msb lsb (chorus type)
bool XgMapper::GetEffectType(const MidiMessage& message, bool& chorus, int& type)
{
	if (!IsXgParameter(message) || message.getSysExDataSize() < 8)
	{
		return false;
	}
	const uint8* data = message.getSysExData();
	if (data[3] != 0x02 || data[4] != 0x01 || (data[5] != 0x00 && data[5] != 0x20))
	{
		return false;
	}
	chorus = data[5] == 0x20;
	type = (data[6] << 8) | data[7];
	return true;
}

// Effect 1: 02 01 40 msb lsb (variation type), 02 01 5A value (variation connection)
bool XgMapper::GetVariation(const MidiMessage& message, bool& connection, int& value)
{
	if (!IsXgParameter(message) || message.getSysExDataSize() < 7)
	{
		return false;
	}
	const uint8* data = message.getSysExData();
	if (data[3] != 0x02 || data[4] != 0x01)
	{
		return false;
	}
	if (data[5] == 0x40 && message.getSysExDataSize() >= 8)
	{
		connection = false;
		value = (data[6] << 8) | data[7];
		return true;
	}
	if (data[5] == 0x5A)
	{
		connection = true;
		value = data[6];
		return true;
	}
	return false;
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
	selection.yamaha = state.bankMsb != NotSent || state.bankLsb != NotSent;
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
			out.push_back(message); // (the synthesizer has its own things to set back)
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
				bool chorus;
				int type;
				if (GetEffectType(message, chorus, type) || GetVariation(message, chorus, type))
				{
					out.push_back(message);
				}
				else if ((data[3] == 0x30 || data[3] == 0x31) && data[5] == 0x02 && message.getSysExDataSize() >= 7)
				{
					// Drum Setup 1 or 2 (3n rr 02 level): for the parts whose mode is that
					// Drum Setup (2 or 3). A part that takes the Drum Setup later does not
					// get it: the songs set the modes of the parts first.
					bool used = false;
					for (int p = 0; p < NumChannels; p++)
					{
						if (m_partMode[p] == data[3] - 0x30 + 2 && m_partChannel[p] >= 0)
						{
							out.push_back(DrumLevelMessage(m_partChannel[p], data[4], data[6]));
							used = true;
						}
					}
					if (!used)
					{
						m_ignored++;
					}
				}
				else
				{
					m_ignored++;
				}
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
		Channel& state = m_channels[channel];
		state.program = message.getProgramChangeNumber();
		const int number = voiceNumber(state.bankMsb, state.bankLsb, state.program);
		state.megaVoice = !m_gs && IsMegaVoice(number) ? number : 0;
		out.push_back(Encode(select(channel)));
	}
	else if (message.isNoteOn() && !IsChannelPlayed(channel))
	{
		// no part receives the channel: its notes are not played
	}
	else if (message.isNoteOn() && m_channels[channel].megaVoice != 0 && !IsDrumChannel(channel))
	{
		// a Mega Voice: the noises are left out, the velocity becomes the loudness
		int velocity;
		Articulation articulation;
		if (GetMegaNote(m_channels[channel].megaVoice, message.getNoteNumber(), message.getVelocity(), velocity, articulation))
		{
			out.push_back(MidiMessage::noteOn(channel + 1, message.getNoteNumber(), (uint8)velocity));
		}
	}
	else
	{
		out.push_back(message);
	}
}
