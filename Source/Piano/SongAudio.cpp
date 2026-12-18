/*
 *  This file is part of ConPianist. See <https://github.com/Viktor318/conpianist>.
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


#include "SongAudio.h"

namespace SongAudio
{

static const char* const PartNames[NumParts] = {"Right", "Left", "Backing"};
static const char* const PartIds[NumParts] = {"right", "left", "backing"};

File GetSingleFile(const File& midiFile)
{
	return midiFile.getSiblingFile(midiFile.getFileNameWithoutExtension() + ".flac");
}

File GetPartFile(const File& midiFile, Part part)
{
	return midiFile.getSiblingFile(midiFile.getFileNameWithoutExtension() + " - " + PartNames[part] + ".flac");
}

File GetInfoFile(const File& midiFile)
{
	return midiFile.getSiblingFile(midiFile.getFileNameWithoutExtension() + ".audio.xml");
}

String GetPartId(Part part)
{
	return PartIds[part];
}

Fingerprint GetFingerprint(const File& midiFile)
{
	Fingerprint fingerprint;
	FileInputStream in(midiFile);
	if (in.failedToOpen())
	{
		return fingerprint;
	}
	fingerprint.size = in.getTotalLength();
	fingerprint.checksum = SHA256(in).toHexString().removeCharacters(" ");
	return fingerprint;
}

static void WriteRecording(XmlElement& element, const Recording& recording)
{
	element.setAttribute("date", recording.date);
	element.setAttribute("sampleRate", recording.sampleRate);
	element.setAttribute("length", String(recording.lengthSeconds, 3));
	element.setAttribute("gain", String(recording.gain, 4));
	if (recording.mixPeak > 0.0)
	{
		element.setAttribute("mixPeak", String(recording.mixPeak, 4));
	}
	element.setAttribute("latencySamples", recording.latencySamples);
	element.setAttribute("piano", recording.piano);
}

static void ReadRecording(const XmlElement& element, Recording& recording)
{
	recording.exists = true;
	recording.date = element.getStringAttribute("date");
	recording.sampleRate = element.getDoubleAttribute("sampleRate");
	recording.lengthSeconds = element.getDoubleAttribute("length");
	recording.gain = element.getDoubleAttribute("gain", 1.0);
	recording.mixPeak = element.getDoubleAttribute("mixPeak", 0.0);
	recording.latencySamples = element.getIntAttribute("latencySamples");
	recording.piano = element.getStringAttribute("piano");
}

bool ReadInfo(const File& midiFile, Info& info)
{
	info = Info();
	const std::unique_ptr<XmlElement> root = XmlDocument::parse(GetInfoFile(midiFile));
	if (root == nullptr || !root->hasTagName("SongAudio"))
	{
		return false;
	}
	if (const XmlElement* midi = root->getChildByName("Midi"))
	{
		info.midi.size = midi->getStringAttribute("size").getLargeIntValue();
		info.midi.checksum = midi->getStringAttribute("checksum");
	}
	if (const XmlElement* single = root->getChildByName("Single"))
	{
		ReadRecording(*single, info.single);
	}
	if (const XmlElement* parts = root->getChildByName("Parts"))
	{
		ReadRecording(*parts, info.parts);
		for (const XmlElement* part : parts->getChildWithTagNameIterator("Part"))
		{
			for (int i = 0; i < NumParts; i++)
			{
				if (part->getStringAttribute("id") == PartIds[i])
				{
					info.parts.parts[i] = true;
				}
			}
		}
	}
	return true;
}

bool WriteInfo(const File& midiFile, const Info& info)
{
	XmlElement root("SongAudio");
	root.setAttribute("version", 1);
	XmlElement* midi = root.createNewChildElement("Midi");
	midi->setAttribute("file", midiFile.getFileName());
	midi->setAttribute("size", String(info.midi.size));
	midi->setAttribute("checksum", info.midi.checksum);
	if (info.single.exists)
	{
		XmlElement* single = root.createNewChildElement("Single");
		single->setAttribute("file", GetSingleFile(midiFile).getFileName());
		WriteRecording(*single, info.single);
	}
	if (info.parts.exists)
	{
		XmlElement* parts = root.createNewChildElement("Parts");
		WriteRecording(*parts, info.parts);
		for (int i = 0; i < NumParts; i++)
		{
			if (info.parts.parts[i])
			{
				XmlElement* part = parts->createNewChildElement("Part");
				part->setAttribute("id", PartIds[i]);
				part->setAttribute("file", GetPartFile(midiFile, (Part)i).getFileName());
			}
		}
	}
	// (written under a temporary name first: a broken info file would hide the recordings)
	TemporaryFile temporary(GetInfoFile(midiFile));
	return root.writeTo(temporary.getFile()) && temporary.overwriteTargetFileWithTemporary();
}

Available GetAvailable(const File& midiFile)
{
	return GetAvailable(midiFile, [&midiFile]() { return GetFingerprint(midiFile); });
}

Available GetAvailable(const File& midiFile, const std::function<Fingerprint()>& midiFingerprint)
{
	Available available;
	if (!ReadInfo(midiFile, available.info) || !available.info.midi.IsValid() ||
		available.info.midi != midiFingerprint())
	{
		return available;
	}
	available.single = available.info.single.exists && GetSingleFile(midiFile).existsAsFile();
	if (available.info.parts.exists)
	{
		int count = 0;
		bool all = true;
		for (int i = 0; i < NumParts; i++)
		{
			if (available.info.parts.parts[i])
			{
				count++;
				all = all && GetPartFile(midiFile, (Part)i).existsAsFile();
			}
		}
		available.parts = count > 0 && all;
	}
	return available;
}

}
