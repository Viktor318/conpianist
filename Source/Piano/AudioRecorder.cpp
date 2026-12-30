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


#include "AudioRecorder.h"

AudioRecorder::AudioRecorder(Settings& settings) :
	settings(settings)
{
	for (auto& meter : peaks)
	{
		for (auto& peak : meter)
		{
			peak = 0.0f;
		}
	}
	AudioCapture::DeleteStaleFiles();
	deviceManager.addAudioCallback(&watcher);
}

AudioRecorder::~AudioRecorder()
{
	cancelPendingUpdate();
	capture.Clear();
	SetSynthSource(nullptr);
	SetOutputPlayer(nullptr);
	if (users > 0)
	{
		deviceManager.removeAudioCallback(this);
	}
	deviceManager.removeAudioCallback(&watcher);
	deviceManager.closeAudioDevice();
}

bool AudioRecorder::keepsInputOpen()
{
	std::unique_ptr<XmlElement> state = parseXML(settings.audioState);
	if (state == nullptr)
	{
		return false;
	}
	BigInteger inputChannels;
	inputChannels.parseString(state->getStringAttribute("audioDeviceInChans", "11"), 2);
	const String typeName = state->getStringAttribute("deviceType");
	if (inputChannels.isZero() || !typeName.containsIgnoreCase("ASIO"))
	{
		return false;
	}
	return isOneDeviceType(typeName);
}

bool AudioRecorder::isOneDeviceType(const String& typeName)
{
	for (AudioIODeviceType* type : deviceManager.getAvailableDeviceTypes())
	{
		if (type->getTypeName() == typeName)
		{
			return !type->hasSeparateInputsAndOutputs();
		}
	}
	return false;
}

// Opens the device by what is needed now: the input while somebody uses it (not with the
// synthesizer as the source), the output while there is a player.
void AudioRecorder::openDevice()
{
#if CONPIANIST_AUDIO_PORTS
	const bool portInput = users > 0 && synthSource == nullptr;
	const bool portOutput = outputPlayer != nullptr;
	const bool portList = users > 0 && listInputs && !portInput; // (they are listed while the input is open too)
	AudioIODevice* open = deviceManager.getCurrentAudioDevice();
	if (!openedAsWanted || portInput != openedInput || portOutput != openedOutput || portList != openedList ||
		((portInput || portOutput || portList) && (open == nullptr || !open->isOpen())))
	{
		portAttempts = 0;
		openPorts(portInput, portOutput, portList);
	}
#else
	const bool output = outputPlayer != nullptr;
	const bool input = (users > 0 && synthSource == nullptr) || (output && keepsInputOpen());
	AudioIODevice* current = deviceManager.getCurrentAudioDevice();
	if (openedAsWanted && (input || output) && input == openedInput && output == openedOutput &&
		current != nullptr && current->isOpen())
	{
		return; // (it is open as it is needed)
	}
	const ScopedValueSetter<bool> own(ownOpen, true);
	openedInput = input;
	openedOutput = output;
	openedAsWanted = false;
	outputIsFallback = false;
	if (!input && !output)
	{
		deviceManager.closeAudioDevice();
		return;
	}
	String error = openChosen(input, output);
	bool asWanted = error.isEmpty();
	if (error.isNotEmpty() && input && output)
	{
		// One of the two is not there. The output (e.g. headphones were unplugged): the
		// chosen input with the default output of its device type, so that recording goes on.
		Logger::writeToLog("Audio device: " + error.replace("\n", " "));
		if (openChosen(true, true, true).isEmpty())
		{
			Logger::writeToLog("Audio output: the default output of the device type is used");
			error = String();
			setFallback();
			asWanted = false;
		}
		else
		{
			// The input (e.g. the piano is switched off): the synthesizer must go on playing.
			Logger::writeToLog("Audio device: opened without the input");
			error = openChosen(false, true);
			asWanted = false;
		}
	}
	if (error.isNotEmpty() && output)
	{
		// The default output of the system: of the first device type that has one that can
		// be opened (the device type of the chosen device may have nothing else, e.g. ASIO
		// with the driver of the piano alone while the piano is switched off).
		Logger::writeToLog("Audio output: " + error.replace("\n", " ") + " - the default output is used");
		for (AudioIODeviceType* type : deviceManager.getAvailableDeviceTypes())
		{
			deviceManager.setCurrentAudioDeviceType(type->getTypeName(), false);
			error = deviceManager.initialise(0, NumOutputChannels, nullptr, true);
			AudioIODevice* device = deviceManager.getCurrentAudioDevice();
			if (error.isEmpty() && (device == nullptr || device->getActiveOutputChannels().isZero()))
			{
				error = "no output";
			}
			if (error.isEmpty())
			{
				setFallback();
				asWanted = false;
				break;
			}
			Logger::writeToLog("Audio output: " + type->getTypeName() + ": " + error.replace("\n", " "));
		}
	}
	if (error.isNotEmpty())
	{
		Logger::writeToLog(String(input ? "Audio input: " : "Audio output: ") + error.replace("\n", " "));
	}
	openedAsWanted = asWanted && error.isEmpty();
#endif
}

