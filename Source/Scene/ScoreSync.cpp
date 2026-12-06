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

#include "ScoreSync.h"
#include "LocalSongPlayer.h"

#include <algorithm>
#include <cmath>

namespace ScoreSync
{
	namespace
	{
		const double LengthTolerance = 0.02;   // quarter notes
		const double GraceTolerance = 0.5;     // grace notes just before the score begins
		const int MaxTailMeasures = 2;         // silent measures at the end of the Yamaha data
		const double GuideOnsetTolerance = 0.13;
		const double PlayedOnsetTolerance = 0.3;
		const double OctaveMatch = 0.75;       // a note an octave off (8va) counts so much
		const double CertainAgreement = 0.6;   // the best place agrees at least so much ...
		const double CertainMargin = 0.15;     // ... and so much better than the second best
		const double MismatchAgreement = 0.5;  // a measure agreeing less differs much
		const int FirstWindow = 8;             // measures with notes compared first

		// The notes of a measure from beginning to end of the measure.
		bool HasNoteIn(const Measure& measure, double from, double to)
		{
			for (const Note& note : measure.notes)
			{
				if (note.onset >= from && note.onset < to)
				{
					return true;
				}
			}
			return false;
		}

		// Which notes a measure is measured by: those of both (the one with more notes), or
		// only those of the song or of the score, when the other has much more notes (a
		// score of a duet with both parts against a song file with the student's part on
		// channels 15 and 16; a song file with an accompaniment against a piano score).
		enum class Basis { both, song, score };

		// How much a measure of the score and one of the song agree: the matching notes (the
		// same pitch, beginning at nearly the same time) per the notes of the basis; -1 if
		// the basis has no notes. A first measure shorter than that of the song is a pickup:
		// its notes are at the end of the measure of the song.
		double Agreement(const Measure& score, const Measure* song, bool first, double tolerance, Basis basis)
		{
			const size_t scoreNotes = score.notes.size();
			const size_t songNotes = song != nullptr ? song->notes.size() : 0;
			const size_t basisNotes = basis == Basis::song ? songNotes : basis == Basis::score ? scoreNotes :
				std::max(scoreNotes, songNotes);
			if (basisNotes == 0)
			{
				return -1.0;
			}
			if (scoreNotes == 0 || songNotes == 0)
			{
				return 0.0;
			}
			const double shift = first && score.length < song->length - LengthTolerance ? song->length - score.length : 0.0;
			std::vector<bool> used(songNotes, false);
			double matched = 0.0;
			for (const Note& note : score.notes)
			{
				int octave = -1;
				bool found = false;
				for (size_t i = 0; i < songNotes && !found; i++)
				{
					const Note& other = song->notes[i];
					if (used[i] || std::abs(note.onset + shift - other.onset) > tolerance)
					{
						continue;
					}
					if (other.pitch == note.pitch)
					{
						used[i] = true;
						matched += 1.0;
						found = true;
					}
					else if (octave < 0 && std::abs(other.pitch - note.pitch) == 12)
					{
						octave = (int)i;
					}
				}
				if (!found && octave >= 0)
				{
					used[(size_t)octave] = true;
					matched += OctaveMatch;
				}
			}
			return std::min(1.0, matched / (double)basisNotes);
		}

		const Measure* SongMeasure(const Song& song, int index)
		{
			return index >= 0 && index < (int)song.measures.size() ? &song.measures[(size_t)index] : nullptr;
		}

		// The agreements of the played measures for a place of the score (lead measures).
		std::vector<double> Agreements(const Song& song, const std::vector<Measure>& score,
			const std::vector<int>& order, int lead, Basis basis)
		{
			const double tolerance = song.guideChannels ? GuideOnsetTolerance : PlayedOnsetTolerance;
			std::vector<double> result;
			result.reserve(order.size());
			for (size_t p = 0; p < order.size(); p++)
			{
				const int s = order[p];
				if (s < 0 || s >= (int)score.size())
				{
					result.push_back(-1.0);
					continue;
				}
				result.push_back(Agreement(score[(size_t)s], SongMeasure(song, song.leadInMeasure + lead + (int)p),
					p == 0, tolerance, basis));
			}
			return result;
		}

