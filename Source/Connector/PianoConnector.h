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

class PianoMessage;

class PianoConnector
{
public:
	class Listener
	{
	public:
		virtual ~Listener() {}
		virtual void IncomingMidiMessage(const MidiMessage& message) = 0;
		virtual void IncomingPianoMessage(const PianoMessage& message) = 0;
		// A message of the song transfer protocol (upload over MIDI, see SysExSongUploader).
		virtual void IncomingTransferMessage(const MidiMessage& message) {}
	};

	virtual ~PianoConnector() {}
	void SetListener(Listener* listener) { m_listener = listener; }
	virtual void SendMidiMessage(const MidiMessage& message) = 0;
	// Sends immediately, bypassing any queue (used for song playback timing)
	virtual void SendMidiMessageNow(const MidiMessage& message) { SendMidiMessage(message); }
	virtual void SendPianoMessage(const PianoMessage& message) = 0;
	virtual bool IsConnected() = 0;

protected:
	Listener* m_listener = nullptr;
};