// (audio thread) nothing is played by the watcher
void AudioRecorder::Watcher::audioDeviceIOCallbackWithContext(const float* const*, int, float* const* outputChannelData,
	int numOutputChannels, int numSamples, const AudioIODeviceCallbackContext&)
{
	for (int ch = 0; ch < numOutputChannels; ch++)
	{
		if (outputChannelData[ch] != nullptr)
		{
			FloatVectorOperations::clear(outputChannelData[ch], numSamples);
		}
	}
}

// The device starts. If it is the same device with the same setup as it was after the
// last start, and the program is not opening it, the driver has restarted it (see
// Watcher). A change made in the Audio tab is another setup by now.
void AudioRecorder::deviceStarted(AudioIODevice* device)
{
	if (!ownOpen && device == settledDevice && deviceManager.getAudioDeviceSetup() == settledSetup && device->hasControlPanel())
	{
		driverRestarted = true;
	}
	triggerAsyncUpdate(); // (the rest not from inside the start)
}

void AudioRecorder::handleAsyncUpdate()
{
#if !CONPIANIST_AUDIO_PORTS // (there the input and its channels: see checkPorts)
	if (driverRestarted)
	{
		driverRestarted = false;
		adoptDriverSetup("the driver has restarted the device", true);
	}
	checkInputChannels();
	settledDevice = deviceManager.getCurrentAudioDevice();
	settledSetup = deviceManager.getAudioDeviceSetup();
#endif
}

// See settledInputDevice. Called when everything has settled after a start of the device.
void AudioRecorder::checkInputChannels()
{
	AudioIODevice* device = deviceManager.getCurrentAudioDevice();
	AudioDeviceManager::AudioDeviceSetup setup = deviceManager.getAudioDeviceSetup();
	const int numChannels = device != nullptr ? device->getInputChannelNames().size() : 0;
	const AudioCapture::State state = capture.GetState();
	const bool recording = state == AudioCapture::stArmed || state == AudioCapture::stWriting || state == AudioCapture::stTail;
	// (the input is wanted: not when the device is open for the output alone)
	if (device == nullptr || !openedInput || setup.inputDeviceName.isEmpty() || numChannels == 0 || recording)
	{
		settledInputDevice = String();
		return;
	}
	const String inputDevice = deviceManager.getCurrentAudioDeviceType() + "/" + setup.inputDeviceName;
	const BigInteger active = device->getActiveInputChannels();
	BigInteger wanted = active;
	if (inputDevice != settledInputDevice || active.isZero())
	{
		// another device than before, or no channel: the ones of the last time, else the first ones
		wanted = rememberedInputChannels(inputDevice);
		wanted.setRange(numChannels, 1024, false); // (only channels the device has)
		if (wanted.isZero())
		{
			wanted = active;
		}
		if (wanted.isZero())
		{
			wanted.setRange(0, jmin((int)NumChannels, numChannels), true);
		}
	}
	settledInputDevice = inputDevice;
	if (wanted != active)
	{
		Logger::writeToLog("Audio device: input channels of " + setup.inputDeviceName + ": " + active.toString(2) +
			" are open, " + wanted.toString(2) + " are taken (ticked the last time on this device, or its first ones)");
		const bool chosen = deviceManager.createStateXml() != nullptr;
		setup.useDefaultInputChannels = false;
		setup.inputChannels = wanted;
		const ScopedValueSetter<bool> own(ownOpen, true);
		const String error = deviceManager.setAudioDeviceSetup(setup, chosen);
		if (error.isNotEmpty())
		{
			Logger::writeToLog("Audio device: " + error.replace("\n", " "));
			return;
		}
		device = deviceManager.getCurrentAudioDevice();
	}
	if (device != nullptr && !device->getActiveInputChannels().isZero())
	{
		rememberInputChannels(inputDevice, device->getActiveInputChannels());
	}
}

BigInteger AudioRecorder::rememberedInputChannels(const String& device) const
{
	BigInteger channels;
	for (const String& entry : StringArray::fromTokens(settings.audioInputChannels.replace(";;", "\n"), "\n", ""))
	{
		if (entry.upToLastOccurrenceOf("=", false, false) == device)
		{
			channels.parseString(entry.fromLastOccurrenceOf("=", false, false), 2);
		}
	}
	return channels;
}

void AudioRecorder::rememberInputChannels(const String& device, const BigInteger& channels)
{
	StringArray entries = StringArray::fromTokens(settings.audioInputChannels.replace(";;", "\n"), "\n", "");
	for (int i = entries.size(); --i >= 0;)
	{
		if (entries[i].isEmpty() || entries[i].upToLastOccurrenceOf("=", false, false) == device)
		{
			entries.remove(i);
		}
	}
	entries.add(device + "=" + channels.toString(2));
	settings.audioInputChannels = entries.joinIntoString(";;");
}

