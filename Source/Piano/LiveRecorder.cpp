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

#include "LiveRecorder.h"
#include "Presets.h"
#include <algorithm>
#include <map>
#include <numeric>

static double NowMs()
{
	return Time::getMillisecondCounterHiRes();
}

bool LiveRecorder::IsRecordable(const MidiMessage& message)
{
	return message.isNoteOnOrOff() || message.isController() || message.isPitchWheel() ||
		message.isProgramChange() || message.isChannelPressure() || message.isAftertouch();
}

// Forgets what was recorded (the events, chords, tempos and time signatures, and the note
// count). Lock held.
void LiveRecorder::ResetBuffers()
{
	m_events.clear();
	m_chords.clear();
	m_tempos.clear();
	m_timeSignatures.clear();
	m_noteCount = 0;
}

// alignToDownbeat: if the beats are running (the last beat was a short time ago), the
// recording begins at the last downbeat instead of now.
void LiveRecorder::Begin(double nowMs, bool alignToDownbeat)
{
	ResetBuffers();
	if (((m_currentChord >> 24) & 0x7f) != 0x7f)
	{
		m_chords.push_back({0.0, m_currentChord}); // the chord that is on at the beginning
	}
	m_saved = false;
	m_startMs = nowMs;
	m_leadMs = 0;
	m_alignPending = false;
	if (alignToDownbeat && m_lastDownbeatMs > 0 && nowMs - m_lastBeatMs < 2500 &&
		nowMs - m_lastDownbeatMs < 15000)
	{
		m_startMs = m_lastDownbeatMs;
		m_leadMs = nowMs - m_startMs;
	}
	else if (alignToDownbeat)
	{
		// the downbeat is not known (yet): e.g. the song goes on in the middle of a measure
		m_alignPending = true;
	}
	m_lastEventMs = nowMs;
	m_endMs = nowMs;
	m_lastStyleEventMs = 0;
	m_styleEndMs = nowMs;
	// what was set while armed or counting in is valid from the beginning
	if (m_pendingTempo != NoValue)
	{
		m_tempos.push_back({0.0, m_pendingTempo});
	}
	if (m_pendingNumerator != NoValue)
	{
		m_timeSignatures.push_back({0.0, m_pendingNumerator, m_pendingDenominator});
	}
	ClearPending();
	for (auto& source : m_held)
	{
		std::fill(std::begin(source), std::end(source), 0);
	}
	std::fill(std::begin(m_pedal), std::end(m_pedal), 0);
	m_state = stRecording;
}

void LiveRecorder::Arm()
{
	const ScopedLock lock(m_lock);
	ResetBuffers();
	ClearPending();
	m_state = stArmed;
}

void LiveRecorder::Start()
{
	const ScopedLock lock(m_lock);
	Begin(NowMs(), true);
}

void LiveRecorder::StartCountIn(int measures)
{
	const ScopedLock lock(m_lock);
	ResetBuffers();
	// the next downbeat begins the count-in; the recording starts after its measures
	m_downbeatsLeft = std::max(0, measures) + 1;
	ClearPending();
	m_state = stCountIn;
}

int LiveRecorder::GetCountInMeasuresLeft() const
{
	const ScopedLock lock(m_lock);
	return m_state == stCountIn ? m_downbeatsLeft : 0;
}

void LiveRecorder::Beat(int beat)
{
	const double nowMs = NowMs();
	const bool downbeat = beat == 1;
	const ScopedLock lock(m_lock);
	if (m_lastBeatMs > 0 && nowMs - m_lastBeatMs < 100)
	{
		return; // the same beat reported twice
	}
	const bool running = m_lastBeatMs > 0 && nowMs - m_lastBeatMs < 2500;
	if (!running)
	{
		// the beats have paused (the song or the metronome was stopped): the downbeat
		// before the pause is not the beginning of this measure
		m_lastDownbeatMs = 0;
	}
	else if (m_lastDownbeatMs == 0 && m_lastBeat >= 1)
	{
		// The beats went on in the middle of a measure: its beginning, from the number of
		// the previous beat and the time between the two beats.
		const double beatMs = nowMs - m_lastBeatMs;
		const double measureStartMs = m_lastBeatMs - (m_lastBeat - 1) * beatMs;
		m_lastDownbeatMs = measureStartMs;
		if (m_state == stRecording && m_alignPending && measureStartMs < m_startMs &&
			m_startMs - measureStartMs < 15000)
		{
			// the recording began in this measure: it begins with the measure (a rest first)
			m_leadMs += m_startMs - measureStartMs;
			MoveStart(measureStartMs);
		}
		m_alignPending = false;
	}
	m_lastBeat = beat;
	m_lastBeatMs = nowMs;
	if (!downbeat)
	{
		return;
	}
	m_lastDownbeatMs = nowMs;
	if (m_state == stCountIn)
	{
		if (--m_downbeatsLeft <= 0)
		{
			Begin(nowMs, false);
		}
	}
	else if (m_state == stRecording && m_noteCount == 0)
	{
		// nothing was played yet: the empty measures at the beginning are left out
		MoveStart(nowMs);
		m_leadMs = 0;
		m_alignPending = false;
	}
}

