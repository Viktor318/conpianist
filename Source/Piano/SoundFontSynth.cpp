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

#include "SoundFontSynth.h"

// The TinySoundFont library is compiled in SoundFontLibrary.cpp; only its functions are
// declared here.
#define TSF_NO_STDIO
#include "../../Library/TinySoundFont/tsf.h"

// (in SoundFontLibrary.cpp)
bool SoundFontLibraryAttackSeconds(tsf* f, int channel, int key, int velocity, float* shortest, float* longest);

void SoundFontSynth::ChannelState::Reset()
{
	program = 0;
	selected = false;
	pitchWheel = 8192;
	for (int& value : controllers)
	{
		value = -1; // not set
	}
	for (auto& parameter : registeredParameters)
	{
		parameter[0] = parameter[1] = -1;
	}
	selectedParameter = -1;
	std::fill(std::begin(drumLevels), std::end(drumLevels), (uint8)127);
}

SoundFontSynth::SoundFontSynth() : Thread("SoundFont loader")
{
	std::fill(std::begin(m_yamahaKits), std::end(m_yamahaKits), NoYamahaKit);
	Prepare(m_sampleRate, 512);
}

SoundFontSynth::~SoundFontSynth()
{
	stopThread(30000); // (a SoundFont being loaded is loaded to the end)
	const SpinLock::ScopedLockType lock(m_lock);
	if (m_synth != nullptr)
	{
		tsf_close(m_synth);
		m_synth = nullptr;
	}
}

File SoundFontSynth::GetFile() const
{
	const ScopedLock stateLock(m_stateLock);
	return m_file;
}

bool SoundFontSynth::Load(const File& file)
{
	MemoryBlock data;
	if (!file.loadFileAsData(data) || data.getSize() < 12)
	{
		return false;
	}
	tsf* synth = tsf_load_memory(data.getData(), (int)data.getSize());
	data.reset();
	if (synth == nullptr)
	{
		return false;
	}
	if (!tsf_set_max_voices(synth, MaxVoices))
	{
		tsf_close(synth);
		return false;
	}

	// the voice map of the SoundFont, if it has one
	std::unique_ptr<const SoundFontMap> map;
	String mapInfo;
	{
		const File mapFile = SoundFontMap::FileFor(file);
		if (mapFile.existsAsFile())
		{
			auto loaded = std::make_unique<SoundFontMap>();
			StringArray messages;
			const bool ok = loaded->Load(mapFile, messages);
			for (const String& message : messages)
			{
				Logger::writeToLog("Voice map " + mapFile.getFileName() + ": " + message);
			}
			if (ok)
			{
				if (loaded->GetSoundFontSize() >= 0 && loaded->GetSoundFontSize() != file.getSize())
				{
					Logger::writeToLog("Voice map " + mapFile.getFileName() + ": made for a SoundFont of " +
						String(loaded->GetSoundFontSize()) + " bytes, this one has " + String(file.getSize()) + " (used anyway)");
				}
				mapInfo = mapFile.getFileName() + ": " + String(loaded->GetNumVoices()) + " voices, " +
					String(loaded->GetNumKits()) + " drum kits, " + String(loaded->GetNumKitLayouts()) + " kit layouts";
				Logger::writeToLog("Voice map " + mapInfo);
				map = std::move(loaded);
			}
			else
			{
				Logger::writeToLog("Voice map " + mapFile.getFileName() + ": nothing in it can be used");
			}
		}
	}

	tsf* old = nullptr;
	{
		const ScopedLock stateLock(m_stateLock);
		// set up like the one in use, before the audio thread gets it
		tsf_set_output(synth, TSF_STEREO_INTERLEAVED, (int)m_sampleRate, GainDb);
		uint8 yamahaKits[NumChannels];
		ParameterSelection parameters[NumChannels];
		applyState(synth, map.get(), m_channels, m_effects, yamahaKits, parameters);
		{
			const SpinLock::ScopedLockType lock(m_lock);
			old = m_synth;
			m_synth = synth;
			std::swap(m_map, map); // ("map" is the one before from here: deleted when it goes out of scope)
			std::copy(std::begin(yamahaKits), std::end(yamahaKits), std::begin(m_yamahaKits));
			std::copy(std::begin(parameters), std::end(parameters), std::begin(m_parameters));
			m_playedEffects = m_effects;
		}
		m_mapInfo = mapInfo;
		m_file = file;
		m_loaded = true;
	}
	if (old != nullptr)
	{
		tsf_close(old);
	}
	return true;
}

void SoundFontSynth::LoadInBackground(const File& file, const File& fallback)
{
	{
		const ScopedLock stateLock(m_stateLock);
		if (file == m_wanted || (!m_loading && m_loaded && file == m_file))
		{
			return;
		}
		m_wanted = file;
		m_fallback = fallback;
		m_loading = true;
	}
	startThread(); // (if it is running, it takes the new file when it has finished)
}

void SoundFontSynth::run()
{
	for (;;)
	{
		File file, fallback;
		{
			const ScopedLock stateLock(m_stateLock);
			file = m_wanted;
			fallback = m_fallback;
		}
		const double start = Time::getMillisecondCounterHiRes();
		bool ok = Load(file);
		Logger::writeToLog("SoundFont " + file.getFileName() + (ok ? ": loaded in " +
			String(roundToInt(Time::getMillisecondCounterHiRes() - start)) + " ms" : ": cannot be loaded"));
		if (!ok && !m_loaded && fallback != File() && fallback != file)
		{
			ok = Load(fallback);
			Logger::writeToLog("SoundFont " + fallback.getFileName() + (ok ? ": loaded instead" : ": cannot be loaded"));
		}
		const ScopedLock stateLock(m_stateLock);
		if (file == m_wanted)
		{
			m_wanted = File();
			m_loading = false;
			return;
		}
	}
}

