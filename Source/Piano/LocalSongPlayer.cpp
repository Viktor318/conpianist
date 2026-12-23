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

#include "LocalSongPlayer.h"
#include "XgMapper.h"

#include <algorithm>
#include <numeric>
#include <limits>

LocalSongPlayer::~LocalSongPlayer()
{
	stopTimer();
}

//==============================================================================
// Loading

bool LocalSongPlayer::ReadMidiFile(InputStream& stream, MidiFile& midiFile)
{
	MemoryBlock data;
	if (!stream.readIntoMemoryBlock(data, 200 * 1024 * 1024))
	{
		return false;
	}
	{
		MemoryInputStream input(data, false);
		if (midiFile.readFrom(input))
		{
			return true;
		}
	}

	// the header (MThd), then only the track chunks (MTrk) of the file
	auto bigEndian = [&data](size_t offset)
		{
			const uint8* d = static_cast<const uint8*>(data.getData()) + offset;
			return (uint32)d[0] << 24 | (uint32)d[1] << 16 | (uint32)d[2] << 8 | (uint32)d[3];
		};
	const size_t size = data.getSize();
	if (size < 14 || bigEndian(0) != ByteOrder::bigEndianInt("MThd"))
	{
		return false;
	}
	const size_t headerSize = 8 + (size_t)bigEndian(4);
	if (headerSize < 14 || headerSize > size)
	{
		return false;
	}
	MemoryBlock cleaned(data.getData(), headerSize);
	int tracks = 0;
	size_t offset = headerSize;
	while (offset + 8 <= size)
	{
		const size_t chunkSize = (size_t)bigEndian(offset + 4);
		if (chunkSize > size - offset - 8)
		{
			return false; // a chunk longer than the file: damaged
		}
		if (bigEndian(offset) == ByteOrder::bigEndianInt("MTrk"))
		{
			cleaned.append(static_cast<const uint8*>(data.getData()) + offset, 8 + chunkSize);
			tracks++;
		}
		offset += 8 + chunkSize;
	}
	if (tracks == 0 || offset != size)
	{
		return false;
	}
	// the number of tracks in the header (bytes 10-11)
	uint8* header = static_cast<uint8*>(cleaned.getData());
	header[10] = (uint8)(tracks >> 8);
	header[11] = (uint8)(tracks & 0xff);

	MemoryInputStream input(cleaned, false);
	return midiFile.readFrom(input);
}

LocalSongPlayer::LeadIn LocalSongPlayer::GetLeadIn(const MidiFile& midiFile)
{
	LeadIn leadIn;
	const int ticksPerQuarter = midiFile.getTimeFormat();
	if (ticksPerQuarter <= 0)
	{
		return leadIn;
	}

	// the first note, and the time signatures (4/4 unless the file says otherwise)
	struct Signature { int tick; int measureTicks; };
	std::vector<Signature> signatures;
	int firstNoteTick = std::numeric_limits<int>::max();
	for (int t = 0; t < midiFile.getNumTracks(); t++)
	{
		const MidiMessageSequence* track = midiFile.getTrack(t);
		for (int i = 0; i < track->getNumEvents(); i++)
		{
			const MidiMessage& msg = track->getEventPointer(i)->message;
			const int tick = roundToInt(msg.getTimeStamp());
			if (msg.isNoteOn())
			{
				firstNoteTick = std::min(firstNoteTick, tick);
			}
			else if (msg.isTimeSignatureMetaEvent())
			{
				int numerator, denominator;
				msg.getTimeSignatureInfo(numerator, denominator);
				signatures.push_back({tick, std::max(1, numerator) * std::max(1, ticksPerQuarter * 4 / std::max(1, denominator))});
			}
		}
	}
	if (firstNoteTick == std::numeric_limits<int>::max())
	{
		return leadIn; // no note in the file
	}
	std::stable_sort(signatures.begin(), signatures.end(),
		[](const Signature& a, const Signature& b) { return a.tick < b.tick; });
	auto measureTicksAt = [&](int tick)
	{
		int measureTicks = ticksPerQuarter * 4;
		for (const Signature& signature : signatures)
		{
			if (signature.tick <= tick)
			{
				measureTicks = signature.measureTicks;
			}
		}
		return measureTicks;
	};

	// every whole measure before the measure of the first note
	while (leadIn.ticks + measureTicksAt(leadIn.ticks) <= firstNoteTick)
	{
		leadIn.ticks += measureTicksAt(leadIn.ticks);
		leadIn.measures++;
	}
	leadIn.setup = leadIn.measures > 0;
	return leadIn;
}

int LocalSongPlayer::EmptyLeadMeasures(const File& file)
{
	FileInputStream stream(file);
	MidiFile midiFile;
	if (!stream.openedOk() || !ReadMidiFile(stream, midiFile))
	{
		return 0;
	}
	const LeadIn leadIn = GetLeadIn(midiFile);
	return std::max(0, leadIn.measures - (leadIn.setup ? 1 : 0));
}