// Moves the beginning of the recording (later: what was recorded before it, e.g. the pedal,
// is kept at the beginning; earlier: everything recorded is later in the recording).
void LiveRecorder::MoveStart(double newStartMs)
{
	const double delta = newStartMs - m_startMs;
	for (Event& event : m_events)
	{
		event.time = std::max(0.0, event.time - delta);
	}
	for (ChordEvent& event : m_chords)
	{
		event.time = std::max(0.0, event.time - delta);
	}
	// (moved earlier: the tempo and the time signature of the beginning stay at the
	// beginning, they are valid in the rest before the recording too)
	for (TempoEvent& event : m_tempos)
	{
		if (delta >= 0 || event.time > 0)
		{
			event.time = std::max(0.0, event.time - delta);
		}
	}
	for (TimeSignatureEvent& event : m_timeSignatures)
	{
		if (delta >= 0 || event.time > 0)
		{
			event.time = std::max(0.0, event.time - delta);
		}
	}
	m_startMs = newStartMs;
}

void LiveRecorder::AddTempo(int tempo)
{
	const double nowMs = NowMs();
	const ScopedLock lock(m_lock);
	if (tempo <= 0)
	{
		return;
	}
	if (m_state == stRecording)
	{
		m_tempos.push_back({nowMs - m_startMs, tempo});
	}
	else if (m_state == stArmed || m_state == stCountIn)
	{
		m_pendingTempo = tempo; // the tempo of the beginning (see Begin)
	}
}

void LiveRecorder::AddTimeSignature(int numerator, int denominator)
{
	const double nowMs = NowMs();
	const ScopedLock lock(m_lock);
	if (numerator <= 0 || denominator <= 0)
	{
		return;
	}
	if (m_state == stRecording)
	{
		m_timeSignatures.push_back({nowMs - m_startMs, numerator, denominator});
	}
	else if (m_state == stArmed || m_state == stCountIn)
	{
		m_pendingNumerator = numerator; // the time signature of the beginning (see Begin)
		m_pendingDenominator = denominator;
	}
}

void LiveRecorder::ClearPending()
{
	m_pendingTempo = NoValue;
	m_pendingNumerator = NoValue;
	m_pendingDenominator = NoValue;
}

// The place of a time in the file (ticks), by the tempo map of the file being written.
double LiveRecorder::TickOf(double timeMs) const
{
	const double time = std::max(0.0, timeMs);
	const TempoSegment* segment = &m_saveTempoMap.front();
	for (const TempoSegment& candidate : m_saveTempoMap)
	{
		if (candidate.time <= time)
		{
			segment = &candidate;
		}
	}
	return segment->tick + (time - segment->time) * segment->ticksPerMs;
}

void LiveRecorder::AddChord(int chord)
{
	const double nowMs = NowMs();
	const ScopedLock lock(m_lock);
	m_currentChord = chord;
	if (m_state == stRecording)
	{
		m_chords.push_back({nowMs - m_startMs, chord});
	}
}

void LiveRecorder::Stop()
{
	const ScopedLock lock(m_lock);
	if (m_state == stRecording)
	{
		// the end is the last played event, not the moment of stopping; the accompaniment
		// may go on after it (its events are recorded until the stop): then its held notes
		// are released at the stop, not before their beginning
		const double endMs = m_lastEventMs;
		const double styleEndMs = m_lastStyleEventMs > 0 && m_lastStyleEventMs >= endMs ? NowMs() : endMs;
		for (int source = 1; source <= NumSources; source++)
		{
			const double releaseMs = source >= srcStyle9 ? styleEndMs : endMs;
			for (int note = 0; note < 128; note++)
			{
				if (m_held[source][note] > 0)
				{
					m_events.push_back({releaseMs - m_startMs, source, MidiMessage::noteOff(1, note)});
					m_held[source][note] = 0;
				}
			}
			if (m_pedal[source] > 0)
			{
				m_events.push_back({releaseMs - m_startMs, source, MidiMessage::controllerEvent(1, 64, 0)});
				m_pedal[source] = 0;
			}
		}
		m_endMs = endMs;
		m_styleEndMs = styleEndMs;
	}
	ClearPending();
	m_state = stIdle;
}

void LiveRecorder::Clear()
{
	const ScopedLock lock(m_lock);
	ResetBuffers();
	ClearPending();
	m_state = stIdle;
}

LiveRecorder::State LiveRecorder::GetState() const
{
	const ScopedLock lock(m_lock);
	return m_state;
}

void LiveRecorder::SetSetup(int source, const Setup& setup)
{
	if (source >= 1 && source <= NumSources)
	{
		const ScopedLock lock(m_lock);
		m_setup[source] = setup;
	}
}

void LiveRecorder::SetStyleSetup(int index, const Setup& setup)
{
	if (index < 0 || index >= numElementsInArray(m_styleSetup))
	{
		return;
	}
	const ScopedLock lock(m_lock);
	Setup& target = m_styleSetup[index];
	if (setup.voice != NoValue) target.voice = setup.voice;
	if (setup.volume != NoValue) target.volume = setup.volume;
	if (setup.pan != NoValue) target.pan = setup.pan;
	if (setup.reverb != NoValue) target.reverb = setup.reverb;

	// The rhythm parts are XG drum parts. The piano sends this on MIDI only when the
	// style is started for the first time, so it is also derived from the voice: the
	// bank MSB of a drum kit is 127, of an SFX kit 126.
	const int bankMsb = target.voice == NoValue ? 0 : (target.voice >> 16) & 0x7f;
	if (setup.partMode != NoValue)
	{
		target.partMode = setup.partMode;
	}
	else if (bankMsb >= 126)
	{
		if (target.partMode == NoValue || target.partMode == 0)
		{
			target.partMode = index == 0 ? 3 : 2; // drum setup 2 on channel 9, 1 otherwise
		}
	}
	else if (target.voice != NoValue)
	{
		target.partMode = NoValue; // a normal voice
	}
}