void SoundFontSynth::Prepare(double sampleRate, int blockSize)
{
	const ScopedLock stateLock(m_stateLock);
	const SpinLock::ScopedLockType lock(m_lock);
	m_sampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
	m_bufferSamples = jmax(blockSize, 64);
	m_limiterGain = 1.0f;
	m_limiterRelease = 1.0f - std::exp(-1.0f / (LimiterReleaseMs * 0.001f * (float)m_sampleRate));
	m_interleaved.allocate((size_t)m_bufferSamples * 2, true);
	{
		const SpinLock::ScopedLockType listenerLock(m_listenerLock);
		m_tap[0].allocate((size_t)m_bufferSamples, true);
		m_tap[1].allocate((size_t)m_bufferSamples, true);
	}
	m_collector.reset(m_sampleRate);
	m_blockMessages.ensureSize(4096);
	if (m_synth != nullptr)
	{
		// (the voices sounding are of the old rate: they are stopped)
		tsf_reset(m_synth);
		tsf_set_output(m_synth, TSF_STEREO_INTERLEAVED, (int)m_sampleRate, GainDb);
		applyState(m_synth, m_map.get(), m_channels, m_effects, m_yamahaKits, m_parameters);
		m_playedEffects = m_effects;
	}
	if (m_listener != nullptr) // (set and read on this side by the same threads: see SetListener)
	{
		m_listener->SynthAudioFormatChanged(m_sampleRate, m_bufferSamples);
	}
}

void SoundFontSynth::SetListener(Listener* listener)
{
	const ScopedLock stateLock(m_stateLock);
	{
		const SpinLock::ScopedLockType listenerLock(m_listenerLock);
		m_listener = listener;
	}
	if (listener != nullptr)
	{
		listener->SynthAudioFormatChanged(m_sampleRate, m_bufferSamples);
	}
}

// (audio thread) the block that was played, for the listener: the output itself if it has
// two channels, else a copy (silence if nothing was played).
void SoundFontSynth::tap(float* const* output, int usedChannels, int numSamples)
{
	const SpinLock::ScopedLockType listenerLock(m_listenerLock);
	if (m_listener == nullptr)
	{
		return;
	}
	if (usedChannels == 2)
	{
		m_listener->SynthAudioRendered(output[0], output[1], numSamples);
		return;
	}
	for (int done = 0; done < numSamples; )
	{
		const int part = jmin(numSamples - done, m_bufferSamples);
		for (int ch = 0; ch < 2; ch++)
		{
			if (usedChannels == 1)
			{
				FloatVectorOperations::copy(m_tap[ch], output[0] + done, part);
			}
			else
			{
				FloatVectorOperations::clear(m_tap[ch], part);
			}
		}
		m_listener->SynthAudioRendered(m_tap[0], m_tap[1], part);
		done += part;
	}
}

void SoundFontSynth::audioDeviceAboutToStart(AudioIODevice* device)
{
	Prepare(device->getCurrentSampleRate(), device->getCurrentBufferSizeSamples());
}

void SoundFontSynth::audioDeviceStopped()
{
}

void SoundFontSynth::Send(const MidiMessage& message)
{
	if (message.getChannel() == 0 && !message.isSysEx())
	{
		return;
	}
	// (the lock is held until the messages are in the queue: they get there in the order
	// they were sent in, also when they come from two threads)
	const ScopedLock stateLock(m_stateLock);
	m_mapped.clear();
	m_mapper.Process(message, m_mapped);
	const double now = Time::getMillisecondCounterHiRes() * 0.001;
	for (MidiMessage& mapped : m_mapped)
	{
		if (XgMapper::IsReset(mapped))
		{
			// GM System On / Off, XG System On, GS Reset: the instrument is set to its defaults
			for (ChannelState& channel : m_channels)
			{
				channel.Reset();
			}
			m_effects = {};
		}
		else
		{
			remember(mapped);
		}
		mapped.setTimeStamp(now);
		m_collector.addMessageToQueue(mapped);
	}
}

String SoundFontSynth::GetPresetOf(int channel)
{
	const SpinLock::ScopedLockType lock(m_lock);
	const int index = m_synth != nullptr ? tsf_channel_get_preset_index(m_synth, channel) : -1;
	if (index < 0)
	{
		return String();
	}
	return String(tsf_get_presetbank(m_synth, index)) + ":" + String(tsf_get_presetnumber(m_synth, index)) + " " +
		String(tsf_get_presetname(m_synth, index));
}

String SoundFontSynth::GetMapInfo()
{
	const ScopedLock stateLock(m_stateLock);
	return m_mapInfo;
}

void SoundFontSynth::GetEffectTypes(int& reverbType, int& chorusType)
{
	const ScopedLock stateLock(m_stateLock);
	reverbType = m_effects.reverbType;
	chorusType = m_effects.chorusType;
}

bool SoundFontSynth::IsDrumKeyTranslated(int channel)
{
	const SpinLock::ScopedLockType lock(m_lock);
	return channel >= 0 && channel < NumChannels && m_yamahaKits[channel] != NoYamahaKit;
}

