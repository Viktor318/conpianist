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

// Makes the built-in synthesizer (SoundFontSynth) understand the songs of Yamaha
// instruments. Such a song chooses its voices by bank numbers a SoundFont does not have
// (panel voices, XG voices, drum kits of the piano), and tells by XG system exclusive
// messages which parts are drums and which parts are not played at all. The messages for
// the synthesizer go through Process, which
// - follows the bank, the program, the mode of the parts (voice or drums) and the
//   channels the parts receive;
// - gives a Selection instead of the bank and program messages: what was asked for, and
//   what to play instead where the SoundFont has no such sound (the nearest General MIDI
//   voice or drum kit); the synthesizer chooses by what the SoundFont loaded has;
// - leaves out the notes of the channels no part receives;
// - passes on the song start message and the XG messages that choose the type of the
//   reverb and of the chorus (see GetEffectType) and the type and the connection of the
//   Variation effect (see GetVariation), for the synthesizer to act on;
// - turns the XG messages that set the level of a drum note (Drum Setup) into a message of
//   its own for the channels of the parts that use that Drum Setup (see GetDrumLevel);
// - plays the Mega Voices as a voice without them can: with a Mega Voice (the guitars,
//   basses, strings, brass and choirs of the accompaniment) the velocity of a note is not
//   its loudness but the way it is played (open, muted, dead, slide ...), and the keys
//   from C6 are noises (strum, fret, breath). The noises are left out, and the velocity
//   becomes the loudness the way of playing has (see GetMegaNote).
// A General MIDI file (no bank messages) and a GS file (after the GS reset) are played
// as before.
//
// Not thread safe: the caller holds a lock.
class XgMapper
{
public:
	static const int NumChannels = 16;
	static const int NotSent = -1;

	// What a channel plays. Where the SoundFont has no (bank, program) asked for, the
	// next one of its kind is tried.
	struct Selection
	{
		enum Kind
		{
			kRaw = 0,      // the bank messages as they came (bankMsb, bankLsb), then the program:
			               // General MIDI, GS and what is not known
			kVoice = 1,    // a voice of a Yamaha instrument: bank 0, the program "first"
			kSfxVoice = 2, // an XG SFX voice: bank 64 and the program; bank 0, "first"
			kDrumKit = 3,  // a drum kit of a Yamaha instrument: bank 127 (the XG kits), the kit
			               // "first"; the percussion bank (128), the kit "second"; its kit 0
			kSfxKit = 4    // an SFX or percussion kit: bank 126 and the program; then as kDrumKit
		};
		int channel = 0;        // 0..15
		Kind kind = kRaw;
		bool drums = false;     // the channel plays drums
		// The bank numbers are those of a Yamaha instrument (they came, and not after a GS
		// Reset): the voice map of the SoundFont is asked first (see SoundFontMap).
		bool yamaha = false;
		int bankMsb = NotSent;  // as the messages came
		int bankLsb = NotSent;
		int program = 0;
		int first = 0;
		int second = 0;
	};
	// A Selection as a message (a system exclusive message of the program's own), so that
	// it is played in its place among the other messages.
	static MidiMessage Encode(const Selection& selection);
	static bool Decode(const MidiMessage& message, Selection& selection);

	// Sent before the setup of a song: the modes of the parts and the channels they
	// receive are the defaults again, and the bank numbers of the last song are forgotten
	// (what the channels play stays until they get a program).
	static MidiMessage SongStartMessage();
	static bool IsSongStart(const MidiMessage& message);
	// The level of a note of the drum kit of a channel (0..127, as the Level of the Drum
	// Setup of XG: the default of nearly every note is 127); false: another message.
	static MidiMessage DrumLevelMessage(int channel, int key, int level);
	static bool GetDrumLevel(const MidiMessage& message, int& channel, int& key, int& level);
	// An XG parameter change (not XG System On); with its address.
	static bool IsXgParameter(const MidiMessage& message);
	// The mode of a part set by an XG message (0: voice, other: drums); false: another message.
	static bool GetPartMode(const MidiMessage& message, int& part, int& mode);
	// The type of the reverb (chorus: false) or of the chorus (chorus: true) chosen by an
	// XG message: the two bytes of the type, 0x0100 is Hall 1, 0x4100 is Chorus 1 (the
	// first byte is the kind of the effect, see "Effect Type List" of the Data List of the
	// CSP-170); false: another message.
	static bool GetEffectType(const MidiMessage& message, bool& chorus, int& type);
	// What an XG message sets of the Variation effect: its type (connection: false; the
	// two bytes of the type as above, 0x0500 is Delay LCR) or its connection (connection:
	// true; value 1: a system effect, which the parts send to with CC 94, 0: an insertion
	// effect of one part); false: another message.
	static bool GetVariation(const MidiMessage& message, bool& connection, int& value);
	// A message that sets the instrument to its defaults (GM System On / Off, XG System On, GS Reset).
	static bool IsReset(const MidiMessage& message);

