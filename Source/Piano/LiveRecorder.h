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

// Records what is played live (virtual keyboard, MIDI In, the piano's own keys and,
// optionally, the piano's accompaniment) and writes it into a standard MIDI file,
// together with the voices and mixer settings, so that it sounds the same when played.
//
// The played messages come from different "sources"; each source becomes one MIDI
// channel (and one track) of the file.
class LiveRecorder
{
public:
	// Sources
	enum
	{
		srcMixer1 = 1,      // Live Play on Mixer channel 1..16: srcMixer1 + (channel - 1)
		srcMain = 17,       // the piano's keyboard parts
		srcLayer = 18,
		srcLeft = 19,
		srcStyle9 = 20,     // accompaniment, MIDI channel 9..16: srcStyle9 + (channel - 9)
		NumSources = srcStyle9 + 7 // (the last one: MIDI channel 16)
	};

	static const int NoValue = -1;

	// Voice and mixer settings of a source, written at the beginning of the file.
	struct Setup
	{
		int voice = NoValue;    // 0x00MMLLPP (bank MSB, bank LSB, program)
		int volume = NoValue;   // 0..127
		int pan = NoValue;      // 0..127 (64: centre)
		int reverb = NoValue;   // 0..127
		int partMode = NoValue; // XG part mode (accompaniment: drum parts)
	};

	enum State { stIdle, stArmed, stCountIn, stRecording };

	// Automatic start: armed, starts with the first played note.
	void Arm();
	// Starts at once (cancels a previous recording that was not saved).
	void Start();
	// Starts on a downbeat, after the given number of count-in measures (see Beat), or
	// earlier, with the first note played during the count-in.
	void StartCountIn(int measures);
	int GetCountInMeasuresLeft() const;
	// A beat of the metronome or of the playing song (1: the downbeat). A recording that
	// starts while the beats are running begins at the last downbeat, so its measures match
	// the beats: the first measure begins with a rest then (see GetLeadSeconds). After a
	// pause of the beats (the song was stopped) the downbeats before it do not count: if the
	// beats go on in the middle of a measure, its beginning is worked out from the number
	// of the beat and the time between two beats.
	void Beat(int beat);
	// Ends the recording: held notes and the pedal are released in the recording.
	void Stop();
	// Drops the recording.
	void Clear();
	State GetState() const;

	void SetSetup(int source, const Setup& setup);
	// The settings of an accompaniment part (index 0..7: MIDI channel 9..16) as the piano
	// reports them; the values that are not known (NoValue) keep what was heard on MIDI.
	void SetStyleSetup(int index, const Setup& setup);
	// The key signature written into the file: the number of sharps (positive) or flats
	// (negative), major or minor; SetNoKeySignature: none is written.
	void SetKeySignature(int sharps, bool minor) { const ScopedLock lock(m_lock); m_keySharps = jlimit(-7, 7, sharps); m_keyMinor = minor; }
	void SetNoKeySignature() { const ScopedLock lock(m_lock); m_keySharps = NoValue; }

	// A chord recognized by the piano (root, type, bass root, bass type in one number,
	// 0xRRTTBBbb; 0x7f in the root: no chord); thread safe. The chords are written into
	// the file in Yamaha's XF format, and by their names as text if chordName is set.
	void AddChord(int chord);

	// The tempo has changed (beats per minute) while recording; thread safe. The change is
	// written into the file at its time, and the music after it is placed by the new
	// tempo, so it sounds as it was played and its measures stay in place.
	void AddTempo(int tempo);
	// The time signature has changed while recording (e.g. a style with another time
	// signature was chosen); thread safe. It is written into the file at the measure line
	// nearest to its time, only if it differs from the one before.
	void AddTimeSignature(int numerator, int denominator);
	std::function<String(int chord)> chordName;