void AudioRecorder::ShowControlPanel()
{
	AudioIODevice* device = deviceManager.getCurrentAudioDevice();
	if (device == nullptr || !device->hasControlPanel())
	{
		return;
	}
	bool closed = false;
	{
		// (as the device setup of JUCE does it: the program waits while a panel that
		// waits for its closing is open)
		Component modalWindow;
		modalWindow.setOpaque(true);
		modalWindow.addToDesktop(0);
		modalWindow.enterModalState();
		closed = device->showControlPanel();
	}
	Logger::writeToLog(String("Audio device: control panel ") + (closed ? "closed" : "opened (it does not wait for its closing)"));
	if (closed)
	{
		adoptDriverSetup("the control panel was closed", false);
	}
}

void AudioRecorder::RestartDevice()
{
	adoptDriverSetup("restart asked for", false);
}

// Opens the device anew, the driver too, and takes over the buffer size the driver asks
// for now: a size that is not offered any more is replaced by JUCE; if the size the
// driver prefers has changed since the device was opened, that one is taken.
void AudioRecorder::adoptDriverSetup(const String& reason, bool rateLimited)
{
	AudioIODevice* device = deviceManager.getCurrentAudioDevice();
	if (device == nullptr)
	{
		return;
	}
	const String start = "Audio device: " + reason + " (buffer " + String(device->getCurrentBufferSizeSamples()) +
		" samples, the driver prefers " + String(device->getDefaultBufferSize()) + ")";
	const AudioCapture::State state = capture.GetState();
	if (state == AudioCapture::stArmed || state == AudioCapture::stWriting || state == AudioCapture::stTail)
	{
		Logger::writeToLog(start + " - nothing is done during a recording");
		return;
	}
	const uint32 now = Time::getMillisecondCounter();
	if (rateLimited && lastAdoptMs != 0 && now - lastAdoptMs < 2000)
	{
		Logger::writeToLog(start + " - it was opened anew a moment ago, nothing is done");
		return;
	}
	lastAdoptMs = now;
	Logger::writeToLog(start + " - it is opened anew");

	const int oldPreferred = device->getDefaultBufferSize();
	AudioDeviceManager::AudioDeviceSetup setup = deviceManager.getAudioDeviceSetup();
	const bool chosen = deviceManager.createStateXml() != nullptr; // (not the default device nobody has chosen)
	String error;
	{
		const ScopedValueSetter<bool> own(ownOpen, true);
		deviceManager.closeAudioDevice();
		error = deviceManager.setAudioDeviceSetup(setup, chosen);
		device = deviceManager.getCurrentAudioDevice();
		if (error.isEmpty() && device != nullptr)
		{
			const int preferred = device->getDefaultBufferSize();
			if (preferred > 0 && preferred != oldPreferred && preferred != device->getCurrentBufferSizeSamples())
			{
				setup = deviceManager.getAudioDeviceSetup();
				setup.bufferSize = preferred;
				error = deviceManager.setAudioDeviceSetup(setup, chosen);
				device = deviceManager.getCurrentAudioDevice();
			}
		}
	}
	if (error.isNotEmpty() || device == nullptr)
	{
		Logger::writeToLog("Audio device: " + error.replace("\n", " ") + " - opened by the saved setup");
		openedAsWanted = false;
		openDevice();
		return;
	}
	Logger::writeToLog("Audio device: opened anew, buffer " + String(device->getCurrentBufferSizeSamples()) +
		" samples, the driver prefers " + String(device->getDefaultBufferSize()));
	SaveState();
}

void AudioRecorder::setFallback()
{
	outputIsFallback = true;
	fallbackType = deviceManager.getCurrentAudioDeviceType();
	fallbackSetup = deviceManager.getAudioDeviceSetup();
}