bool LocalSongPlayer::FirstNotePlace(const File& file, double& fromStart, double& toEnd, int& measure)
{
	fromStart = 0.0;
	toEnd = 0.0;
	measure = 0;
	FileInputStream stream(file);
	MidiFile midiFile;
	if (!stream.openedOk() || !ReadMidiFile(stream, midiFile))
	{
		return false;
	}
	const int ticksPerQuarter = midiFile.getTimeFormat();
	if (ticksPerQuarter <= 0)
	{
		return false;
	}

	// the first note, and the time signatures (4/4 unless the file says otherwise)
	struct Signature { int tick; int measureTicks; };
	std::vector<Signature> signatures;
	int firstNoteTick = std::numeric_limits<int>::max();
	for (int t = 0; t < midiFile.getNumTracks(); t++)
	{
		const MidiMessageSequence* track = midiFile.getTrack(t);
		for (int i = 0; i < track->getNumEvents(); i++)
		{
			const MidiMessage& msg = track->getEventPointer(i)->message;
			const int tick = roundToInt(msg.getTimeStamp());
			if (msg.isNoteOn())
			{
				firstNoteTick = std::min(firstNoteTick, tick);
			}
			else if (msg.isTimeSignatureMetaEvent())
			{
				int numerator, denominator;
				msg.getTimeSignatureInfo(numerator, denominator);
				signatures.push_back({tick, std::max(1, numerator) * std::max(1, ticksPerQuarter * 4 / std::max(1, denominator))});
			}
		}
	}
	if (firstNoteTick == std::numeric_limits<int>::max())
	{
		return false;
	}
	std::stable_sort(signatures.begin(), signatures.end(),
		[](const Signature& a, const Signature& b) { return a.tick < b.tick; });
	auto measureTicksAt = [&](int tick)
	{
		int measureTicks = ticksPerQuarter * 4;
		for (const Signature& signature : signatures)
		{
			if (signature.tick <= tick)
			{
				measureTicks = signature.measureTicks;
			}
		}
		return measureTicks;
	};

	// the measure of the first note: the measures are counted from the end of the measures
	// left out (see GetLeadIn; from the beginning of the file if there are none)
	int measureStart = LeadInTicks(midiFile);
	while (measureStart + measureTicksAt(measureStart) <= firstNoteTick)
	{
		measureStart += measureTicksAt(measureStart);
		measure++;
	}
	fromStart = (double)(firstNoteTick - measureStart) / ticksPerQuarter;
	toEnd = (double)(measureStart + measureTicksAt(measureStart) - firstNoteTick) / ticksPerQuarter;
	return true;
}

double LocalSongPlayer::ReadStartTempo(const File& file)
{
	FileInputStream stream(file);
	MidiFile midiFile;
	if (!stream.openedOk() || !ReadMidiFile(stream, midiFile) || midiFile.getTimeFormat() <= 0)
	{
		return 0.0;
	}
	// as Load builds its tempo map: the last tempo at the beginning of the song, 120 BPM if none
	const int leadInTicks = LeadInTicks(midiFile);
	double secondsPerQuarter = 0.5;
	int bestTick = -1;
	int bestOrder = -1;
	int order = 0;
	for (int t = 0; t < midiFile.getNumTracks(); t++)
	{
		const MidiMessageSequence* track = midiFile.getTrack(t);
		for (int i = 0; i < track->getNumEvents(); i++, order++)
		{
			const MidiMessage& msg = track->getEventPointer(i)->message;
			if (!msg.isTempoMetaEvent() || msg.getTempoSecondsPerQuarterNote() <= 0.0)
			{
				continue;
			}
			const int tick = std::max(0, roundToInt(msg.getTimeStamp()) - leadInTicks);
			// (Load sorts the tempos by tick, stable: at tick 0 the last one in file order wins)
			if (tick == 0 && (bestTick != 0 || order > bestOrder))
			{
				bestTick = 0;
				bestOrder = order;
				secondsPerQuarter = msg.getTempoSecondsPerQuarterNote();
			}
		}
	}
	return 60.0 / secondsPerQuarter;
}

