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

#pragma once

// Not JuceHeader.h: AudioInputPorts.mm includes AVFoundation too, and the two cannot be
// together in one file. JuceHeader.h has "using namespace juce" (the system's AudioBuffer and
// Point would be ambiguous), and its OpenGL header must come before those of the system.
#include "../JuceLibraryCode/AppConfig.h"
#include <juce_core/juce_core.h>

// The audio inputs of the iPad. For JUCE the iPad has one audio device ("iOS Audio"), whose
// input is whatever the system has chosen: the microphone, or an input that is plugged in
// (the piano, a USB audio interface). Here the inputs can be listed and one of them asked
// for. Everything is called from the message thread.
//
// CONPIANIST_AUDIO_PORTS: the program chooses the input this way (iPad), and not with the
// device setup of JUCE (see AudioRecorder and AudioPortsComponent). It can be set to 1 on
// another system for trying it out; the functions below must be given then.
#ifndef CONPIANIST_AUDIO_PORTS
 #define CONPIANIST_AUDIO_PORTS JUCE_IOS
#endif

#if CONPIANIST_AUDIO_PORTS

namespace AudioInputPorts
{
	struct Port
	{
		juce::String id;            // of the system; empty: no port
		juce::String name;          // as the system calls it
		int numChannels = 0;
		bool microphone = false; // the built-in microphone
		bool piano = false;      // "CSP", "Clavinova" or "Yamaha" in its name or in those of its channels

		bool IsValid() const { return id.isNotEmpty(); }
	};

	// Makes the audio session one that can record, and active: the inputs are known, and one
	// can be asked for, only then. The microphone is not opened by this.
	void Prepare();
	// The inputs that are there now (none while the session is for playing only).
	juce::Array<Port> GetAvailable();
	// The input in use; not valid: none.
	Port GetCurrent();
	// Asks the system for an input, and waits (up to half a second) until it is the one in
	// use. False: the system uses another one.
	bool Select(const Port& port);
	// The output in use, as the system calls it; empty: none. speaker: the speaker of the iPad.
	juce::String GetOutputName(bool& speaker);

	// Whether the name of a port or of a channel is that of a piano.
	bool IsPianoName(const juce::String& name);
}

#endif