// The device chosen the last time, and no other one if it is not available; without a
// chosen device the default one of the system. Of the saved setup only the part that is
// needed is opened; a setup saved before the output could be chosen has no output: the
// default output of its device type is taken. defaultOutput: that output in the place of
// the chosen one (only where the input and the output are separate devices).
String AudioRecorder::openChosen(bool input, bool output, bool defaultOutput)
{
	std::unique_ptr<XmlElement> state = parseXML(settings.audioState);
	if (state == nullptr)
	{
		return deviceManager.initialise(input ? (int)NumChannels : 0, output ? (int)NumOutputChannels : 0, nullptr, true);
	}
	auto noChannels = [&state](const char* attribute)
		{
			BigInteger channels;
			channels.parseString(state->getStringAttribute(attribute, "11"), 2);
			return channels.isZero();
		};
	// One device for both (e.g. ASIO): the two names are the same device. A setup that
	// names two (saved by an earlier version after the device was changed) is put right:
	// the device of the output, with its default input channels.
	const bool oneDevice = state->getStringAttribute("audioDeviceName").isNotEmpty() ||
		isOneDeviceType(state->getStringAttribute("deviceType"));
	if (oneDevice && state->hasAttribute("audioOutputDeviceName") && state->hasAttribute("audioInputDeviceName") &&
		state->getStringAttribute("audioOutputDeviceName") != state->getStringAttribute("audioInputDeviceName"))
	{
		Logger::writeToLog("Audio device: the saved setup names two devices of a one-device type (" +
			state->getStringAttribute("audioOutputDeviceName") + ", " + state->getStringAttribute("audioInputDeviceName") +
			") - the first one is used, with its default input channels");
		state->setAttribute("audioInputDeviceName", state->getStringAttribute("audioOutputDeviceName"));
		state->removeAttribute("audioDeviceInChans");
	}
	if (!input)
	{
		state->removeAttribute("audioInputDeviceName");
		state->setAttribute("audioDeviceInChans", "0");
	}
	else if (noChannels("audioDeviceInChans"))
	{
		state->removeAttribute("audioDeviceInChans"); // (the default channels)
	}
	if (!output)
	{
		state->removeAttribute("audioOutputDeviceName");
		state->setAttribute("audioDeviceOutChans", "0");
	}
	else
	{
		if (noChannels("audioDeviceOutChans"))
		{
			state->removeAttribute("audioDeviceOutChans");
		}
		const String chosenOutput = state->getStringAttribute("audioOutputDeviceName");
		String otherOutput;
		if (!oneDevice && (defaultOutput || chosenOutput.isEmpty()))
		{
			for (AudioIODeviceType* type : deviceManager.getAvailableDeviceTypes())
			{
				if (type->getTypeName() == state->getStringAttribute("deviceType") && type->hasSeparateInputsAndOutputs())
				{
					type->scanForDevices();
					const StringArray names = type->getDeviceNames(false);
					if (!names.isEmpty())
					{
						otherOutput = names[jlimit(0, names.size() - 1, type->getDefaultDeviceIndex(false))];
					}
				}
			}
		}
		if (defaultOutput && (otherOutput.isEmpty() || otherOutput == chosenOutput))
		{
			return "no other output"; // (nothing else to try)
		}
		if (otherOutput.isNotEmpty())
		{
			state->setAttribute("audioOutputDeviceName", otherOutput);
			if (defaultOutput)
			{
				state->removeAttribute("audioDeviceOutChans"); // (the default channels)
			}
		}
	}
	String error = deviceManager.initialise(input ? (int)NumChannels : 0, output ? (int)NumOutputChannels : 0, state.get(), false);
	AudioIODevice* device = deviceManager.getCurrentAudioDevice();
	if (error.isEmpty() && input && device != nullptr && device->getActiveInputChannels().isZero() &&
		!device->getInputChannelNames().isEmpty() && state->hasAttribute("audioDeviceInChans"))
	{
		// (the saved input channels are not channels of this device: its default ones)
		Logger::writeToLog("Audio device: none of the saved input channels (" + state->getStringAttribute("audioDeviceInChans") +
			") is there - the default input channels are used");
		state->removeAttribute("audioDeviceInChans");
		error = deviceManager.initialise((int)NumChannels, output ? (int)NumOutputChannels : 0, state.get(), false);
	}
	return error;
}

void AudioRecorder::SetOutputPlayer(AudioIODeviceCallback* player)
{
	if (player == outputPlayer)
	{
		return;
	}
	if (outputPlayer != nullptr)
	{
		deviceManager.removeAudioCallback(outputPlayer);
	}
	outputPlayer = player;
	openDevice();
	if (outputPlayer != nullptr)
	{
		deviceManager.addAudioCallback(outputPlayer);
	}
	Logger::writeToLog(String("Audio output: ") + (outputPlayer == nullptr ? "closed" : !IsOutputOpen() ? "not available" :
		"open, " + deviceManager.getCurrentAudioDevice()->getTypeName() + ", " + deviceManager.getCurrentAudioDevice()->getName() +
		(outputIsFallback ? " (the default output, the chosen one is not available)" : "")));
}

AudioIODevice* AudioRecorder::getOutputDevice() const
{
	return deviceManager.getCurrentAudioDevice();
}

bool AudioRecorder::IsOutputOpen() const
{
	AudioIODevice* device = getOutputDevice();
	return outputPlayer != nullptr && device != nullptr && device->isOpen() &&
		device->getActiveOutputChannels().countNumberOfSetBits() > 0;
}

void AudioRecorder::SetSynthSource(SoundFontSynth* synth)
{
	if (synth == synthSource)
	{
		return;
	}
	synthFeeds = false;
	synthSelected = synth != nullptr;
	if (synthSource != nullptr)
	{
		synthSource->SetListener(nullptr); // (it is not called any more when this returns)
		capture.DeviceStopped();
	}
	synthSource = synth;
	if (users > 0)
	{
		openDevice(); // the input is opened or closed
	}
	if (synthSource != nullptr)
	{
		synthSource->SetListener(this);
		synthFeeds = users > 0;
	}
	Logger::writeToLog(String("Audio recording source: ") + (synthSource != nullptr ? "built-in synthesizer" : "audio input"));
}

