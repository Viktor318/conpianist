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
#include "XgMapper.h"
#include "SoundFontMap.h"

struct tsf;

// The built-in synthesizer of the program: plays MIDI messages with the sounds of a
// SoundFont file (.sf2, .sf3), with the TinySoundFont2 library (Library/TinySoundFont: a
// continuation of TinySoundFont with the whole of SoundFont 2.01, see its
// TECHNICAL_DETAILS.md). It is a MIDI output like a MIDI device (see
// MidiDeviceConnector): 16 channels, channel 10 is the drums.
//
// The messages may come from any thread (Send); they are played by the audio thread, at
// the time they were sent (one block later, so their distance is kept inside a block
// too). The library itself is used by one thread at a time: by the audio thread, or by
// the thread that holds the lock (loading a SoundFont, a change of the sample rate).
//
// The library has the reverb and the chorus (by the sends of the channels, CC 91 and 93),
// the modulators of the SoundFont, the pedals (sustain, sostenuto, soft) and the
// controllers of General MIDI 1; not GM2, GS and XG. A channel has some reverb by
// default (DefaultReverbSend), so what sets none is not dry.
//
// The songs of Yamaha instruments (panel voices, XG voices and drum kits, drum parts on
// other channels than 10, parts that are not played) are understood by XgMapper, which
// every message goes through; the voice or the drum kit of a channel is chosen by what
// the SoundFont loaded has (see select). A SoundFont may have a voice map beside it
// (SoundFontMap, loaded with it): where the map has a line for the voice or the drum kit
// a song asks for, the preset is chosen by it; without a map file nothing changes.
//
// Of what a song of a Yamaha instrument sets beyond the voices, the synthesizer does this
// much (the library has no such controls of its own; they are turned into what it has):
// - the sound controllers of a channel: brightness and resonance (CC 74, 71) move the
//   filter of its voices, attack, decay and release time (CC 73, 75, 72) their volume
//   envelope, by the real-time generator offsets of SoundFont 2.01 (see setSoundController).
//   XG gives no units for them: they were measured on a CSP-170 (Tools/vezerlo_meres.py).
//   Brightness: 80 cents for a step. Attack: nothing below 64, above it the piano adds
//   time (the same to an organ and to strings), so the offset is worked out for each note
//   from the attack time of its zone (see attackOffset). Release: a curve (see
//   releaseTimecents; measured on one voice). The resonance of the piano is stronger than
//   here (+18 dB at 127) and does not make the voice quieter, but the filter of the
//   library lowers the level by half of the resonance, so a larger step would mostly turn
//   the voice down. Decay: not measured (the songs do not use it);
// - the type of the reverb and of the chorus (XG messages): the settings of the reverb and
//   of the chorus of the library that give what was measured on the piano for the type:
//   the decay time and the level of the reverb, the rate, the depth and the strength of
//   the chorus (see reverbSetting, chorusSetting; for this the reverb of the library was
//   given a wider range of decay times, see "ConPianist" in tsf.h). A SoundFont takes less
//   than half of the send of a channel at its highest; the chorus of the piano is much
//   stronger, and so are two of its rooms: the sends of the channels are raised for those
//   by an offset to the send of their voices (see setSends);
// - the Variation effect of XG, where the song makes it a reverb (a hall, room, stage or
//   plate type) and a system effect: what a part sends to it (CC 94) is added to what it
//   sends to the reverb (see reverbSend). It is not a second room: it sounds in the reverb
//   of the song. (A song of the piano gives many of its parts their room this way.) The
//   other types (the delays) are not done;
// - the level of a drum note (Drum Setup of XG, see XgMapper::GetDrumLevel): the velocity
//   of the note is multiplied by level / 127. The level of a SoundFont follows the square
//   of the velocity, which is the curve of the piano (measured: 40 * log10(level / 127)
//   dB). The velocity also chooses the sample and opens the filter, so the note may get
//   a little softer in tone too; and the default is taken as 127 for every note (on the
//   piano a few notes of seven kits have less). Set back also when the channel gets
//   another voice, as on the piano.
// They are set back by a reset and by the song start message, and kept (as the rest of the
// state of the channels) when another SoundFont is loaded. Not done: the EQ of the parts,
// the Variation and Insertion effects, the other settings of single drum notes (pan,
// tuning, effect sends).
//
// The gain suits the usual songs (a piano piece peaks at about -5 dBFS); a limiter after
// the library holds the peaks of the dense ones below full scale (see limit).
class SoundFontSynth : public AudioIODeviceCallback, private Thread
{
public:
	SoundFontSynth();
	~SoundFontSynth() override;