		// The mean of the first measures with notes (window: how many; 0: all).
		double Mean(const std::vector<double>& agreements, int window, int& counted)
		{
			double sum = 0.0;
			counted = 0;
			for (double agreement : agreements)
			{
				if (agreement < 0.0)
				{
					continue;
				}
				sum += agreement;
				counted++;
				if (window > 0 && counted >= window)
				{
					break;
				}
			}
			return counted > 0 ? sum / counted : 0.0;
		}
	}

	bool ReadSong(const File& file, Song& song)
	{
		song = Song();
		FileInputStream stream(file);
		MidiFile midiFile;
		if (!stream.openedOk() || !LocalSongPlayer::ReadMidiFile(stream, midiFile) || midiFile.getTimeFormat() <= 0)
		{
			return false;
		}
		const int ticksPerQuarter = midiFile.getTimeFormat();
		song.ticksPerQuarter = ticksPerQuarter;
		const LocalSongPlayer::LeadIn leadIn = LocalSongPlayer::GetLeadIn(midiFile);
		song.leadInMeasure = leadIn.measures;
		song.dataStart = leadIn.setup ? 1 : 0;

		struct RawNote { int tick; int channel; int pitch; };
		std::vector<RawNote> notes;
		std::vector<std::pair<int, int>> signatures; // tick -> ticks of a measure
		for (int t = 0; t < midiFile.getNumTracks(); t++)
		{
			const MidiMessageSequence* track = midiFile.getTrack(t);
			for (int i = 0; i < track->getNumEvents(); i++)
			{
				const MidiMessage& msg = track->getEventPointer(i)->message;
				const int tick = roundToInt(msg.getTimeStamp());
				if (msg.isNoteOn())
				{
					notes.push_back({ tick, msg.getChannel(), msg.getNoteNumber() });
				}
				else if (msg.isTimeSignatureMetaEvent())
				{
					int numerator, denominator;
					msg.getTimeSignatureInfo(numerator, denominator);
					signatures.push_back({ tick, std::max(1, numerator) * std::max(1, ticksPerQuarter * 4 / std::max(1, denominator)) });
				}
			}
		}
		if (notes.empty())
		{
			return false;
		}
		std::stable_sort(signatures.begin(), signatures.end(),
			[](const std::pair<int, int>& a, const std::pair<int, int>& b) { return a.first < b.first; });
		auto measureTicksAt = [&signatures, ticksPerQuarter](int tick)
			{
				int ticks = ticksPerQuarter * 4;
				for (const auto& signature : signatures)
				{
					if (signature.first > tick)
					{
						break;
					}
					ticks = signature.second;
				}
				return std::max(1, ticks);
			};

		int lastTick = 0;
		for (const RawNote& note : notes)
		{
			lastTick = std::max(lastTick, note.tick);
			song.guideChannels = song.guideChannels || note.channel >= 15;
		}
		std::vector<int> starts;
		for (int tick = 0; tick <= lastTick; tick += measureTicksAt(tick))
		{
			starts.push_back(tick);
		}
		song.measures.resize(starts.size());
		song.allNotes.resize(starts.size());
		for (size_t m = 0; m < starts.size(); m++)
		{
			const double length = (double)measureTicksAt(starts[m]) / ticksPerQuarter;
			song.measures[m].length = length;
			song.allNotes[m].length = length;
		}
		for (const RawNote& note : notes)
		{
			const size_t m = (size_t)(std::upper_bound(starts.begin(), starts.end(), note.tick) - starts.begin() - 1);
			const Note entry { (double)(note.tick - starts[m]) / ticksPerQuarter, note.pitch };
			song.allNotes[m].notes.push_back(entry);
			if (song.guideChannels ? note.channel >= 15 : note.channel != 10)
			{
				song.measures[m].notes.push_back(entry);
			}
			if (song.firstNoteMeasure < 0 || (int)m < song.firstNoteMeasure)
			{
				song.firstNoteMeasure = (int)m;
			}
		}
		return true;
	}