// (audio thread of the output) what the built-in synthesizer played
void AudioRecorder::SynthAudioRendered(const float* left, const float* right, int numSamples)
{
	if (!synthFeeds)
	{
		return;
	}
	const float* channels[NumChannels] = {left, right};
	addPeaks(channels, NumChannels, numSamples);
	capture.Feed(channels, NumChannels, numSamples, Time::getMillisecondCounterHiRes());
}

// This source has no latency: a block is given when it has been made, and the sound of
// a message is in the block that follows it, at the place of its time (see
// SoundFontSynth) - like a sound that arrives at the input with no delay.
void AudioRecorder::SynthAudioFormatChanged(double sampleRate, int)
{
	capture.Prepare(sampleRate, 0);
}

void AudioRecorder::Acquire()
{
	if (users++ > 0)
	{
		return;
	}
	openDevice();
	deviceManager.addAudioCallback(this);
	synthFeeds = synthSource != nullptr;
}

void AudioRecorder::Release()
{
	if (users <= 0 || users > 1)
	{
		users = jmax(0, users - 1);
		return;
	}
	deviceManager.removeAudioCallback(this);
	synthFeeds = false;
	SaveState();
	users = 0;
	openDevice(); // closed (it stays open for the output, without the input, while there is a player)
	Logger::writeToLog("Audio input: closed");
	for (auto& meter : peaks)
	{
		for (auto& peak : meter)
		{
			peak = 0.0f;
		}
	}
}

bool AudioRecorder::IsOpen() const
{
	if (synthSource != nullptr)
	{
		return users > 0 && IsOutputOpen();
	}
	AudioIODevice* device = deviceManager.getCurrentAudioDevice();
#if CONPIANIST_AUDIO_PORTS
	if (!portInUse)
	{
		return false;
	}
#endif
	return users > 0 && device != nullptr && device->isOpen() &&
		device->getActiveInputChannels().countNumberOfSetBits() > 0;
}

// The names of the open channels of the input.
static StringArray ActiveInputChannelNames(AudioIODevice& device)
{
	const StringArray all = device.getInputChannelNames();
	const BigInteger active = device.getActiveInputChannels();
	StringArray names;
	for (int i = 0; i < all.size(); i++)
	{
		if (active[i])
		{
			names.add(all[i]);
		}
	}
	return names;
}

String AudioRecorder::GetInputName() const
{
	AudioIODevice* device = deviceManager.getCurrentAudioDevice();
	if (synthSource != nullptr || device == nullptr || device->getActiveInputChannels().isZero())
	{
		return String();
	}
#if JUCE_IOS
	return ActiveInputChannelNames(*device).joinIntoString(", ");
#else
	const String name = deviceManager.getAudioDeviceSetup().inputDeviceName;
	return name.isNotEmpty() ? name : device->getName();
#endif
}

bool AudioRecorder::IsPianoInput() const
{
#if CONPIANIST_AUDIO_PORTS
	if (synthSource == nullptr && portInUse && inputState.current.piano)
	{
		return true;
	}
#endif
	const String name = GetInputName();
	if (name.isEmpty())
	{
		return false;
	}
	const String names = name + " " + ActiveInputChannelNames(*deviceManager.getCurrentAudioDevice()).joinIntoString(" ");
	return names.containsIgnoreCase("CSP") || names.containsIgnoreCase("Clavinova") || names.containsIgnoreCase("Yamaha");
}

bool AudioRecorder::HasChosenDevice() const
{
#if CONPIANIST_AUDIO_PORTS
	return true; // (the piano, if nothing else was chosen)
#else
	return synthSource != nullptr || settings.audioState.isNotEmpty();
#endif
}

