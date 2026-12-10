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

#include "../JuceLibraryCode/JuceHeader.h"

#include "LocalMidiConnector.h"

LocalMidiConnector::LocalMidiConnector(AudioDeviceManager* audioDeviceManager)
	: m_audioDeviceManager(audioDeviceManager)
{
	m_audioDeviceManager->addMidiInputDeviceCallback("", this);
	if (m_audioDeviceManager->getDefaultMidiOutput())
	{
		m_outputName = m_audioDeviceManager->getDefaultMidiOutput()->getName();
	}
}

LocalMidiConnector::~LocalMidiConnector()
{
	m_audioDeviceManager->removeMidiInputDeviceCallback("", this);
}

void LocalMidiConnector::handleIncomingMidiMessage(MidiInput* source, const MidiMessage& message)
{
	// read once: the listener may be cleared on the message thread meanwhile
	if (MidiConnector::Listener* listener = m_listener.load())
	{
		listener->IncomingMidiMessage(message);
	}
}

void LocalMidiConnector::SendMessage(const MidiMessage& message)
{
	std::lock_guard<std::mutex> guard(m_sendMutex);
	if (m_audioDeviceManager->getDefaultMidiOutput())
	{
		m_audioDeviceManager->getDefaultMidiOutput()->sendMessageNow(message);
	}
}

//==============================================================================

MidiDeviceConnector::~MidiDeviceConnector()
{
	SetPorts("", "");
}

bool MidiDeviceConnector::HasVirtualPorts()
{
#if JUCE_WINDOWS
	return false;
#else
	return true;
#endif
}

bool MidiDeviceConnector::IsPianoPort(const String& name)
{
	return name.startsWithIgnoreCase("CSP") || name.startsWithIgnoreCase("CLP") || name.startsWithIgnoreCase("CVP");
}

bool MidiDeviceConnector::IsSecondPianoPort(const String& name)
{
	return IsPianoPort(name) && (name.endsWith("-2") || name.endsWithIgnoreCase(" 2 port") || name.endsWithIgnoreCase(" 2port"));
}

StringArray MidiDeviceConnector::GetPianoPorts()
{
	StringArray inputs, ports;
	for (auto& device : MidiInput::getAvailableDevices()) inputs.add(device.name);
	for (auto& device : MidiOutput::getAvailableDevices())
	{
		if (IsPianoPort(device.name) && !IsSecondPianoPort(device.name) && inputs.contains(device.name))
		{
			ports.addIfNotAlreadyThere(device.name);
		}
	}
	return ports;
}

String MidiDeviceConnector::FindPianoPort(const String& wanted)
{
	if (wanted.isNotEmpty())
	{
		for (auto& device : MidiOutput::getAvailableDevices())
		{
			if (device.name == wanted) return wanted;
		}
		return String();
	}
	const StringArray ports = GetPianoPorts();
	return ports.isEmpty() ? String() : ports[0];
}

String MidiDeviceConnector::GetDisplayName(const String& outputName)
{
	return outputName == BuiltInSynthOutput ? TRANS("Built-in synthesizer") :
		outputName == VirtualPortOutput ? TRANS("ConPianist (virtual port)") : outputName;
}

void MidiDeviceConnector::SetSynth(SoundFontSynth* synth)
{
	std::lock_guard<std::mutex> guard(m_mutex);
	m_synth = synth;
}

void MidiDeviceConnector::SetPorts(const String& inputName, const String& outputName)
{
	std::unique_ptr<MidiInput> oldInput;
	std::unique_ptr<MidiOutput> oldOutput;
	{
		std::lock_guard<std::mutex> guard(m_mutex);
		if (inputName != m_inputName) oldInput = std::move(m_input);
		if (outputName != m_outputName) oldOutput = std::move(m_output);
		m_inputName = inputName;
		m_outputName = outputName;
	}
	if (oldInput) oldInput->stop();
	oldInput.reset(); // closed outside the lock: the MIDI thread may be waiting for it
	oldOutput.reset();
	Refresh();
}

