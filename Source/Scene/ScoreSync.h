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

#include <vector>

// Checks whether a song file (MIDI) and its score agree, and where the score stands in the
// song (the menu item "Check Score" of the score window: the check runs only when the user
// asks for it, and nothing is changed in the playback). Two things are worked out:
// - the beginning of the song: the measure of the file where measure 1 of the piano is
//   (see LocalSongPlayer::GetLeadIn); the Yamaha score data (JSON) of a PDF score is
//   checked against it: the number and the lengths of the measures, the beats not in the
//   score are silent (the data begins after the setup measure, with the empty measures
//   that the piano leaves out as measures not in the score);
// - the place of a MusicXML score in the song: in which measure of the song the score
//   begins (the measures before it are lead measures, see ScoreComponent), found by
//   comparing the notes measure by measure in the playback order.
// The checks allow for small differences (an arrangement, ornaments, a few wrong notes):
// they look at several measures, and at more of them if the result is not clear.
namespace ScoreSync
{
	// A note: its pitch and its beginning, in quarter notes from the beginning of its measure.
	struct Note
	{
		double onset = 0.0;
		int pitch = 0;
	};

	struct Measure
	{
		double length = 0.0; // in quarter notes
		std::vector<Note> notes;
	};

	// A song file, measure by measure from the beginning of the file.
	struct Song
	{
		int ticksPerQuarter = 0;
		int leadInMeasure = 0;             // the measures left out at the beginning (GetLeadIn)
		int dataStart = 0;                 // where the Yamaha score data begins: 1 after a setup measure
		int firstNoteMeasure = -1;
		bool guideChannels = false;        // the notes are those of channels 15 and 16
		std::vector<Measure> measures;     // the notes compared with the score (see ReadSong)
		std::vector<Measure> allNotes;     // the notes of every channel
	};

	// Reads a song file. The notes compared with a score: those of channels 15 and 16 if the
	// file has notes there (in the song files of Yamaha they are a copy of the score, right
	// and left hand, on the grid), otherwise those of every channel but the drums (10).
	bool ReadSong(const File& file, Song& song);

	struct YamahaResult
	{
		bool checked = false;     // there is Yamaha score data and it could be read
		int start = -1;           // the measure of the file where it fits; -1 if nowhere
		int candidates = 0;       // how many beginnings fit (more than 1: not decided)
		int playedMeasures = 0;
		String problem;           // why the beginning of the data (dataStart) does not fit
		String problemText;       // the same for the user (translated)
	};

	// Checks the beginnings from the beginning of the file to the measure of the first note
	// against the Yamaha score data (the "bars" and "seqs" of the JSON file of a PDF score).
	YamahaResult CheckYamahaData(const Song& song, const File& json);

	struct ScoreResult
	{
		bool checked = false;
		bool certain = false;
		int leadMeasures = -1;        // the measures of the song before the score
		double agreement = 0.0;       // 0..1, in the measures compared to decide
		double runnerUp = 0.0;        // the same for the second best place
		int window = 0;               // how many measures with notes were compared to decide
		String basis;                 // the notes measured by: "both", "song" or "score"
		int playedMeasures = 0;
		int songMeasures = 0;
		int firstMismatch = -1;       // the first played measure (1-based, in the song) of
		                              // two in a row whose notes differ much; -1 if none
		int differingMeasures = 0;    // the measures whose notes differ much
		int comparedMeasures = 0;     // the measures with notes
		int longestRunStart = -1;     // the longest run of measures in a row whose notes
		int longestRun = 0;           // differ much (its first measure as firstMismatch)
		std::vector<double> agreements; // for each played measure (-1: no notes on either)
		std::vector<int> scoreMeasures; // for each played measure: its measure in the score
		                                // (0..; -1: beyond the end of the score)
	};

	// Finds the place of a score in the song. score: the measures of the score with their
	// notes; order: the measure of the score for each played measure (straight through if
	// empty); maxLead: the most measures of the song which may stand before the score.
	ScoreResult FindScorePlace(const Song& song, const std::vector<Measure>& score,
		const std::vector<int>& order, int maxLead);

	// A one-line summary for the log.
	String Summary(const Song& song, const YamahaResult& yamaha, const ScoreResult& score, int currentLeadMeasures);

	// The measures of the score (0.., each once, in order) whose notes differ much from the
	// song in a played measure.
	std::vector<int> DifferingScoreMeasures(const ScoreResult& score);

	// The measures in words, e.g. "1, 3, 5, 7–12, 15": three or more in a row as a range.
	// labels: the numbers of the measures in the score (measure + 1 if missing); at most
	// maxItems items (0: all), then "… and N more".
	String MeasureList(const std::vector<int>& measures, const StringArray& labels, int maxItems);

	// The results in detail, for the user (a text file, translated): the beginning of the
	// song, the Yamaha score data, the place of the score, the measures of the score whose
	// notes differ, and the agreement of every played measure. measureLabels: the numbers
	// of the measures in the score (see MeasureList).
	String Details(const Song& song, const YamahaResult& yamaha, const ScoreResult& score, int currentLeadMeasures,
		const StringArray& measureLabels);
}