// The chosen device and setup, kept in the settings (saved when the program exits). The
// device may be open with a part of the setup only (the output alone while nothing is
// recorded, the input alone without the built-in synthesizer): the other part is kept as
// it was chosen. Nothing is saved while the default output stands in for the chosen one,
// unless the user has changed the setup since.
void AudioRecorder::SaveState()
{
	AudioIODevice* current = deviceManager.getCurrentAudioDevice();
	if (current == nullptr)
	{
		return;
	}
	if (outputIsFallback)
	{
		if (deviceManager.getCurrentAudioDeviceType() == fallbackType && deviceManager.getAudioDeviceSetup() == fallbackSetup)
		{
			return; // (the chosen device is kept for the time when it is there again)
		}
		outputIsFallback = false; // the user has chosen something else in the Audio tab: that is saved
	}
	std::unique_ptr<XmlElement> state = deviceManager.createStateXml();
	if (state == nullptr)
	{
		return; // (the default device was opened, nothing was chosen)
	}
	const bool inputOpen = current->getActiveInputChannels().countNumberOfSetBits() > 0;
	const bool outputOpen = current->getActiveOutputChannels().countNumberOfSetBits() > 0;
	std::unique_ptr<XmlElement> old = parseXML(settings.audioState);
	bool sameType = old != nullptr && old->getStringAttribute("deviceType") == state->getStringAttribute("deviceType");
	if (sameType && isOneDeviceType(state->getStringAttribute("deviceType")))
	{
		// One device for both (e.g. ASIO): the part that is not open is kept only if it is
		// the part of this very device (not the input channels of the device used before).
		const String oldName = old->getStringAttribute("audioOutputDeviceName", old->getStringAttribute("audioInputDeviceName",
			old->getStringAttribute("audioDeviceName")));
		sameType = oldName == current->getName() &&
			old->getStringAttribute("audioInputDeviceName", oldName) == oldName;
	}
	auto keep = [&](bool open, const char* nameAttribute, const char* channelsAttribute)
		{
			if (open)
			{
				return;
			}
			for (const char* attribute : {nameAttribute, channelsAttribute})
			{
				if (sameType && old->hasAttribute(attribute))
				{
					state->setAttribute(attribute, old->getStringAttribute(attribute));
				}
				else
				{
					state->removeAttribute(attribute); // (the default of the device type, when it is opened)
				}
			}
		};
	keep(inputOpen, "audioInputDeviceName", "audioDeviceInChans");
	keep(outputOpen, "audioOutputDeviceName", "audioDeviceOutChans");
	settings.audioState = state->toString(XmlElement::TextFormat().singleLine().withoutHeader());
}

int AudioRecorder::GetInputLatencySamples() const
{
	if (synthSource != nullptr)
	{
		return 0; // (see SynthAudioFormatChanged)
	}
	AudioIODevice* device = deviceManager.getCurrentAudioDevice();
	return device != nullptr ? device->getInputLatencyInSamples() : 0;
}

int AudioRecorder::GetOutputLatencySamples() const
{
	AudioIODevice* device = getOutputDevice();
	return IsOutputOpen() && device != nullptr ? device->getOutputLatencyInSamples() : -1;
}

double AudioRecorder::GetSampleRate() const
{
	AudioIODevice* device = synthSource != nullptr ? getOutputDevice() : deviceManager.getCurrentAudioDevice();
	return device != nullptr ? device->getCurrentSampleRate() : 0.0;
}

float AudioRecorder::TakePeak(Meter meter, int channel)
{
	return peaks[meter][channel].exchange(0.0f);
}

// (audio thread) the levels for the meters, and the samples for the recording
void AudioRecorder::audioDeviceIOCallbackWithContext(const float* const* inputChannelData,
	int numInputChannels, float* const* outputChannelData, int numOutputChannels, int numSamples,
	const AudioIODeviceCallbackContext&)
{
	// (the synthesizer as the source: the input is not used, even if the device has one)
	bool inputUsed = numInputChannels > 0 && !synthSelected;
#if CONPIANIST_AUDIO_PORTS
	inputUsed = inputUsed && portInUse; // (not the sound of another input)
#endif
	if (inputUsed)
	{
#if CONPIANIST_AUDIO_PORTS
		// (a microphone with one channel is recorded on both sides: so do the levels show it)
		const float* const both[NumChannels] = {inputChannelData[0], inputChannelData[numInputChannels > 1 ? 1 : 0]};
		addPeaks(both, NumChannels, numSamples);
#else
		addPeaks(inputChannelData, numInputChannels, numSamples);
#endif
		capture.Feed(inputChannelData, numInputChannels, numSamples, Time::getMillisecondCounterHiRes());
	}
	// nothing is played here (the output of the built-in synthesizer is added by its own
	// callback)
	for (int ch = 0; ch < numOutputChannels; ch++)
	{
		if (outputChannelData[ch] != nullptr)
		{
			FloatVectorOperations::clear(outputChannelData[ch], numSamples);
		}
	}
}

// The highest levels of the block, for the meters.
void AudioRecorder::addPeaks(const float* const* channels, int numChannels, int numSamples)
{
	for (int ch = 0; ch < jmin(numChannels, (int)NumChannels); ch++)
	{
		if (channels[ch] == nullptr)
		{
			continue;
		}
		const Range<float> range = FloatVectorOperations::findMinAndMax(channels[ch], numSamples);
		const float peak = jmax(std::abs(range.getStart()), std::abs(range.getEnd()));
		for (auto& meter : peaks)
		{
			float previous = meter[ch].load();
			while (peak > previous && !meter[ch].compare_exchange_weak(previous, peak))
			{
			}
		}
	}
}

// (the device of the input; with the synthesizer as the source the format is that of the
// output, see SynthAudioFormatChanged)
void AudioRecorder::audioDeviceAboutToStart(AudioIODevice* device)
{
#if CONPIANIST_AUDIO_PORTS
	// (JUCE starts it again by itself too, when an input was plugged in or pulled out)
	portInUse = openPort.isNotEmpty() && AudioInputPorts::GetCurrent().id == openPort;
#endif
	if (synthSource == nullptr)
	{
		capture.Prepare(device->getCurrentSampleRate(), device->getInputLatencyInSamples());
	}
}

