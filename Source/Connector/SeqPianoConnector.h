/*
 *  This file is part of ConPianist. See <https://github.com/Viktor318/conpianist>.
 *  Fork of the original project <https://github.com/hugbug/conpianist>.
 *
 *  Copyright (C) 2020 Andrey Prygunkov <hugbug@users.sourceforge.net>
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

#include "PianoConnector.h"
#include "MidiConnector.h"
#include "PianoMessage.h"

#include <atomic>
#include <deque>
#include <mutex>

class SeqPianoConnector : public PianoConnector, public MidiConnector::Listener, public Thread
{
public:
	SeqPianoConnector() : Thread("SeqPianoConnector") {}
	~SeqPianoConnector() {}
	void SetMidiConnector(MidiConnector* midiConnector);
	void SendMidiMessage(const MidiMessage& message) override;
	void SendMidiMessageNow(const MidiMessage& message) override;
	void SendPianoMessage(const PianoMessage& message) override;
	bool IsConnected() override;
	void IncomingMidiMessage(const MidiMessage& message) override;
	// (read on the message thread: the attempt and the time the message got stuck)
	int GetAttempt() { return m_attempt; }
	Time GetStallTime() { return Time(m_stallTimeMs.load()); }
	void run() override;
	int QueueSize();
	// Nothing is waiting to be sent or for the confirmation of the piano.
	bool IsIdle();
	void ClearQueue();

private:
	MidiConnector* m_midiConnector = nullptr;
	std::deque<MidiMessage> m_queue;
	std::mutex m_mutex;
	// held while a message is sent to the MIDI connector: the connector can be replaced
	// (and the old one deleted) only when no message is being sent to it
	std::mutex m_sendMutex;
	void SendToConnector(const MidiMessage& message);
	MidiMessage m_lastMessage;
	bool m_waitConfirmation = false;
	Time m_lastTime;
	std::atomic<int64> m_stallTimeMs{0}; // when the message being repeated was sent first
	std::atomic<int> m_attempt{0};
	int m_repeatInterval = 0;
	const static int DefaultRepeatInterval = 5000; // milliseconds
	const static int StallRepeatInterval = 500; // milliseconds

	void ProcessQueue();
	void PrintLog(const String& prefix, const MidiMessage& message);
};