	YamahaResult CheckYamahaData(const Song& song, const File& json)
	{
		YamahaResult result;
		const var data = JSON::parse(json);
		const Array<var>* bars = data["bars"].getArray();
		const Array<var>* seqs = data["seqs"].getArray();
		if (bars == nullptr || seqs == nullptr || seqs->isEmpty() || song.allNotes.empty())
		{
			return result;
		}
		result.checked = true;
		result.playedMeasures = seqs->size();

		struct Bar { double length = 0.0; double fullLength = 0.0; std::vector<bool> inScore; };
		std::vector<Bar> barList;
		for (const var& item : *bars)
		{
			Bar bar;
			bar.length = (double)item["len"];
			const int top = (int)item["timeSignatureTop"];
			const int bottom = (int)item["timeSignatureBottom"];
			bar.fullLength = top > 0 && bottom > 0 ? top * 4.0 / bottom : bar.length;
			if (const Array<var>* beats = item["beats"].getArray())
			{
				for (const var& beat : *beats)
				{
					bar.inScore.push_back((bool)beat["isInScore"]);
				}
			}
			barList.push_back(bar);
		}
		std::vector<std::vector<int>> played;
		for (const var& item : *seqs)
		{
			std::vector<int> measure;
			if (const Array<var>* list = item.getArray())
			{
				for (const var& bar : *list)
				{
					const int index = (int)bar;
					if (index >= 0 && index < (int)barList.size())
					{
						measure.push_back(index);
					}
				}
			}
			if (measure.empty())
			{
				result.checked = false;
				return result;
			}
			played.push_back(measure);
		}

		const int lastMeasure = (int)song.allNotes.size() - 1;
		const int count = (int)played.size();
		std::vector<int> fits;
		String leadInProblem;
		String leadInProblemText;
		for (int start = 0; start <= song.firstNoteMeasure; start++)
		{
			String problem;
			String problemText; // the same, for the user
			auto measureAt = [&song, start](int i) -> const Measure*
				{
					const int m = start + i;
					return m >= 0 && m < (int)song.allNotes.size() ? &song.allNotes[(size_t)m] : nullptr;
				};

			// where the score begins: the first beat in the score
			int scoreMeasure = -1;
			double scoreOffset = 0.0;
			for (int i = 0; i < count && scoreMeasure < 0; i++)
			{
				const Bar& bar = barList[(size_t)played[(size_t)i][0]];
				const double beat = bar.inScore.empty() ? 0.0 : bar.fullLength / bar.inScore.size();
				for (size_t j = 0; j < bar.inScore.size(); j++)
				{
					if (bar.inScore[j])
					{
						scoreMeasure = i;
						scoreOffset = beat * j;
						break;
					}
				}
			}
			if (scoreMeasure < 0)
			{
				scoreMeasure = 0;
			}
			const Measure* first = measureAt(scoreMeasure);
			if (first == nullptr || !HasNoteIn(*first, scoreOffset - 0.01, first->length))
			{
				problem = "no note where the score begins";
				problemText = TRANS("no note where the score begins");
			}

			// the lengths of the measures
			for (int i = 0; i < count && problem.isEmpty(); i++)
			{
				const Measure* measure = measureAt(i);
				if (measure == nullptr)
				{
					break; // the silent end (checked below)
				}
				double length = 0.0;
				for (int bar : played[(size_t)i])
				{
					length += barList[(size_t)bar].length;
				}
				if (std::abs(measure->length - length) <= LengthTolerance)
				{
					continue;
				}
				const bool shorter = length < measure->length;
				const bool pickup = shorter && i == 0 &&
					!HasNoteIn(*measure, 0.0, measure->length - length - GraceTolerance);
				const bool last = shorter && i == count - 1;
				if (!pickup && !last)
				{
					problem = "measure " + String(i + 1) + ": " + String(measure->length, 2) + " quarters in the song, " +
						String(length, 2) + " in the score data";
					problemText = TRANS("measure NUMBER: SONG quarters in the song, DATA in the score data")
						.replace("NUMBER", String(i + 1)).replace("SONG", String(measure->length, 2))
						.replace("DATA", String(length, 2));
				}
			}

			// the beats not in the score before it begins are silent (grace notes just before)
			for (int i = 0; i <= scoreMeasure && problem.isEmpty(); i++)
			{
				const Measure* measure = measureAt(i);
				const Bar& bar = barList[(size_t)played[(size_t)i][0]];
				if (measure == nullptr || bar.inScore.empty())
				{
					continue;
				}
				const double beat = bar.fullLength / bar.inScore.size();
				for (size_t j = 0; j < bar.inScore.size(); j++)
				{
					if (bar.inScore[j])
					{
						continue;
					}
					const double from = beat * j;
					const double to = beat * (j + 1);
					const double limit = i == scoreMeasure ? scoreOffset - GraceTolerance : measure->length + 1.0;
					for (const Note& note : measure->notes)
					{
						if (note.onset >= from && note.onset < to &&
							(i < scoreMeasure ? !(i == scoreMeasure - 1 && note.onset >= measure->length - GraceTolerance && scoreOffset <= 0.0) : note.onset < limit))
						{
							problem = "a note in a beat not in the score (measure " + String(i + 1) + ")";
							problemText = TRANS("a note in a beat not in the score (measure NUMBER)")
								.replace("NUMBER", String(i + 1));
							break;
						}
					}
					if (problem.isNotEmpty())
					{
						break;
					}
				}
			}

			// the end: the last note in the last played measures
			if (problem.isEmpty())
			{
				const int lastPlayed = lastMeasure - start + 1;
				const int tail = count - lastPlayed;
				if (tail < 0 || tail > MaxTailMeasures)
				{
					problem = String(lastPlayed) + " measures in the song, " + String(count) + " in the score data";
					problemText = TRANS("SONG measures in the song, DATA in the score data")
						.replace("SONG", String(lastPlayed)).replace("DATA", String(count));
				}
			}

			if (problem.isEmpty())
			{
				fits.push_back(start);
			}
			if (start == song.dataStart)
			{
				leadInProblem = problem;
				leadInProblemText = problemText;
			}
		}
		result.candidates = (int)fits.size();
		if (fits.size() == 1)
		{
			result.start = fits[0];
		}
		else if (std::find(fits.begin(), fits.end(), song.dataStart) != fits.end())
		{
			result.start = song.dataStart;
		}
		else if (!fits.empty())
		{
			result.start = fits[0];
		}
		result.problem = leadInProblem;
		result.problemText = leadInProblemText;
		return result;
	}