void AudioRecorder::audioDeviceStopped()
{
	if (synthSource == nullptr)
	{
		capture.DeviceStopped();
	}
}

void AudioRecorder::audioDeviceError(const String& errorMessage)
{
	Logger::writeToLog("Audio input: error: " + errorMessage);
}

#if CONPIANIST_AUDIO_PORTS

bool AudioRecorder::isRecording() const
{
	const AudioCapture::State state = capture.GetState();
	return state == AudioCapture::stArmed || state == AudioCapture::stWriting || state == AudioCapture::stTail;
}

// The first two channels (a microphone may have one: it is recorded on both sides), or the
// pair chosen on an input that has more.
BigInteger AudioRecorder::portChannels(const AudioInputPorts::Port& port) const
{
	BigInteger channels;
	const int first = GetFirstChannel(port);
	channels.setRange(first, jmin((int)NumChannels, port.numChannels - first), true);
	return channels;
}

int AudioRecorder::GetFirstChannel(const AudioInputPorts::Port& port) const
{
	const int first = rememberedInputChannels("port/" + port.name).findNextSetBit(0);
	return first > 0 && first < port.numChannels && !port.piano ? first - first % NumChannels : 0;
}

void AudioRecorder::SetFirstChannel(const AudioInputPorts::Port& port, int channel)
{
	if (isRecording() || channel == GetFirstChannel(port))
	{
		return;
	}
	BigInteger channels;
	channels.setRange(channel, NumChannels, true);
	rememberInputChannels("port/" + port.name, channels);
	portAttempts = 0;
	checkPorts();
}

void AudioRecorder::ChooseInput(const AudioInputPorts::Port* port)
{
	settings.audioInputPort = port != nullptr ? port->id : String();
	settings.audioInputPortName = port != nullptr ? port->name : String();
	Logger::writeToLog("Audio input: chosen: " + (port != nullptr ? port->name : String("the piano")));
	portAttempts = 0;
	checkPorts();
}

void AudioRecorder::SetListInputs(bool list)
{
	listInputs = list;
	if (users > 0 && !isRecording())
	{
		openDevice();
	}
}

void AudioRecorder::SetFormat(double sampleRate, int bufferSize)
{
	if (isRecording())
	{
		return;
	}
	wantedSampleRate = sampleRate > 0.0 ? sampleRate : wantedSampleRate;
	wantedBufferSize = bufferSize > 0 ? bufferSize : wantedBufferSize;
	openPorts(openedInput, openedOutput, openedList);
	SaveState();
}

// What is there now, and which of them is the chosen one: the piano, or the input with the
// saved id, else with the saved name.
void AudioRecorder::updateInputState()
{
	inputState.ports = AudioInputPorts::GetAvailable();
	inputState.current = AudioInputPorts::GetCurrent();
	inputState.chosen = {};
	for (const AudioInputPorts::Port& port : inputState.ports)
	{
		const bool byName = !inputState.chosen.IsValid() && (IsPianoChosen() ? port.piano : port.name == settings.audioInputPortName);
		if (byName || (!IsPianoChosen() && port.id == settings.audioInputPort))
		{
			inputState.chosen = port;
		}
	}
	portInUse = openPort.isNotEmpty() && inputState.current.id == openPort;
	AudioIODevice* device = deviceManager.getCurrentAudioDevice();
	inputState.open = portInUse && device != nullptr && device->isOpen() && !device->getActiveInputChannels().isZero();
}

