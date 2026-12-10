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

#include "../JuceLibraryCode/JuceHeader.h"
#include "SeqPianoConnector.h"
#include "PianoMessage.h"
#include "SysExSongUploader.h"

// Sets the MIDI connector (or none: nullptr). Waits until a message that is being sent
// to the previous connector is sent, so the previous connector can be deleted afterwards.
void SeqPianoConnector::SetMidiConnector(MidiConnector* midiConnector)
{
	std::lock_guard<std::mutex> sendGuard(m_sendMutex);
	std::lock_guard<std::mutex> guard(m_mutex);
	m_midiConnector = midiConnector;
	if (m_midiConnector)
	{
		m_midiConnector->SetListener(this);
	}
}

bool SeqPianoConnector::IsConnected()
{
	std::lock_guard<std::mutex> sendGuard(m_sendMutex);
	return m_midiConnector && m_midiConnector->IsConnected();
}

void SeqPianoConnector::SendToConnector(const MidiMessage& message)
{
	std::lock_guard<std::mutex> sendGuard(m_sendMutex);
	if (m_midiConnector)
	{
		m_midiConnector->SendMessage(message);
	}
}

void SeqPianoConnector::SendMidiMessage(const MidiMessage& message)
{
	PrintLog("ENQUEUE", message);
	std::lock_guard<std::mutex> guard(m_mutex);
	m_queue.push_back(message);
}

// Song playback: the note must go out at once, so it does not wait in the queue
// behind piano messages that are waiting for confirmation. Not logged, because a
// song produces thousands of messages.
void SeqPianoConnector::SendMidiMessageNow(const MidiMessage& message)
{
	SendToConnector(message);
}

void SeqPianoConnector::SendPianoMessage(const PianoMessage& message)
{
	MidiMessage midiMessage = MidiMessage::createSysExMessage(
		message.GetSysExData().getData(), (int)message.GetSysExData().getSize());
	std::lock_guard<std::mutex> guard(m_mutex);
	if (!m_pianoMessagesEnabled)
	{
		return;
	}
	PrintLog("ENQUEUE", midiMessage);
	m_queue.push_back(midiMessage);
}

void SeqPianoConnector::SetPianoMessagesEnabled(bool enabled)
{
	std::lock_guard<std::mutex> guard(m_mutex);
	m_pianoMessagesEnabled = enabled;
	if (!enabled)
	{
		// Drop the piano messages that are still waiting (other MIDI messages stay). The
		// ones that stay are copied into a new queue: moving a MidiMessage onto another
		// one (as std::remove_if does) loses the memory of the one written over.
		std::deque<MidiMessage> kept;
		for (const MidiMessage& message : m_queue)
		{
			if (!PianoMessage::IsCspMessage(message.getSysExData(), message.getSysExDataSize()))
			{
				kept.push_back(message);
			}
		}
		m_queue.swap(kept);
		m_waitConfirmation = false;
		m_attempt = 0;
	}
}

void SeqPianoConnector::IncomingMidiMessage(const MidiMessage& message)
{
	PrintLog("RECEIVE", message);

	// the answers of the song transfer have the CSP prefix too, but they are not piano
	// messages: they go to the uploader and never confirm a message waiting in the queue
	if (message.isSysEx() &&
		SysExSongUploader::IsTransferMessage(message.getSysExData(), message.getSysExDataSize()))
	{
		m_listener->IncomingTransferMessage(message);
		return;
	}

	if (message.isSysEx() &&
		PianoMessage::IsCspMessage(message.getSysExData(), message.getSysExDataSize()))
	{
		PianoMessage pianoMessage(message.getSysExData(), message.getSysExDataSize());
		{
			std::lock_guard<std::mutex> guard(m_mutex);
			if (m_waitConfirmation)
			{
				PianoMessage prevMessage = PianoMessage(m_lastMessage.getSysExData(), m_lastMessage.getSysExDataSize());
				if (prevMessage.GetProperty() == pianoMessage.GetProperty() &&
					prevMessage.GetIndex() == pianoMessage.GetIndex())
				{
					m_waitConfirmation = false;
					// the message got through: its repeats must not count any more, otherwise
					// the stall check would reset a healthy connection 10 s after the first
					// send if nothing else is sent meanwhile
					m_attempt = 0;
					PrintLog("CONFIRM", m_lastMessage);
				}
			}
		}
		m_listener->IncomingPianoMessage(pianoMessage);
	}
	else
	{
		m_listener->IncomingMidiMessage(message);
	}
}

void SeqPianoConnector::PrintLog(const String& prefix, const MidiMessage& message)
{
	if (Logger::getCurrentLogger())
	{
		int size = message.getRawDataSize();
		const uint8* data = message.getRawData();
		String text("[MIDI] " + prefix + " " + String::toHexString(data, size, 1) + "  ");
		for (int i = 0; i < size; i++)
		{
			uint8 b = data[i];
			char ch = b >= 32 && b < 128 ? b : '.';
			text += ch;
		}
		Logger::writeToLog(text);
	}
}

void SeqPianoConnector::run()
{
	while (!threadShouldExit())
	{
		ProcessQueue();
		Thread::sleep(1);
	}
}

void SeqPianoConnector::ProcessQueue()
{
	while (true)
	{
		MidiMessage message;
		{
			std::lock_guard<std::mutex> guard(m_mutex);

			if (m_waitConfirmation && (Time::getCurrentTime() - m_lastTime).inMilliseconds() > m_repeatInterval)
			{
				message = m_lastMessage;
			}
			else if (m_queue.empty() || m_waitConfirmation)
			{
				return;
			}
			else
			{
				message = m_queue.front();
				m_queue.pop_front();
				m_attempt = 0;
			}

			m_attempt++;
			m_waitConfirmation = PianoMessage::IsCspMessage(message.getSysExData(), message.getSysExDataSize());
			if (m_waitConfirmation)
			{
				m_lastMessage = message;
				m_lastTime = Time::getCurrentTime();
				if (m_attempt == 1)
				{
					m_stallTime = m_lastTime;
				}
				PianoMessage pm(message.getSysExData(), message.getSysExDataSize());
				m_repeatInterval = pm.GetProperty(true).repeatInterval;
				m_repeatInterval = m_repeatInterval > 0 ? m_repeatInterval : DefaultRepeatInterval;
				m_repeatInterval = m_attempt > 5 && m_repeatInterval < StallRepeatInterval ? StallRepeatInterval :  m_repeatInterval;
			}
		}

		PrintLog(m_attempt == 1 ? "SEND   " : "REPEAT" + String(m_attempt - 1), message);
		SendToConnector(message);
	}
}

int SeqPianoConnector::QueueSize()
{
	std::lock_guard<std::mutex> guard(m_mutex);
	return (int)m_queue.size();
}

bool SeqPianoConnector::IsIdle()
{
	std::lock_guard<std::mutex> guard(m_mutex);
	return m_queue.empty() && !m_waitConfirmation;
}

void SeqPianoConnector::ClearQueue()
{
	std::lock_guard<std::mutex> guard(m_mutex);
	m_queue.clear();
	m_waitConfirmation = false;
	// the message that was repeated is dropped: its attempts must not count any more,
	// otherwise the connection would be reset again on every check (every 250 ms) while
	// the piano is not available, until another message is sent
	m_attempt = 0;
}