	ScoreResult FindScorePlace(const Song& song, const std::vector<Measure>& score,
		const std::vector<int>& playbackOrder, int maxLead)
	{
		ScoreResult result;
		if (score.empty() || song.measures.empty())
		{
			return result;
		}
		std::vector<int> order = playbackOrder;
		if (order.empty())
		{
			for (int i = 0; i < (int)score.size(); i++)
			{
				order.push_back(i);
			}
		}
		result.checked = true;
		result.playedMeasures = (int)order.size();
		result.songMeasures = (int)song.measures.size() - song.leadInMeasure;

		// the places: from no lead measure to the measure of the first note of the song (and
		// one more: a measure of grace notes)
		const int lastLead = jlimit(0, maxLead, song.firstNoteMeasure - song.leadInMeasure + 1);

		// the basis: the notes of both, unless one has much more notes than the other
		size_t scoreNotes = 0;
		size_t songNotes = 0;
		for (int s : order)
		{
			scoreNotes += s >= 0 && s < (int)score.size() ? score[(size_t)s].notes.size() : 0;
		}
		for (size_t m = (size_t)song.leadInMeasure; m < song.measures.size(); m++)
		{
			songNotes += song.measures[m].notes.size();
		}
		const Basis basis = scoreNotes > songNotes * 3 / 2 ? Basis::song :
			songNotes > scoreNotes * 3 / 2 ? Basis::score : Basis::both;
		result.basis = basis == Basis::song ? "song" : basis == Basis::score ? "score" : "both";

		std::vector<std::vector<double>> agreements;
		for (int lead = 0; lead <= lastLead; lead++)
		{
			agreements.push_back(Agreements(song, score, order, lead, basis));
		}

		// more and more measures, until one place is clearly the best
		for (int window = FirstWindow; ; window *= 2)
		{
			const bool all = window >= (int)order.size();
			int best = -1;
			double bestMean = -1.0;
			double secondMean = 0.0;
			int counted = 0;
			for (int lead = 0; lead <= lastLead; lead++)
			{
				int n = 0;
				const double mean = Mean(agreements[(size_t)lead], all ? 0 : window, n);
				if (mean > bestMean)
				{
					secondMean = std::max(secondMean, bestMean);
					bestMean = mean;
					best = lead;
					counted = n;
				}
				else
				{
					secondMean = std::max(secondMean, mean);
				}
			}
			result.leadMeasures = best;
			result.agreement = bestMean;
			result.runnerUp = lastLead > 0 ? secondMean : 0.0;
			result.window = counted;
			result.certain = bestMean >= CertainAgreement && (lastLead == 0 || bestMean - secondMean >= CertainMargin);
			if (result.certain || all)
			{
				break;
			}
		}

		// the measures which differ much: the first two in a row, and the longest run (a
		// measure without notes on either side does not break a run)
		result.agreements = agreements[(size_t)result.leadMeasures];
		for (size_t p = 0; p < result.agreements.size(); p++)
		{
			result.scoreMeasures.push_back(p < order.size() ? order[p] : -1);
		}
		int runStart = -1;
		int run = 0;
		for (int p = 0; p < (int)result.agreements.size(); p++)
		{
			const double agreement = result.agreements[(size_t)p];
			if (agreement < 0.0)
			{
				continue;
			}
			result.comparedMeasures++;
			if (agreement < MismatchAgreement)
			{
				result.differingMeasures++;
				if (run == 0)
				{
					runStart = p;
				}
				run++;
				if (run == 2 && result.firstMismatch < 0)
				{
					result.firstMismatch = result.leadMeasures + runStart + 1;
				}
				if (run > result.longestRun)
				{
					result.longestRun = run;
					result.longestRunStart = result.leadMeasures + runStart + 1;
				}
			}
			else
			{
				run = 0;
			}
		}
		return result;
	}