void SoundFontSynth::remember(const MidiMessage& message)
{
	XgMapper::Selection selection;
	if (XgMapper::Decode(message, selection))
	{
		ChannelState& selected = m_channels[selection.channel];
		selected.selected = true;
		selected.selection = selection;
		// (another voice, or the same again: the levels of the drum notes are the defaults)
		std::fill(std::begin(selected.drumLevels), std::end(selected.drumLevels), (uint8)127);
		return;
	}
	bool chorus;
	int type;
	if (XgMapper::GetEffectType(message, chorus, type))
	{
		(chorus ? m_effects.chorusType : m_effects.reverbType) = type;
		return;
	}
	bool connection;
	if (XgMapper::GetVariation(message, connection, type))
	{
		if (connection)
		{
			m_effects.variationSystem = type == 1;
		}
		else
		{
			m_effects.variationType = type;
		}
		return;
	}
	int drumChannel, drumKey, drumLevel;
	if (XgMapper::GetDrumLevel(message, drumChannel, drumKey, drumLevel))
	{
		m_channels[drumChannel].drumLevels[drumKey] = (uint8)drumLevel;
		return;
	}
	if (XgMapper::IsSongStart(message))
	{
		// what a song sets for itself only (see apply)
		for (ChannelState& channel : m_channels)
		{
			for (int number = 71; number <= 75; number++)
			{
				channel.controllers[number] = -1;
			}
			std::fill(std::begin(channel.drumLevels), std::end(channel.drumLevels), (uint8)127);
		}
		m_effects = {};
		return;
	}
	if (message.getChannel() < 1 || message.getChannel() > NumChannels)
	{
		return;
	}
	ChannelState& channel = m_channels[message.getChannel() - 1];
	if (message.isProgramChange())
	{
		// (XgMapper gives a Selection instead; kept for a message that comes another way)
		channel.program = message.getProgramChangeNumber();
		channel.selected = false;
	}
	else if (message.isController())
	{
		const int number = message.getControllerNumber();
		if (number == 121)
		{
			// Reset All Controllers (as the library does it, by RP-015): the program, the
			// bank, the volume, the pan, the effect sends, the sound controllers and what
			// was set by RPN stay; the wheels, the expression and the pedals are reset
			for (int reset : {1, 2, 4, 11, 64, 65, 66, 67, 68, 69, 98, 99, 100, 101})
			{
				channel.controllers[reset] = -1;
			}
			channel.pitchWheel = 8192;
			channel.selectedParameter = -1;
		}
		else if (number < 120 && number != 64 && number != 66 && number != 67 && number != 69 && number != 96 && number != 97)
		{
			// (not the channel mode messages, the pedals that are down for a while only,
			// and the steps of a value)
			channel.controllers[number] = message.getControllerValue();
			if (number == 100 || number == 101)
			{
				// (as the library: the half that was not sent yet counts as 0)
				const int parameter = (jmax(0, channel.controllers[101]) << 7) | jmax(0, channel.controllers[100]);
				channel.selectedParameter = -1;
				for (int i = 0; i < ChannelState::NumRegisteredParameters; i++)
				{
					if (ChannelState::RegisteredParameterNumber(i) == parameter)
					{
						channel.selectedParameter = i;
					}
				}
			}
			else if (number == 98 || number == 99)
			{
				channel.selectedParameter = -1; // a non-registered parameter
			}
			else if (number == 6 && channel.selectedParameter >= 0)
			{
				// (the first byte of a value clears the second, as in the library)
				channel.registeredParameters[channel.selectedParameter][0] = message.getControllerValue();
				channel.registeredParameters[channel.selectedParameter][1] = -1;
			}
			else if (number == 38 && channel.selectedParameter >= 0)
			{
				channel.registeredParameters[channel.selectedParameter][1] = message.getControllerValue();
			}
		}
	}
	else if (message.isPitchWheel())
	{
		channel.pitchWheel = message.getPitchWheelValue();
	}
}

void SoundFontSynth::applyState(tsf* synth, const SoundFontMap* map, const ChannelState* channels, const EffectState& effects,
	uint8* yamahaKits, ParameterSelection* parameters)
{
	setReverb(synth, effects.reverbType);
	setChorus(synth, effects.chorusType);
	// in the order that gives the same result as the messages gave: the bank before the
	// program, then the registered parameters, then the rest
	static const int first[] = {0, 32};
	for (int ch = 0; ch < NumChannels; ch++)
	{
		const ChannelState& channel = channels[ch];
		tsf_channel_midi_control(synth, ch, 121, 0);
		for (int number : first)
		{
			if (channel.controllers[number] >= 0)
			{
				tsf_channel_midi_control(synth, ch, number, channel.controllers[number]);
			}
			if (number == 32)
			{
				yamahaKits[ch] = NoYamahaKit;
				if (channel.selected)
				{
					select(synth, map, channel.selection, yamahaKits);
				}
				else
				{
					tsf_channel_set_presetnumber(synth, ch, channel.program, ch == DrumChannel);
				}
			}
		}
		// the sound controllers (they are set by non-registered parameters: before the
		// registered ones, so that the parameter the channel had selected is the last one)
		bool parameterSent = false;
		for (int number = 71; number <= 75; number++)
		{
			if (channel.controllers[number] >= 0)
			{
				setSoundController(synth, ch, number, channel.controllers[number]);
				parameterSent = true;
			}
		}
		// The registered parameters, each with its own number: the data entry the channel
		// had last is not enough, a song deselects the parameter after setting it (the
		// pitch bend range of a part would be lost, and its bends would sound out of tune).
		for (int i = 0; i < ChannelState::NumRegisteredParameters; i++)
		{
			const int* value = channel.registeredParameters[i];
			if (value[0] < 0 && value[1] < 0)
			{
				continue;
			}
			tsf_channel_midi_control(synth, ch, 101, 0);
			tsf_channel_midi_control(synth, ch, 100, ChannelState::RegisteredParameterNumber(i));
			if (value[0] >= 0)
			{
				tsf_channel_midi_control(synth, ch, 6, value[0]);
			}
			if (value[1] >= 0)
			{
				tsf_channel_midi_control(synth, ch, 38, value[1]);
			}
			parameterSent = true;
		}
		// then the parameter the channel had selected, or none
		parameters[ch] = {};
		if (channel.controllers[73] >= 0)
		{
			parameters[ch].attack = (uint8)channel.controllers[73]; // (the offset is set by the next note)
		}
		std::copy(std::begin(channel.drumLevels), std::end(channel.drumLevels), std::begin(parameters[ch].drumLevels));
		if (channel.selectedParameter >= 0)
		{
			parameters[ch].kind = ParameterSelection::kRegistered;
			parameters[ch].numbers[3] = 0;
			parameters[ch].numbers[2] = (int8)ChannelState::RegisteredParameterNumber(channel.selectedParameter);
		}
		if (channel.selectedParameter >= 0 || parameterSent)
		{
			selectParameter(synth, ch, parameters[ch]);
		}
		for (int number = 1; number < 120; number++)
		{
			if (number == 6 || number == 32 || number == 38 || (number >= 98 && number <= 101))
			{
				continue; // (sent above; a non-registered parameter cannot be sent again: its value is not known)
			}
			const int value = channel.controllers[number] >= 0 ? channel.controllers[number] :
				number == 91 ? DefaultReverbSend : -1;
			if (value >= 0)
			{
				tsf_channel_midi_control(synth, ch, number, value);
			}
		}
		// the send to the reverb, with what goes to a Variation effect that is a reverb
		parameters[ch].reverbSend = (uint8)(channel.controllers[91] >= 0 ? channel.controllers[91] : DefaultReverbSend);
		parameters[ch].variationSend = (uint8)jmax(0, channel.controllers[94]);
		parameters[ch].chorusSend = (uint8)jmax(0, channel.controllers[93]);
		setSends(synth, ch, effects, parameters[ch], true);
		tsf_channel_set_pitchwheel(synth, ch, channel.pitchWheel);
	}
}