void LiveRecorder::Store(int source, const MidiMessage& message, double nowMs)
{
	MidiMessage copy(message);
	copy.setChannel(1); // the channel is assigned when the file is written
	copy.setTimeStamp(0);
	if (message.isNoteOn() && m_noteCount == 0 &&
		!(m_lastDownbeatMs > 0 && nowMs - m_lastBeatMs < 2500))
	{
		// no beats to keep in step with: the recording begins with its first note, the
		// silence before it is left out
		MoveStart(nowMs);
		m_leadMs = 0;
	}
	m_events.push_back({nowMs - m_startMs, source, copy});
	m_lastEventMs = nowMs;

	if (message.isNoteOn())
	{
		m_held[source][message.getNoteNumber()]++;
		m_noteCount++;
	}
	else if (message.isNoteOff())
	{
		int& held = m_held[source][message.getNoteNumber()];
		held = std::max(0, held - 1);
	}
	else if (message.isControllerOfType(64))
	{
		m_pedal[source] = message.getControllerValue();
	}
}

void LiveRecorder::Add(int source, const MidiMessage& message)
{
	if (source < 1 || source > NumSources || !IsRecordable(message))
	{
		return;
	}

	const double nowMs = NowMs();
	const ScopedLock lock(m_lock);

	if ((m_state == stArmed || m_state == stCountIn) && message.isNoteOn())
	{
		// The first note starts the recording. Also during the count-in: a note played
		// before its end is not lost, the recording begins with the measure of the note
		// (e.g. the metronome was already running and the player starts on the next bell).
		Begin(nowMs, true);
	}
	if (m_state != stRecording)
	{
		if (message.isControllerOfType(64))
		{
			m_pedal[source] = 0; // not recorded
		}
		return;
	}
	if (message.isNoteOff() && m_held[source][message.getNoteNumber()] == 0)
	{
		return; // the note was started before the recording
	}
	Store(source, message, nowMs);
}

void LiveRecorder::AddStyle(const MidiMessage& message)
{
	if (message.isSysEx())
	{
		// XG part mode of an accompaniment channel: F0 43 1n 4C 08 pp 07 mm F7
		const uint8* data = message.getSysExData();
		if (message.getSysExDataSize() == 7 && data[0] == 0x43 && (data[1] & 0xf0) == 0x10 &&
			data[2] == 0x4c && data[3] == 0x08 && data[4] >= 8 && data[4] <= 15 && data[5] == 0x07)
		{
			const ScopedLock lock(m_lock);
			m_styleSetup[data[4] - 8].partMode = data[6];
		}
		return;
	}

	const int channel = message.getChannel();
	if (channel < 9 || channel > 16 || !IsRecordable(message))
	{
		return;
	}
	const int index = channel - 9;
	const double nowMs = NowMs();
	const ScopedLock lock(m_lock);

	// the settings of the channel: remembered, not recorded
	if (message.isProgramChange())
	{
		m_styleSetup[index].voice = (m_styleBankMsb[index] << 16) | (m_styleBankLsb[index] << 8) |
			message.getProgramChangeNumber();
		return;
	}
	if (message.isController())
	{
		const int value = message.getControllerValue();
		switch (message.getControllerNumber())
		{
			case 0: m_styleBankMsb[index] = value; return;
			case 32: m_styleBankLsb[index] = value; return;
			case 7: m_styleSetup[index].volume = value; return;
			case 10: m_styleSetup[index].pan = value; return;
			case 91: m_styleSetup[index].reverb = value; return;
		}
	}

	// If the accompaniment is recorded, its first note starts an armed recording (as the
	// first played note does, see Add); otherwise it does not start the recording, it is
	// only recorded with it.
	if (m_styleCounts && (m_state == stArmed || m_state == stCountIn) && message.isNoteOn())
	{
		Begin(nowMs, true);
	}
	if (m_state != stRecording)
	{
		return;
	}
	const int source = srcStyle9 + index;
	if (message.isNoteOff() && m_held[source][message.getNoteNumber()] == 0)
	{
		return;
	}
	const double lastEventMs = m_lastEventMs;
	Store(source, message, nowMs);
	if (!m_styleCounts)
	{
		m_lastEventMs = lastEventMs; // the automatic stop waits for the player, not for the style
	}
	m_lastStyleEventMs = nowMs;
}

bool LiveRecorder::HasData() const
{
	const ScopedLock lock(m_lock);
	return m_state == stIdle && m_noteCount > 0;
}

bool LiveRecorder::IsUnsaved() const
{
	const ScopedLock lock(m_lock);
	return m_state == stRecording || (m_state == stIdle && m_noteCount > 0 && !m_saved);
}

void LiveRecorder::MarkSaved()
{
	const ScopedLock lock(m_lock);
	m_saved = true;
}

int LiveRecorder::GetNoteCount() const
{
	const ScopedLock lock(m_lock);
	return m_noteCount;
}

