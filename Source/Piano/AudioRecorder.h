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
#include "AudioInputPorts.h"
#include "Settings.h"
#include "SoundFontSynth.h"

// The audio device of the program, the same on every system: the device set up on the
// Audio tab of the MIDI and Audio Settings, with an output (the built-in synthesizer plays
// on it) and an input (the sound of the piano for the audio recording, e.g. the USB audio
// interface of the piano). There is one device manager for both: an ASIO device can be
// opened once only, and on the iPad the system has one audio device. The output is open
// while there is a player (the built-in synthesizer is the MIDI Out); the input only while
// somebody uses it (Acquire, Release: the Audio tab is shown, or audio is recorded), so
// the device is opened again when the input begins or ends to be used (a short gap in
// the sound of the synthesizer). The levels of the input for the meters, and the
// recording itself (see AudioCapture). The MIDI connections of the program do not use
// this device manager.
class AudioRecorder : private AudioIODeviceCallback, private SoundFontSynth::Listener, private AsyncUpdater
{
public:
	explicit AudioRecorder(Settings& settings);
	~AudioRecorder() override;

	static const int NumChannels = AudioCapture::NumChannels;
	// The meters: each one takes the peaks on its own.
	enum Meter { meterInterfaceWindow, meterRecorderWindow, NumMeters };

	AudioDeviceManager& GetDeviceManager() { return deviceManager; }
	// Opens the device chosen the last time, if nobody uses it yet; every Acquire needs a
	// Release. If that device cannot be opened (e.g. the piano is switched off), no other one
	// is opened instead: the sound of another input (a microphone) must not be recorded as
	// the piano. Only without a chosen device is the default input of the system opened.
	void Acquire();
	void Release();
	bool IsOpen() const;          // a device with an input is open
	bool HasChosenDevice() const; // a device was chosen on the Audio tab
	// The name of the open audio input, to be shown (iPad: that of its channels, the device
	// is the same for every input there); empty: none is open.
	String GetInputName() const;
	// The open input looks like that of the piano, by the names of the device and of its
	// channels: "CSP", "Clavinova", or the driver of Yamaha (ASIO, named after the driver).
	bool IsPianoInput() const;
	void SaveState();             // the chosen device and its setup, into the settings (the part that is not open now is kept)
	// The input latency the driver reports, in samples; the sample rate (0: no device).
	int GetInputLatencySamples() const;
	int GetOutputLatencySamples() const; // (-1: the output is not open)
	double GetSampleRate() const;
	// The highest level of a channel since this meter asked the last time.
	float TakePeak(Meter meter, int channel);

	AudioCapture& GetCapture() { return capture; }

	// The own control panel of the driver (ASIO), for the Control Panel and the Reset
	// Device buttons of the Audio tab. What is set in the panel is taken over: the device
	// is opened anew with the buffer size the driver asks for (see adoptDriverSetup).
	void ShowControlPanel();
	void RestartDevice();

	// The audio output of the built-in synthesizer (SoundFontSynth): the output of the
	// device above, open while there is a player. If the chosen output cannot be opened,
	// the default output of the system is used instead (the choice is kept), so that the
	// synthesizer is heard; an input is never replaced by another one.
	void SetOutputPlayer(AudioIODeviceCallback* player); // nullptr: none
	bool IsOutputOpen() const;

	// The source of the recording and of the levels: the audio input (nullptr, the
	// default), or the sound of the built-in synthesizer, taken inside the program (what
	// it plays, without the audio input: the input device is not opened then). The
	// synthesizer plays on the output above.
	void SetSynthSource(SoundFontSynth* synth);
	bool IsSynthSource() const { return synthSource != nullptr; }

#if CONPIANIST_AUDIO_PORTS
	// iPad: the input is chosen among those of the system (see AudioInputPorts), the piano
	// by default. An input that is not there is not replaced by another one: the microphone
	// is used only if it is the one chosen. An input that is plugged in is taken by itself.
	struct InputState
	{
		Array<AudioInputPorts::Port> ports; // the inputs that are there
		AudioInputPorts::Port chosen;       // not valid: it is not there
		AudioInputPorts::Port current;      // the one the system uses
		bool open = false;                  // the chosen one is open
	};
	const InputState& GetInputState() const { return inputState; }
	bool IsPianoChosen() const { return settings.audioInputPort.isEmpty(); }
	void ChooseInput(const AudioInputPorts::Port* port); // nullptr: the piano
	// The pair of channels of an input that has more than two: the first one of the pair.
	int GetFirstChannel(const AudioInputPorts::Port& port) const;
	void SetFirstChannel(const AudioInputPorts::Port& port, int channel);
	// The inputs are to be known with the synthesizer as the source too (the Audio tab is shown).
	void SetListInputs(bool list);
	void SetFormat(double sampleRate, int bufferSize); // of the device; 0: as it is
#endif