bool LocalSongPlayer::Load(const File& file)
{
	FileInputStream stream(file);
	MidiFile midiFile;
	if (!stream.openedOk() || !ReadMidiFile(stream, midiFile))
	{
		return false;
	}

	// only the usual "ticks per quarter note" format is supported (not SMPTE time)
	const int ticksPerQuarter = midiFile.getTimeFormat();
	if (ticksPerQuarter <= 0)
	{
		return false;
	}

	// The measures without notes at the beginning of a song file are left out (see
	// GetLeadIn): their messages are sent at the beginning of the song, everything else comes
	// earlier by their length (the last tempo and time signature in them are those of the
	// beginning of the song).
	const int leadInTicks = LeadInTicks(midiFile);

	Unload();

	const ScopedLock lock(m_lock);

	m_ticksPerQuarter = ticksPerQuarter;
	m_events.clear();
	m_chords.clear();
	m_reportedChord = NoChord;
	m_reportedSignature = -1;
	m_endTick = 0;

	struct Meta { int tick; double secondsPerQuarter; int numerator; int denominator; };
	std::vector<Meta> tempos;
	std::vector<Meta> signatures;
	std::vector<std::pair<int, MidiMessage>> sysEx; // with their ticks

	for (int t = 0; t < midiFile.getNumTracks(); t++)
	{
		const MidiMessageSequence* track = midiFile.getTrack(t);
		for (int i = 0; i < track->getNumEvents(); i++)
		{
			const MidiMessage& msg = track->getEventPointer(i)->message;
			const int tick = std::max(0, roundToInt(msg.getTimeStamp()) - leadInTicks);
			m_endTick = std::max(m_endTick, tick);

			if (msg.isTempoMetaEvent())
			{
				if (msg.getTempoSecondsPerQuarterNote() <= 0.0)
				{
					continue; // a damaged file: a tempo of 0 cannot be played (division by zero)
				}
				tempos.push_back({tick, msg.getTempoSecondsPerQuarterNote(), 0, 0});
			}
			else if (msg.isTimeSignatureMetaEvent())
			{
				int numerator, denominator;
				msg.getTimeSignatureInfo(numerator, denominator);
				signatures.push_back({tick, 0.0, numerator, denominator});
			}
			else if (msg.isMetaEvent() && msg.getMetaEventType() == 0x7f && msg.getMetaEventLength() >= 7)
			{
				// chord of Yamaha's XF format: 43 7B 01 root type bass-root bass-type
				const uint8* data = msg.getMetaEventData();
				if (data[0] == 0x43 && data[1] == 0x7b && data[2] == 0x01)
				{
					m_chords.push_back({tick, 0.0, (data[3] << 24) | (data[4] << 16) | (data[5] << 8) | data[6]});
				}
			}
			else if (msg.isSysEx())
			{
				// System exclusive messages (e.g. GM/XG reset) are not played on purpose:
				// they could reset the piano's own settings. The XG parameter changes
				// of the setup are given to sendSetupSysEx below.
				sysEx.push_back({tick, msg});
			}
			else if (!msg.isMetaEvent() && msg.getChannel() > 0)
			{
				m_events.push_back({tick, 0.0, msg, false});
			}
		}
	}

	// tempo map (default: 120 BPM)
	auto byTick = [](const Meta& a, const Meta& b) { return a.tick < b.tick; };
	std::stable_sort(tempos.begin(), tempos.end(), byTick);
	m_tempoMap.clear();
	m_tempoMap.push_back({0, 0.0, 0.5 / m_ticksPerQuarter});
	for (const Meta& tempo : tempos)
	{
		TempoPoint& last = m_tempoMap.back();
		const double secondsPerTick = tempo.secondsPerQuarter / m_ticksPerQuarter;
		if (tempo.tick == last.tick)
		{
			last.secondsPerTick = secondsPerTick;
		}
		else
		{
			const double seconds = last.seconds + (tempo.tick - last.tick) * last.secondsPerTick;
			m_tempoMap.push_back({tempo.tick, seconds, secondsPerTick});
		}
	}
	m_baseBpm = 60.0 / (m_tempoMap.front().secondsPerTick * m_ticksPerQuarter);

	// time signature map (default: 4/4); changes are assumed to start a new measure
	std::stable_sort(signatures.begin(), signatures.end(), byTick);
	m_timeSignatures.clear();
	m_timeSignatures.push_back({0, 0, 4, m_ticksPerQuarter});
	for (const Meta& signature : signatures)
	{
		TimeSignaturePoint& last = m_timeSignatures.back();
		const int ticksPerBeat = std::max(1, m_ticksPerQuarter * 4 / std::max(1, signature.denominator));
		const int numerator = std::max(1, signature.numerator);
		if (signature.tick == last.tick)
		{
			last.numerator = numerator;
			last.ticksPerBeat = ticksPerBeat;
		}
		else
		{
			const int ticksPerMeasure = last.numerator * last.ticksPerBeat;
			const int measures = (signature.tick - last.tick + ticksPerMeasure - 1) / ticksPerMeasure;
			m_timeSignatures.push_back({signature.tick, last.measure + measures, numerator, ticksPerBeat});
		}
	}

	// order at the same tick: note-offs first, then controllers/programs, then note-ons
	auto rank = [](const MidiMessage& msg) { return msg.isNoteOff() ? 0 : msg.isNoteOn() ? 2 : 1; };
	std::stable_sort(m_events.begin(), m_events.end(), [&](const Event& a, const Event& b)
		{
			return a.tick != b.tick ? a.tick < b.tick : rank(a.message) < rank(b.message);
		});

	// first note of each channel; everything before it is "setup"
	int firstNoteTick[NumChannels];
	std::fill(std::begin(firstNoteTick), std::end(firstNoteTick), std::numeric_limits<int>::max());
	std::fill(std::begin(m_usedChannels), std::end(m_usedChannels), false);
	std::fill(std::begin(m_audibleChannels), std::end(m_audibleChannels), false);
	bool volumeOff[NumChannels] = {};
	for (const Event& event : m_events)
	{
		const int ch = event.message.getChannel() - 1;
		if (event.message.isNoteOn())
		{
			firstNoteTick[ch] = std::min(firstNoteTick[ch], event.tick);
			m_usedChannels[ch] = true;
			m_audibleChannels[ch] = m_audibleChannels[ch] || !volumeOff[ch];
		}
		else if (event.message.isControllerOfType(7))
		{
			volumeOff[ch] = event.message.getControllerValue() == 0;
		}
	}

	for (int ch = 0; ch < NumChannels; ch++)
	{
		for (int cc = 0; cc < 128; cc++)
		{
			m_midSongController[ch][cc] = false;
			m_setupController[ch][cc] = NoValue;
		}
		m_midSongProgram[ch] = false;
		m_midSongPitchWheel[ch] = false;
		m_setupProgram[ch] = NoValue;
		m_setupPitchWheel[ch] = NoValue;
	}

	for (Event& event : m_events)
	{
		const MidiMessage& msg = event.message;
		const int ch = msg.getChannel() - 1;
		event.seconds = TickToSeconds(event.tick);
		event.setup = !msg.isNoteOnOrOff() && event.tick <= firstNoteTick[ch];

		if (msg.isController())
		{
			if (event.setup)
				m_setupController[ch][msg.getControllerNumber()] = msg.getControllerValue();
			else
				m_midSongController[ch][msg.getControllerNumber()] = true;
		}
		else if (msg.isProgramChange())
		{
			if (event.setup)
				m_setupProgram[ch] = msg.getProgramChangeNumber();
			else
				m_midSongProgram[ch] = true;
		}
		else if (msg.isPitchWheel())
		{
			if (event.setup)
				m_setupPitchWheel[ch] = msg.getPitchWheelValue();
			else
				m_midSongPitchWheel[ch] = true;
		}
	}

	// The XG parameter changes before the first note of the song. The parts they make
	// drum parts (in the piano's songs often part 9 too), and the channels that choose a
	// drum kit the way XG does (bank MSB 127, 126), are not transposed.
	const int firstNote = *std::min_element(std::begin(firstNoteTick), std::end(firstNoteTick));
	// (By their numbers, and copied to a list of their own: sorting or erasing the
	// messages in place moves one onto another, and the move assignment of MidiMessage
	// does not free what the overwritten message had allocated.)
	std::vector<int> order(sysEx.size());
	std::iota(order.begin(), order.end(), 0);
	std::stable_sort(order.begin(), order.end(), [&sysEx](int a, int b) { return sysEx[a].first < sysEx[b].first; });
	std::vector<MidiMessage> setup;
	for (int index : order)
	{
		if (sysEx[index].first <= firstNote && XgMapper::IsXgParameter(sysEx[index].second))
		{
			setup.push_back(sysEx[index].second);
		}
	}
	for (int ch = 0; ch < NumChannels; ch++)
	{
		m_drumChannel[ch] = ch == DrumChannel - 1 || m_setupController[ch][0] == 127 || m_setupController[ch][0] == 126;
	}
	for (const MidiMessage& message : setup)
	{
		int part, mode;
		if (XgMapper::GetPartMode(message, part, mode))
		{
			m_drumChannel[part] = mode != 0;
		}
	}

	std::stable_sort(m_chords.begin(), m_chords.end(),
		[](const ChordPoint& a, const ChordPoint& b) { return a.tick < b.tick; });
	for (ChordPoint& point : m_chords)
	{
		point.seconds = TickToSeconds(point.tick);
	}

	m_endSeconds = TickToSeconds(m_endTick);

	for (auto& channel : m_sounding)
	{
		std::fill(std::begin(channel), std::end(channel), NoValue);
	}

	// a new song starts with the song's own mixer values
	ResetMixer();

	// send the setup part of the song (voices, volumes etc.)
	SilenceAll();
	if (sendSetupSysEx)
	{
		sendSetupSysEx(XgMapper::SongStartMessage());
		for (const MidiMessage& message : setup)
		{
			sendSetupSysEx(message);
		}
	}
	for (const Event& event : m_events)
	{
		if (event.setup)
		{
			Send(event.message);
		}
	}

	m_playing = false;
	m_songSeconds = 0.0;
	m_nextEvent = 0;
	Rebase(); // (the timeline: not playing, at the beginning)
	m_tempoFactor = 1.0;
	m_loopBeginTick = NoValue;
	m_loopEndTick = NoValue;
	m_stopTick = NoValue;
	m_reportedPosition = {1, 1};
	m_loaded = true;

	startTimer(1);
	return true;
}

