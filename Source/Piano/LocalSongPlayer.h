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
#include "SongAudioPlayer.h"

#include <functional>
#include <vector>

// Plays a standard MIDI file by sending its events to a MIDI output in real time.
// Used when the piano is connected via a MIDI port (USB) instead of the network:
// in that case the song cannot be uploaded to the piano's own player, so ConPianist
// plays it itself and the piano (or any other MIDI device) just produces the sound.
//
// Positions are 1-based (measure 1, beat 1 is the start of the song), the same way
// the piano reports them, so the rest of the program can use them unchanged.
// The measures without notes at the beginning of a song file (the setup measure of
// Yamaha's song files, and empty measures before the first note) are not measures of the
// song (see GetLeadIn): measure 1 is the measure of the first note, as on the piano.
//
// Setup events (program changes, controllers etc. before the first note of a channel)
// are sent once when the song is loaded and never again. This way voices chosen by the
// user in the Mixer are kept until the MIDI file is loaded again - the same behaviour
// as with the piano's own player.
class LocalSongPlayer : private HighResolutionTimer, public SongClock
{
public:
	struct Position
	{
		int measure;
		int beat;
		bool operator==(const Position& rhs) const { return measure == rhs.measure && beat == rhs.beat; }
		bool operator!=(const Position& rhs) const { return !(*this == rhs); }
	};

	// Sends one MIDI message to the output. Called from the playback thread.
	std::function<void(const MidiMessage&)> sendMidi;
	// The system exclusive messages of the song are not sent to the output (they could
	// reset the piano's own settings). When a song is loaded, this gets, before the setup
	// part of the song goes to sendMidi: XgMapper's song start message, then the XG
	// parameter changes the song has before its first note (which parts are drums, which
	// are not played etc.), for the output that needs them (the built-in synthesizer).
	// Called from the thread that loads the song.
	std::function<void(const MidiMessage&)> sendSetupSysEx;

	// Called when the position or the playing state changed (from the playback thread
	// or from the thread that called a method of this class).
	std::function<void(bool positionChanged, bool playingChanged)> onChanged;
	// The chord of the song at the playback position has changed (the chords written into
	// the file in Yamaha's XF format): root, type, bass root, bass type in one number
	// (0xRRTTBBbb), NoChord if there is none. Called from the playback thread.
	std::function<void(int chord)> onChord;
	// The time signature of the song has changed at the playback position (while playing,
	// also after a jump or in a loop). Called from the playback thread.
	std::function<void(int numerator, int denominator)> onTimeSignature;
	// A note is started on a channel (1..16) with this velocity, also on a muted channel,
	// whose notes are not sent: for the activity meters of the Mixer. Called from the
	// playback thread.
	std::function<void(int channel, int velocity)> onNoteActivity;
	static const int NoChord = 0x7f7f7f7f;

	// Reads a MIDI file like MidiFile::readFrom, but also accepts the files of Yamaha with
	// extra chunks besides the tracks (e.g. the XF chunks XFIH and XFKM after the track
	// of the piano's Lesson songs), which JUCE rejects: those chunks are left out.
	static bool ReadMidiFile(InputStream& stream, MidiFile& midiFile);
	// The measures without notes at the beginning of a song file, which are not measures of
	// the song. A song file of Yamaha begins with a measure without notes (the setup
	// measure: GM/XG reset, voices, volumes, XF data), some songs also with empty measures
	// before the first note (e.g. Classic21 Prelude). The piano leaves out every whole
	// measure before the measure of the first note: it begins the song at once, and that
	// measure is its measure 1 (tried on the piano with Classic21, December 6). A measure
	// with grace notes at its very end is the measure of the first note, so it stays (see
	// ScoreComponent, lead measures). The tempo and the time signature do not matter: in
	// the files of the Bonus Songs the tempo stands at the beginning of the setup measure.
	// The player leaves these measures out too (see Load): the positions of the two players
	// are the same.
	struct LeadIn
	{
		int ticks = 0;      // the length of the measures left out
		int measures = 0;   // how many measures are left out
		bool setup = false; // the first of them is the setup measure (the first measure of the file)
	};
	static LeadIn GetLeadIn(const MidiFile& midiFile);
	// The length (in ticks) of the measures left out at the beginning (see GetLeadIn).
	static int LeadInTicks(const MidiFile& midiFile) { return GetLeadIn(midiFile).ticks; }
	// The empty measures left out after the setup measure (see GetLeadIn): the Yamaha score
	// data (JSON) of a song has them as played measures not in the score, but the piano does
	// not play them. 0 if the file cannot be read.
	static int EmptyLeadMeasures(const File& file);
	// The tempo at the beginning of the song (after the measures left out, see GetLeadIn), in
	// BPM: what GetBaseTempo gives when the song is loaded; without loading it. 0: the file
	// cannot be read.
	static double ReadStartTempo(const File& file);