	static const int NumChannels = 16;
	static const int DrumChannel = 9;                // (channel 10, counted from 0)
	// The voices are set aside in advance (nothing is allocated while playing); a note
	// that would need more is not played.
	static const int MaxVoices = 256;
	static constexpr float GainDb = 1.0f;            // the dense pieces are held by the limiter
	static constexpr float LimiterThreshold = 0.891f; // -1 dBFS: no sample of the output is above it
	static constexpr float LimiterReleaseMs = 150.0f; // the time the gain needs to come back
	static const int DefaultReverbSend = 40;         // CC 91 of a channel that set none (as GM2 and XG do)
	// A step of a sound controller (64: no change, 0..127), see setSoundController
	static const int BrightnessCents = 80;           // CC 74: the cutoff of the filter (measured; 0: 5120 cents lower)
	static const int ResonanceCentibels = 2;         // CC 71: the resonance of the filter (see above)
	static const int DecayTimecents = 60;            // CC 75: the decay time (1200: twice as long; not measured)
	// CC 73 above 64 adds time to the attack: AttackExtraSeconds * ((value - 64) / 16) ^ AttackExtraPower
	// (measured, as the time the sound takes to reach 70% of its level: 41 ms more at 72,
	// 287 ms at 80, 1.8 s at 96, 3.4 s at 104, the same on two voices; the attack of a
	// SoundFont is a straight line, which reaches 70% at 0.7 of its time: 0.287 / 0.7)
	static constexpr double AttackExtraSeconds = 0.41;
	static constexpr double AttackExtraPower = 2.7;
	static constexpr double LongestAttackExtraSeconds = 6.0;
	static const int DefaultEffectType = -1;         // no type was chosen: the settings of the library
	// What the send to a Variation effect that is a reverb is worth as a send to the
	// reverb. Measured on the piano: the same hall as the Variation effect is 2.6 dB
	// below the reverb at the same send (and follows the send the same way).
	static constexpr double VariationReverbWeight = 0.75;
	// The send of a voice of the library (in 0.1%) at the highest value of the send of its
	// channel, as measured (JJazzLab SoundFont: raising it by 200 raised the reverb by 3.3 dB).
	static constexpr double SendUnitsAtFull = 470.0;
	// The offset to the send to the chorus at the highest value of CC 93: with it the send
	// is full (measured: a larger offset changes nothing). It grows with the square of the
	// value (the chorus of the piano is that much narrower at the low values).
	static constexpr double ChorusExtraUnits = 330.0;

	// Loads the SoundFont (it may take seconds, it can be called on a thread of its own),
	// and plays with it from then on; the programs and the controllers of the channels
	// are kept. false: the file cannot be read or it is not a SoundFont (the one loaded
	// before stays).
	bool Load(const File& file);
	bool IsLoaded() const { return m_loaded.load(); }
	File GetFile() const;
	// Loads the SoundFont on a thread of its own, if it is not the one loaded (or being
	// loaded) already. If it cannot be loaded, the other one is loaded instead (the one
	// that comes with the program), unless a SoundFont is loaded already. The last call counts.
	void LoadInBackground(const File& file, const File& fallback);
	bool IsLoading() const { return m_loading.load(); }

	// A MIDI message for the synthesizer, from any thread. Messages on channels, the
	// system exclusive messages that reset the instrument (GM, XG, GS), the XG parameter
	// changes XgMapper knows and its song start message are used.
	void Send(const MidiMessage& message);

	// Gets the sound the synthesizer plays (for recording it inside the program).
	class Listener
	{
	public:
		virtual ~Listener() = default;
		// (audio thread) a block that was played; both channels are there
		virtual void SynthAudioRendered(const float* left, const float* right, int numSamples) = 0;
		// (not the audio thread) the format of the output; the sound of a message is
		// played one block after the message was sent
		virtual void SynthAudioFormatChanged(double sampleRate, int blockSize) = 0;
	};
	// nullptr: none. When it returns, the listener set before is not called any more.
	void SetListener(Listener* listener);
	double GetSampleRate() const { return m_sampleRate; }
	int GetBlockSize() const { return m_bufferSamples; }