// Opens the one device of the iPad. The input is asked for before that, so that the device
// is opened with its channels. If the chosen input is not there, or the system uses another
// one, no input is opened (see NoInputChannel).
void AudioRecorder::openPorts(bool input, bool output, bool list)
{
	const ScopedValueSetter<bool> own(ownOpen, true);
	openedInput = input;
	openedOutput = output;
	openedList = list;
	openedAsWanted = true;
	portInUse = false;
	openPort = String();
	if (wantedSampleRate <= 0.0)
	{
		if (std::unique_ptr<XmlElement> state = parseXML(settings.audioState))
		{
			wantedSampleRate = state->getDoubleAttribute("audioDeviceRate", 0.0);
			wantedBufferSize = state->getIntAttribute("audioDeviceBufferSize", 0);
		}
	}
	deviceManager.closeAudioDevice();
	if (input || list)
	{
		portTimer.startTimer(500);
	}
	else
	{
		portTimer.stopTimer();
	}
	if (!input && !output && !list)
	{
		return;
	}

	const OwnedArray<AudioIODeviceType>& types = deviceManager.getAvailableDeviceTypes();
	if (types.isEmpty())
	{
		return;
	}
	deviceManager.setCurrentAudioDeviceType(types[0]->getTypeName(), false);
	AudioDeviceManager::AudioDeviceSetup setup;
	setup.sampleRate = wantedSampleRate;
	setup.bufferSize = wantedBufferSize;
	setup.useDefaultInputChannels = false;
	setup.useDefaultOutputChannels = false;
	setup.outputDeviceName = types[0]->getDeviceNames(false)[0];
	setup.outputChannels.setRange(0, NumOutputChannels, true);
	if (input || list)
	{
		AudioInputPorts::Prepare();
		updateInputState();
		setup.inputDeviceName = types[0]->getDeviceNames(true)[0];
		setup.inputChannels.setBit(NoInputChannel);
		if (input && inputState.chosen.IsValid())
		{
			if (AudioInputPorts::Select(inputState.chosen))
			{
				openPort = inputState.chosen.id;
				setup.inputChannels = portChannels(inputState.chosen);
			}
			else
			{
				Logger::writeToLog("Audio input: the system does not use " + inputState.chosen.name);
			}
		}
	}
	const String error = deviceManager.setAudioDeviceSetup(setup, true);
	if (error.isNotEmpty())
	{
		Logger::writeToLog("Audio device: " + error.replace("\n", " "));
		openedAsWanted = false;
	}
	if (input || list)
	{
		updateInputState();
		Logger::writeToLog("Audio input: " + (!input ? String("not used (the inputs are listed)") :
			inputState.open ? inputState.chosen.name + " is open, channels " + setup.inputChannels.toString(2) :
			inputState.chosen.IsValid() ? inputState.chosen.name + " could not be opened, in use: " + inputState.current.name :
			String("the chosen one is not connected")));
	}
}

// (twice a second while the input is used or listed) An input was plugged in or pulled out,
// or the system has changed over to another one: the chosen one is opened again, a few times
// at most until something changes. During a recording nothing is opened: if its input is
// gone, the recording ends there (the sound of another input must not get into it).
void AudioRecorder::checkPorts()
{
	if (!openedInput && !openedList)
	{
		return;
	}
	const bool wasInUse = portInUse;
	updateInputState();
	StringArray seen;
	for (const AudioInputPorts::Port& port : inputState.ports)
	{
		seen.add(port.name + " (" + String(port.numChannels) + ", " + port.id + ")");
	}
	const String ports = (seen.isEmpty() ? String("(none)") : seen.joinIntoString("; ")) + "; in use: " +
		(inputState.current.IsValid() ? inputState.current.name : String("(none)"));
	if (ports != portsSeen)
	{
		portsSeen = ports;
		portAttempts = 0;
		Logger::writeToLog("Audio inputs: " + ports);
	}
	if (isRecording())
	{
		if (wasInUse && !portInUse && synthSource == nullptr)
		{
			Logger::writeToLog("Audio input: the input of the recording is gone");
			capture.DeviceStopped();
		}
		return;
	}
	if (!openedInput)
	{
		return;
	}
	AudioIODevice* device = deviceManager.getCurrentAudioDevice();
	const BigInteger active = device != nullptr ? device->getActiveInputChannels() : BigInteger();
	const bool asWanted = device != nullptr && device->isOpen() && (inputState.chosen.IsValid() ?
		openPort == inputState.chosen.id && portInUse && active == portChannels(inputState.chosen) : active.isZero());
	if (asWanted)
	{
		portAttempts = 0;
	}
	else if (portAttempts < MaxPortAttempts)
	{
		portAttempts++;
		openPorts(openedInput, openedOutput, openedList);
	}
}

#endif

void AudioRecorder::DrawLevelBar(Graphics& g, Rectangle<float> bar, float level)
{
	const float minDecibels = -60.0f;
	g.setColour(Colour(0xff1b2226));
	g.fillRect(bar);
	if (level <= 0.0f)
	{
		return;
	}
	const float decibels = Decibels::gainToDecibels(level);
	auto position = [&](float db) { return bar.getX() + bar.getWidth() * jlimit(0.0f, 1.0f, (db - minDecibels) / -minDecibels); };
	const struct { float from, to; uint32 colour; } zones[] = {
		{minDecibels, -12.0f, 0xff50be5a}, {-12.0f, -3.0f, 0xffebc83c}, {-3.0f, 0.0f, 0xffe0503c}};
	for (const auto& zone : zones)
	{
		if (decibels > zone.from)
		{
			const float x0 = position(zone.from);
			const float x1 = position(jmin(decibels, zone.to));
			g.setColour(Colour(zone.colour));
			g.fillRect(Rectangle<float>(x0, bar.getY(), x1 - x0, bar.getHeight()));
		}
	}
}

File AudioRecorder::GetLameFolder()
{
	return File::getSpecialLocation(File::userApplicationDataDirectory).getChildFile("ConPianist").getChildFile("Lame");
}

File AudioRecorder::FindLame()
{
#if JUCE_WINDOWS
	const String name = "lame.exe";
#else
	const String name = "lame";
#endif
	const File beside = File::getSpecialLocation(File::currentExecutableFile).getSiblingFile(name);
	return beside.existsAsFile() ? beside : GetLameFolder().getChildFile(name);
}
