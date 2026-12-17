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
#include "SongAudio.h"

// Where the playback of a song is, for something that sounds together with it: the
// song was (or would have been) at "songSeconds" at the time "wallMs"
// (Time::getMillisecondCounterHiRes), and goes on from there in real time while
// "playing". "serial" changes whenever this changes (started, stopped, jumped).
struct SongTimeline
{
	bool playing = false;
	double songSeconds = 0.0;
	double wallMs = 0.0;
	int serial = 0;
};

// The clock of the song (the own player of the program). GetTimeline is called on the
// audio thread: it must not block.
class SongClock
{
public:
	virtual ~SongClock() = default;
	virtual SongTimeline GetTimeline() const = 0;
};

// Plays the recorded sound of a song (see SongAudio) on the audio output, in time with
// the own player of the program, which goes on moving the cursor of the score but does
// not send the notes of the song. The parts in a file each are played if the song has
// them (the parts can then be switched), otherwise the whole song in one file.
//
// The files are read into the memory when the song is loaded (on a thread of its own),
// so a jump costs nothing. The sound follows the clock of the song: when the playback
// starts, jumps or loops, the place in the file is taken from the clock (with the
// latency of the output), then the file runs by the clock of the audio device; the two
// clocks differ by a few milliseconds in a song, so they are set together again only if
// they get further apart than ResyncSeconds. Starts, stops and jumps are faded.
//
// The time of the file is the time of the player: the recording begins where the player
// begins the song (see SongConverter).
//
// It is the callback of the audio output; another callback (the built-in synthesizer)
// can sound together with it (SetNext).
class SongAudioPlayer : public AudioIODeviceCallback
{
public:
	SongAudioPlayer();
	~SongAudioPlayer() override;

	void SetClock(SongClock* clock) { m_clock = clock; }
	// Rendered before the recording, into the same output (nullptr: nothing).
	void SetNext(AudioIODeviceCallback* next);

	// Loads the recording of the song in the background; what was loaded is dropped.
	// False: the song has no recording that can be played (nothing is loaded).
	bool Load(const File& midiFile);
	void Unload();
	File GetSongFile() const { return m_songFile; }
	bool IsLoading() const { return m_loading; }
	bool IsReady() const { return m_ready; }       // loaded: it can sound
	bool HasParts() const { return m_hasParts; }   // the recording loaded (or being loaded) is the one with parts
	bool HasPart(int part) const { return part >= 0 && part < SongAudio::NumParts && m_partPresent[part]; }
	// (message thread) the loading has ended; "ok": the recording can sound
	std::function<void(bool ok)> onLoaded;

	// It sounds only while enabled.
	void SetEnabled(bool enabled) { m_enabled = enabled; }
	void SetPartOn(int part, bool on);
	// The level of a part, 0..1 (1: as recorded); only a recording with parts has them.
	void SetPartLevel(int part, float level);
	void SetVolume(float gain) { m_volume = jlimit(0.0f, 1.0f, gain); }

	// AudioIODeviceCallback
	void audioDeviceIOCallbackWithContext(const float* const* inputChannelData, int numInputChannels,
		float* const* outputChannelData, int numOutputChannels, int numSamples,
		const AudioIODeviceCallbackContext& context) override;
	void audioDeviceAboutToStart(AudioIODevice* device) override;
	void audioDeviceStopped() override;

	// Adds the sound of the recording to the output (what the device callback does; public
	// for the tests): "nowMs" is the time of the call, "latencyMs" how much later the
	// first sample of the block is heard.
	void Render(float* const* output, int numChannels, int numSamples, double sampleRate, double nowMs, double latencyMs);
	// (for the tests) the place in the file where the next block begins, in seconds; -1: it does not sound
	double GetFilePosition() const;

	static constexpr double FadeSeconds = 0.01;
	static constexpr double ResyncSeconds = 0.06;

private:
	// the recording in the memory
	struct Data
	{
		bool separate = false;
		double sampleRate = 44100.0;
		int64 length = 0;       // of the longest file
		float scale = 1.0f;     // keeps the parts together below full scale (a recording made before its sum was measured)
		AudioBuffer<float> buffers[SongAudio::NumParts]; // (the whole song: the first one)
		bool present[SongAudio::NumParts] = {false, false, false};
	};
	std::unique_ptr<Data> m_data; // (guarded by m_lock)
	SpinLock m_lock;              // the audio thread only tries it

	std::atomic<SongClock*> m_clock{nullptr};
	std::atomic<bool> m_enabled{false};
	std::atomic<float> m_volume{1.0f};
	std::atomic<bool> m_partOn[SongAudio::NumParts];
	std::atomic<float> m_partLevel[SongAudio::NumParts];

	// the state of the audio thread (under m_lock)
	struct Voice
	{
		double position = 0.0; // frames of the file
		float gain = 0.0f;     // the fade
		bool active = false;
	};
	Voice m_current;   // fading in, or sounding
	Voice m_previous;  // fading out (after a stop or a jump)
	bool m_running = false;
	int m_serial = -1;
	float m_partGain[SongAudio::NumParts] = {1.0f, 1.0f, 1.0f};
	float m_volumeGain = 1.0f;
	void renderVoice(Voice& voice, bool fadeIn, float* const* output, int numChannels, int numSamples, double ratio, double sampleRate);

	// the loading
	File m_songFile;
	std::atomic<bool> m_loading{false};
	std::atomic<bool> m_ready{false};
	std::atomic<bool> m_hasParts{false};
	std::atomic<bool> m_partPresent[SongAudio::NumParts];
	std::thread m_loadThread;
	std::atomic<bool> m_loadCancel{false};
	std::atomic<int> m_loadId{0};
	std::shared_ptr<bool> m_alive;
	void joinLoad();

	// the output
	SpinLock m_nextLock;
	AudioIODeviceCallback* m_next = nullptr;
	AudioIODevice* m_device = nullptr;
	std::atomic<double> m_deviceRate{44100.0};
	std::atomic<double> m_latencyMs{0.0};

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SongAudioPlayer)
};