	String Summary(const Song& song, const YamahaResult& yamaha, const ScoreResult& score, int currentLeadMeasures)
	{
		String text = "[SYNC] beginning of the song: measure " + String(song.leadInMeasure + 1) + " of the file";
		if (yamaha.checked)
		{
			if (yamaha.start == song.dataStart)
			{
				text += " (agrees with the Yamaha score data)";
			}
			else if (yamaha.start >= 0)
			{
				text += " (the Yamaha score data fits measure " + String(yamaha.start + 1) + ": " + yamaha.problem + ")";
			}
			else
			{
				text += " (the Yamaha score data fits nowhere: " + yamaha.problem + ")";
			}
		}
		if (score.checked)
		{
			text += "; the score begins after " + String(score.leadMeasures) + " measure(s) of the song (" +
				String(roundToInt(score.agreement * 100)) + "% in " + String(score.window) + " measures, the next best " +
				String(roundToInt(score.runnerUp * 100)) + "%" + (score.certain ? "" : ", not certain") + "; now " +
				String(currentLeadMeasures) + (score.leadMeasures == currentLeadMeasures ? ", the same)" : ", DIFFERENT)");
			if (score.differingMeasures > 0)
			{
				text += "; the notes differ much in " + String(score.differingMeasures) + " of " +
					String(score.comparedMeasures) + " measures";
				if (score.longestRun >= 2)
				{
					text += " (the longest run: " + String(score.longestRun) + " from measure " +
						String(score.longestRunStart) + ")";
				}
			}
			if (score.playedMeasures + score.leadMeasures != score.songMeasures)
			{
				text += "; " + String(score.playedMeasures + score.leadMeasures) + " measures by the score, " +
					String(score.songMeasures) + " in the song";
			}
		}
		return text;
	}

	std::vector<int> DifferingScoreMeasures(const ScoreResult& score)
	{
		std::vector<int> measures;
		for (size_t p = 0; p < score.agreements.size() && p < score.scoreMeasures.size(); p++)
		{
			const double agreement = score.agreements[p];
			if (agreement >= 0.0 && agreement < MismatchAgreement && score.scoreMeasures[p] >= 0)
			{
				measures.push_back(score.scoreMeasures[p]);
			}
		}
		std::sort(measures.begin(), measures.end());
		measures.erase(std::unique(measures.begin(), measures.end()), measures.end());
		return measures;
	}

	String MeasureList(const std::vector<int>& measures, const StringArray& labels, int maxItems)
	{
		auto label = [&labels](int measure)
			{
				return measure >= 0 && measure < labels.size() && labels[measure].isNotEmpty() ?
					labels[measure] : String(measure + 1);
			};
		StringArray items;
		for (size_t i = 0; i < measures.size();)
		{
			size_t j = i;
			while (j + 1 < measures.size() && measures[j + 1] == measures[j] + 1)
			{
				j++;
			}
			// (a measure divided by a barline inside it: two measures with the same number)
			const String first = label(measures[i]);
			const String last = label(measures[j]);
			if (j - i >= 2 && first != last)
			{
				items.add(first + String(CharPointer_UTF8("\xe2\x80\x93")) + last);
			}
			else
			{
				for (size_t k = i; k <= j; k++)
				{
					if (items.isEmpty() || items[items.size() - 1] != label(measures[k]))
					{
						items.add(label(measures[k]));
					}
				}
			}
			i = j + 1;
		}
		if (maxItems > 0 && items.size() > maxItems)
		{
			const int more = items.size() - maxItems;
			items.removeRange(maxItems, more);
			return items.joinIntoString(", ") + String(CharPointer_UTF8(" \xe2\x80\xa6 ")) +
				TRANS("and NUMBER more").replace("NUMBER", String(more));
		}
		return items.joinIntoString(", ");
	}