	// The accompaniment is recorded too (the Recording window's option): then it also
	// starts an armed recording (its first note, e.g. after the style's Start button), and
	// the automatic stop waits for it too (see GetSecondsSinceLastEvent).
	void SetStyleCounts(bool counts) { const ScopedLock lock(m_lock); m_styleCounts = counts; }

	// A played message of a source (the channel of the message is ignored); thread safe.
	void Add(int source, const MidiMessage& message);
	// A message of the piano's accompaniment (channel 9..16): the voices and settings are
	// always remembered (they are sent when the style is chosen), the rest is recorded.
	void AddStyle(const MidiMessage& message);

	bool HasData() const;
	// A recording is going on, or the finished recording has not been saved yet.
	bool IsUnsaved() const;
	void MarkSaved();
	int GetNoteCount() const;
	double GetLengthSeconds() const;         // from the start to now (recording) or to the end
	double GetSecondsSinceLastEvent() const; // while recording
	// Where the recording begins and ends on the clock of the program
	// (Time::getMillisecondCounterHiRes): what is written into the file begins at the
	// first and ends at the second (withStyle: with the accompaniment, if that ends later).
	double GetStartMs() const;
	// The rest at the beginning of the recording, when it was started in the middle of a
	// measure (the time from the downbeat to the start); 0 if it began where it was started.
	double GetLeadSeconds() const;
	double GetEndMs(bool withStyle) const;
	int GetHeldNoteCount() const;            // notes and pedals held now

	// Writes the recording; tempo in quarter notes per minute. The accompaniment is left
	// out if includeStyle is false. reverbType: XG reverb type (MSB << 8 | LSB) or NoValue.
	// quantizeTicks: if not 0, the beginning of every played note is moved to the nearest
	// multiple of this many ticks (see TicksPerQuarter), keeping the length of the note;
	// with quantizeEnds the end of the note is moved to the grid too. If tripletTicks is
	// not 0, it is a second grid (320: quarter-note triplets, 160: eighth-note triplets,
	// 80: sixteenth-note triplets): the measure is divided into the shortest parts that
	// both grids fit into, and each part uses the grid that fits its played notes better.
	// With fillGaps a note is lengthened to the beginning of the next note if it was held
	// for at least half of the time between them (no short rests in the score; notes
	// played short stay short). The accompaniment, the pedal and the other controllers
	// are not changed; the recording itself is not changed either.
	static const int TicksPerQuarter = 480;
	bool Save(const File& file, int tempo, int beatNumerator, int beatDenominator,
		bool includeStyle, int reverbType, String& error,
		int quantizeTicks = 0, bool quantizeEnds = false, int tripletTicks = 0,
		bool fillGaps = false, bool styleOnly = false) const;
	// (styleOnly: only the accompaniment is written, without the player's parts; e.g. into a
	// file of its own next to the player's. The times are the same as in the player's file.)

private:
	struct Event
	{
		double time; // milliseconds from the start
		int source;
		MidiMessage message;
	};

