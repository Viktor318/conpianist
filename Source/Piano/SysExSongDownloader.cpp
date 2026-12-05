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

#include "SysExSongDownloader.h"
#include "SysExSongUploader.h"

namespace
{
	const uint8 Prefix[] = { 0x43, 0x73, 0x01, 0x52, 0x25, 0x26 };
	const int PrefixLength = (int)sizeof(Prefix);

	// the kinds of the messages (the two bytes after the prefix)
	const int ExportRequest = 0x1100;
	const int ExportAck = 0x1101;
	const int ExportResult = 0x1102;
	const int DataRequest = 0x2000;
	const int DataPacket = 0x2001;
	const int Abort = 0x2002;
	const int RetryRequest = 0x2003;

	const uint8 NotProtected = 0x00;

	void AppendPrefix(MemoryBlock& out, int kind)
	{
		out.append(Prefix, PrefixLength);
		const uint8 kindBytes[2] = { (uint8)((kind >> 8) & 0x7F), (uint8)(kind & 0x7F) };
		out.append(kindBytes, 2);
	}

	void AppendByte(MemoryBlock& out, uint8 value)
	{
		out.append(&value, 1);
	}
}

// The groups of the encoded data: a byte with the top bits (the first data byte's on
// bit 6, the second's on bit 5, ...), followed by up to 7 bytes without them.
void SysExSongDownloader::Decode7Bit(const uint8* data, size_t size, MemoryBlock& out)
{
	for (size_t group = 0; group < size; group += 8)
	{
		const uint8 topBits = data[group];
		for (size_t i = 1; i < 8 && group + i < size; i++)
		{
			const bool top = (topBits & (0x40 >> (i - 1))) != 0;
			AppendByte(out, (uint8)((data[group + i] & 0x7F) | (top ? 0x80 : 0)));
		}
	}
}

MemoryBlock SysExSongDownloader::BuildExportRequest(const String& path, int fileType)
{
	MemoryBlock encodedPath;
	const char* utf8 = path.toRawUTF8();
	SysExSongUploader::Encode7Bit((const uint8*)utf8, strlen(utf8), encodedPath);

	MemoryBlock out;
	AppendPrefix(out, ExportRequest);
	AppendByte(out, (uint8)(fileType & 0x7F));
	AppendByte(out, NotProtected);
	SysExSongUploader::EncodeNumber(encodedPath.getSize(), 2, out);
	out.append(encodedPath.getData(), encodedPath.getSize());
	SysExSongUploader::EncodeNumber(0, 5, out);
	return out;
}

MemoryBlock SysExSongDownloader::BuildDataRequest(int kind, int capacity)
{
	MemoryBlock out;
	AppendPrefix(out, kind);
	SysExSongUploader::EncodeNumber((uint64)capacity, 2, out);
	return out;
}

void SysExSongDownloader::Send(const MemoryBlock& sysExData)
{
	m_sender(MidiMessage::createSysExMessage(sysExData.getData(), (int)sysExData.getSize()));
}

String SysExSongDownloader::GetPianoPath() const
{
	const ScopedLock lock(m_lock);
	return m_pianoPath;
}

bool SysExSongDownloader::IsProtected() const
{
	const ScopedLock lock(m_lock);
	return m_protected;
}

int64 SysExSongDownloader::GetPianoSize() const
{
	const ScopedLock lock(m_lock);
	return m_pianoSize;
}

int SysExSongDownloader::GetResultCode() const
{
	const ScopedLock lock(m_lock);
	return m_resultCode;
}