void LocalSongPlayer::Unload()
{
	stopTimer();

	const ScopedLock lock(m_lock);
	if (m_loaded)
	{
		SilenceAll();
	}
	m_loaded = false;
	m_playing = false;
	PublishTimeline();
	m_events.clear();
	m_chords.clear();
	m_reportedChord = NoChord;
}

bool LocalSongPlayer::IsLoaded() const
{
	const ScopedLock lock(m_lock);
	return m_loaded;
}

std::vector<int> LocalSongPlayer::GetUsedChannels() const
{
	const ScopedLock lock(m_lock);
	std::vector<int> channels;
	for (int ch = 0; ch < NumChannels; ch++)
	{
		if (m_loaded && m_usedChannels[ch])
		{
			channels.push_back(ch + 1);
		}
	}
	return channels;
}

bool LocalSongPlayer::IsAudibleChannel(int channel) const
{
	const ScopedLock lock(m_lock);
	return m_loaded && channel >= 1 && channel <= NumChannels && m_audibleChannels[channel - 1];
}

//==============================================================================
// Transport

void LocalSongPlayer::Play()
{
	bool changed = false;
	{
		const ScopedLock lock(m_lock);
		if (!m_loaded || m_playing)
		{
			return;
		}

		if (m_nextEvent >= m_events.size() || (m_stopTick != NoValue && m_songSeconds >= m_stopSeconds))
		{
			// at the end of the song: start again from the beginning
			SeekToTick(0);
		}

		// restore controllers (e.g. sustain pedal) that were reset when pausing: as the
		// events sent so far left them
		Chase(m_nextEvent);
		m_playing = true;
		Rebase();
		changed = true;
	}
	Notify(false, changed);
}