	mutable CriticalSection m_lock;
	State m_state = stIdle;
	double m_startMs = 0;
	double m_lastEventMs = 0;
	double m_endMs = 0;
	// the last accompaniment event: the accompaniment may go on after the last note of the
	// player (e.g. an Ending), its notes are released at the end of the accompaniment
	double m_lastStyleEventMs = 0;
	bool m_styleCounts = false; // see SetStyleCounts
	double m_styleEndMs = 0;
	// a tempo or time signature set while armed or counting in: the one of the beginning
	int m_pendingTempo = NoValue;
	int m_pendingNumerator = NoValue;
	int m_pendingDenominator = NoValue;
	double m_lastBeatMs = 0;
	double m_lastDownbeatMs = 0; // 0: not known (no beats yet, or the beats have paused since)
	int m_lastBeat = 0;          // the number of the last beat
	bool m_alignPending = false; // the recording began without a known downbeat: see Beat
	double m_leadMs = 0;         // see GetLeadSeconds
	int m_downbeatsLeft = 0;
	std::vector<Event> m_events;
	Setup m_setup[NumSources + 1];
	int m_noteCount = 0;
	bool m_saved = false;
	int m_keySharps = NoValue;
	static const int NoChord = 0x7f7f7f7f;
	struct ChordEvent
	{
		double time; // milliseconds from the start
		int chord;
	};
	std::vector<ChordEvent> m_chords;
	struct TempoEvent
	{
		double time; // milliseconds from the start
		int tempo;
	};
	std::vector<TempoEvent> m_tempos;
	struct TimeSignatureEvent
	{
		double time; // milliseconds from the start
		int numerator;
		int denominator;
	};
	std::vector<TimeSignatureEvent> m_timeSignatures;
	// while a file is written: where the tempo changes (time, tick, ticks per millisecond)
	struct TempoSegment
	{
		double time;
		double tick;
		double ticksPerMs;
	};
	mutable std::vector<TempoSegment> m_saveTempoMap;
	double TickOf(double timeMs) const; // not rounded
	void ClearPending(); // forgets the tempo and time signature set while armed (lock held)
	int m_currentChord = NoChord;
	bool m_keyMinor = false;
	int m_held[NumSources + 1][128] = {}; // held notes of each source
	int m_pedal[NumSources + 1] = {};     // sustain pedal value of each source

	// the accompaniment channels as the piano has set them (bank, program, controllers)
	int m_styleBankMsb[8] = {};
	int m_styleBankLsb[8] = {};
	Setup m_styleSetup[8];

	void ResetBuffers();
	void Begin(double nowMs, bool alignToDownbeat);
	void MoveStart(double newStartMs);
	void Store(int source, const MidiMessage& message, double nowMs);
	// A part of the written file with one time signature: where it begins and how long its
	// measures are (in ticks). The parts follow each other; the first begins at 0.
	struct MeasureSection
	{
		double tick;
		double measureTicks;
	};
	// The section a tick belongs to (the last one beginning at or before it).
	static size_t SectionOf(const std::vector<MeasureSection>& measures, double tick);
	// The grid point nearest to the tick: the grid is counted from the measure line, and
	// the end of the measure is a grid point too (the measure need not be a multiple of the
	// grid, e.g. 3/8 with a quarter-note grid).
	static double SnapToGrid(double tick, double grid, const std::vector<MeasureSection>& measures);
	double AddQuantized(MidiMessageSequence& track, int source, int channel,
		int grid, bool quantizeEnds, int tripletTicks, bool fillGaps,
		const std::vector<MeasureSection>& measures) const;
	static bool IsRecordable(const MidiMessage& message);

	// the parts of Save (see there)
	struct TimeSignatureChange
	{
		double tick;
		int numerator;
		int denominator;
	};
	void MakeTempoMap(double endTime, int quantizeTicks, int& startTempo,
		std::vector<std::pair<double, int>>& tempoChanges) const;
	std::vector<TimeSignatureChange> MakeTimeSignatures(int beatNumerator, int beatDenominator, double endTime) const;
	static std::vector<MeasureSection> MeasuresOf(const std::vector<TimeSignatureChange>& timeSignatures);
	bool FindUsedSources(bool used[NumSources + 1], bool includeStyle, bool styleOnly) const;
	static void AssignChannels(const bool used[NumSources + 1], int channelOf[NumSources + 1]);
	MidiMessageSequence MakeConductorTrack(const std::vector<TimeSignatureChange>& timeSignatures, int startTempo,
		const std::vector<std::pair<double, int>>& tempoChanges, const std::vector<MeasureSection>& measures,
		double endTime, int quantizeTicks, int reverbType) const;
	MidiMessageSequence MakeSourceTrack(int source, int channel, int quantizeTicks,
		bool quantizeEnds, int tripletTicks, bool fillGaps, const std::vector<MeasureSection>& measures) const;
	static bool WriteMidiFile(const File& file, const MidiFile& midiFile, String& error);
};
