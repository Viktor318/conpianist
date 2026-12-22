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
#include "AudioCapture.h"
#include "SongAudio.h"

// Records the sound of songs into audio files (see SongAudio): the songs of a list are
// played one after the other by the own player of the program on the piano, in real time,
// and the sound of the piano coming in on the audio input is written into a FLAC file
// beside the MIDI file of each song, normalized, with the info file of the song.
//
// The recording of a song begins exactly where the song begins (the player tells when
// that was) and lasts until the sound has faded after the end of the song. A song is
// left out if it has such a recording already, or has no MIDI file. A song that cannot
// be loaded or recorded is left out too, and the next one follows. Nothing is left
// beside the song unless its recording succeeded: the audio is written to a temporary
// file first. The run ends, and what it was doing is dropped, when it is cancelled,
// when the playback is stopped by hand, when another song or player is chosen, or when
// the audio input stops.
//
// There are two kinds of recording (see SongAudio), chosen when the run is started:
//   - the whole song in one file: the song is played once;
//   - its parts in a file each: the song is played once for each of its parts (right
//     hand, left hand, backing) that has notes, with the other parts switched off. The
//     files of a song get the same gain, by which the files played together are
//     normalized: together they sound as the song does, and do not go over full scale. A part that turns out silent gets no file.
//     The files are put beside the song only when every pass of the song has succeeded.
//
// Before the first song a quiet test note is played on the piano: it has to arrive on the
// audio input, clearly above the noise that is there without it. If it does not (twice),
// nothing is recorded: the run ends with Report::noTestSound.
//
// Used on the message thread only (the file is written on a thread of its own). What it
// needs of the program is behind Host, so it can be tested without the piano.
class SongConverter : private Timer
{
public:
	struct Song
	{
		File file;    // the MIDI file (may not exist)
		String title;
	};

	class Host
	{
	public:
		virtual ~Host() = default;
		// The run begins and ends: the own player on the piano is chosen (and what was
		// there before is given back), the audio input is kept open.
		virtual void BeginSession() = 0;
		virtual void EndSession() = 0;
		// The own player on the piano is chosen by now (it may take a moment after BeginSession).
		virtual bool IsSessionReady() = 0;
		// Still the own player on the piano (the user has not chosen another one).
		virtual bool IsSessionIntact() = 0;
		// The test note (see above): the piano is made ready for it, it is switched on and
		// off, and what was changed for it is given back. EndTest is called after PrepareTest
		// in every case.
		virtual void PrepareTest() = 0;
		virtual void TestNote(bool on) = 0;
		virtual void EndTest() = 0;
		virtual void LoadFile(const File& file) = 0;
		virtual bool IsFileLoaded(const File& file) = 0; // the song of the player is this file
		virtual int GetLoadCount() = 0;                  // counted up when a song is loaded
		// The loaded song is to sound as it is written: its own speed, no transposition,
		// every part on.
		virtual void PrepareSong() = 0;
		// The parts (SongAudio::Part) of the loaded song that have notes.
		virtual void GetPartsPresent(bool present[SongAudio::NumParts]) = 0;
		// Only this part is to sound (SongAudio::Part); -1: every part.
		virtual void SelectPart(int part) = 0;
		virtual void Play() = 0;
		virtual void Stop() = 0;
		virtual bool IsPlaying() = 0;
		virtual double GetSongStartMs() = 0; // while it plays: when the song began (see NowMs)
		virtual int GetMeasure() = 0;
		virtual int GetLastMeasure() = 0;
		virtual AudioCapture& GetCapture() = 0;
		virtual int GetLatencySamples() = 0;
		virtual String GetPianoModel() = 0;
		virtual double NowMs() { return Time::getMillisecondCounterHiRes(); }
	};

	class Listener
	{
	public:
		virtual ~Listener() = default;
		virtual void ConverterChanged() = 0; // the state or the song of the run has changed
	};

	enum State
	{
		stIdle,
		stBeginning, // waiting for the own player on the piano
		stTesting,   // the test note is played
		stLoading,   // the song was asked for
		stSettling,  // loaded and prepared; the audio is armed
		stStarting,  // started; waiting until the player plays
		stPlaying,
		stTail,      // the song has ended; until the sound fades
		stSaving,    // the file is written
		stPassGap,   // before the next pass of the same song
		stGap        // before the next song
	};

	// What a run did (the titles of the songs).
	struct Report
	{
		StringArray converted;
		StringArray skippedExisting; // had a recording already
		StringArray skippedNoFile;   // no MIDI file
		StringArray failed;          // could not be loaded or recorded ...
		StringArray failedReasons;   // ... and why (in English: to be translated when shown)
		bool cancelled = false;      // by the user
		bool noTestSound = false;    // the test note did not arrive on the audio input: nothing was recorded
		String aborted;              // the reason (in English), if the run ended by itself before the end of the list
	};

	explicit SongConverter(Host& host);
	~SongConverter() override;

	void AddListener(Listener* listener) { m_listeners.add(listener); }
	void RemoveListener(Listener* listener) { m_listeners.remove(listener); }