	// The way a note of a Mega Voice is played (by its velocity; "Mega Voice Map" of the
	// Data List of the CSP-170). Not used yet, only the loudness: for the day the
	// synthesizer can play them with other sounds (muted guitar, tremolo strings ...).
	enum Articulation
	{
		arNormal, arDead, arMute, arHammer, arSlide, arHarmonics, arSlap, arLegato, arSpiccato,
		arTremolo, arAttack,
		arEffect, // falls, scoops, shakes, glissandos, growl: played as a plain note
		arNoise   // a noise, not a note: not played
	};
	static const int FirstMegaNoiseKey = 96; // C6 (as Yamaha counts the octaves): from here noises
	static bool IsMegaVoice(int voiceNumber); // 0x00MMLLPP
	// A note of a Mega Voice: the velocity to play it with on a voice that is not a Mega
	// Voice, and the way it is played. false: not played (a noise), or not a Mega Voice.
	static bool GetMegaNote(int voiceNumber, int note, int velocity, int& playedVelocity, Articulation& articulation);

	// The keys of a drum kit below 35 are not the same in the kits of a Yamaha instrument
	// (XG) and in General MIDI / GS kits (above they are, in the acoustic kits): key 32 is
	// the sticks in XG and a click in GS, 33 a bass drum in XG and a metronome click in GS.
	// Gives the key of a GS kit (gsKit: its number, 40 is the brush kit) that has the sound
	// of this key of the Yamaha kit (yamahaKit: its program number; "Drum/SFX Kit List" of
	// the Data List of the CSP-170); -1: the GS kit has no such sound (the brush swirls, if
	// it is not the brush kit; noises). "gain": what to multiply the velocity with (a
	// brush tap played with a snare is softer). Used when the drum part of a song of a
	// Yamaha instrument is played with a kit of the percussion bank of the SoundFont.
	static int GsDrumKey(int key, int yamahaKit, int gsKit, float& gain);

	XgMapper() { Reset(); }
	void Reset();

	// A message for the synthesizer: what the synthesizer has to play instead is added to
	// "out" (channel messages, Selections, drum levels; the resets, the song start message
	// and the effect type messages as they are).
	void Process(const MidiMessage& message, std::vector<MidiMessage>& out);

	bool IsDrumChannel(int channel) const; // 0..15
	bool IsChannelPlayed(int channel) const;
	// The XG messages that were not used so far (for the log and the tests).
	int GetIgnoredCount() const { return m_ignored; }

private:
	struct Channel
	{
		int bankMsb = NotSent;
		int bankLsb = NotSent;
		int program = 0;
		int megaVoice = 0; // the Mega Voice the channel plays (its number), 0: none
	};
	Channel m_channels[NumChannels];
	int m_partMode[NumChannels];    // 0: voice, other: drums
	int m_partChannel[NumChannels]; // the channel the part receives; -1: none
	bool m_gs = false;              // after a GS Reset: the bank numbers are GS variations
	int m_ignored = 0;

	void resetParts();
	Selection select(int channel) const;
	// The parts were changed: the channels whose state is not what it was (given by the
	// two arrays) are set again.
	void partsChanged(const bool* wasDrums, const bool* wasPlayed, std::vector<MidiMessage>& out);
};