// Sets what a channel plays: by the voice map of the SoundFont (map; nullptr: none) where
// it has a line for what was asked for, else by what the SoundFont has (see
// XgMapper::Selection). yamahaKits: see m_yamahaKits.
void SoundFontSynth::select(tsf* synth, const SoundFontMap* map, const XgMapper::Selection& selection, uint8* yamahaKits)
{
	const int ch = selection.channel;
	yamahaKits[ch] = NoYamahaKit;
	// (the bank of the channel is set anew every time: what an earlier selection left
	// there must not count)
	tsf_channel_set_bank(synth, ch, 0);
	const bool kit = selection.kind == XgMapper::Selection::kDrumKit || selection.kind == XgMapper::Selection::kSfxKit;
	if (map != nullptr && selection.yamaha && (kit || !selection.drums))
	{
		const int number = (jmax(0, selection.bankMsb) << 16) | (jmax(0, selection.bankLsb) << 8) | selection.program;
		SoundFontMap::Target target;
		if ((kit ? map->FindKit(number, target) : map->FindVoice(number, target)) &&
			tsf_channel_set_bank_preset(synth, ch, target.bank, target.program))
		{
			// (the keys of a kit laid out as General MIDI / GS kits are translated, see below)
			if (selection.kind == XgMapper::Selection::kDrumKit &&
				map->GetKitLayout(target.bank, target.program) == SoundFontMap::kGs)
			{
				yamahaKits[ch] = (uint8)selection.program;
			}
			return;
		}
		// (no line for it, or the SoundFont has no such preset: the built-in rules)
	}
	switch (selection.kind)
	{
		case XgMapper::Selection::kVoice:
			if (tsf_channel_set_bank_preset(synth, ch, 0, selection.first))
			{
				return;
			}
			break;
		case XgMapper::Selection::kSfxVoice:
			if (tsf_channel_set_bank_preset(synth, ch, 64, selection.program) ||
				tsf_channel_set_bank_preset(synth, ch, 0, selection.first))
			{
				return;
			}
			break;
		case XgMapper::Selection::kDrumKit:
		case XgMapper::Selection::kSfxKit:
			if (tsf_channel_set_bank_preset(synth, ch, selection.kind == XgMapper::Selection::kDrumKit ? 127 : 126,
					selection.kind == XgMapper::Selection::kDrumKit ? selection.first : selection.program))
			{
				return; // a kit with the keys of XG
			}
			if (tsf_channel_set_bank_preset(synth, ch, 128, selection.second) ||
				tsf_channel_set_bank_preset(synth, ch, 128, 0))
			{
				// A General MIDI / GS kit instead of the drum kit of the Yamaha instrument:
				// the keys below 35 are to be translated (see apply). Not for an SFX kit:
				// its keys are others anyway; and not if the voice map says the kit has the
				// keys of a Yamaha kit.
				if (selection.kind == XgMapper::Selection::kDrumKit && (map == nullptr ||
					map->GetKitLayout(128, tsf_channel_get_preset_number(synth, ch)) == SoundFontMap::kGs))
				{
					yamahaKits[ch] = (uint8)selection.program;
				}
				return;
			}
			tsf_channel_set_presetnumber(synth, ch, 0, 1);
			return;
		case XgMapper::Selection::kRaw:
			if (selection.bankMsb != XgMapper::NotSent)
			{
				tsf_channel_midi_control(synth, ch, 0, selection.bankMsb);
			}
			if (selection.bankLsb != XgMapper::NotSent)
			{
				tsf_channel_midi_control(synth, ch, 32, selection.bankLsb);
			}
			break;
	}
	tsf_channel_set_presetnumber(synth, ch, selection.program, selection.drums);
}