// The inputs of AutoInput follow the devices of the system: the new ones are opened, the
// ones that are not there any more (or not wanted any more) are closed.
void MidiDeviceConnector::refreshAutoInputs()
{
	String outputName;
	bool automatic;
	std::vector<std::unique_ptr<MidiInput>> closed, opened;
	StringArray openIdentifiers;
	const Array<MidiDeviceInfo> devices = MidiInput::getAvailableDevices();
	{
		std::lock_guard<std::mutex> guard(m_mutex);
		automatic = m_inputName == AutoInput;
		outputName = m_outputName;
		for (auto it = m_autoInputs.begin(); it != m_autoInputs.end(); )
		{
			bool there = false;
			for (auto& device : devices)
			{
				there = there || device.identifier == (*it)->getIdentifier();
			}
			if (!automatic || !there)
			{
				closed.push_back(std::move(*it));
				it = m_autoInputs.erase(it);
			}
			else
			{
				openIdentifiers.add((*it)->getIdentifier());
				++it;
			}
		}
	}
	for (auto& input : closed) input->stop();
	closed.clear(); // (outside the lock, like the input of SetPorts)
	if (!automatic)
	{
		return;
	}
	for (auto& device : devices)
	{
		// (the port of the program, and the port that is the output, would send everything back)
		if (IsPianoPort(device.name) || device.name == VirtualPortName || device.name == outputName ||
			openIdentifiers.contains(device.identifier))
		{
			continue;
		}
		if (std::unique_ptr<MidiInput> input = MidiInput::openDevice(device.identifier, this))
		{
			opened.push_back(std::move(input));
		}
	}
	if (opened.empty())
	{
		return;
	}
	std::lock_guard<std::mutex> guard(m_mutex);
	if (m_inputName != AutoInput)
	{
		return; // (changed meanwhile: the new inputs are closed as they go out of scope)
	}
	for (auto& input : opened)
	{
		input->start();
		m_autoInputs.push_back(std::move(input));
	}
	opened.clear();
}

void MidiDeviceConnector::Refresh()
{
	String inputName, outputName;
	bool needInput, needOutput;
	{
		std::lock_guard<std::mutex> guard(m_mutex);
		inputName = m_inputName;
		outputName = m_outputName;
		// the same port for input and output (e.g. loopMIDI) would send everything
		// back to itself endlessly, so the input is not used then
		needInput = !m_input && inputName.isNotEmpty() && inputName != outputName && inputName != AutoInput;
		needOutput = !m_output && outputName.isNotEmpty() && outputName != BuiltInSynthOutput;
	}

	std::unique_ptr<MidiOutput> output;
	if (needOutput && outputName == VirtualPortOutput)
	{
		if (HasVirtualPorts())
		{
			output = MidiOutput::createNewDevice(VirtualPortName);
		}
	}
	else if (needOutput)
	{
		for (auto& device : MidiOutput::getAvailableDevices())
		{
			if (device.name == outputName)
			{
				output = MidiOutput::openDevice(device.identifier);
				break;
			}
		}
	}

	std::unique_ptr<MidiInput> input;
	if (needInput)
	{
		for (auto& device : MidiInput::getAvailableDevices())
		{
			if (device.name == inputName)
			{
				input = MidiInput::openDevice(device.identifier, this);
				break;
			}
		}
	}

	{
		std::lock_guard<std::mutex> guard(m_mutex);
		if (output && outputName == m_outputName && !m_output) m_output = std::move(output);
		if (input && inputName == m_inputName && !m_input)
		{
			m_input = std::move(input);
			m_input->start();
		}
	}
	refreshAutoInputs();
}

bool MidiDeviceConnector::IsOutputOpen()
{
	std::lock_guard<std::mutex> guard(m_mutex);
	// (the built-in synthesizer: once its SoundFont is loaded)
	return m_outputName == BuiltInSynthOutput ? (m_synth != nullptr && m_synth->IsLoaded()) : m_output != nullptr;
}

void MidiDeviceConnector::Send(const MidiMessage& message)
{
	std::lock_guard<std::mutex> guard(m_mutex);
	if (m_outputName == BuiltInSynthOutput)
	{
		if (m_synth != nullptr)
		{
			m_synth->Send(message);
		}
	}
	else if (m_output)
	{
		m_output->sendMessageNow(message);
	}
}

void MidiDeviceConnector::SendToSynth(const MidiMessage& message)
{
	std::lock_guard<std::mutex> guard(m_mutex);
	if (m_outputName == BuiltInSynthOutput && m_synth != nullptr)
	{
		m_synth->Send(message);
	}
}

void MidiDeviceConnector::handleIncomingMidiMessage(MidiInput*, const MidiMessage& message)
{
	if (onIncoming)
	{
		onIncoming(message);
	}
}

bool LocalMidiConnector::IsConnected()
{
	return m_audioDeviceManager->getDefaultMidiOutput() != nullptr &&
		m_audioDeviceManager->getDefaultMidiOutput()->getName() == m_outputName;
}