double LiveRecorder::GetLengthSeconds() const
{
	const ScopedLock lock(m_lock);
	if (m_state == stRecording)
	{
		return (NowMs() - m_startMs) / 1000.0;
	}
	// with the accompaniment recorded, until its end (e.g. an Ending after the last note),
	// as it is saved
	const double endMs = m_styleCounts ? std::max(m_endMs, m_styleEndMs) : m_endMs;
	return m_noteCount > 0 ? (endMs - m_startMs) / 1000.0 : 0.0;
}

double LiveRecorder::GetStartMs() const
{
	const ScopedLock lock(m_lock);
	return m_startMs;
}

double LiveRecorder::GetLeadSeconds() const
{
	const ScopedLock lock(m_lock);
	return m_leadMs / 1000.0;
}

double LiveRecorder::GetEndMs(bool withStyle) const
{
	const ScopedLock lock(m_lock);
	return withStyle ? std::max(m_endMs, m_styleEndMs) : m_endMs;
}

double LiveRecorder::GetSecondsSinceLastEvent() const
{
	const ScopedLock lock(m_lock);
	return m_state == stRecording ? (NowMs() - m_lastEventMs) / 1000.0 : 0.0;
}

int LiveRecorder::GetHeldNoteCount() const
{
	const ScopedLock lock(m_lock);
	int count = 0;
	for (int source = 1; source < srcStyle9; source++) // not the accompaniment
	{
		for (int note = 0; note < 128; note++)
		{
			count += m_held[source][note] > 0 ? 1 : 0;
		}
		count += m_pedal[source] > 0 ? 1 : 0;
	}
	return count;
}

// Writes the events of a source into the track with the notes moved to the grid.
// Returns the time of the last event (ticks).
size_t LiveRecorder::SectionOf(const std::vector<MeasureSection>& measures, double tick)
{
	size_t index = 0;
	while (index + 1 < measures.size() && measures[index + 1].tick <= tick)
	{
		index++;
	}
	return index;
}

double LiveRecorder::SnapToGrid(double tick, double grid, const std::vector<MeasureSection>& measures)
{
	// (a tick a little before a measure line belongs to the next measure)
	const MeasureSection& section = measures[SectionOf(measures, tick + grid / 2.0)];
	const double measure = std::max(0.0, std::floor((tick + grid / 2.0 - section.tick) / section.measureTicks));
	const double start = section.tick + measure * section.measureTicks;
	const double offset = std::floor((tick - start) / grid + 0.5) * grid;
	return start + jlimit(0.0, section.measureTicks, offset);
}