	// Starts a run over the songs (in this order); "separate": the parts in a file each.
	// Does nothing while one is running.
	void Start(const std::vector<Song>& songs, bool separate);
	bool IsSeparate() const { return m_separate; }
	// The pass of the song going on: the part it records (SongAudio::Part; -1: the whole
	// song), its number (from 1) and the number of passes of the song (0: not known yet).
	int GetPassPart() const;
	int GetPassNumber() const { return m_pass + 1; }
	int GetNumPasses() const { return (int)m_passes.size(); }
	void Cancel();
	bool IsRunning() const { return m_state != stIdle; }
	State GetState() const { return m_state; }
	// The song of the run: its index in the list given to Start; -1: none.
	int GetCurrentIndex() const { return IsRunning() ? m_current : -1; }
	int GetNumSongs() const { return (int)m_songs.size(); }
	String GetCurrentTitle() const;
	// While the song plays: how long it has played; else 0.
	double GetElapsedSeconds();
	const Report& GetReport() const { return m_report; } // of the last run
	// (message thread) the run has ended
	std::function<void(const Report& report)> onFinished;

	// One step of the run (called by the timer; by the tests directly).
	void Tick();

	static const int TickMs = 50;
	static const int BeginTimeoutMs = 10000;
	// The test note: a pause (what sounded before fades), the noise is measured, the note
	// sounds and is measured, all this at most TestTries times; a pause before the first song.
	static const int TestPauseMs = 500;
	static const int TestQuietMs = 500;
	static const int TestNoteMs = 600;
	static const int TestTries = 2;
	static constexpr float TestMinLevel = 0.003f; // -50 dBFS: the note has to be louder than this ...
	static constexpr float TestNoiseFactor = 3.0f; // ... and than this many times the noise
	static const int LoadTimeoutMs = 20000;
	static const int SettleMs = 800;       // after the song is loaded and prepared, before it is started
	static const int StartTimeoutMs = 5000;
	static const int TailTimeoutMs = 60000; // the sound has to fade by then (it is cut off then)
	// A sound that stays after the song without fading (a hum on the input) is not waited
	// for: if it is below SteadyLevel and has not got quieter by a third in the last
	// SteadySeconds, the recording is cut there.
	static const int SteadySeconds = 4;
	static constexpr float SteadyLevel = 0.01f; // -40 dBFS
	static const int GapMs = 1500;
	static const int EndMeasures = 2;      // a stop in the last ... measures is the end of the song

private:
	Host& m_host;
	ListenerList<Listener> m_listeners;
	std::vector<Song> m_songs;
	std::vector<bool> m_wanted; // the songs to record (the others are left out)
	State m_state = stIdle;
	int m_current = -1;
	double m_stateMs = 0.0;
	int m_loadCount = 0;
	int m_measure = 0;
	double m_startMs = 0.0;
	SongAudio::Fingerprint m_fingerprint; // of the MIDI file, taken before it is loaded
	Report m_report;
	bool m_session = false;
	enum TestStep { tsPause, tsQuiet, tsNote, tsDone };
	TestStep m_testStep = tsPause;
	int m_testTry = 0;
	float m_testNoise = 0.0f;
	bool m_testPrepared = false; // PrepareTest was called, EndTest not yet
	bool m_testNoteOn = false;
	bool m_separate = false;
	// the passes of the song: the parts to record (-1: the whole song); empty until the song
	// is loaded the first time
	std::vector<int> m_passes;
	int m_pass = -1;
	// (the parts in a file each) what the passes done have given: a temporary file each
	struct PassResult
	{
		int part = -1;
		File file;
		float peak = 0.0f;
		double lengthSeconds = 0.0;
	};
	std::vector<PassResult> m_results;
	bool m_finalizing = false; // the files of the parts are being written beside the song
	float m_commonGain = 1.0f;
	float m_mixPeak = 0.0f;   // the loudest sample of the files of the parts played together (as written)
	// the fading of the sound after the song: the loudest sample of each second so far
	std::vector<float> m_tailSeconds;
	float m_tailPeak = 0.0f;
	double m_tailSecondMs = 0.0;

	// the writing of the file
	std::thread m_saveThread;
	std::atomic<bool> m_saveDone{false};
	std::atomic<bool> m_saveCancel{false};
	bool m_saveOk = false;
	float m_savePeak = 0.0f;
	float m_saveGain = 1.0f;
	String m_saveError;

	void timerCallback() override;
	void setState(State state);
	void changed();
	void beginTest();
	void tickTest(double inState);
	void setTestStep(TestStep step);
	void endTest();
	void next();              // the next song to record, or the end of the run
	void beginSong(int index);
	void beginPass();
	void endPass();
	void beginFinalize();
	void endFinalize();
	void deleteResults();
	bool writeInfo(const File& midiFile, const SongAudio::Recording& recording);
	void failSong(const String& reason);
	void abort(const String& reason);
	void finish();
	void dropSong();          // stops the player and the audio of the song going on
	void beginSave();
	void endSave();
	void joinSave();

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SongConverter)
};