// A sound controller of a channel (CC 71 to 75; 64: no change), as an offset to a
// generator of the voices of the channel, which the library takes by the non-registered
// parameters of SoundFont 2.01 (9.6: NRPN MSB 120, LSB the generator; the data entry is
// 8192 + the offset, in units of 1, 2 or 4 of the unit of the generator). It works on the
// notes that sound too. The data entry of the channel belongs to this parameter
// afterwards: the caller selects the one the channel had (selectParameter).
void SoundFontSynth::setSoundController(tsf* synth, int ch, int number, int value)
{
	value = jlimit(0, 127, value);
	int generator, offset; // (the offset in the units of the data entry)
	switch (number)
	{
		case 71: generator = 9; offset = (value - 64) * ResonanceCentibels; break;     // initialFilterQ (centibels)
		case 72: generator = 38; offset = releaseTimecents(value) / 4; break;          // releaseVolEnv (timecents / 4)
		case 73: generator = 34; offset = 0; break;                                    // attackVolEnv: set when a note starts
		case 74: generator = 8; offset = (value - 64) * BrightnessCents / 2; break;    // initialFilterFc (cents / 2)
		case 75: generator = 36; offset = (value - 64) * DecayTimecents / 4; break;    // decayVolEnv
		default: return;
	}
	setGeneratorOffset(synth, ch, generator, jlimit(0, 16383, 8192 + offset));
}

// The change of the release time for a value of CC 72, in timecents (1200: twice as long),
// by the curve of the piano: nothing between 64 and 88, about twice as long for every 8
// steps above that, and steeply shorter below 64 (at 16 the sound is cut at once).
int SoundFontSynth::releaseTimecents(int value)
{
	static const int points[][2] = {{0, -12000}, {16, -12000}, {32, -7080}, {48, -2746}, {56, -844}, {64, 0}, {88, 0},
		{96, 1254}, {104, 2212}, {112, 3344}, {120, 4332}, {127, 4547}};
	for (size_t i = 1; i < sizeof(points) / sizeof(points[0]); i++)
	{
		if (value <= points[i][0])
		{
			const int* low = points[i - 1];
			return low[1] + (points[i][1] - low[1]) * (value - low[0]) / (points[i][0] - low[0]);
		}
	}
	return 4547;
}

// The offset of the attack time (as a data entry) for a note of a channel whose CC 73 is
// above 64: the piano adds time to the attack, the offset of the library multiplies it,
// so it is worked out from the attack time of the zone the note sounds (the shortest one
// if it has layers: those with a longer attack get slower than on the piano).
int SoundFontSynth::attackOffset(tsf* synth, int ch, int key, int velocity, int value)
{
	float shortest = 0.0f, longest = 0.0f;
	if (value <= 64 || !SoundFontLibraryAttackSeconds(synth, ch, key, velocity, &shortest, &longest))
	{
		return 8192;
	}
	const double base = jmax(0.001, (double)shortest);
	const double extra = jmin(LongestAttackExtraSeconds, AttackExtraSeconds * std::pow((value - 64) / 16.0, AttackExtraPower));
	return jlimit(0, 16383, 8192 + roundToInt(1200.0 * std::log2((base + extra) / base) / 4.0));
}

// The send of a channel to the reverb of the library (0..127): its send to the reverb, and
// its send to the Variation effect where that is a reverb too. The two are taken as two
// rooms that sound together: their powers are added.
int SoundFontSynth::reverbSend(const EffectState& effects, const ParameterSelection& parameter)
{
	if (!effects.IsVariationReverb() || parameter.variationSend == 0)
	{
		return parameter.reverbSend;
	}
	const double variation = parameter.variationSend * VariationReverbWeight;
	return jmin(127, roundToInt(std::sqrt((double)parameter.reverbSend * parameter.reverbSend + variation * variation)));
}

// An offset to a generator of the voices of a channel (see setSoundController).
void SoundFontSynth::setGeneratorOffset(tsf* synth, int ch, int generator, int data)
{
	tsf_channel_midi_control(synth, ch, 99, 120);
	tsf_channel_midi_control(synth, ch, 98, generator);
	tsf_channel_midi_control(synth, ch, 38, data & 0x7f);
	tsf_channel_midi_control(synth, ch, 6, data >> 7); // (the offset is taken with this byte)
}

// Selects the parameter for the data entry of the channel in the library; none: a
// non-registered parameter the library does not have, which leaves it as a channel that
// never had a parameter selected (a data entry changes nothing).
void SoundFontSynth::selectParameter(tsf* synth, int ch, const ParameterSelection& parameter)
{
	if (parameter.kind == ParameterSelection::kNone)
	{
		tsf_channel_midi_control(synth, ch, 99, 0);
		return;
	}
	const int first = parameter.kind == ParameterSelection::kRegistered ? 101 : 99;
	for (int number : {first, first - 1})
	{
		if (parameter.numbers[number - 98] >= 0)
		{
			tsf_channel_midi_control(synth, ch, number, parameter.numbers[number - 98]);
		}
	}
}

