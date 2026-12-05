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

#include "SysExSongUploader.h"

namespace
{
	const uint8 Prefix[] = { 0x43, 0x73, 0x01, 0x52, 0x25, 0x26 };
	const int PrefixLength = (int)sizeof(Prefix);

	// the kinds of the messages (the two bytes after the prefix)
	const int ImportRequest = 0x1000;
	const int ImportResult = 0x1002;
	const int DataRequest = 0x2000;
	const int DataPacket = 0x2001;
	const int RetryRequest = 0x2003;

	const uint8 FileTypeSong = 0x01;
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

bool SysExSongUploader::IsTransferMessage(const uint8* sysExData, int size)
{
	if (sysExData == nullptr || size < PrefixLength + 2 || memcmp(sysExData, Prefix, PrefixLength) != 0)
	{
		return false;
	}
	const uint8 kind = sysExData[PrefixLength];
	return kind == 0x10 || kind == 0x11 || kind == 0x12 || kind == 0x20;
}

// Each group of up to 7 bytes is preceded by a byte with their top bits: the first
// byte's on bit 6, the second's on bit 5, and so on; the bytes follow without it.
void SysExSongUploader::Encode7Bit(const uint8* data, size_t size, MemoryBlock& out)
{
	for (size_t group = 0; group < size; group += 7)
	{
		const size_t count = jmin((size_t)7, size - group);
		uint8 topBits = 0;
		for (size_t i = 0; i < count; i++)
		{
			if (data[group + i] & 0x80)
			{
				topBits |= (uint8)(0x40 >> i);
			}
		}
		AppendByte(out, topBits);
		for (size_t i = 0; i < count; i++)
		{
			AppendByte(out, (uint8)(data[group + i] & 0x7F));
		}
	}
}

void SysExSongUploader::EncodeNumber(uint64 value, int digits, MemoryBlock& out)
{
	for (int i = digits - 1; i >= 0; i--)
	{
		AppendByte(out, (uint8)((value >> (7 * i)) & 0x7F));
	}
}

uint64 SysExSongUploader::DecodeNumber(const uint8* data, int digits)
{
	uint64 value = 0;
	for (int i = 0; i < digits; i++)
	{
		value = (value << 7) | (uint64)(data[i] & 0x7F);
	}
	return value;
}

// The sum of the bytes before encoding, in 7 bits.
uint8 SysExSongUploader::Checksum(const uint8* data, size_t size)
{
	uint32 sum = 0;
	for (size_t i = 0; i < size; i++)
	{
		sum += data[i];
	}
	return (uint8)(sum & 0x7F);
}

MemoryBlock SysExSongUploader::BuildImportRequest(const String& name, size_t fileSize)
{
	MemoryBlock encodedName;
	const char* utf8 = name.toRawUTF8();
	Encode7Bit((const uint8*)utf8, strlen(utf8), encodedName);

	MemoryBlock out;
	AppendPrefix(out, ImportRequest);
	AppendByte(out, FileTypeSong);
	AppendByte(out, NotProtected);
	EncodeNumber(encodedName.getSize(), 2, out);
	out.append(encodedName.getData(), encodedName.getSize());
	EncodeNumber(fileSize, 5, out);
	return out;
}

MemoryBlock SysExSongUploader::BuildDataPacket(const uint8* data, size_t size, bool last)
{
	MemoryBlock encoded;
	Encode7Bit(data, size, encoded);

	MemoryBlock out;
	AppendPrefix(out, DataPacket);
	AppendByte(out, last ? 1 : 0);
	EncodeNumber(encoded.getSize(), 2, out);
	out.append(encoded.getData(), encoded.getSize());
	AppendByte(out, Checksum(data, size));
	return out;
}

void SysExSongUploader::Send(const MemoryBlock& sysExData)
{
	m_sender(MidiMessage::createSysExMessage(sysExData.getData(), (int)sysExData.getSize()));
}

int SysExSongUploader::GetResultCode() const
{
	const ScopedLock lock(m_lock);
	return m_resultCode;
}

void SysExSongUploader::HandleMessage(const uint8* sysExData, int size)
{
	if (!IsTransferMessage(sysExData, size) || size < PrefixLength + 4)
	{
		return;
	}

	const uint8* body = sysExData + PrefixLength;
	const int kind = (body[0] << 8) | body[1];
	Event event;
	switch (kind)
	{
		case DataRequest:
			event = { EventKind::DataRequest, (int)DecodeNumber(body + 2, 2) };
			break;
		case RetryRequest:
			event = { EventKind::RetryRequest, (int)DecodeNumber(body + 2, 2) };
			break;
		case ImportResult:
			event = { EventKind::ImportResult, (int)DecodeNumber(body + 2, 2) };
			break;
		default:
			return; // other kinds (export) are not used
	}

	{
		const ScopedLock lock(m_lock);
		if (!m_active)
		{
			return;
		}
		m_events.push_back(event);
	}
	m_answer.signal();
}

SysExSongUploader::Result SysExSongUploader::Upload(const MemoryBlock& data, const String& name)
{
	if (!m_sender)
	{
		return Result::Failed;
	}

	{
		const ScopedLock lock(m_lock);
		m_events.clear();
		m_resultCode = -1;
		m_active = true;
	}
	m_answer.reset();

	const uint8* bytes = (const uint8*)data.getData();
	const size_t total = data.getSize();
	const uint32 startMs = Time::getMillisecondCounter();
	Logger::writeToLog("SysEx upload: " + name + ", " + String((int64)total) + " bytes");

	const MemoryBlock request = BuildImportRequest(name, total);
	Logger::writeToLog("SysEx upload: request F0 " + String::toHexString(request.getData(), (int)request.getSize(), 1) + " F7");
	Send(request);

	size_t offset = 0;
	MemoryBlock lastPacket;
	bool lastSent = false;
	bool answered = false;
	int packets = 0;
	int retries = 0;
	int firstCapacity = -1;
	Result result = Result::Timeout;

	while (true)
	{
		const int timeout = !answered ? FirstAnswerTimeoutMs : lastSent ? ResultTimeoutMs : RequestTimeoutMs;
		if (!m_answer.wait(timeout))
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
			if (event.kind == EventKind::DataRequest)
			{
				const size_t capacity = (size_t)jmax(0, event.value);
				if (firstCapacity < 0)
				{
					firstCapacity = event.value;
				}
				const size_t count = jmin(capacity, total - offset);
				const bool last = offset + count >= total;
				lastPacket = BuildDataPacket(bytes + offset, count, last);
				offset += count;
				lastSent = last;
				packets++;
				Send(lastPacket);
			}
			else if (event.kind == EventKind::RetryRequest)
			{
				if (lastPacket.getSize() > 0)
				{
					retries++;
					Send(lastPacket);
				}
			}
			else
			{
				const ScopedLock lock(m_lock);
				m_resultCode = event.value;
				result = event.value == 0 ? Result::Success : Result::Rejected;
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
	Logger::writeToLog(String("SysEx upload: ") + resultNames[(int)result] +
		", result code " + String(GetResultCode()) +
		", capacity " + String(firstCapacity) +
		", " + String(packets) + " packets, " + String(retries) + " retries, " +
		String((int)(offset)) + " of " + String((int64)total) + " bytes, " +
		String((int)(Time::getMillisecondCounter() - startMs)) + " ms");
	return result;
}