double LiveRecorder::AddQuantized(MidiMessageSequence& track, int source, int channel,
	int grid, bool quantizeEnds, int tripletTicks, bool fillGaps,
	const std::vector<MeasureSection>& measures) const
{
	struct Note
	{
		double on;
		double off;
		MidiMessage onMessage;
		MidiMessage offMessage;
		bool dropped;
	};
	struct Out
	{
		double tick;
		int kind; // at the same time: note offs, then the other messages, then note ons
		MidiMessage message;
	};

	std::vector<Note> notes;
	std::vector<Out> out;
	std::vector<size_t> open[128]; // notes not ended yet, by note number

	for (const Event& event : m_events)
	{
		if (event.source != source)
		{
			continue;
		}
		MidiMessage message(event.message);
		message.setChannel(channel);
		message.setTimeStamp(0); // see Save
		const double tick = std::floor(TickOf(event.time) + 0.5);
		if (message.isNoteOn())
		{
			const int number = message.getNoteNumber();
			open[number].push_back(notes.size());
			notes.push_back({tick, tick + grid, message, MidiMessage::noteOff(channel, number), false});
		}
		else if (message.isNoteOff())
		{
			std::vector<size_t>& list = open[message.getNoteNumber()];
			if (!list.empty())
			{
				Note& note = notes[list.front()];
				note.off = tick;
				note.offMessage = message;
				list.erase(list.begin());
			}
		}
		else
		{
			out.push_back({tick, 1, message});
		}
	}

	// The measure is divided into windows: the shortest length that the grid and a group
	// of three triplet steps both fit into. In a window the notes are moved either to the
	// grid or to the triplet grid. A note played a little before a window belongs to it.
	// The measures are counted from the beginning of their time signature section, so the
	// windows follow the measure lines of the file after a time signature change too.
	const bool triplets = tripletTicks > 0;
	const double window = triplets ? (double)std::lcm(grid, tripletTicks * 3) : grid * 2.0;
	const double tripletGrid = triplets ? tripletTicks : grid;
	const double early = std::min((double)grid, tripletGrid) / 2.0;
	struct Place
	{
		long long key;  // identifies the window
		double start;   // beginning of the window
		double length;  // the last window of a measure can be shorter
		double offset;  // position in the window (negative: a little before it)
	};
	auto placeOf = [=, &measures](double tick)
		{
			const double shifted = tick + early;
			const size_t sectionIndex = SectionOf(measures, shifted);
			const MeasureSection& section = measures[sectionIndex];
			const double measureTicks = section.measureTicks;
			const double measure = std::floor((shifted - section.tick) / measureTicks);
			const double inMeasure = shifted - section.tick - measure * measureTicks;
			const double index = std::floor(inMeasure / window);
			const double start = section.tick + measure * measureTicks + index * window;
			return Place{((long long)sectionIndex << 44) + (long long)measure * 4096 + (long long)index, start,
				std::min(window, measureTicks - index * window), tick - start};
		};
	auto snap = [](const Place& place, double step)
		{
			double offset = std::floor(place.offset / step + 0.5) * step;
			// the end of the window (the beginning of the next one) is a grid point too
			if (offset > place.length || std::abs(place.offset - place.length) < std::abs(place.offset - offset))
			{
				offset = place.length;
			}
			return place.start + offset;
		};

	// which windows are played in triplets: where the notes are clearly nearer to the
	// triplet grid (in doubt the plain grid is kept)
	std::map<long long, bool> tripletWindows;
	if (triplets)
	{
		std::map<long long, std::pair<double, double>> errors; // plain, triplet
		for (const Note& note : notes)
		{
			const Place place = placeOf(note.on);
			std::pair<double, double>& error = errors[place.key];
			error.first += std::abs(note.on - snap(place, grid));
			error.second += std::abs(note.on - snap(place, tripletGrid));
		}
		for (const auto& item : errors)
		{
			tripletWindows[item.first] = item.second.second < item.second.first * 0.8;
		}
	}
	auto stepOf = [&](const Place& place)
		{
			const auto found = tripletWindows.find(place.key);
			return found != tripletWindows.end() && found->second ? tripletGrid : (double)grid;
		};

	std::vector<double> lengths;  // as played
	std::vector<double> steps;    // the grid step where the note begins
	std::vector<double> rawEnds;
	std::vector<double> begins;   // the beginnings on the grid, sorted
	for (Note& note : notes)
	{
		lengths.push_back(std::max(1.0, note.off - note.on));
		rawEnds.push_back(note.off);
		const Place onPlace = placeOf(note.on);
		steps.push_back(stepOf(onPlace));
		note.on = std::max(0.0, snap(onPlace, steps.back()));
		begins.push_back(note.on);
	}
	std::sort(begins.begin(), begins.end());

	for (size_t i = 0; i < notes.size(); i++)
	{
		Note& note = notes[i];
		if (quantizeEnds)
		{
			// a note is at least one grid step long if its end is moved to the grid too
			const Place offPlace = placeOf(rawEnds[i]);
			note.off = std::max(note.on + steps[i], snap(offPlace, stepOf(offPlace)));
		}
		else
		{
			note.off = note.on + lengths[i];
		}
		if (fillGaps)
		{
			// up to the next note, if the note was held for at least half of the way
			const auto next = std::upper_bound(begins.begin(), begins.end(), note.on);
			if (next != begins.end() && note.off < *next && lengths[i] >= (*next - note.on) * 0.5)
			{
				note.off = *next;
			}
		}
	}

	// notes of the same pitch must not overlap: two notes moved to the same time become
	// one note, and a note ends when the next one of the same pitch begins
	size_t last[128];
	bool hasLast[128] = {};
	for (size_t i = 0; i < notes.size(); i++)
	{
		Note& note = notes[i];
		const int number = note.onMessage.getNoteNumber();
		if (hasLast[number])
		{
			Note& previous = notes[last[number]];
			if (note.on <= previous.on)
			{
				previous.off = std::max(previous.off, note.off);
				note.dropped = true;
				continue;
			}
			if (previous.off > note.on)
			{
				previous.off = note.on;
			}
		}
		last[number] = i;
		hasLast[number] = true;
	}

	for (const Note& note : notes)
	{
		if (!note.dropped)
		{
			out.push_back({note.on, 2, note.onMessage});
			out.push_back({note.off, 0, note.offMessage});
		}
	}
	std::stable_sort(out.begin(), out.end(), [](const Out& a, const Out& b)
		{
			return a.tick < b.tick || (a.tick == b.tick && a.kind < b.kind);
		});

	double lastTick = 0;
	for (const Out& item : out)
	{
		track.addEvent(item.message, item.tick);
		lastTick = std::max(lastTick, item.tick);
	}
	return lastTick;
}

bool LiveRecorder::Save(const File& file, int tempo, int beatNumerator, int beatDenominator,
	bool includeStyle, int reverbType, String& error, int quantizeTicks, bool quantizeEnds,
	int tripletTicks, bool fillGaps, bool styleOnly) const
{
	const ScopedLock lock(m_lock);
	if (m_noteCount == 0)
	{
		error = "Nothing was recorded";
		return false;
	}

	// the end of what is written: the accompaniment may go on after the player's last note
	const double endTime = (styleOnly ? m_styleEndMs : includeStyle ? std::max(m_endMs, m_styleEndMs) : m_endMs) -
		m_startMs + 1.0;

	int startTempo = tempo;
	std::vector<std::pair<double, int>> tempoChanges;
	MakeTempoMap(endTime, quantizeTicks, startTempo, tempoChanges);
	const std::vector<TimeSignatureChange> timeSignatures = MakeTimeSignatures(beatNumerator, beatDenominator, endTime);
	// the measures of the file, for the quantization: the notes and the chords are moved
	// to the grid of the measure they are in
	const std::vector<MeasureSection> measures = MeasuresOf(timeSignatures);

	bool used[NumSources + 1] = {};
	if (!FindUsedSources(used, includeStyle, styleOnly))
	{
		error = "No accompaniment was recorded";
		return false;
	}
	int channelOf[NumSources + 1] = {};
	AssignChannels(used, channelOf);

	MidiFile midiFile;
	midiFile.setTicksPerQuarterNote(TicksPerQuarter);
	midiFile.addTrack(MakeConductorTrack(timeSignatures, startTempo, tempoChanges, measures, endTime,
		quantizeTicks, reverbType));
	int skipped = 0;
	for (int source = 1; source <= NumSources; source++)
	{
		if (!used[source])
		{
			continue;
		}
		if (channelOf[source] == 0)
		{
			skipped++; // no free channel
			continue;
		}
		midiFile.addTrack(MakeSourceTrack(source, channelOf[source], quantizeTicks, quantizeEnds,
			tripletTicks, fillGaps, measures));
	}

	// the file is written without the lock (the MIDI file is complete): the recording of
	// incoming notes is not held up while the disk is busy
	const ScopedUnlock unlock(m_lock);
	if (!WriteMidiFile(file, midiFile, error))
	{
		return false;
	}
	if (skipped > 0)
	{
		error = "Not all parts fit into the 16 MIDI channels";
	}
	return true;
}

