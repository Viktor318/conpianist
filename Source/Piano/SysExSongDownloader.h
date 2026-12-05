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

#include "../JuceLibraryCode/JuceHeader.h"

#include <deque>
#include <functional>

// Downloads the song loaded in the piano's own player over MIDI (USB), in system
// exclusive messages: the other direction of the song transfer (see SysExSongUploader),
// the way the Smart Pianist takes a song from the piano. For personal use only: if the
// piano does not give a song (e.g. a protected one), that is accepted.
//
// The messages start with the CSP prefix (43 73 01 52 25 26), followed by two bytes of
// the kind of the message:
//   11 00  export request   program -> piano: file type, protection, path (empty: the
//                           song loaded in the player), size 0
//   11 01  export ack       piano -> program: file type, protection, path, file size
//   20 00  data request     program -> piano: how many bytes the next packet may hold
//   20 01  data packet      piano -> program: last flag, length, data, checksum
//   20 03  retry request    program -> piano: the previous packet again
//   11 02  export result    piano -> program: result code (0 = success)
// Only the export request, the data request and the retry request are ever sent.
class SysExSongDownloader
{
public:
	enum class Result
	{
		Success,  // the whole file arrived and the piano reported success
		NoAnswer, // the piano did not answer the request
		Rejected, // the piano answered with an error code
		Timeout,  // the piano stopped answering during the download
		Failed    // nothing could be sent
	};

	using Sender = std::function<void(const MidiMessage& message)>;

	explicit SysExSongDownloader(Sender sender) : m_sender(std::move(sender)) {}

	// Downloads the file at the path ("" = the song loaded in the piano's player) into
	// data. Called on the message thread; returns when the piano reported the result or
	// a time limit passed. The requests are sent from here, not from the MIDI input thread.
	// fileType: 1 = song (the only type the Smart Pianist uses; others are tried for styles)
	Result Download(const String& path, MemoryBlock& data, int fileType = 1);

	// What the piano answered to the last request.
	String GetPianoPath() const;
	bool IsProtected() const;
	int64 GetPianoSize() const;
	int GetResultCode() const; // -1: no result

	// A message of the transfer protocol arrived (system exclusive data without F0 and
	// F7). Called on the MIDI input thread.
	void HandleMessage(const uint8* sysExData, int size);

	// The parts of the messages (public for testing).
	static void Decode7Bit(const uint8* data, size_t size, MemoryBlock& out);
	static MemoryBlock BuildExportRequest(const String& path, int fileType = 1);
	static MemoryBlock BuildDataRequest(int kind, int capacity);

	// bytes asked for in one packet (as the Smart Pianist asks), and the time limit of
	// each step
	static const int Capacity = 768;
	static const int FirstAnswerTimeoutMs = 5000;
	static const int StepTimeoutMs = 15000;

private:
	enum class EventKind { Ack, Packet, ExportResult, Abort };
	struct Event
	{
		EventKind kind = EventKind::Abort;
		bool last = false;
		bool checksumOk = false;
		MemoryBlock data;
		int value = 0; // result code
	};

	Sender m_sender;
	mutable CriticalSection m_lock;
	WaitableEvent m_answer;
	std::deque<Event> m_events;
	bool m_active = false;
	String m_pianoPath;
	bool m_protected = false;
	int64 m_pianoSize = -1;
	int m_resultCode = -1;

	void Send(const MemoryBlock& sysExData);
};
