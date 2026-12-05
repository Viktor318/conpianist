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

// Uploads a song file to the piano's own player over MIDI (USB), in system exclusive
// messages, the way the piano expects it on a cable connection (over the network the
// file is sent over TCP, see PianoController::UploadSong).
//
// The messages start with the CSP prefix (43 73 01 52 25 26), followed by two bytes of
// the kind of the message:
//   10 00  import request   program -> piano: file type, protection, name, file size
//   20 00  data request     piano -> program: how many bytes the next packet may hold
//   20 01  data packet      program -> piano: last flag, length, data, checksum
//   20 03  retry request    piano -> program: the previous packet again
//   10 02  import result    piano -> program: result code (0 = success), name, size
// The data is sent in groups of 7 bytes, each preceded by a byte collecting their top
// bits; numbers are sent in a fixed count of 7-bit digits, the highest first.
//
// Only the import request and the data packets are ever sent. The other kinds of the
// same protocol (export from the piano, firmware update) are not built here.
class SysExSongUploader
{
public:
	enum class Result
	{
		Success,  // the piano took the song
		NoAnswer, // the piano did not answer the request (protocol not supported)
		Rejected, // the piano answered with an error code
		Timeout,  // the piano stopped answering during the upload
		Failed    // nothing could be sent
	};

	using Sender = std::function<void(const MidiMessage& message)>;

	explicit SysExSongUploader(Sender sender) : m_sender(std::move(sender)) {}

	// Uploads the data under the given name (e.g. "EXTERNAL:C:\...\song.mid"). Called on
	// the message thread; returns when the piano reported the result or a time limit
	// passed. The packets are sent from here, not from the MIDI input thread.
	Result Upload(const MemoryBlock& data, const String& name);

	// The piano's code of the last import result (0 = success, -1 = none).
	int GetResultCode() const;

	// A message of the transfer protocol arrived (system exclusive data without F0 and
	// F7). Called on the MIDI input thread.
	void HandleMessage(const uint8* sysExData, int size);

	// A message of the transfer protocol: the CSP prefix and one of the kinds 10, 11, 12
	// or 20 (the piano's other messages start with 00 to 04 there).
	static bool IsTransferMessage(const uint8* sysExData, int size);

	// The parts of the messages (public for testing).
	static void Encode7Bit(const uint8* data, size_t size, MemoryBlock& out);
	static void EncodeNumber(uint64 value, int digits, MemoryBlock& out);
	static uint64 DecodeNumber(const uint8* data, int digits);
	static uint8 Checksum(const uint8* data, size_t size);
	static MemoryBlock BuildImportRequest(const String& name, size_t fileSize);
	static MemoryBlock BuildDataPacket(const uint8* data, size_t size, bool last);

	// Time limits: the first answer (the piano may not support the protocol), the next
	// data request, and the result after the last packet.
	static const int FirstAnswerTimeoutMs = 3000;
	static const int RequestTimeoutMs = 15000;
	static const int ResultTimeoutMs = 30000;

private:
	enum class EventKind { DataRequest, RetryRequest, ImportResult };
	struct Event
	{
		EventKind kind;
		int value; // capacity or result code
	};

	Sender m_sender;
	mutable CriticalSection m_lock;
	WaitableEvent m_answer;
	std::deque<Event> m_events;
	bool m_active = false;
	int m_resultCode = -1;

	void Send(const MemoryBlock& sysExData);
};