	// The lowest gain of the limiter since the last call (1: it did nothing); for the tests.
	float TakeLowestLimiterGain() { return m_limiterLowest.exchange(1.0f); }
	// What a channel (0..15) plays now: the bank and the number of the preset of the
	// SoundFont, and its name, "128:16 Power"; empty without a SoundFont (for the tests and the log).
	String GetPresetOf(int channel);
	// The voice map loaded with the SoundFont: "JJazzLab-SoundFont.map: 792 voices, 32 drum
	// kits, 15 kit layouts"; empty: none (for the tests and the log).
	String GetMapInfo();
	// The keys of the notes of the channel (0..15) are translated from a drum kit of a
	// Yamaha instrument to a General MIDI / GS kit now (for the tests).
	bool IsDrumKeyTranslated(int channel);
	// The types of the reverb and of the chorus chosen by the song (see
	// XgMapper::GetEffectType), DefaultEffectType: none (for the tests and the log).
	void GetEffectTypes(int& reverbType, int& chorusType);
	// The number of the voices sounding now (for the tests and the log).
	int GetActiveVoices() const { return m_activeVoices.load(); }

	// (audio thread; also called directly by the tests)
	void audioDeviceIOCallbackWithContext(const float* const* inputChannelData, int numInputChannels,
		float* const* outputChannelData, int numOutputChannels, int numSamples,
		const AudioIODeviceCallbackContext& context) override;
	void audioDeviceAboutToStart(AudioIODevice* device) override;
	void audioDeviceStopped() override;
	// The format of the output (called by audioDeviceAboutToStart, and by the tests).
	void Prepare(double sampleRate, int blockSize);

private:
	// What was set on a channel: sent again to a SoundFont that is loaded later.
	struct ChannelState
	{
		int program = 0;
		bool selected = false;          // "selection" is what the channel plays, not "program"
		XgMapper::Selection selection;
		int controllers[128];
		int pitchWheel = 8192;
		// The registered parameters the library knows (0: pitch bend range, 1: fine tuning,
		// 2: coarse tuning, 5: modulation depth range): the two bytes of their value, -1:
		// not set. Kept apart from "controllers": the data entry there is that of the last
		// parameter only, and a song deselects the parameter after setting it.
		static const int NumRegisteredParameters = 4;
		static int RegisteredParameterNumber(int index) { return index < 3 ? index : 5; }
		int registeredParameters[NumRegisteredParameters][2];
		int selectedParameter = -1;     // the index of the one the data entry sets, -1: none of them
		uint8 drumLevels[128];          // the levels of the drum notes (127: the default)
		ChannelState() { Reset(); }
		void Reset();
	};

	// The types of the effects, which all the channels share.
	struct EffectState
	{
		int reverbType = DefaultEffectType;
		int chorusType = DefaultEffectType;
		int variationType = 0x0500;     // (the defaults of XG: Delay LCR, an insertion effect)
		bool variationSystem = false;
		// The Variation effect is a reverb the parts send to.
		bool IsVariationReverb() const
		{
			const int kind = variationType >> 8;
			return variationSystem && ((kind >= 0x01 && kind <= 0x04) || (kind >= 0x10 && kind <= 0x13));
		}
	};
	// The parameter the data entry of a channel sets in the library (the last of CC 98 to
	// 101 it got): selected again after a sound controller, which is set by a
	// non-registered parameter of its own.
	// Also what the audio thread needs of the channel when a note starts: the attack time
	// controller, which is turned into an offset then (see attackOffset), and the levels
	// of the drum notes.
	struct ParameterSelection
	{
		enum Kind : uint8 { kNone, kRegistered, kNonRegistered };
		Kind kind = kNone;
		int8 numbers[4] = {-1, -1, -1, -1}; // the values of CC 98, 99, 100, 101; -1: not sent
		uint8 attack = 64;                  // the value of CC 73
		int attackData = 8192;              // the offset of the attack time the library has (as a data entry)
		uint8 reverbSend = DefaultReverbSend; // the value of CC 91
		uint8 variationSend = 0;              // the value of CC 94
		uint8 chorusSend = 0;                 // the value of CC 93
		int reverbExtra = 0;                  // the offsets the library has for the sends of the channel (see setSends)
		int chorusExtra = 0;
		uint8 drumLevels[128];              // see ChannelState
		ParameterSelection() { ResetDrumLevels(); }
		void ResetDrumLevels() { std::fill(std::begin(drumLevels), std::end(drumLevels), (uint8)127); }
		void Deselect() { kind = kNone; std::fill(std::begin(numbers), std::end(numbers), (int8)-1); }
	};

