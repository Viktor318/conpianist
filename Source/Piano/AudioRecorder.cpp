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
}

AudioRecorder::~AudioRecorder()
{
	capture.Clear();
	SetOutputPlayer(nullptr);
	if (users > 0)
	{
		deviceManager.removeAudioCallback(this);
		deviceManager.closeAudioDevice();
	}
}

// Opens the device of the input by what is needed now. On the iPad it is the device of
// the output of the built-in synthesizer too (see SetOutputPlayer).
void AudioRecorder::openDevice()
{
	const bool input = users > 0;
#if JUCE_IOS
	const bool output = outputPlayer != nullptr;
#else
	const bool output = false;
#endif
	if (!input && !output)
	{
		deviceManager.closeAudioDevice();
		return;
	}
	// the device chosen the last time, and no other one if it is not available; without a
	// chosen device the default input of the system. Without an input the saved setup is
	// not used: it would open the input too.
	std::unique_ptr<XmlElement> state = input ? parseXML(settings.audioState) : nullptr;
	const String error = deviceManager.initialise(input ? (int)NumChannels : 0,
		output ? (int)NumOutputChannels : 0, state.get(), !input);
	if (error.isNotEmpty())
	{
		Logger::writeToLog(String(input ? "Audio input: " : "Audio output: ") + error);
	}
}

void AudioRecorder::SetOutputPlayer(AudioIODeviceCallback* player)
{
	if (player == outputPlayer)
	{
		return;
	}
#if JUCE_IOS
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
#else
	if (outputPlayer != nullptr)
	{
		outputManager.removeAudioCallback(outputPlayer);
		outputManager.closeAudioDevice();
	}
	outputPlayer = player;
	if (outputPlayer != nullptr)
	{
		const String error = outputManager.initialise(0, NumOutputChannels, nullptr, true);
		if (error.isNotEmpty())
		{
			Logger::writeToLog("Audio output: " + error);
		}
		outputManager.addAudioCallback(outputPlayer);
	}
#endif
	Logger::writeToLog(String("Audio output: ") + (outputPlayer == nullptr ? "closed" : IsOutputOpen() ? "open" : "not available"));
}

bool AudioRecorder::IsOutputOpen() const
{
#if JUCE_IOS
	AudioIODevice* device = deviceManager.getCurrentAudioDevice();
#else
	AudioIODevice* device = outputManager.getCurrentAudioDevice();
#endif
	return outputPlayer != nullptr && device != nullptr && device->isOpen() &&
		device->getActiveOutputChannels().countNumberOfSetBits() > 0;
}

void AudioRecorder::Acquire()
{
	if (users++ > 0)
	{
		return;
	}
	openDevice();
	deviceManager.addAudioCallback(this);
}

void AudioRecorder::Release()
{
	if (users <= 0 || users > 1)
	{
		users = jmax(0, users - 1);
		return;
	}
	deviceManager.removeAudioCallback(this);
	SaveState();
	users = 0;
	openDevice(); // closed (on the iPad it stays open for the output, without the input)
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
	AudioIODevice* device = deviceManager.getCurrentAudioDevice();
	return users > 0 && device != nullptr && device->isOpen() &&
		device->getActiveInputChannels().countNumberOfSetBits() > 0;
}

bool AudioRecorder::HasChosenDevice() const
{
	return settings.audioState.isNotEmpty();
}

// The chosen device and setup, kept in the settings (saved when the program exits).
void AudioRecorder::SaveState()
{
	// (the chosen device could not be opened: the choice is kept)
	if (deviceManager.getCurrentAudioDevice() == nullptr)
	{
		return;
	}
	if (std::unique_ptr<XmlElement> state = deviceManager.createStateXml())
	{
		settings.audioState = state->toString(XmlElement::TextFormat().singleLine().withoutHeader());
	}
}

int AudioRecorder::GetInputLatencySamples() const
{
	AudioIODevice* device = deviceManager.getCurrentAudioDevice();
	return device != nullptr ? device->getInputLatencyInSamples() : 0;
}

double AudioRecorder::GetSampleRate() const
{
	AudioIODevice* device = deviceManager.getCurrentAudioDevice();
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
	const double nowMs = Time::getMillisecondCounterHiRes();
	for (int ch = 0; ch < jmin(numInputChannels, NumChannels); ch++)
	{
		if (inputChannelData[ch] == nullptr)
		{
			continue;
		}
		const Range<float> range = FloatVectorOperations::findMinAndMax(inputChannelData[ch], numSamples);
		const float peak = jmax(std::abs(range.getStart()), std::abs(range.getEnd()));
		for (auto& meter : peaks)
		{
			float previous = meter[ch].load();
			while (peak > previous && !meter[ch].compare_exchange_weak(previous, peak))
			{
			}
		}
	}
	if (numInputChannels > 0)
	{
		capture.Feed(inputChannelData, numInputChannels, numSamples, nowMs);
	}
	// nothing is played here (the device may have outputs, e.g. an ASIO driver, or the
	// output of the built-in synthesizer on the iPad, which is added by its own callback)
	for (int ch = 0; ch < numOutputChannels; ch++)
	{
		if (outputChannelData[ch] != nullptr)
		{
			FloatVectorOperations::clear(outputChannelData[ch], numSamples);
		}
	}
}

void AudioRecorder::audioDeviceAboutToStart(AudioIODevice* device)
{
	capture.Prepare(device->getCurrentSampleRate(), device->getInputLatencyInSamples());
}

void AudioRecorder::audioDeviceStopped()
{
	capture.DeviceStopped();
}

void AudioRecorder::audioDeviceError(const String& errorMessage)
{
	Logger::writeToLog("Audio input: error: " + errorMessage);
}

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
