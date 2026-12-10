/*
 *  This file is part of ConPianist. See <https://github.com/Viktor318/conpianist>.
 *  Fork of the original project <https://github.com/hugbug/conpianist>.
 *
 *  Copyright (C) 2018 Andrey Prygunkov <hugbug@users.sourceforge.net>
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

#include "MidiConnector.h"
#include "SoundFontSynth.h"

#include <mutex>

class LocalMidiConnector : public MidiConnector, public MidiInputCallback
{
public:
	LocalMidiConnector(AudioDeviceManager* audioDeviceManager);
	~LocalMidiConnector();
	void SendMessage(const MidiMessage& message) override;
	bool IsConnected() override;
	void handleIncomingMidiMessage(MidiInput* source, const MidiMessage& message) override;

private:
	AudioDeviceManager* m_audioDeviceManager;
	String m_outputName;
	std::mutex m_sendMutex; // messages are sent from the queue thread and the song player
};

// The additional MIDI ports, independent of the piano's port: MIDI Out (a MIDI device,
// e.g. loopMIDI to a software instrument) and MIDI In (e.g. a MIDI keyboard).
class MidiDeviceConnector : private MidiInputCallback
{
public:
	~MidiDeviceConnector() override;

	// Two outputs that are not MIDI devices of the system, by the names they are saved
	// by (they cannot be the names of devices):
	// - the built-in synthesizer of the program (see SoundFontSynth; given by SetSynth);
	// - a MIDI port made by the program, "ConPianist": other programs (synthesizers)
	//   see it as a MIDI source. Only where the system has such ports (not on Windows).
	static constexpr const char* BuiltInSynthOutput = "<built-in synthesizer>";
	static constexpr const char* VirtualPortOutput = "<ConPianist port>";
	static constexpr const char* VirtualPortName = "ConPianist";
	static bool HasVirtualPorts();
	// An input that is not one device: every MIDI input of the system that is not a port
	// of a piano (and not the port of the program), as they come and go. (The settings do
	// not use it since 5.3: the MIDI In is chosen by hand, also on the iPad.)
	static constexpr const char* AutoInput = "<automatic>";
	// A port of a CSP piano, by its name: it begins with CSP ("CSP-170", "CSP-170-1", on
	// the iPad "CSP-170 1 port"). Such ports are chosen in the Connection Settings only:
	// they are not in the MIDI In and MIDI Out lists. (Other Yamaha pianos, CLP and CVP,
	// are not looked for yet: the program supports the CSP series only.)
	static bool IsPianoPort(const String& name);
	// The second port of a piano ("CSP-170-2", "CSP-170 2 port"): not the one the piano
	// is controlled through.
	static bool IsSecondPianoPort(const String& name);
	// The ports the piano can be controlled through, as they are there now: the ports of
	// a piano that are not second ports, and are both an input and an output.
	static StringArray GetPianoPorts();
	// The port of the piano to use: the wanted one if it is there now, with "" (automatic)
	// the first of GetPianoPorts; "" if there is none.
	static String FindPianoPort(const String& wanted);
	// The name of an output as it is shown.
	static String GetDisplayName(const String& outputName);
	void SetSynth(SoundFontSynth* synth);

	// Called from the MIDI thread for every message from MIDI In.
	std::function<void(const MidiMessage&)> onIncoming;

	// Opens the ports by name ("" = none). A port that is not available now is
	// opened later by Refresh(), e.g. when loopMIDI is started after ConPianist.
	void SetPorts(const String& inputName, const String& outputName);
	void Refresh();
	bool IsOutputOpen();
	const String& GetOutputName() const { return m_outputName; }
	void Send(const MidiMessage& message);
	// Sends the message if the output is the built-in synthesizer; nothing to a MIDI device.
	void SendToSynth(const MidiMessage& message);

private:
	std::mutex m_mutex;
	String m_inputName;
	String m_outputName;
	std::unique_ptr<MidiInput> m_input;
	std::unique_ptr<MidiOutput> m_output;
	SoundFontSynth* m_synth = nullptr;
	// the inputs of AutoInput, by the identifiers of their devices
	std::vector<std::unique_ptr<MidiInput>> m_autoInputs;
	void refreshAutoInputs();

	void handleIncomingMidiMessage(MidiInput* source, const MidiMessage& message) override;
};
