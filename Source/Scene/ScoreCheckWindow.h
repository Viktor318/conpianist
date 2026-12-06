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

#include <functional>

// The window with the result of the check of a score (the menu item "Check Score" of the
// score window, see ScoreSync): a line for each finding with a mark (done, a difference,
// a piece of advice) and its details below it in a lighter colour; the buttons "Save
// Details" and "Close". Where the details were saved is shown in the status line at the
// bottom of the window (no second window, which on the iPad could get behind the first).
namespace ScoreCheckWindow
{
	enum class Kind { ok, difference, advice };

	struct Row
	{
		Kind kind = Kind::ok;
		String text;
		String detail;
	};

	// saveDetails: writes the details into a file and returns it (a non-existing file if it
	// could not be written).
	void Show(const String& title, const String& subtitle, const Array<Row>& rows,
		std::function<File()> saveDetails);
}