	String Details(const Song& song, const YamahaResult& yamaha, const ScoreResult& score, int currentLeadMeasures,
		const StringArray& measureLabels)
	{
		String text;
		text << TRANS("The beginning of the song: measure NUMBER of the MIDI file.").replace("NUMBER", String(song.leadInMeasure + 1)) << "\n";
		text << TRANS("The notes compared:") << " " << (song.guideChannels ?
			TRANS("channels 15 and 16 (the copy of the score)") : TRANS("every channel but 10")) << "\n";
		if (yamaha.checked)
		{
			text << TRANS("Yamaha score data:") << " " << TRANS("NUMBER played measures").replace("NUMBER", String(yamaha.playedMeasures)) << "; ";
			if (yamaha.start == song.dataStart)
			{
				text << TRANS("it agrees with the beginning of the song");
			}
			else if (yamaha.start >= 0)
			{
				text << TRANS("it fits measure NUMBER of the MIDI file").replace("NUMBER", String(yamaha.start + 1));
			}
			else
			{
				text << TRANS("it fits nowhere");
			}
			text << " (" << TRANS("beginnings that fit: NUMBER").replace("NUMBER", String(yamaha.candidates)) << ")";
			if (yamaha.problemText.isNotEmpty())
			{
				text << "; " << TRANS("at the beginning used:") << " " << yamaha.problemText;
			}
			text << "\n";
		}
		if (score.checked)
		{
			text << TRANS("Measures of the song before the score: NUMBER (agreement: PERCENT% in WINDOW measures, at the next best place: NEXT%).")
				.replace("NUMBER", String(score.leadMeasures)).replace("PERCENT", String(roundToInt(score.agreement * 100)))
				.replace("WINDOW", String(score.window)).replace("NEXT", String(roundToInt(score.runnerUp * 100)));
			if (!score.certain)
			{
				text << " " << TRANS("This is not certain.");
			}
			text << "\n";
			text << (score.leadMeasures == currentLeadMeasures ?
				TRANS("By the program: the same.") :
				TRANS("By the program: NUMBER, DIFFERENT.").replace("NUMBER", String(currentLeadMeasures))) << "\n";
			const String basis = score.basis == "song" ? TRANS("the notes of the MIDI file") :
				score.basis == "score" ? TRANS("the notes of the score") : TRANS("the notes of both");
			text << TRANS("Compared by:") << " " << basis << "\n";
			if (score.playedMeasures + score.leadMeasures != score.songMeasures)
			{
				text << TRANS("By the score SCORE measures are played, the MIDI file has SONG.")
					.replace("SCORE", String(score.playedMeasures + score.leadMeasures)).replace("SONG", String(score.songMeasures)) << "\n";
			}
			if (score.differingMeasures > 0)
			{
				text << TRANS("The notes differ in COUNT of TOTAL measures.")
					.replace("COUNT", String(score.differingMeasures)).replace("TOTAL", String(score.comparedMeasures)) << "\n";
				const String list = MeasureList(DifferingScoreMeasures(score), measureLabels, 0);
				if (list.isNotEmpty())
				{
					text << "\n" << TRANS("Differing measures of the score:") << " " << list << "\n";
				}
			}
			text << "\n" << TRANS("Agreement of the notes in the order of playing (measure of the score: percent; - no notes on either side; ! differs):") << "\n";
			int column = 0;
			for (size_t p = 0; p < score.agreements.size(); p++)
			{
				const double agreement = score.agreements[p];
				const int measure = p < score.scoreMeasures.size() ? score.scoreMeasures[p] : -1;
				const String name = measure < 0 ? String("?") : measure < measureLabels.size() && measureLabels[measure].isNotEmpty() ?
					measureLabels[measure] : String(measure + 1);
				String item = name + ": " +
					(agreement < 0.0 ? String("-") : String(roundToInt(agreement * 100)) + "%" + (agreement < MismatchAgreement ? "!" : ""));
				text << item.paddedRight(' ', 12);
				if (++column == 8)
				{
					text << "\n";
					column = 0;
				}
			}
			text << "\n";
		}
		return text;
	}
}