// The tempo of the beginning: the one when the recording was started (startTempo, in), or
// the last one set before the music began (while armed or counting in, or before the first
// note: these changes are at the beginning of the recording). The tempo map
// (m_saveTempoMap, see TickOf): the tempo of the beginning, then the changes made while
// recording (tempoChanges: tick, tempo); the same tempo again is not a change. A change at
// the very beginning becomes the tempo of the beginning (startTempo, out). Lock held.
void LiveRecorder::MakeTempoMap(double endTime, int quantizeTicks, int& startTempo,
	std::vector<std::pair<double, int>>& tempoChanges) const
{
	const int ticksPerQuarter = TicksPerQuarter;
	for (const TempoEvent& event : m_tempos)
	{
		if (event.time < 1.0)
		{
			startTempo = event.tempo;
		}
	}
	const double ticksPerMs = startTempo * ticksPerQuarter / 60000.0;

	m_saveTempoMap.clear();
	m_saveTempoMap.push_back({0.0, 0.0, ticksPerMs});
	{
		int lastTempo = startTempo;
		for (const TempoEvent& event : m_tempos)
		{
			if (event.tempo == lastTempo || event.time > endTime)
			{
				continue;
			}
			if (event.time < 1.0)
			{
				continue; // before the music: already the tempo of the beginning
			}
			double tick = std::floor(TickOf(event.time) + 0.5);
			if (quantizeTicks > 0)
			{
				tick = std::floor(tick / quantizeTicks + 0.5) * quantizeTicks; // on the grid, like the notes
			}
			const double time = m_saveTempoMap.back().time + (tick - m_saveTempoMap.back().tick) / m_saveTempoMap.back().ticksPerMs;
			if (tick <= m_saveTempoMap.back().tick)
			{
				if (tempoChanges.empty())
				{
					// at the very beginning (e.g. moved to the grid line 0): it is the tempo of
					// the beginning
					startTempo = event.tempo;
					m_saveTempoMap.front().ticksPerMs = event.tempo * ticksPerQuarter / 60000.0;
					lastTempo = event.tempo;
					continue;
				}
				// two changes at the same place: the later one counts
				m_saveTempoMap.back().ticksPerMs = event.tempo * ticksPerQuarter / 60000.0;
				tempoChanges.back().second = event.tempo;
			}
			else
			{
				m_saveTempoMap.push_back({time, tick, event.tempo * ticksPerQuarter / 60000.0});
				tempoChanges.push_back({tick, event.tempo});
			}
			lastTempo = event.tempo;
		}
	}
}

// The time signatures: the one of the beginning, then the changes made while recording,
// each moved to the measure line (of the time signature before it) nearest to it, so
// the measures of the file stay whole. Two changes at the same line: the later one
// counts (e.g. the piano sets the style's own time signature, then the program the one
// in its name); a change to the same time signature is not written. Lock held.
std::vector<LiveRecorder::TimeSignatureChange> LiveRecorder::MakeTimeSignatures(int beatNumerator,
	int beatDenominator, double endTime) const
{
	const int ticksPerQuarter = TicksPerQuarter;
	std::vector<TimeSignatureChange> timeSignatures{{0.0, beatNumerator, beatDenominator}};
	for (const TimeSignatureEvent& event : m_timeSignatures)
	{
		if (event.time > endTime)
		{
			continue;
		}
		const TimeSignatureChange& last = timeSignatures.back();
		const double measureTicks = ticksPerQuarter * 4.0 * std::max(1, last.numerator) / std::max(1, last.denominator);
		const double measures = std::floor((TickOf(event.time) - last.tick) / measureTicks + 0.5);
		const double tick = last.tick + std::max(0.0, measures) * measureTicks;
		if (tick <= last.tick)
		{
			timeSignatures.back().numerator = event.numerator; // at the same line: the later one
			timeSignatures.back().denominator = event.denominator;
		}
		else
		{
			timeSignatures.push_back({tick, event.numerator, event.denominator});
		}
	}
	for (size_t i = 1; i < timeSignatures.size(); )
	{
		if (timeSignatures[i].numerator == timeSignatures[i - 1].numerator &&
			timeSignatures[i].denominator == timeSignatures[i - 1].denominator)
		{
			timeSignatures.erase(timeSignatures.begin() + (long)i); // no change
		}
		else
		{
			i++;
		}
	}
	return timeSignatures;
}

