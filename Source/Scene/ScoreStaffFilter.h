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

// One staff of a piano score in a single part (MusicXML).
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
namespace ScoreStaffFilter
{
	// The text is a score in one part with two staves (score-partwise).
	bool Applies(const String& text);

	// The text of the score with only the staff 1 (upper) or 2 (lower). Empty if the score is
	// not one part with two staves, or its text cannot be read.
	String Filter(const String& text, int staff);
}
