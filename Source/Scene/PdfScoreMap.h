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

#include <utility>
#include <vector>

// The places of the measures and beats of a PDF score, from the JSON file next to it (as the
// Yamaha scores have it, in Songs › PDF Score): for each measure of the score its page and
// rectangle, and the places of its beats; and the playback order ("seqs"): which measure(s)
// of the score each played measure is. The places are fractions of the page (0..1, from its
// top left corner). Played measures and beats are counted from 1, as the piano reports them;
// pages from 0.
//
// A played measure is usually one measure of the score, with all its beats: in a pickup
// measure its first beats are not in the score (they have no place to show). A played
// measure can also be made of the parts of two measures of the score (e.g. the end of a
// repeat and the pickup again): then its beats are the beats of those parts in order.
class PdfScoreMap
{
public:
	// emptyLeadMeasures: the empty measures at the beginning of the song that the piano
	// leaves out (see LocalSongPlayer::EmptyLeadMeasures); the score data has them as
	// played measures not in the score, they are left out here too.
	bool Load(const File& file, int emptyLeadMeasures = 0);
	void Clear();
	bool IsLoaded() const { return !m_seqs.empty(); }
	int GetPlayedMeasures() const { return (int)m_seqs.size(); }

	// The end of the score in the song (see PianoController::SetScoreEnd): the last played
	// measure and the number of its beats. False if it is not known (no beat there).
	bool GetEnd(int& measure, int& beats) const;

	struct Place
	{
		int page = -1;
		juce::Rectangle<float> area; // on the page, in fractions of its size
	};

	// What to show for a position of the playback: the measures of the score that are being
	// played (none during a lead measure that is not in the score) and the line of the beat
	// (its x and the height of its measure; page -1 if the beat is not in the score).
	struct Highlight
	{
		Array<Place> measures;
		Place beatLine;
	};
	Highlight GetHighlight(int measure, int beat) const;

	// The place of an A–B mark at a position: a line at its beat (or at the start of its
	// measure). False if the position has no place in the score.
	bool GetMarkPlace(int measure, int beat, Place& place) const;

	// The played position at a point of a page (fractions of the page): the beat under the
	// point, in the played measure of that measure of the score that is nearest to the
	// current played measure (in the same pass of the repeats, if it is played there).
	// False if there is no measure at the point.
	bool GetPositionAt(int page, juce::Point<float> point, int currentMeasure, int& measure, int& beat) const;

private:
	struct Beat
	{
		float x = 0;
		float width = 0;
		bool inScore = true;
	};
	struct Measure
	{
		int page = 0;
		juce::Rectangle<float> area;
		std::vector<Beat> beats;
		bool HasPlace() const;
	};

	// the beats of a played measure (0-based): pairs of (measure of the score, beat)
	std::vector<std::pair<int, int>> BeatsOfPlayed(int played) const;
	int MeasureAt(int page, juce::Point<float> point) const;

	std::vector<Measure> m_measures;
	std::vector<std::vector<int>> m_seqs;   // the measures of the score of each played measure
	std::vector<int> m_passStarts;          // played measures where a new pass of the repeats starts
};