std::vector<LiveRecorder::MeasureSection> LiveRecorder::MeasuresOf(const std::vector<TimeSignatureChange>& timeSignatures)
{
	const int ticksPerQuarter = TicksPerQuarter;
	std::vector<MeasureSection> measures;
	for (const TimeSignatureChange& change : timeSignatures)
	{
		measures.push_back({change.tick,
			ticksPerQuarter * 4.0 * std::max(1, change.numerator) / std::max(1, change.denominator)});
	}
	return measures;
}

// The sources that played notes (used): without the accompaniment unless it is asked for;
// only the accompaniment with styleOnly (false if it played nothing). Lock held.
bool LiveRecorder::FindUsedSources(bool used[NumSources + 1], bool includeStyle, bool styleOnly) const
{
	for (const Event& event : m_events)
	{
		if (event.message.isNoteOn())
		{
			used[event.source] = true;
		}
	}
	if (!includeStyle && !styleOnly)
	{
		for (int source = srcStyle9; source <= NumSources; source++)
		{
			used[source] = false;
		}
	}
	if (styleOnly)
	{
		bool any = false;
		for (int source = 0; source <= NumSources; source++)
		{
			if (source < srcStyle9)
			{
				used[source] = false;
			}
			any = any || used[source];
		}
		if (!any)
		{
			return false;
		}
	}
	return true;
}

// MIDI channel of each source: the accompaniment keeps its channels (9..16); a Mixer
// channel keeps its number if it is free; the keyboard parts take the first free
// channels (channel 10 is the drum channel). 0: no free channel.
void LiveRecorder::AssignChannels(const bool used[NumSources + 1], int channelOf[NumSources + 1])
{
	bool taken[17] = {};
	for (int source = srcStyle9; source <= NumSources; source++)
	{
		if (used[source])
		{
			channelOf[source] = 9 + (source - srcStyle9);
			taken[channelOf[source]] = true;
		}
	}
	auto freeChannel = [&taken]()
		{
			for (int channel = 1; channel <= 16; channel++)
			{
				if (!taken[channel] && channel != 10)
				{
					return channel;
				}
			}
			return 0;
		};
	for (int source = srcMixer1; source < srcMain; source++)
	{
		if (used[source])
		{
			const int own = source - srcMixer1 + 1;
			const int channel = !taken[own] ? own : freeChannel();
			channelOf[source] = channel;
			taken[channel] = true;
		}
	}
	for (int source = srcMain; source <= srcLeft; source++)
	{
		if (used[source])
		{
			const int channel = freeChannel();
			channelOf[source] = channel;
			taken[channel] = true;
		}
	}
}

// The conductor track: time signatures, tempo, key, the chords the piano recognized, the
// reverb type. Lock held.
MidiMessageSequence LiveRecorder::MakeConductorTrack(const std::vector<TimeSignatureChange>& timeSignatures,
	int startTempo, const std::vector<std::pair<double, int>>& tempoChanges,
	const std::vector<MeasureSection>& measures, double endTime, int quantizeTicks, int reverbType) const
{
	MidiMessageSequence conductor;
	for (const TimeSignatureChange& change : timeSignatures)
	{
		// written by hand: 24 MIDI clocks per metronome click and 8 thirty-second notes
		// per quarter note, the usual values (some programs do not accept others)
		int power = 0;
		while ((1 << (power + 1)) <= std::max(1, change.denominator)) power++;
		const uint8 data[] = {0xff, 0x58, 0x04, (uint8)jlimit(1, 127, change.numerator), (uint8)power, 24, 8};
		conductor.addEvent(MidiMessage(data, (int)sizeof(data), change.tick));
	}
	conductor.addEvent(MidiMessage::tempoMetaEvent(60000000 / std::max(1, startTempo)), 0);
	for (const auto& change : tempoChanges)
	{
		MidiMessage message = MidiMessage::tempoMetaEvent(60000000 / std::max(1, change.second));
		message.setTimeStamp(change.first);
		conductor.addEvent(message);
	}
	if (m_keySharps != NoValue)
	{
		conductor.addEvent(MidiMessage::keySignatureMetaEvent(m_keySharps, m_keyMinor), 0);
	}

	// The chords the piano recognized: as chords of Yamaha's XF format (a sequencer
	// specific meta event: 43 7B 01 root type bass-root bass-type) and by their names as
	// text. With quantization they are moved to the grid like the notes.
	{
		int lastChord = -1;
		double lastTick = -1;
		for (const ChordEvent& event : m_chords)
		{
			if (event.time > endTime || event.chord == lastChord)
			{
				continue; // after the end of the recording, or the same chord again
			}
			double tick = std::floor(TickOf(event.time) + 0.5);
			if (quantizeTicks > 0)
			{
				tick = SnapToGrid(tick, quantizeTicks, measures);
			}
			tick = std::max(tick, lastTick);
			lastTick = tick;
			lastChord = event.chord;

			const int root = (event.chord >> 24) & 0x7f;
			const int type = (event.chord >> 16) & 0x7f;
			int bassRoot = (event.chord >> 8) & 0x7f;
			int bassType = event.chord & 0x7f;
			if (root == 0x7f)
			{
				bassRoot = bassType = 0x7f; // no chord
			}
			else if (bassRoot == root)
			{
				bassRoot = bassType = 0x7f; // no separate bass note
			}
			const uint8 data[] = {0xff, 0x7f, 0x07, 0x43, 0x7b, 0x01, (uint8)root, (uint8)type, (uint8)bassRoot, (uint8)bassType};
			conductor.addEvent(MidiMessage(data, (int)sizeof(data), tick));

			const String name = chordName ? chordName(event.chord) : String();
			if (name.isNotEmpty())
			{
				MidiMessage text = MidiMessage::textMetaEvent(1, name);
				text.setTimeStamp(tick);
				conductor.addEvent(text);
			}
		}
	}
	if (reverbType != NoValue)
	{
		const uint8 data[] = {0x43, 0x10, 0x4c, 0x02, 0x01, 0x00,
			(uint8)((reverbType >> 8) & 0x7f), (uint8)(reverbType & 0x7f)};
		conductor.addEvent(MidiMessage::createSysExMessage(data, sizeof(data)), 0);
	}
	return conductor;
}

