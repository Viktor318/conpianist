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

// One staff of a piano score in a single part, or the first part of a score for more
// players (MusicXML).
//
// The Parts item of the score view (Right, Left) shows the hands by the MIDI channels of the
// parts. A piano score written as one part with two staves (the scores of pdf2musicxml, a
// piano part saved from Dorico or MuseScore) has nothing to choose from: there the right
// hand is the upper staff, the left hand the lower one. Filter makes a copy of the text of
// such a score with only one of its staves; the score file is not changed.
//
// What is left out of the copy: the notes of the other staff (an invisible <forward> keeps
// the time of each, so the measures stay as long as they were), its clef and the directions
// written for it (dynamics, pedal). Beams, tuplet brackets, ties and slurs that went between
// the two staves are kept only as far as their notes are kept: a beam is shortened (or left
// out if only one note remains), a tuplet bracket, a tie or a slur that lost one end is left
// out. The filter goes by staff, not by hand: notes a hand plays written in the other staff
// are left out with that staff.
//
// A score for four (or three) hands without MIDI channels (pdf2musicxml, Dorico) has a part
// for each player; the first one (Piano I) is played on the piano (its hands are the
// channels 1 and 2 of the songs), the others by the second player. There Filter can also
// keep the first part alone (BothStaves), and a staff of it is that part's staff; the other
// parts and their brackets are left out of the copy.
namespace ScoreStaffFilter
{
	enum Kind
	{
		None,		// not such a score: the Parts item goes by the MIDI channels of the parts
		OnePart,	// one part with two staves (score-partwise)
		FirstPart	// more parts, none with a MIDI channel, the first with two staves
	};
	Kind KindOf(const String& text);

	// The staves of the copy: 1 (upper) or 2 (lower) of the (first) part, or both staves of
	// the first part (only for a FirstPart score).
	constexpr int BothStaves = 3;

	// The text of the score with only that staff (or part). Empty if the score is not of such
	// a kind, or its text cannot be read.
	String Filter(const String& text, int staff);
}
