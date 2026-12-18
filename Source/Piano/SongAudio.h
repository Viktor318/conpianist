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


#pragma once

#include "../JuceLibraryCode/JuceHeader.h"

// The recorded sound of a song: audio files beside the MIDI file of the song, made by
// the program from the sound of the piano (see SongConverter), and played instead of
// the MIDI file. There are two kinds, and a song may have both:
//   - the whole song in one file:        "Song.flac"
//   - its parts in a file each:          "Song - Right.flac", "Song - Left.flac",
//                                        "Song - Backing.flac" (only the parts that sound)
// What there is is told by the info file of the song, "Song.audio.xml": the files of each
// kind and how they were recorded, and the fingerprint of the MIDI file they were
// recorded from (its size and checksum). A recording counts only if the info file names
// it, its files exist, and the MIDI file is still the one it was recorded from: a
// recording must not be played with the score of another version of the song.
//
// The names of the files do not depend on the language of the program: the files can be
// used in other programs, and on another device.
namespace SongAudio
{
	enum Part { ptRight = 0, ptLeft = 1, ptBacking = 2, NumParts = 3 };

	File GetSingleFile(const File& midiFile);
	File GetPartFile(const File& midiFile, Part part);
	File GetInfoFile(const File& midiFile);
	// "right", "left", "backing": the name of the part in the info file
	String GetPartId(Part part);

	struct Fingerprint
	{
		int64 size = 0;
		String checksum; // SHA-256 of the file, hexadecimal
		bool IsValid() const { return size > 0 && checksum.isNotEmpty(); }
		bool operator==(const Fingerprint& other) const { return size == other.size && checksum == other.checksum; }
		bool operator!=(const Fingerprint& other) const { return !(*this == other); }
	};
	// Not valid if the file cannot be read.
	Fingerprint GetFingerprint(const File& midiFile);

	// How a recording (of either kind) was made.
	struct Recording
	{
		bool exists = false;
		bool parts[NumParts] = {false, false, false}; // (the kind with parts) the parts that have a file
		String date;              // ISO 8601, local time
		double sampleRate = 0.0;
		double lengthSeconds = 0.0;
		double gain = 1.0;        // applied when the recording was normalized (the same for all its files)
		// (the kind with parts) the loudest sample of its files played together; 0: not known
		// (a recording made before this was measured: its files together may go over full scale)
		double mixPeak = 0.0;
		int latencySamples = 0;   // the latency of the input taken off
		String piano;             // the model of the piano it was recorded from
	};

	struct Info
	{
		Fingerprint midi;
		Recording single;
		Recording parts;
	};

	// The info file of the song as it is written (the files are not looked at). False: there
	// is none, or it cannot be read.
	bool ReadInfo(const File& midiFile, Info& info);
	bool WriteInfo(const File& midiFile, const Info& info);

	// The recordings of the song that can be played: named by the info file, recorded from
	// the MIDI file as it is now, and all their files exist. (Reads the MIDI file: not for
	// a long list of songs at once.)
	struct Available
	{
		bool single = false;
		bool parts = false;
		Info info;
	};
	Available GetAvailable(const File& midiFile);
	// The same with the fingerprint of the MIDI file given by the caller (asked only if the
	// info file names recordings; e.g. the Song Selector keeps the fingerprints of the files
	// that have not changed).
	Available GetAvailable(const File& midiFile, const std::function<Fingerprint()>& midiFingerprint);
}