	tsf* m_synth = nullptr;            // guarded by m_lock
	// The voice map of the SoundFont loaded (nullptr: none); changed together with m_synth,
	// with m_lock held. (The one before is deleted outside the lock.)
	std::unique_ptr<const SoundFontMap> m_map;
	String m_mapInfo;                  // guarded by m_stateLock
	SpinLock m_lock;                   // the audio thread never waits for it (it plays silence)
	std::atomic<bool> m_loaded{false};
	std::atomic<int> m_activeVoices{0};
	File m_file;                       // guarded by m_stateLock
	File m_wanted, m_fallback;         // of LoadInBackground; guarded by m_stateLock
	std::atomic<bool> m_loading{false};
	CriticalSection m_stateLock;       // m_file, m_channels (never taken by the audio thread)
	ChannelState m_channels[NumChannels];
	EffectState m_effects;             // guarded by m_stateLock
	XgMapper m_mapper;                 // guarded by m_stateLock
	// The channels that play the drum kit of a Yamaha instrument with a General MIDI / GS
	// kit of the SoundFont (the keys of their notes are translated, see apply): the number
	// of the Yamaha kit, NoYamahaKit: the others. Used by the audio thread, or with m_lock held.
	static constexpr uint8 NoYamahaKit = 0xff;
	uint8 m_yamahaKits[NumChannels];
	ParameterSelection m_parameters[NumChannels]; // used by the audio thread, or with m_lock held
	EffectState m_playedEffects;       // the effects the library is set to (as m_parameters)
	std::vector<MidiMessage> m_mapped; // (of Send; guarded by m_stateLock)
	double m_sampleRate = 44100.0;
	MidiMessageCollector m_collector;  // the messages sent, with their times
	MidiBuffer m_blockMessages;
	HeapBlock<float> m_interleaved;    // a block of the library (left, right, left, ...)
	int m_bufferSamples = 0;
	Listener* m_listener = nullptr;    // guarded by m_listenerLock
	SpinLock m_listenerLock;           // held by the audio thread only while the listener is called
	HeapBlock<float> m_tap[2];         // the block for the listener when the output has not two channels
	float m_limiterGain = 1.0f;        // (audio thread) the gain of the limiter now, 1: it does nothing
	float m_limiterRelease = 0.0f;     // the part of the way back to 1 taken in a sample
	std::atomic<float> m_limiterLowest{1.0f};

	void tap(float* const* output, int usedChannels, int numSamples);

	void run() override;
	void apply(tsf* synth, const MidiMessage& message);
	static void select(tsf* synth, const SoundFontMap* map, const XgMapper::Selection& selection, uint8* yamahaKits);
	static void applyState(tsf* synth, const SoundFontMap* map, const ChannelState* channels, const EffectState& effects,
		uint8* yamahaKits, ParameterSelection* parameters);
	static bool isSoundController(int number) { return number >= 71 && number <= 75; }
	static void setSoundController(tsf* synth, int ch, int number, int value);
	static void setGeneratorOffset(tsf* synth, int ch, int generator, int data);
	static int releaseTimecents(int value);
	static int attackOffset(tsf* synth, int ch, int key, int velocity, int value);
	static int reverbSend(const EffectState& effects, const ParameterSelection& parameter);
	struct ReverbSetting { int type; float roomSize, damping, wet, sendBoost; };
	struct ChorusSetting { int type; float depth, rate, wet; };
	static const ReverbSetting& reverbSetting(int type);
	static const ChorusSetting& chorusSetting(int type);
	static void setSends(tsf* synth, int ch, const EffectState& effects, ParameterSelection& parameter, bool force = false);
	static void selectParameter(tsf* synth, int ch, const ParameterSelection& parameter);
	static void setReverb(tsf* synth, int type);
	static void setChorus(tsf* synth, int type);
	void remember(const MidiMessage& message);
	void renderPart(float* const* output, int numOutputChannels, int start, int count);
	void limit(float* interleaved, int numSamples);
};