// The track of a source on its MIDI channel: its name and voice, its mixer settings, and
// what it played (moved to the grid with quantization, except the accompaniment). Lock
// held.
MidiMessageSequence LiveRecorder::MakeSourceTrack(int source, int channel, int quantizeTicks,
	bool quantizeEnds, int tripletTicks, bool fillGaps, const std::vector<MeasureSection>& measures) const
{
	static const char* names[] = {"", "", "", "Main", "Layer", "Left"};
	// the parts of the accompaniment on MIDI channel 9..16, as Yamaha names them
	static const char* styleNames[] = {"Rhythm 1", "Rhythm 2", "Bass", "Chord 1", "Chord 2", "Pad", "Phrase 1", "Phrase 2"};

	MidiMessageSequence track;
	// voice and mixer settings
	const Setup& setup = source >= srcStyle9 ? m_styleSetup[source - srcStyle9] : m_setup[source];

	// the name of the track: the part and its voice (e.g. "Main: Pop Grand"); the
	// voice also as the instrument name of the track
	String name = source < srcMain ? "Mixer " + String(source) :
		source < srcStyle9 ? String(names[source - srcMain + 3]) :
		String(styleNames[jlimit(0, 7, source - srcStyle9)]);
	const String voiceName = setup.voice != NoValue ? Presets::VoiceName(setup.voice) : String();
	if (voiceName.isNotEmpty())
	{
		name += ": " + voiceName;
	}
	track.addEvent(MidiMessage::textMetaEvent(3, name), 0);
	if (voiceName.isNotEmpty())
	{
		track.addEvent(MidiMessage::textMetaEvent(4, voiceName), 0);
	}
	if (setup.partMode != NoValue)
	{
		const uint8 data[] = {0x43, 0x10, 0x4c, 0x08, (uint8)(channel - 1), 0x07, (uint8)setup.partMode};
		track.addEvent(MidiMessage::createSysExMessage(data, sizeof(data)), 0);
	}
	if (setup.voice != NoValue)
	{
		track.addEvent(MidiMessage::controllerEvent(channel, 0, (setup.voice >> 16) & 0x7f), 0);
		track.addEvent(MidiMessage::controllerEvent(channel, 32, (setup.voice >> 8) & 0x7f), 0);
		track.addEvent(MidiMessage::programChange(channel, setup.voice & 0x7f), 0);
	}
	if (setup.volume != NoValue) track.addEvent(MidiMessage::controllerEvent(channel, 7, jlimit(0, 127, setup.volume)), 0);
	if (setup.pan != NoValue) track.addEvent(MidiMessage::controllerEvent(channel, 10, jlimit(0, 127, setup.pan)), 0);
	if (setup.reverb != NoValue) track.addEvent(MidiMessage::controllerEvent(channel, 91, jlimit(0, 127, setup.reverb)), 0);

	double lastTick = 0;
	if (quantizeTicks > 0 && source < srcStyle9)
	{
		lastTick = AddQuantized(track, source, channel, quantizeTicks, quantizeEnds,
			tripletTicks, fillGaps, measures);
	}
	else
	{
		for (const Event& event : m_events)
		{
			if (event.source != source)
			{
				continue;
			}
			MidiMessage message(event.message);
			message.setChannel(channel);
			// addEvent adds its time to the time stamp of the message: messages coming from a
			// MIDI input carry the time of their arrival, which must not be added
			message.setTimeStamp(0);
			const double tick = std::floor(TickOf(event.time) + 0.5);
			track.addEvent(message, tick);
			lastTick = std::max(lastTick, tick);
		}
	}
	track.addEvent(MidiMessage::endOfTrack(), lastTick + 1);
	track.updateMatchedPairs();
	return track;
}

// The file is written into a temporary file next to it first, and replaces the old file
// only if every byte was written (e.g. not on a full disk): so a failed save neither
// destroys an earlier recording of the same name nor reports success.
bool LiveRecorder::WriteMidiFile(const File& file, const MidiFile& midiFile, String& error)
{
	file.getParentDirectory().createDirectory();
	TemporaryFile temporary(file);
	{
		FileOutputStream stream(temporary.getFile());
		if (!stream.openedOk() || !midiFile.writeTo(stream, 1))
		{
			error = "Cannot write the file";
			return false;
		}
		stream.flush();
		if (stream.getStatus().failed())
		{
			error = "Cannot write the file";
			return false;
		}
	}
	if (!temporary.overwriteTargetFileWithTemporary())
	{
		error = "Cannot write the file";
		return false;
	}
	return true;
}