void LocalSongPlayer::Pause()
{
	bool changed = false;
	{
		const ScopedLock lock(m_lock);
		if (m_playing)
		{
			m_playing = false;
			SilenceAll();
			PublishTimeline();
			changed = true;
		}
	}
	Notify(false, changed);
}

void LocalSongPlayer::Stop()
{
	bool playingChanged = false;
	bool positionChanged = false;
	{
		const ScopedLock lock(m_lock);
		if (!m_loaded)
		{
			return;
		}
		playingChanged = m_playing;
		m_playing = false;
		SilenceAll();
		SeekToTick(0);
		positionChanged = UpdateReportedPosition();
	}
	Notify(positionChanged, playingChanged);
}

double LocalSongPlayer::GetSongStartMs() const
{
	const ScopedLock lock(m_lock);
	return m_playing ? m_startMs - m_startSongSeconds * 1000.0 / m_tempoFactor : 0.0;
}

bool LocalSongPlayer::IsPlaying() const
{
	const ScopedLock lock(m_lock);
	return m_playing;
}

//==============================================================================
// Position, tempo, transpose, loop

LocalSongPlayer::Position LocalSongPlayer::GetPosition() const
{
	const ScopedLock lock(m_lock);
	return m_reportedPosition;
}

LocalSongPlayer::Position LocalSongPlayer::GetLength() const
{
	const ScopedLock lock(m_lock);
	if (!m_loaded)
	{
		return {0, 0};
	}
	// the last event (usually a note-off) often lies exactly on the next bar line
	return TickToPosition(std::max(0, m_endTick - 1));
}

void LocalSongPlayer::SetPosition(Position position)
{
	bool positionChanged = false;
	{
		const ScopedLock lock(m_lock);
		if (!m_loaded)
		{
			return;
		}
		SilenceAll();
		SeekToTick(PositionToTick(position));
		positionChanged = UpdateReportedPosition();
	}
	Notify(positionChanged, false);
}

bool LocalSongPlayer::GetTimeSignature(int& numerator, int& denominator) const
{
	const ScopedLock lock(m_lock);
	if (!m_loaded || m_timeSignatures.empty())
	{
		return false;
	}
	const TimeSignaturePoint& point = TimeSignatureAt(std::max(0, roundToInt(SecondsToTick(m_songSeconds))));
	numerator = point.numerator;
	denominator = std::max(1, m_ticksPerQuarter * 4 / std::max(1, point.ticksPerBeat));
	return true;
}

int LocalSongPlayer::GetBaseTempo() const
{
	const ScopedLock lock(m_lock);
	return roundToInt(m_baseBpm);
}

double LocalSongPlayer::GetFileTempo() const
{
	const ScopedLock lock(m_lock);
	if (!m_loaded || m_tempoMap.empty())
	{
		return m_baseBpm;
	}
	auto it = std::upper_bound(m_tempoMap.begin(), m_tempoMap.end(), m_songSeconds,
		[](double s, const TempoPoint& point) { return s < point.seconds; });
	const TempoPoint& point = *(it - 1);
	return 60.0 / (point.secondsPerTick * m_ticksPerQuarter);
}

void LocalSongPlayer::SetSpeed(double speed)
{
	const ScopedLock lock(m_lock);
	if (m_playing)
	{
		// continue from the current position with the new speed
		m_songSeconds = m_startSongSeconds + (Time::getMillisecondCounterHiRes() - m_startMs) / 1000.0 * m_tempoFactor;
	}
	m_tempoFactor = jlimit(0.05, 10.0, speed);
	Rebase();
}

double LocalSongPlayer::GetSpeed() const
{
	const ScopedLock lock(m_lock);
	return m_tempoFactor;
}

void LocalSongPlayer::SetTranspose(int semitones)
{
	const ScopedLock lock(m_lock);
	// notes already sounding keep their pitch and are released correctly (see m_sounding)
	m_transpose = jlimit(-24, 24, semitones);
}

void LocalSongPlayer::SetLoop(Position begin, Position end)
{
	const ScopedLock lock(m_lock);
	if (!m_loaded)
	{
		// no song (e.g. a registration memory with an A–B loop loaded before any song): the
		// positions cannot be converted into ticks
		m_loopBeginTick = NoValue;
		m_loopEndTick = NoValue;
		return;
	}
	const int beginTick = PositionToTick(begin);
	const int endTick = PositionToTick(end);
	if (endTick > beginTick)
	{
		m_loopBeginTick = beginTick;
		m_loopEndTick = endTick;
	}
	else
	{
		m_loopBeginTick = NoValue;
		m_loopEndTick = NoValue;
	}
}

void LocalSongPlayer::ResetLoop()
{
	const ScopedLock lock(m_lock);
	m_loopBeginTick = NoValue;
	m_loopEndTick = NoValue;
}

void LocalSongPlayer::SetEndPosition(Position position)
{
	const ScopedLock lock(m_lock);
	m_stopTick = NoValue;
	if (m_loaded && position.measure > 0)
	{
		const int tick = PositionToTick(position);
		if (tick > 0 && tick < m_endTick)
		{
			m_stopTick = tick;
			m_stopSeconds = TickToSeconds(tick);
		}
	}
}