	// The place of the first note of a song file: its measure (0-based, counted from the
	// beginning of the song, see GetLeadIn: so always 0), and how far it is from the
	// beginning of its measure and from its end, in quarter notes. False if the file cannot be read or there is no note in it.
	// A song beginning with grace notes has a measure of its own for them: the grace notes
	// sound at its very end, before the first beat of the first measure of the score.
	static bool FirstNotePlace(const File& file, double& fromStart, double& toEnd, int& measure);

	LocalSongPlayer() { ResetMixer(); }
	~LocalSongPlayer() override;

	bool Load(const File& file);
	void Unload();
	bool IsLoaded() const;

	void Play();
	void Pause();
	void Stop();
	bool IsPlaying() const;

	Position GetPosition() const;
	Position GetLength() const;
	void SetPosition(Position position);

	int GetBaseTempo() const; // tempo at the start of the file, in BPM
	// The time signature of the song at the playback position; false if no song is loaded.
	bool GetTimeSignature(int& numerator, int& denominator) const;
	// The tempo of the file at the current position (BPM, without the speed); the file
	// may change its tempo many times (e.g. the piano's Classics songs).
	double GetFileTempo() const;
	// The speed of the playback: 1.0 = as written in the file (all tempo changes of the
	// file are played, faster or slower in proportion).
	void SetSpeed(double speed);
	double GetSpeed() const;
	void SetTranspose(int semitones);

	void SetLoop(Position begin, Position end);
	void ResetLoop();
	// The song ends at this position (the end of its score) if the file goes on after it:
	// the playback stops there and goes back to the beginning. {0,0}: at the end of the
	// file. Reset when a song is loaded.
	void SetEndPosition(Position position);

	// A muted channel (1..16) plays silently: its notes are not sent, but its controllers
	// and program changes are, so it sounds right when it is switched on again.
	// Used for the Mixer channel switches and the right/left/backing part buttons.
	void SetChannelMuted(int channel, bool muted);

	// Mixer for devices that are not Yamaha pianos (general MIDI devices), where the
	// mixer settings are sent as standard controllers. Reset when a song is loaded.
	// The volume of a channel (CC7) is scaled: the song's own volume changes are kept,
	// in proportion. Pan (CC10), reverb (CC91) and chorus (CC93) replace the song's values.
	void SetVolumeScale(int channel, double scale);
	void SetMasterVolumeScale(double scale);
	void SetControllerOverride(int channel, int controller, int value); // NoValue: song's value
	// The controller is the song's again: what the song sends later is sent.
	void ClearControllerOverride(int channel, int controller) { SetControllerOverride(channel, controller, NoValue); }
	// Value of a controller in the setup part of the song (before the first note), or -1
	int GetSetupController(int channel, int controller) const;
	int GetSetupProgram(int channel) const;

	// While it plays: the time (Time::getMillisecondCounterHiRes) at which the beginning of
	// the song was, or would have been, played at the speed of now; 0: it does not play.
	// (For a recording of the sound that is to begin where the song begins.)
	double GetSongStartMs() const;

	// SongClock: where the playback is, for the recorded sound of the song that is played in
	// time with it (see SongAudioPlayer). Does not block: for the audio thread.
	SongTimeline GetTimeline() const override;

	// MIDI channels (1..16) that contain notes
	std::vector<int> GetUsedChannels() const;