void SysExSongDownloader::HandleMessage(const uint8* sysExData, int size)
{
	if (!SysExSongUploader::IsTransferMessage(sysExData, size) || size < PrefixLength + 2)
	{
		return;
	}

	const uint8* body = sysExData + PrefixLength + 2;
	const int bodySize = size - PrefixLength - 2;
	const int kind = (sysExData[PrefixLength] << 8) | sysExData[PrefixLength + 1];
	Event event;
	String path;
	bool isProtected = false;
	int64 fileSize = -1;

	if (kind == ExportAck && bodySize >= 4)
	{
		// file type, protection, length of the encoded path, the path, the file size
		const int length = (int)SysExSongUploader::DecodeNumber(body + 2, 2);
		if (bodySize < 4 + length + 5)
		{
			return;
		}
		isProtected = body[1] != 0;
		MemoryBlock decoded;
		Decode7Bit(body + 4, (size_t)length, decoded);
		path = String::fromUTF8((const char*)decoded.getData(), (int)decoded.getSize());
		fileSize = (int64)SysExSongUploader::DecodeNumber(body + 4 + length, 5);
		event.kind = EventKind::Ack;
	}
	else if (kind == DataPacket && bodySize >= 3)
	{
		// last flag, length of the encoded data, the data, the checksum
		const int length = (int)SysExSongUploader::DecodeNumber(body + 1, 2);
		if (bodySize < 3 + length + 1)
		{
			return;
		}
		event.kind = EventKind::Packet;
		event.last = body[0] != 0;
		Decode7Bit(body + 3, (size_t)length, event.data);
		event.checksumOk = SysExSongUploader::Checksum((const uint8*)event.data.getData(), event.data.getSize()) ==
			body[3 + length];
	}
	else if (kind == ExportResult && bodySize >= 2)
	{
		event.kind = EventKind::ExportResult;
		event.value = (int)SysExSongUploader::DecodeNumber(body, 2);
	}
	else if (kind == Abort)
	{
		event.kind = EventKind::Abort;
	}
	else
	{
		return; // the answers of an upload, or kinds not used here
	}

	{
		const ScopedLock lock(m_lock);
		if (!m_active)
		{
			return;
		}
		if (event.kind == EventKind::Ack)
		{
			m_pianoPath = path;
			m_protected = isProtected;
			m_pianoSize = fileSize;
		}
		m_events.push_back(event);
	}
	m_answer.signal();
}

SysExSongDownloader::Result SysExSongDownloader::Download(const String& path, MemoryBlock& data, int fileType)
{
	data.reset();
	if (!m_sender)
	{
		return Result::Failed;
	}

	{
		const ScopedLock lock(m_lock);
		m_events.clear();
		m_pianoPath.clear();
		m_protected = false;
		m_pianoSize = -1;
		m_resultCode = -1;
		m_active = true;
	}
	m_answer.reset();

	const uint32 startMs = Time::getMillisecondCounter();
	const MemoryBlock request = BuildExportRequest(path, fileType);
	Logger::writeToLog("SysEx download: request for \"" + path + "\" (file type " + String(fileType) + "): F0 " +
		String::toHexString(request.getData(), (int)request.getSize(), 1) + " F7");
	Send(request);

	bool answered = false;
	bool lastReceived = false;
	int packets = 0;
	int retries = 0;
	Result result = Result::Timeout;

	while (true)
	{
		if (!m_answer.wait(answered ? StepTimeoutMs : FirstAnswerTimeoutMs))
		{
			result = answered ? Result::Timeout : Result::NoAnswer;
			break;
		}
		answered = true;

		std::deque<Event> events;
		{
			const ScopedLock lock(m_lock);
			events.swap(m_events);
		}

		bool finished = false;
		for (const Event& event : events)
		{
			if (event.kind == EventKind::Ack)
			{
				Logger::writeToLog("SysEx download: the piano gives \"" + GetPianoPath() + "\", " +
					String(GetPianoSize()) + " bytes" + (IsProtected() ? ", protected" : ""));
				Send(BuildDataRequest(DataRequest, Capacity));
			}
			else if (event.kind == EventKind::Packet)
			{
				if (!event.checksumOk)
				{
					retries++;
					Send(BuildDataRequest(RetryRequest, Capacity));
					continue;
				}
				data.append(event.data.getData(), event.data.getSize());
				packets++;
				if (event.last)
				{
					lastReceived = true; // the result comes next
				}
				else
				{
					Send(BuildDataRequest(DataRequest, Capacity));
				}
			}
			else if (event.kind == EventKind::ExportResult)
			{
				{
					const ScopedLock lock(m_lock);
					m_resultCode = event.value;
				}
				result = event.value == 0 && lastReceived ? Result::Success : Result::Rejected;
				finished = true;
				break;
			}
			else
			{
				result = Result::Rejected; // the piano aborted
				finished = true;
				break;
			}
		}
		if (finished)
		{
			break;
		}
	}

	{
		const ScopedLock lock(m_lock);
		m_active = false;
		m_events.clear();
	}

	static const char* const resultNames[] = { "success", "no answer", "rejected", "timeout", "failed" };
	Logger::writeToLog(String("SysEx download: ") + resultNames[(int)result] +
		", result code " + String(GetResultCode()) +
		", " + String(packets) + " packets, " + String(retries) + " retries, " +
		String((int64)data.getSize()) + " of " + String(GetPianoSize()) + " bytes, " +
		String((int)(Time::getMillisecondCounter() - startMs)) + " ms");
	if (result != Result::Success)
	{
		data.reset();
	}
	return result;
}
