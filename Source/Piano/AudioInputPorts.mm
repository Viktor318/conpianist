/*
 *  This file is part of ConPianist. See <https://github.com/Viktor318/conpianist>.
 *  Fork of the original project <https://github.com/hugbug/conpianist>.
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

// The system's header must come first: JuceHeader.h has "using namespace juce", after which
// the system's own AudioBuffer and Point are ambiguous in the system's headers. (JUCE_IOS
// is not defined yet here.)
#ifdef __APPLE__
 #include <TargetConditionals.h>
 #if TARGET_OS_IPHONE
  #import <AVFoundation/AVFoundation.h>
 #endif
#endif

#include "AudioInputPorts.h"

#if JUCE_IOS

namespace
{
	juce::String ToString(NSString* text)
	{
		return text != nil ? juce::String::fromUTF8([text UTF8String]) : juce::String();
	}

	void LogError(const char* what, NSError* error)
	{
		if (error != nil)
		{
			juce::Logger::writeToLog(juce::String("Audio session: ") + what + ": " + ToString([error localizedDescription]));
		}
	}

	AudioInputPorts::Port ToPort(AVAudioSessionPortDescription* description)
	{
		AudioInputPorts::Port port;
		if (description == nil)
		{
			return port;
		}
		port.id = ToString(description.UID);
		port.name = ToString(description.portName);
		port.numChannels = (int)[description.channels count];
		port.microphone = [description.portType isEqualToString: AVAudioSessionPortBuiltInMic];
		port.piano = AudioInputPorts::IsPianoName(port.name);
		for (AVAudioSessionChannelDescription* channel in description.channels)
		{
			port.piano = port.piano || AudioInputPorts::IsPianoName(ToString(channel.channelName));
		}
		// (a port that is not in use may give no channels: the microphone has one, others two)
		if (port.numChannels == 0)
		{
			port.numChannels = port.microphone ? 1 : 2;
		}
		return port;
	}
}

// (the category and the options are those JUCE opens its device with)
void AudioInputPorts::Prepare()
{
	AVAudioSession* session = [AVAudioSession sharedInstance];
#if defined(__IPHONE_26_0) && __IPHONE_OS_VERSION_MAX_ALLOWED >= __IPHONE_26_0
	const NSUInteger bluetooth = AVAudioSessionCategoryOptionAllowBluetoothHFP;
#else
	const NSUInteger bluetooth = AVAudioSessionCategoryOptionAllowBluetooth;
#endif
	const NSUInteger options = AVAudioSessionCategoryOptionMixWithOthers | AVAudioSessionCategoryOptionDefaultToSpeaker |
		AVAudioSessionCategoryOptionAllowAirPlay | AVAudioSessionCategoryOptionAllowBluetoothA2DP | bluetooth;
	NSError* error = nil;
	[session setCategory: AVAudioSessionCategoryPlayAndRecord withOptions: options error: &error];
	LogError("category", error);
	error = nil;
	[session setActive: YES error: &error];
	LogError("active", error);
}

juce::Array<AudioInputPorts::Port> AudioInputPorts::GetAvailable()
{
	juce::Array<Port> ports;
	for (AVAudioSessionPortDescription* description in [AVAudioSession sharedInstance].availableInputs)
	{
		ports.add(ToPort(description));
	}
	return ports;
}

AudioInputPorts::Port AudioInputPorts::GetCurrent()
{
	return ToPort([AVAudioSession sharedInstance].currentRoute.inputs.firstObject);
}

bool AudioInputPorts::Select(const Port& port)
{
	AVAudioSession* session = [AVAudioSession sharedInstance];
	for (AVAudioSessionPortDescription* description in session.availableInputs)
	{
		if (ToString(description.UID) == port.id)
		{
			NSError* error = nil;
			[session setPreferredInput: description error: &error];
			LogError("preferred input", error);
			for (int i = 0; i < 10 && GetCurrent().id != port.id; i++)
			{
				juce::Thread::sleep(50);
			}
			break;
		}
	}
	return GetCurrent().id == port.id;
}

juce::String AudioInputPorts::GetOutputName(bool& speaker)
{
	AVAudioSessionPortDescription* output = [AVAudioSession sharedInstance].currentRoute.outputs.firstObject;
	speaker = output != nil && [output.portType isEqualToString: AVAudioSessionPortBuiltInSpeaker];
	return output != nil ? ToString(output.portName) : juce::String();
}

bool AudioInputPorts::IsPianoName(const juce::String& name)
{
	return name.containsIgnoreCase("CSP") || name.containsIgnoreCase("Clavinova") || name.containsIgnoreCase("Yamaha");
}

#endif