void LocalSongPlayer::ResetMixer()
{
	for (int ch = 0; ch < NumChannels; ch++)
	{
		m_volumeScale[ch] = 1.0;
		m_songVolume[ch] = 100; // MIDI default
		for (int& value : m_controllerOverride[ch])
		{
			value = NoValue;
		}
	}
}

void LocalSongPlayer::SetVolumeScale(int channel, double scale)
{
	if (channel < 1 || channel > NumChannels) return;
	const ScopedLock lock(m_lock);
	m_volumeScale[channel - 1] = std::max(0.0, scale);
	if (m_loaded) SendVolume(channel - 1);
}

void LocalSongPlayer::SetMasterVolumeScale(double scale)
{
	const ScopedLock lock(m_lock);
	m_masterVolumeScale = std::max(0.0, scale);
	if (m_loaded)
	{
		for (int ch = 0; ch < NumChannels; ch++)
		{
			if (m_usedChannels[ch]) SendVolume(ch);
		}
	}
}

void LocalSongPlayer::SetControllerOverride(int channel, int controller, int value)
{
	const int index = OverrideIndex(controller);
	if (channel < 1 || channel > NumChannels || index < 0) return;
	const ScopedLock lock(m_lock);
	const int ch = channel - 1;
	m_controllerOverride[ch][index] = value;
	if (m_loaded && value != NoValue)
	{
		Send(MidiMessage::controllerEvent(channel, controller, jlimit(0, 127, value)));
	}
}

int LocalSongPlayer::OverrideIndex(int controller)
{
	return controller == 10 ? 0 : controller == 91 ? 1 : controller == 93 ? 2 : -1;
}

int LocalSongPlayer::GetSetupController(int channel, int controller) const
{
	if (channel < 1 || channel > NumChannels || controller < 0 || controller > 127) return NoValue;
	const ScopedLock lock(m_lock);
	return m_loaded ? m_setupController[channel - 1][controller] : NoValue;
}

int LocalSongPlayer::GetSetupProgram(int channel) const
{
	if (channel < 1 || channel > NumChannels) return NoValue;
	const ScopedLock lock(m_lock);
	return m_loaded ? m_setupProgram[channel - 1] : NoValue;
}

// Sends the scaled volume of a channel (with m_lock held).
void LocalSongPlayer::SendVolume(int ch)
{
	const int value = roundToInt(m_songVolume[ch] * m_volumeScale[ch] * m_masterVolumeScale);
	if (sendMidi)
	{
		sendMidi(MidiMessage::controllerEvent(ch + 1, 7, jlimit(0, 127, value)));
	}
}

void LocalSongPlayer::SetChannelMuted(int channel, bool muted)
{
	if (channel < 1 || channel > NumChannels)
	{
		return;
	}

	const ScopedLock lock(m_lock);
	const int ch = channel - 1;
	if (m_muted[ch] == muted)
	{
		return;
	}
	m_muted[ch] = muted;

	if (muted && m_loaded && m_usedChannels[ch])
	{
		// silence the channel at once, even notes held by the sustain pedal
		for (int note = 0; note < 128; note++)
		{
			if (m_sounding[ch][note] != NoValue)
			{
				Send(MidiMessage::noteOff(channel, m_sounding[ch][note]));
				m_sounding[ch][note] = NoValue;
			}
		}
		Send(MidiMessage::allSoundOff(channel));
	}
}

//==============================================================================
// Playback thread

void LocalSongPlayer::hiResTimerCallback()
{
	bool positionChanged = false;
	bool playingChanged = false;
	bool chordChanged = false;
	int chord = NoChord;
	bool signatureChanged = false;
	int numerator = 4;
	int denominator = 4;
	{
		const ScopedLock lock(m_lock);
		if (!m_loaded || !m_playing)
		{
			return;
		}

		m_songSeconds = m_startSongSeconds + (Time::getMillisecondCounterHiRes() - m_startMs) / 1000.0 * m_tempoFactor;

		// A-B loop: jump back to the beginning of the loop
		if (m_loopEndTick != NoValue && m_songSeconds >= TickToSeconds(m_loopEndTick))
		{
			SilenceAll();
			SeekToTick(m_loopBeginTick);
			Rebase();
		}

		// the end of the score (see SetEndPosition): the notes from there on are not played
		const bool scoreEnd = m_stopTick != NoValue && m_songSeconds >= m_stopSeconds;
		while (m_nextEvent < m_events.size() && m_events[m_nextEvent].seconds <= m_songSeconds &&
			!(scoreEnd && m_events[m_nextEvent].tick >= m_stopTick))
		{
			const Event& event = m_events[m_nextEvent++];
			if (!event.setup)
			{
				SendEvent(event.message);
			}
		}

		if (scoreEnd || (m_nextEvent >= m_events.size() && m_songSeconds >= m_endSeconds))
		{
			// end of the song: stop and go back to the beginning, like the piano does
			m_playing = false;
			SilenceAll();
			SeekToTick(0);
			playingChanged = true;
		}

		positionChanged = UpdateReportedPosition();

		// the chord at the position (also right after a jump or in a loop)
		if (!m_chords.empty())
		{
			auto next = std::upper_bound(m_chords.begin(), m_chords.end(), m_songSeconds,
				[](double seconds, const ChordPoint& point) { return seconds < point.seconds; });
			chord = next == m_chords.begin() ? NoChord : (next - 1)->chord;
			chordChanged = chord != m_reportedChord;
			m_reportedChord = chord;
		}

		// the time signature at the position
		if (m_playing && !m_timeSignatures.empty())
		{
			const int tick = std::max(0, roundToInt(SecondsToTick(m_songSeconds)));
			auto next = std::upper_bound(m_timeSignatures.begin(), m_timeSignatures.end(), tick,
				[](int t, const TimeSignaturePoint& point) { return t < point.tick; });
			const int index = (int)(next - m_timeSignatures.begin()) - 1;
			if (index != m_reportedSignature)
			{
				const bool first = m_reportedSignature < 0;
				m_reportedSignature = index;
				const TimeSignaturePoint& point = m_timeSignatures[(size_t)index];
				numerator = point.numerator;
				denominator = std::max(1, m_ticksPerQuarter * 4 / std::max(1, point.ticksPerBeat));
				signatureChanged = !first || index > 0;
			}
		}
	}
	Notify(positionChanged, playingChanged);
	if (chordChanged && onChord)
	{
		onChord(chord);
	}
	if (signatureChanged && onTimeSignature)
	{
		onTimeSignature(numerator, denominator);
	}
}

