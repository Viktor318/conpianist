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

#include "PdfScoreMap.h"

#include <algorithm>
#include <cmath>

bool PdfScoreMap::Measure::HasPlace() const
{
	return area.getWidth() > 0 && area.getHeight() > 0 &&
		std::any_of(beats.begin(), beats.end(), [](const Beat& beat) { return beat.inScore; });
}

void PdfScoreMap::Clear()
{
	m_measures.clear();
	m_seqs.clear();
	m_passStarts.clear();
}

bool PdfScoreMap::Load(const File& file, int emptyLeadMeasures)
{
	Clear();
	if (!file.existsAsFile())
	{
		return false;
	}
	const var json = JSON::parse(file);
	const Array<var>* measures = json["bars"].getArray();
	const Array<var>* seqs = json["seqs"].getArray();
	if (measures == nullptr || seqs == nullptr || measures->isEmpty() || seqs->isEmpty())
	{
		return false;
	}

	for (const var& item : *measures)
	{
		Measure measure;
		measure.page = jmax(0, (int)item["page"] - 1); // 1-based in the file
		measure.area = {(float)(double)item["x"], (float)(double)item["y"],
			(float)(double)item["w"], (float)(double)item["h"]};
		if (const Array<var>* beats = item["beats"].getArray())
		{
			for (const var& b : *beats)
			{
				Beat beat;
				beat.x = (float)(double)b["x"];
				beat.width = (float)(double)b["w"];
				beat.inScore = b.hasProperty("isInScore") ? (bool)b["isInScore"] : true;
				measure.beats.push_back(beat);
			}
		}
		m_measures.push_back(measure);
	}

	const int count = (int)m_measures.size();
	for (const var& item : *seqs)
	{
		std::vector<int> played;
		if (const Array<var>* list = item.getArray())
		{
			for (const var& index : *list)
			{
				if ((int)index >= 0 && (int)index < count)
				{
					played.push_back((int)index);
				}
			}
		}
		m_seqs.push_back(played);
	}

	// the empty measures the piano leaves out: played measures at the beginning with no beat
	// in the score
	auto inScore = [this](const std::vector<int>& parts)
	{
		for (int part : parts)
		{
			for (const Beat& beat : m_measures[(size_t)part].beats)
			{
				if (beat.inScore)
				{
					return true;
				}
			}
		}
		return false;
	};
	int leftOut = 0;
	while (leftOut < emptyLeadMeasures && leftOut + 1 < (int)m_seqs.size() && !inScore(m_seqs[(size_t)leftOut]))
	{
		leftOut++;
	}
	m_seqs.erase(m_seqs.begin(), m_seqs.begin() + leftOut);

	// a new pass of the repeats starts where the playback jumps back in the score
	int last = -1;
	for (int i = 0; i < (int)m_seqs.size(); i++)
	{
		if (m_seqs[i].empty())
		{
			continue;
		}
		if (m_seqs[i].front() < last)
		{
			m_passStarts.push_back(i);
		}
		last = m_seqs[i].back();
	}
	return true;
}

std::vector<std::pair<int, int>> PdfScoreMap::BeatsOfPlayed(int played) const
{
	std::vector<std::pair<int, int>> beats;
	if (played < 0 || played >= (int)m_seqs.size())
	{
		return beats;
	}
	const std::vector<int>& parts = m_seqs[(size_t)played];
	if (parts.size() == 1)
	{
		// one measure of the score: all its beats (in a pickup measure the first ones are
		// not in the score, the piano still counts them)
		for (int i = 0; i < (int)m_measures[(size_t)parts[0]].beats.size(); i++)
		{
			beats.push_back({parts[0], i});
		}
		return beats;
	}
	// parts of measures: their beats that are in the score, one after the other
	for (int part : parts)
	{
		const Measure& measure = m_measures[(size_t)part];
		for (int i = 0; i < (int)measure.beats.size(); i++)
		{
			if (measure.beats[(size_t)i].inScore)
			{
				beats.push_back({part, i});
			}
		}
	}
	return beats;
}

bool PdfScoreMap::GetEnd(int& measure, int& beats) const
{
	const int played = (int)m_seqs.size();
	const int count = played > 0 ? (int)BeatsOfPlayed(played - 1).size() : 0;
	if (count <= 0)
	{
		return false;
	}
	measure = played;
	beats = count;
	return true;
}