// The settings of the reverb of the library for a type of the reverb of XG: the room size
// (which gives the decay time), the damping and the level were chosen so that the decay
// time and the energy of the reverb after a short note are those measured on a CSP-170
// for the type (Tools/vezerlo_meres.py; the library was measured the same way). The level
// cannot go above 1: for the two short rooms with a loud reverb the sends of the channels
// are raised too (sendBoost, see setSends). The types that were not measured get the
// settings of their kind (the first byte); no type chosen, or one that is not known:
// Hall 1, the default of XG.
const SoundFontSynth::ReverbSetting& SoundFontSynth::reverbSetting(int type)
{
	static const ReverbSetting settings[] =
	{
		//                                      on the piano: decay time, energy
		{0x0100, 0.80f, 0.30f, 0.38f, 1.0f},   // Hall 1      1.8 s  -20 dB
		{0x0101, 0.95f, 0.30f, 0.57f, 1.0f},   //             2.5 s  -14 dB
		{0x0111, 0.955f, 0.30f, 0.44f, 1.0f},  //             2.6 s  -16 dB
		{0x0120, 0.955f, 0.30f, 0.54f, 1.0f},  //             2.6 s  -14 dB
		{0x0121, 0.88f, 0.30f, 0.45f, 1.0f},   //             2.1 s  -17 dB
		{0x0200, 0.00f, 0.30f, 0.79f, 1.0f},   // Room 1      0.5 s  -25 dB
		{0x0214, 0.02f, 0.30f, 1.00f, 1.68f},  //             0.6 s  -19 dB
		{0x0220, 0.67f, 0.30f, 0.73f, 1.0f},   //             1.3 s  -17 dB
		{0x0221, 0.31f, 0.30f, 1.00f, 2.0f},   //             0.8 s  -14 dB
		{0x0300, 0.80f, 0.30f, 0.63f, 1.0f},   // Stage 1     1.8 s  -16 dB
		{0x0400, 0.935f, 0.10f, 0.32f, 1.0f},  // Plate       2.4 s  -19 dB
	};
	static const ReverbSetting kinds[] =
	{
		{0x00, 0.80f, 0.30f, 0.00f, 1.0f},  // no effect
		{0x01, 0.88f, 0.30f, 0.45f, 1.0f},  // hall (as 0121, the one the songs use most)
		{0x02, 0.40f, 0.30f, 0.80f, 1.0f},  // room
		{0x03, 0.80f, 0.30f, 0.63f, 1.0f},  // stage
		{0x04, 0.935f, 0.10f, 0.32f, 1.0f}, // plate
		{0x10, 0.50f, 0.15f, 0.50f, 1.0f},  // white room (the four below were not measured)
		{0x11, 0.97f, 0.30f, 0.50f, 1.0f},  // tunnel
		{0x12, 1.00f, 0.35f, 0.50f, 1.0f},  // canyon
		{0x13, 0.30f, 0.50f, 0.50f, 1.0f},  // basement
	};
	for (const ReverbSetting& setting : settings)
	{
		if (setting.type == type)
		{
			return setting;
		}
	}
	if (type >= 0)
	{
		for (const ReverbSetting& kind : kinds)
		{
			if (kind.type == (type >> 8))
			{
				return kind;
			}
		}
	}
	return settings[0];
}

// The reverb stays switched on also for "no effect" (its memory would be freed, and
// allocated again by the audio thread).
void SoundFontSynth::setReverb(tsf* synth, int type)
{
	const ReverbSetting& setting = reverbSetting(type);
	tsf_set_reverb(synth, 1, setting.roomSize, setting.damping, 1.0f, setting.wet);
}

// The settings of the chorus of the library for a type of the chorus of XG (as
// reverbSetting): the rate is the one measured on the piano (the rate of the beating of a
// held note), the depth gives the spread of the pitch measured there. The level is the
// highest one, and the sends of the channels are raised (see setSends): the chorus of the
// piano makes a note 3..4 dB louder and its beating 6..10 dB deep, the library gets to
// about 1..2 dB and 5 dB.
const SoundFontSynth::ChorusSetting& SoundFontSynth::chorusSetting(int type)
{
	static const ChorusSetting settings[] =
	{
		//                               on the piano: rate, spread of the pitch
		{0x4100, 0.74f, 0.25f, 1.0f},  // Chorus 1     0.25 Hz  7 cents
		{0x4111, 0.29f, 0.28f, 1.0f},  //              0.28 Hz  3 cents
		{0x4200, 1.00f, 0.25f, 1.0f},  // Celeste 1    0.25 Hz  10 cents
		{0x4208, 0.46f, 0.34f, 1.0f},  //              0.34 Hz  6 cents
		{0x4210, 0.53f, 0.42f, 1.0f},  //              0.42 Hz  8 cents
		{0x4211, 0.13f, 0.38f, 1.0f},  //              0.38 Hz  2 cents (the one the songs use most)
		{0x4300, 0.26f, 0.30f, 1.0f},  // Flanger 1    0.3 or 0.6 Hz  3 cents
		{0x4410, 0.38f, 0.25f, 1.0f},  // Symphonic    0.25 Hz  4 cents
		{0x5700, 0.18f, 0.68f, 1.0f},  // Ens. Detune  0.68 Hz  5 cents
		{0x5710, 0.09f, 0.68f, 1.0f},  //              0.68 Hz  2 cents
	};
	static const ChorusSetting kinds[] =
	{
		{0x00, 0.50f, 0.40f, 0.0f},  // no effect
		{0x41, 0.74f, 0.25f, 1.0f},  // chorus (as 4100)
		{0x42, 0.13f, 0.38f, 1.0f},  // celeste (as 4211)
		{0x43, 0.26f, 0.30f, 1.0f},  // flanger
		{0x44, 0.38f, 0.25f, 1.0f},  // symphonic
		{0x57, 0.18f, 0.68f, 1.0f},  // ensemble detune
	};
	for (const ChorusSetting& setting : settings)
	{
		if (setting.type == type)
		{
			return setting;
		}
	}
	if (type >= 0)
	{
		for (const ChorusSetting& kind : kinds)
		{
			if (kind.type == (type >> 8))
			{
				return kind;
			}
		}
	}
	return settings[0]; // (Chorus 1, the default of XG)
}