//==============================================================================
// Helpers (called with m_lock held)

void LocalSongPlayer::Send(const MidiMessage& message)
{
	if (message.isController())
	{
		// mixer settings for general MIDI devices (no effect with the default values)
		const int ch = message.getChannel() - 1;
		const int cc = message.getControllerNumber();
		if (cc == 7)
		{
			m_songVolume[ch] = message.getControllerValue();
			SendVolume(ch);
			return;
		}
		const int index = OverrideIndex(cc);
		if (index >= 0 && m_controllerOverride[ch][index] != NoValue)
		{
			if (sendMidi)
			{
				sendMidi(MidiMessage::controllerEvent(ch + 1, cc, m_controllerOverride[ch][index]));
			}
			return;
		}
	}

	if (sendMidi)
	{
		sendMidi(message);
	}
}

void LocalSongPlayer::SendEvent(const MidiMessage& message)
{
	const int ch = message.getChannel() - 1;
	const bool transposable = !m_drumChannel[ch];

	if (message.isNoteOn())
	{
		if (onNoteActivity)
		{
			onNoteActivity(ch + 1, message.getVelocity());
		}
		if (m_muted[ch])
		{
			return;
		}
		const int note = message.getNoteNumber();
		const int sounding = transposable ? jlimit(0, 127, note + m_transpose) : note;
		if (m_sounding[ch][note] != NoValue)
		{
			// the same note is started again: release the previous one first
			Send(MidiMessage::noteOff(ch + 1, m_sounding[ch][note]));
		}
		m_sounding[ch][note] = sounding;
		MidiMessage msg(message);
		msg.setNoteNumber(sounding);
		Send(msg);
	}
	else if (message.isNoteOff())
	{
		const int note = message.getNoteNumber();
		if (m_sounding[ch][note] != NoValue)
		{
			Send(MidiMessage::noteOff(ch + 1, m_sounding[ch][note], message.getVelocity()));
			m_sounding[ch][note] = NoValue;
		}
	}
	else if (message.isAftertouch())
	{
		const int note = message.getNoteNumber();
		if (m_sounding[ch][note] != NoValue)
		{
			MidiMessage msg(message);
			msg.setNoteNumber(m_sounding[ch][note]);
			Send(msg);
		}
	}
	else
	{
		Send(message);
	}
}

void LocalSongPlayer::SilenceAll()
{
	for (int ch = 0; ch < NumChannels; ch++)
	{
		for (int note = 0; note < 128; note++)
		{
			if (m_sounding[ch][note] != NoValue)
			{
				Send(MidiMessage::noteOff(ch + 1, m_sounding[ch][note]));
				m_sounding[ch][note] = NoValue;
			}
		}
		if (m_usedChannels[ch])
		{
			Send(MidiMessage::controllerEvent(ch + 1, 64, 0)); // sustain pedal off
			Send(MidiMessage::allNotesOff(ch + 1));
		}
	}
}

// Sends the state of the controllers, programs and pitch wheel that change during
// the song, as the events before the given one (m_events[end] and on are not sent yet)
// leave it. Setup values (sent at load time) are only resent where a later change has to
// be undone, e.g. after jumping backwards.
void LocalSongPlayer::Chase(size_t end)
{
	int controller[NumChannels][128];
	int program[NumChannels];
	int pitchWheel[NumChannels];
	for (int ch = 0; ch < NumChannels; ch++)
	{
		std::fill(std::begin(controller[ch]), std::end(controller[ch]), NoValue);
		program[ch] = NoValue;
		pitchWheel[ch] = NoValue;
	}

	for (size_t i = 0; i < end && i < m_events.size(); i++)
	{
		const Event& event = m_events[i];
		if (event.setup)
		{
			continue;
		}
		const MidiMessage& msg = event.message;
		const int ch = msg.getChannel() - 1;
		if (msg.isController())
			controller[ch][msg.getControllerNumber()] = msg.getControllerValue();
		else if (msg.isProgramChange())
			program[ch] = msg.getProgramChangeNumber();
		else if (msg.isPitchWheel())
			pitchWheel[ch] = msg.getPitchWheelValue();
	}

	for (int ch = 0; ch < NumChannels; ch++)
	{
		for (int cc = 0; cc < 128; cc++)
		{
			if (!m_midSongController[ch][cc])
			{
				continue;
			}
			int value = controller[ch][cc] != NoValue ? controller[ch][cc] : m_setupController[ch][cc];
			if (value == NoValue && (cc == 1 || cc == 64))
			{
				value = 0; // modulation, sustain pedal: default is off
			}
			if (value != NoValue)
			{
				Send(MidiMessage::controllerEvent(ch + 1, cc, value));
			}
		}

		if (m_midSongProgram[ch])
		{
			const int value = program[ch] != NoValue ? program[ch] : m_setupProgram[ch];
			if (value != NoValue)
			{
				Send(MidiMessage::programChange(ch + 1, value));
			}
		}

		if (m_midSongPitchWheel[ch])
		{
			int value = pitchWheel[ch] != NoValue ? pitchWheel[ch] : m_setupPitchWheel[ch];
			Send(MidiMessage::pitchWheel(ch + 1, value != NoValue ? value : 8192));
		}
	}
}