	// The channel (1..16) contains a note that is played while the volume of the song (CC7)
	// is not 0. The piano's songs have silent copies of the hands for the Stream Lights
	// (channels 15 and 16, volume 0): used, but not audible.
	bool IsAudibleChannel(int channel) const;

private:
	struct Event
	{
		int tick;
		double seconds; // at the original tempo
		MidiMessage message;
		bool setup;     // sent only once, when the song is loaded
	};

	struct ChordPoint
	{
		int tick;
		double seconds; // at the original tempo
		int chord;
	};
	std::vector<ChordPoint> m_chords;
	int m_reportedChord = NoChord;

	struct TempoPoint
	{
		int tick;
		double seconds;
		double secondsPerTick;
	};

	struct TimeSignaturePoint
	{
		int tick;
		int measure;      // 0-based index of the measure starting at this tick
		int numerator;
		int ticksPerBeat;
	};

	static const int NumChannels = 16;
	static const int DrumChannel = 10;
	static const int NoValue = -1;

	mutable CriticalSection m_lock;

	// song data (read-only while playing)
	std::vector<Event> m_events;
	std::vector<TempoPoint> m_tempoMap;
	std::vector<TimeSignaturePoint> m_timeSignatures;
	int m_reportedSignature = -1; // index in m_timeSignatures, see onTimeSignature
	int m_ticksPerQuarter = 480;
	int m_endTick = 0;
	double m_endSeconds = 0.0;
	double m_baseBpm = 120.0;
	bool m_usedChannels[NumChannels] = {};
	bool m_audibleChannels[NumChannels] = {}; // see IsAudibleChannel
	bool m_drumChannel[NumChannels] = {};     // plays drums: its notes are not transposed
	bool m_muted[NumChannels] = {};
	double m_volumeScale[NumChannels];
	double m_masterVolumeScale = 1.0;
	int m_songVolume[NumChannels];            // last CC7 value of the song (unscaled)
	int m_controllerOverride[NumChannels][3]; // pan, reverb, chorus
	static int OverrideIndex(int controller); // -1: a controller that is not replaced
	bool m_loaded = false;

	// controllers/programs that change during the song (not only in the setup part)
	bool m_midSongController[NumChannels][128] = {};
	bool m_midSongProgram[NumChannels] = {};
	bool m_midSongPitchWheel[NumChannels] = {};
	int m_setupController[NumChannels][128];
	int m_setupProgram[NumChannels];
	int m_setupPitchWheel[NumChannels];

	// playback state
	bool m_playing = false;
	double m_songSeconds = 0.0;      // current position, in original-tempo seconds
	double m_startMs = 0.0;          // wall clock when playback (re)started
	double m_startSongSeconds = 0.0; // song position when playback (re)started
	double m_tempoFactor = 1.0;
	size_t m_nextEvent = 0;
	int m_transpose = 0;
	int m_sounding[NumChannels][128]; // note actually sent for each original note, or NoValue
	int m_loopBeginTick = NoValue;
	int m_loopEndTick = NoValue;
	int m_stopTick = NoValue; // see SetEndPosition
	double m_stopSeconds = 0.0;
	Position m_reportedPosition{1, 1};

	void hiResTimerCallback() override;

	void Send(const MidiMessage& message);
	void SendVolume(int ch);
	void ResetMixer();
	void SendEvent(const MidiMessage& message);
	void SilenceAll();
	void Chase(size_t end);
	void Rebase();
	// what GetTimeline gives: written under m_lock, read without it (the serial is odd while
	// it is written)
	std::atomic<int> m_timelineSerial{0};
	std::atomic<bool> m_timelinePlaying{false};
	std::atomic<double> m_timelineSongSeconds{0.0};
	std::atomic<double> m_timelineMs{0.0};
	void PublishTimeline();
	void SeekToTick(int tick);
	bool UpdateReportedPosition();
	void Notify(bool positionChanged, bool playingChanged);

	double TickToSeconds(double tick) const;
	double SecondsToTick(double seconds) const;
	Position TickToPosition(int tick) const;
	int PositionToTick(Position position) const;
	const TimeSignaturePoint& TimeSignatureAt(int tick) const;
};