void SoundFontSynth::setChorus(tsf* synth, int type)
{
	const ChorusSetting& setting = chorusSetting(type);
	tsf_set_chorus(synth, 1, setting.depth, setting.rate, setting.wet);
}

// The sends of a channel to the reverb and to the chorus of the library: the send to the
// reverb as a controller (with the Variation effect, see reverbSend), and what the types
// of the effects need above what a SoundFont gives for a controller, as offsets to the
// sends of the voices of the channel (the generators 16 and 15; in 0.1%, the library
// keeps the whole at 100%). force: the offsets are sent even if they seem to be set.
void SoundFontSynth::setSends(tsf* synth, int ch, const EffectState& effects, ParameterSelection& parameter, bool force)
{
	const int reverb = reverbSend(effects, parameter);
	tsf_channel_midi_control(synth, ch, 91, reverb);
	const int reverbExtra = jlimit(0, 1000, roundToInt((reverbSetting(effects.reverbType).sendBoost - 1.0) * SendUnitsAtFull * reverb / 127.0));
	const double chorus = parameter.chorusSend / 127.0;
	const int chorusExtra = chorusSetting(effects.chorusType).wet > 0.0f ? roundToInt(ChorusExtraUnits * chorus * chorus) : 0;
	if (!force && reverbExtra == parameter.reverbExtra && chorusExtra == parameter.chorusExtra)
	{
		return;
	}
	if (force || reverbExtra != parameter.reverbExtra)
	{
		setGeneratorOffset(synth, ch, 16, 8192 + reverbExtra);
		parameter.reverbExtra = reverbExtra;
	}
	if (force || chorusExtra != parameter.chorusExtra)
	{
		setGeneratorOffset(synth, ch, 15, 8192 + chorusExtra);
		parameter.chorusExtra = chorusExtra;
	}
	selectParameter(synth, ch, parameter);
}

void SoundFontSynth::apply(tsf* synth, const MidiMessage& message)
{
	XgMapper::Selection selection;
	if (XgMapper::Decode(message, selection))
	{
		select(synth, m_map.get(), selection, m_yamahaKits);
		m_parameters[selection.channel].ResetDrumLevels();
		return;
	}
	if (message.isSysEx())
	{
		bool chorus;
		int type, drumChannel, drumKey, drumLevel;
		if (XgMapper::GetDrumLevel(message, drumChannel, drumKey, drumLevel))
		{
			m_parameters[drumChannel].drumLevels[drumKey] = (uint8)drumLevel;
		}
		else if (XgMapper::GetVariation(message, chorus, type))
		{
			// ("chorus": it is the connection that is set)
			if (chorus)
			{
				m_playedEffects.variationSystem = type == 1;
			}
			else
			{
				m_playedEffects.variationType = type;
			}
			for (int channel = 0; channel < NumChannels; channel++)
			{
				setSends(synth, channel, m_playedEffects, m_parameters[channel]);
			}
		}
		else if (XgMapper::GetEffectType(message, chorus, type))
		{
			if (chorus)
			{
				setChorus(synth, type);
				m_playedEffects.chorusType = type;
			}
			else
			{
				setReverb(synth, type);
				m_playedEffects.reverbType = type;
			}
			for (int channel = 0; channel < NumChannels; channel++)
			{
				setSends(synth, channel, m_playedEffects, m_parameters[channel]);
			}
		}
		else if (XgMapper::IsSongStart(message))
		{
			// What a song sets for itself only goes back to the defaults (the songs of
			// Yamaha instruments begin with a reset; this is for the others, played after
			// one of those): the sound controllers and the types of the effects.
			for (int channel = 0; channel < NumChannels; channel++)
			{
				for (int number = 71; number <= 75; number++)
				{
					tsf_channel_midi_control(synth, channel, number, 64);
					setSoundController(synth, channel, number, 64);
				}
				m_parameters[channel].attack = 64;
				m_parameters[channel].attackData = 8192;
				m_parameters[channel].ResetDrumLevels();
				selectParameter(synth, channel, m_parameters[channel]);
			}
			setReverb(synth, DefaultEffectType);
			setChorus(synth, DefaultEffectType);
			m_playedEffects = EffectState();
			for (int channel = 0; channel < NumChannels; channel++)
			{
				setSends(synth, channel, m_playedEffects, m_parameters[channel]);
			}
		}
		else if (XgMapper::IsReset(message))
		{
			tsf_reset(synth);
			ChannelState defaults[NumChannels];
			applyState(synth, m_map.get(), defaults, EffectState(), m_yamahaKits, m_parameters);
			m_playedEffects = EffectState();
		}
		return;
	}
	const int ch = message.getChannel() - 1;
	if (ch < 0 || ch >= NumChannels)
	{
		return;
	}
	if (message.isNoteOnOrOff())
	{
		int key = message.getNoteNumber();
		// the level of the drum note (127 for the notes of the other channels)
		const float level = m_parameters[ch].drumLevels[key] / 127.0f;
		float gain = 1.0f;
		if (m_yamahaKits[ch] != NoYamahaKit)
		{
			// the drum part of a Yamaha song on a General MIDI / GS kit (see select)
			key = XgMapper::GsDrumKey(key, m_yamahaKits[ch], tsf_channel_get_preset_number(synth, ch), gain);
			if (key < 0)
			{
				return;
			}
		}
		gain *= level;
		if (message.isNoteOn())
		{
			ParameterSelection& parameter = m_parameters[ch];
			if (parameter.attack > 64)
			{
				// the attack time controller adds time: the offset depends on the note
				const int velocity = jlimit(1, 127, roundToInt(message.getFloatVelocity() * gain * 127.0f));
				const int data = attackOffset(synth, ch, key, velocity, parameter.attack);
				if (data != parameter.attackData)
				{
					setGeneratorOffset(synth, ch, 34, data);
					selectParameter(synth, ch, parameter);
					parameter.attackData = data;
				}
			}
			tsf_channel_note_on(synth, ch, key, message.getFloatVelocity() * gain);
		}
		else
		{
			tsf_channel_note_off(synth, ch, key);
		}
	}
	else if (message.isController())
	{
		const int number = message.getControllerNumber();
		tsf_channel_midi_control(synth, ch, number, message.getControllerValue());
		ParameterSelection& parameter = m_parameters[ch];
		if (number == 91 || number == 93 || number == 94)
		{
			(number == 91 ? parameter.reverbSend : number == 93 ? parameter.chorusSend : parameter.variationSend) = (uint8)message.getControllerValue();
			setSends(synth, ch, m_playedEffects, parameter);
		}
		else if (isSoundController(number))
		{
			setSoundController(synth, ch, number, message.getControllerValue());
			if (number == 73)
			{
				parameter.attack = (uint8)message.getControllerValue();
				parameter.attackData = 8192;
			}
			selectParameter(synth, ch, parameter);
		}
		else if (number >= 98 && number <= 101)
		{
			parameter.kind = number >= 100 ? ParameterSelection::kRegistered : ParameterSelection::kNonRegistered;
			parameter.numbers[number - 98] = (int8)message.getControllerValue();
		}
		else if (number == 121)
		{
			parameter.Deselect(); // (Reset All Controllers: no parameter is selected; the rest stays)
		}
	}
	else if (message.isProgramChange())
	{
		tsf_channel_set_presetnumber(synth, ch, message.getProgramChangeNumber(), ch == DrumChannel);
	}
	else if (message.isPitchWheel())
	{
		tsf_channel_set_pitchwheel(synth, ch, message.getPitchWheelValue());
	}
}