	// A level meter bar, the same in every window: from -60 dBFS to 0, green up to -12 dBFS,
	// yellow up to -3 dBFS, red above it (the signal is too high). level: 0..1.
	static void DrawLevelBar(Graphics& g, Rectangle<float> bar, float level);
	// The LAME encoder for the MP3 files (lame.exe): beside the program, or in the Lame
	// folder of the data folder of the program; a file that does not exist if it is not there.
	static File FindLame();
	static File GetLameFolder(); // the folder in the data folder

private:
	Settings& settings;
	AudioDeviceManager deviceManager;
	AudioCapture capture;
	int users = 0;
	AudioIODeviceCallback* outputPlayer = nullptr;
	// The default output is open in the place of the chosen one, with this setup: the
	// choice is kept (not saved over) until the user chooses something else.
	bool outputIsFallback = false;
	String fallbackType;
	AudioDeviceManager::AudioDeviceSetup fallbackSetup;
	void setFallback();
	static const int NumOutputChannels = 2;
	SoundFontSynth* synthSource = nullptr;
	std::atomic<bool> synthFeeds{false};    // the synthesizer is the source and somebody uses it
	std::atomic<bool> synthSelected{false}; // the synthesizer is the source (for the audio thread)
	AudioIODevice* getOutputDevice() const;
	void SynthAudioRendered(const float* left, const float* right, int numSamples) override;
	void SynthAudioFormatChanged(double sampleRate, int blockSize) override;
	void addPeaks(const float* const* channels, int numChannels, int numSamples);

	void openDevice(); // opens the device (again) by what is needed now: input, output
	// What the device was opened for the last time, and whether all of it could be opened:
	// it is not opened again while the same is needed (no gap in the sound for nothing).
	bool openedInput = false, openedOutput = false, openedAsWanted = false;
	// With a driver that gives the input and the output together and is held as a whole
	// anyway (ASIO), the input stays open as long as the output: no restart when a
	// recording begins or the settings window is opened.
	bool keepsInputOpen();

	// A restart of the device that neither the program nor the user asked for is the
	// request of the driver: something was changed in its own control panel. The device
	// is then opened anew, as the driver wants it (JUCE alone restarts it with the old
	// buffer size, and the driver asks again and again, or goes back to the old size).
	struct Watcher : public AudioIODeviceCallback
	{
		explicit Watcher(AudioRecorder& owner) : owner(owner) {}
		AudioRecorder& owner;
		void audioDeviceIOCallbackWithContext(const float* const*, int, float* const* outputChannelData,
			int numOutputChannels, int numSamples, const AudioIODeviceCallbackContext&) override;
		void audioDeviceAboutToStart(AudioIODevice* device) override { owner.deviceStarted(device); }
		void audioDeviceStopped() override {}
	};
	Watcher watcher{*this};
	bool ownOpen = false; // the program itself is opening the device
	// The device and its setup as they were when everything had settled after the last
	// start (JUCE completes the setup after the start): what a start is compared with.
	AudioIODevice* settledDevice = nullptr; // (only compared, never used)
	AudioDeviceManager::AudioDeviceSetup settledSetup;
	bool driverRestarted = false;
	// The input channels of an input device. An input that is open always has channels:
	// the ones ticked on that device the last time (kept in the settings by device), or
	// its first ones. (When another device is chosen in the Audio tab, JUCE carries over
	// the channels of the one before, which the new one may not have; and all of them
	// can be unticked by hand - an input with no channel records nothing.)
	String settledInputDevice; // the input device of the last start
	void checkInputChannels();
	BigInteger rememberedInputChannels(const String& device) const;
	void rememberInputChannels(const String& device, const BigInteger& channels);
	uint32 lastAdoptMs = 0;
	void deviceStarted(AudioIODevice* device);
	void handleAsyncUpdate() override;
	void adoptDriverSetup(const String& reason, bool rateLimited);
	String openChosen(bool input, bool output, bool defaultOutput = false); // by the saved setup; the error, if any
	// The device type gives the input and the output as one device (ASIO, iOS Audio).
	bool isOneDeviceType(const String& typeName);
	std::atomic<float> peaks[NumMeters][NumChannels];

#if CONPIANIST_AUDIO_PORTS
	// The input channel asked for when no input is to be opened: there is no such channel,
	// so the microphone stays closed, but the session is one for recording and the system
	// tells the inputs.
	static const int NoInputChannel = 63;
	static const int MaxPortAttempts = 3;
	struct PortTimer : public Timer
	{
		explicit PortTimer(AudioRecorder& owner) : owner(owner) {}
		AudioRecorder& owner;
		void timerCallback() override { owner.checkPorts(); }
	};
	PortTimer portTimer{*this};
	InputState inputState;
	String openPort;                    // the id of the input the device was opened for; empty: none
	std::atomic<bool> portInUse{false}; // the system uses that input (for the audio thread)
	bool listInputs = false, openedList = false;
	String portsSeen;                   // the inputs as they were at the last check
	int portAttempts = 0;               // to get the chosen input, since the inputs have changed
	double wantedSampleRate = 0.0;
	int wantedBufferSize = 0;
	bool isRecording() const;
	void openPorts(bool input, bool output, bool list);
	void updateInputState();
	void checkPorts();
	BigInteger portChannels(const AudioInputPorts::Port& port) const;
#endif

	void audioDeviceIOCallbackWithContext(const float* const* inputChannelData, int numInputChannels,
		float* const* outputChannelData, int numOutputChannels, int numSamples,
		const AudioIODeviceCallbackContext& context) override;
	void audioDeviceAboutToStart(AudioIODevice* device) override;
	void audioDeviceStopped() override;
	void audioDeviceError(const String& errorMessage) override;

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AudioRecorder)
};