PdfScoreMap::Highlight PdfScoreMap::GetHighlight(int measure, int beat) const
{
	Highlight highlight;
	const int played = measure - 1;
	if (played < 0 || played >= (int)m_seqs.size())
	{
		return highlight;
	}
	for (int part : m_seqs[(size_t)played])
	{
		const Measure& m = m_measures[(size_t)part];
		if (m.HasPlace())
		{
			highlight.measures.add({m.page, m.area});
		}
	}

	const std::vector<std::pair<int, int>> beats = BeatsOfPlayed(played);
	if (!beats.empty())
	{
		const auto& at = beats[(size_t)jlimit(0, (int)beats.size() - 1, beat - 1)];
		const Measure& m = m_measures[(size_t)at.first];
		const Beat& b = m.beats[(size_t)at.second];
		if (b.inScore && m.HasPlace())
		{
			highlight.beatLine = {m.page, {b.x, m.area.getY(), 0.0f, m.area.getHeight()}};
		}
	}
	return highlight;
}

bool PdfScoreMap::GetMarkPlace(int measure, int beat, Place& place) const
{
	const std::vector<std::pair<int, int>> beats = BeatsOfPlayed(measure - 1);
	if (beats.empty())
	{
		return false;
	}
	const auto& at = beats[(size_t)jlimit(0, (int)beats.size() - 1, beat - 1)];
	const Measure& m = m_measures[(size_t)at.first];
	if (!m.HasPlace())
	{
		return false;
	}
	const Beat& b = m.beats[(size_t)at.second];
	// a beat that is not in the score (before a pickup): at the start of the measure
	const float x = b.inScore && beat > 1 ? b.x : m.area.getX();
	place = {m.page, {x, m.area.getY(), 0.0f, m.area.getHeight()}};
	return true;
}

// The measure of the score at a point: the one whose area contains it; otherwise, in the
// same system (a measure whose height contains the point), the nearest one to the side.
int PdfScoreMap::MeasureAt(int page, juce::Point<float> point) const
{
	int nearest = -1;
	float nearestDistance = 0;
	for (int i = 0; i < (int)m_measures.size(); i++)
	{
		const Measure& m = m_measures[(size_t)i];
		if (m.page != page || !m.HasPlace())
		{
			continue;
		}
		if (m.area.contains(point))
		{
			return i;
		}
		if (point.y >= m.area.getY() && point.y <= m.area.getBottom())
		{
			const float distance = point.x < m.area.getX() ? m.area.getX() - point.x : point.x - m.area.getRight();
			if (nearest < 0 || distance < nearestDistance)
			{
				nearest = i;
				nearestDistance = distance;
			}
		}
	}
	return nearest;
}

bool PdfScoreMap::GetPositionAt(int page, juce::Point<float> point, int currentMeasure, int& measure, int& beat) const
{
	const int scoreMeasure = MeasureAt(page, point);
	if (scoreMeasure < 0)
	{
		return false;
	}
	auto contains = [this, scoreMeasure](int played)
		{
			const std::vector<int>& parts = m_seqs[(size_t)played];
			return std::find(parts.begin(), parts.end(), scoreMeasure) != parts.end();
		};

	// the pass of the repeats being played: the measure is looked for there first
	const int count = (int)m_seqs.size();
	const int current = jlimit(0, count - 1, currentMeasure - 1);
	const auto nextPass = std::upper_bound(m_passStarts.begin(), m_passStarts.end(), current);
	const int passStart = nextPass == m_passStarts.begin() ? 0 : *(nextPass - 1);
	const int passEnd = nextPass == m_passStarts.end() ? count : *nextPass;
	int played = -1;
	for (int i = passStart; i < passEnd && played < 0; i++)
	{
		if (contains(i))
		{
			played = i;
		}
	}
	if (played < 0)
	{
		// otherwise the nearest place where it is played
		for (int i = 0; i < count; i++)
		{
			if (contains(i) && (played < 0 || std::abs(i - current) < std::abs(played - current)))
			{
				played = i;
			}
		}
	}
	if (played < 0)
	{
		return false; // the measure is not played
	}

	// the beat: the last beat of the measure that starts before the point
	const std::vector<std::pair<int, int>> beats = BeatsOfPlayed(played);
	int found = -1;
	for (int i = 0; i < (int)beats.size(); i++)
	{
		if (beats[(size_t)i].first != scoreMeasure)
		{
			continue;
		}
		const Beat& b = m_measures[(size_t)scoreMeasure].beats[(size_t)beats[(size_t)i].second];
		if (!b.inScore)
		{
			continue;
		}
		if (found < 0 || b.x <= point.x)
		{
			found = i;
		}
	}
	measure = played + 1;
	beat = jmax(0, found) + 1;
	return true;
}