// The limiter: it does nothing below the threshold. A sample above it lowers the gain at
// once, by as much as needed (both channels alike, so the sound does not move aside); the
// gain comes back slowly, so the sound is not distorted but turned down for a moment. It
// adds no delay (the live play and the recording stay in time).
void SoundFontSynth::limit(float* interleaved, int numSamples)
{
	float gain = m_limiterGain;
	float lowest = 1.0f;
	for (int i = 0; i < numSamples; i++)
	{
		const float peak = jmax(std::abs(interleaved[i * 2]), std::abs(interleaved[i * 2 + 1]));
		gain += (1.0f - gain) * m_limiterRelease;
		if (peak * gain > LimiterThreshold)
		{
			gain = LimiterThreshold / peak;
		}
		interleaved[i * 2] *= gain;
		interleaved[i * 2 + 1] *= gain;
		lowest = jmin(lowest, gain);
	}
	m_limiterGain = gain;
	if (lowest < m_limiterLowest.load(std::memory_order_relaxed))
	{
		m_limiterLowest.store(lowest, std::memory_order_relaxed);
	}
}

void SoundFontSynth::renderPart(float* const* output, int numOutputChannels, int start, int count)
{
	// (m_lock is held, m_synth is there)
	while (count > 0)
	{
		const int part = jmin(count, m_bufferSamples);
		tsf_render_float(m_synth, m_interleaved, part, 0);
		limit(m_interleaved, part);
		if (numOutputChannels >= 2)
		{
			float* left = output[0] + start;
			float* right = output[1] + start;
			for (int i = 0; i < part; i++)
			{
				left[i] = m_interleaved[i * 2];
				right[i] = m_interleaved[i * 2 + 1];
			}
		}
		else if (numOutputChannels == 1)
		{
			float* mono = output[0] + start;
			for (int i = 0; i < part; i++)
			{
				mono[i] = 0.5f * (m_interleaved[i * 2] + m_interleaved[i * 2 + 1]);
			}
		}
		start += part;
		count -= part;
	}
}

void SoundFontSynth::audioDeviceIOCallbackWithContext(const float* const*, int,
	float* const* outputChannelData, int numOutputChannels, int numSamples,
	const AudioIODeviceCallbackContext&)
{
	for (int ch = 0; ch < numOutputChannels; ch++)
	{
		if (outputChannelData[ch] != nullptr)
		{
			FloatVectorOperations::clear(outputChannelData[ch], numSamples);
		}
	}
	if (numSamples <= 0)
	{
		return;
	}

	// the messages are taken even if nothing can be played: they must not pile up
	m_blockMessages.clear();
	m_collector.removeNextBlockOfMessages(m_blockMessages, numSamples);

	const int usedChannels = (numOutputChannels >= 2 && outputChannelData[0] != nullptr && outputChannelData[1] != nullptr) ? 2 :
		(numOutputChannels >= 1 && outputChannelData[0] != nullptr) ? 1 : 0;
	{
		const SpinLock::ScopedTryLockType lock(m_lock);
		if (lock.isLocked() && m_synth != nullptr)
		{
			int position = 0;
			for (const MidiMessageMetadata metadata : m_blockMessages)
			{
				const int at = jlimit(position, numSamples, metadata.samplePosition);
				if (at > position)
				{
					renderPart(outputChannelData, usedChannels, position, at - position);
					position = at;
				}
				apply(m_synth, metadata.getMessage());
			}
			if (position < numSamples)
			{
				renderPart(outputChannelData, usedChannels, position, numSamples - position);
			}
			m_activeVoices = tsf_active_voice_count(m_synth);
		}
		// else: a SoundFont is being put in place, or there is none yet: silence (the state
		// of the channels is kept by Send, so nothing is lost but the notes of this block)
	}
	tap(outputChannelData, usedChannels, numSamples);
}