void LocalSongPlayer::Rebase()
{
	m_startMs = Time::getMillisecondCounterHiRes();
	m_startSongSeconds = m_songSeconds;
	PublishTimeline();
}

// (under m_lock) the playback has started, stopped or jumped
void LocalSongPlayer::PublishTimeline()
{
	m_timelineSerial++;
	m_timelinePlaying = m_playing && m_loaded;
	m_timelineSongSeconds = m_startSongSeconds;
	m_timelineMs = m_startMs;
	m_timelineSerial++;
}

SongTimeline LocalSongPlayer::GetTimeline() const
{
	SongTimeline timeline;
	for (int attempt = 0; attempt < 100; attempt++)
	{
		const int serial = m_timelineSerial.load();
		timeline.playing = m_timelinePlaying.load();
		timeline.songSeconds = m_timelineSongSeconds.load();
		timeline.wallMs = m_timelineMs.load();
		timeline.serial = serial;
		if ((serial & 1) == 0 && serial == m_timelineSerial.load())
		{
			return timeline;
		}
	}
	timeline.playing = false; // (being written again and again: not now)
	return timeline;
}

void LocalSongPlayer::SeekToTick(int tick)
{
	tick = jlimit(0, m_endTick, tick);
	m_songSeconds = TickToSeconds(tick);
	m_nextEvent = (size_t)(std::lower_bound(m_events.begin(), m_events.end(), tick,
		[](const Event& event, int t) { return event.tick < t; }) - m_events.begin());
	Chase(m_nextEvent);
	Rebase();
}

bool LocalSongPlayer::UpdateReportedPosition()
{
	const Position position = TickToPosition(roundToInt(std::floor(SecondsToTick(m_songSeconds))));
	if (position != m_reportedPosition)
	{
		m_reportedPosition = position;
		return true;
	}
	return false;
}

void LocalSongPlayer::Notify(bool positionChanged, bool playingChanged)
{
	if ((positionChanged || playingChanged) && onChanged)
	{
		onChanged(positionChanged, playingChanged);
	}
}

//==============================================================================
// Conversions

double LocalSongPlayer::TickToSeconds(double tick) const
{
	auto it = std::upper_bound(m_tempoMap.begin(), m_tempoMap.end(), tick,
		[](double t, const TempoPoint& point) { return t < point.tick; });
	const TempoPoint& point = *(it - 1);
	return point.seconds + (tick - point.tick) * point.secondsPerTick;
}

double LocalSongPlayer::SecondsToTick(double seconds) const
{
	auto it = std::upper_bound(m_tempoMap.begin(), m_tempoMap.end(), seconds,
		[](double s, const TempoPoint& point) { return s < point.seconds; });
	const TempoPoint& point = *(it - 1);
	return point.tick + (seconds - point.seconds) / point.secondsPerTick;
}

const LocalSongPlayer::TimeSignaturePoint& LocalSongPlayer::TimeSignatureAt(int tick) const
{
	auto it = std::upper_bound(m_timeSignatures.begin(), m_timeSignatures.end(), tick,
		[](int t, const TimeSignaturePoint& point) { return t < point.tick; });
	return *(it - 1);
}

LocalSongPlayer::Position LocalSongPlayer::TickToPosition(int tick) const
{
	const TimeSignaturePoint& point = TimeSignatureAt(std::max(0, tick));
	const int ticksPerMeasure = point.numerator * point.ticksPerBeat;
	const int delta = std::max(0, tick - point.tick);
	return {point.measure + delta / ticksPerMeasure + 1, (delta % ticksPerMeasure) / point.ticksPerBeat + 1};
}

int LocalSongPlayer::PositionToTick(Position position) const
{
	// find the time signature valid for the requested measure
	if (m_timeSignatures.empty())
	{
		return 0; // no song loaded
	}
	const int measure = std::max(0, position.measure - 1);
	const TimeSignaturePoint* point = &m_timeSignatures.front();
	for (const TimeSignaturePoint& p : m_timeSignatures)
	{
		if (p.measure <= measure)
			point = &p;
	}
	// beats outside the measure (e.g. beat 0) simply continue into the neighbouring measure
	const int tick = point->tick + (measure - point->measure) * point->numerator * point->ticksPerBeat +
		(position.beat - 1) * point->ticksPerBeat;
	return jlimit(0, m_endTick, tick);
}
