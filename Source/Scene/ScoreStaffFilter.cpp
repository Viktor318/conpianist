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


#include "ScoreStaffFilter.h"

#include <pugixml/pugixml.hpp>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace ScoreStaffFilter
{
namespace
{
	// The one part of the score, if it has two staves (the <staves> of its attributes).
	int StavesOf(pugi::xml_node part)
	{
		int staves = 1;
		for (pugi::xml_node measure : part.children("measure"))
		{
			for (pugi::xml_node attributes : measure.children("attributes"))
			{
				if (pugi::xml_node node = attributes.child("staves"))
				{
					staves = std::max(staves, node.text().as_int(1));
				}
			}
		}
		return staves;
	}

	Kind KindOf(const pugi::xml_document& doc)
	{
		const pugi::xml_node score = doc.child("score-partwise");
		const pugi::xml_node part = score.child("part");
		if (!part || StavesOf(part) != 2)
		{
			return None;
		}
		if (!part.next_sibling("part"))
		{
			return OnePart;
		}
		// (a score whose parts have MIDI channels: the Parts item goes by them)
		return score.child("part-list").select_node(".//midi-channel") ? None : FirstPart;
	}

	// Only the first part is left in the score (with its entry in the part list; the brackets
	// of the parts go too).
	void KeepFirstPart(pugi::xml_document& doc)
	{
		pugi::xml_node score = doc.child("score-partwise");
		const pugi::xml_node first = score.child("part");
		const std::string id = first.attribute("id").value();
		while (pugi::xml_node other = first.next_sibling("part"))
		{
			score.remove_child(other);
		}
		pugi::xml_node list = score.child("part-list");
		std::vector<pugi::xml_node> removed;
		for (pugi::xml_node node : list.children())
		{
			if (std::string(node.name()) == "part-group" ||
				(std::string(node.name()) == "score-part" && node.attribute("id").value() != id))
			{
				removed.push_back(node);
			}
		}
		for (pugi::xml_node node : removed)
		{
			list.remove_child(node);
		}
	}

	int StaffOf(pugi::xml_node node)
	{
		return node.child("staff").text().as_int(1);
	}

	std::string VoiceOf(pugi::xml_node note)
	{
		return note.child_value("voice");
	}

	// "number" of an element that may have one (beam, tuplet, slur): "1" if it has none
	std::string NumberOf(pugi::xml_node node)
	{
		const char* number = node.attribute("number").value();
		return *number ? number : "1";
	}

	// A note with its place in the score, and whether it stays in the copy.
	struct Note
	{
		pugi::xml_node node;
		bool kept = true;
	};

	// The elements of a beam, a tuplet bracket, a tie or a slur, with their notes (indexes of
	// the notes in the order of the score).
	struct Span
	{
		std::vector<std::pair<size_t, pugi::xml_node>> parts;
	};

	// Beams: a group from "begin" to "end" for each voice and beam level. Of the notes kept,
	// the first begins it, the last ends it; one note left has no beam of that level.
	void MendBeams(const std::vector<Note>& notes)
	{
		std::vector<Span> groups;
		std::map<std::pair<std::string, std::string>, size_t> open;
		for (size_t i = 0; i < notes.size(); i++)
		{
			for (pugi::xml_node beam : notes[i].node.children("beam"))
			{
				const std::string type = beam.text().get();
				if (type == "forward hook" || type == "backward hook")
				{
					continue; // (belongs to its note only)
				}
				const auto key = std::make_pair(VoiceOf(notes[i].node), NumberOf(beam));
				auto it = open.find(key);
				if (type == "begin" || it == open.end())
				{
					groups.push_back({});
					it = open.insert_or_assign(key, groups.size() - 1).first;
				}
				groups[it->second].parts.push_back({i, beam});
				if (type == "end")
				{
					open.erase(it);
				}
			}
		}
		for (const Span& group : groups)
		{
			std::vector<pugi::xml_node> kept;
			for (const auto& [index, beam] : group.parts)
			{
				if (notes[index].kept)
				{
					kept.push_back(beam);
				}
			}
			if (kept.size() == group.parts.size())
			{
				continue; // (whole)
			}
			if (kept.size() == 1)
			{
				kept[0].parent().remove_child(kept[0]);
				continue;
			}
			for (size_t k = 0; k < kept.size(); k++)
			{
				kept[k].text().set(k == 0 ? "begin" : k + 1 == kept.size() ? "end" : "continue");
			}
		}
	}

	// Spans with a start and a stop (tuplet brackets, slurs, ties): if one end is left out,
	// the other is left out too. The key tells which start a stop belongs to: the last open
	// start with the same key. With oneOpen (slurs), the ends are paired as Lomse pairs them
	// when it draws the whole score: a start while one with the same key is open, and a stop
	// with none open, are not drawn there, so they are left out of the copy too (some scores
	// give the same number to overlapping slurs of the two staves).
	using KeyOf = std::function<std::string(size_t, pugi::xml_node)>;
	void MendSpans(const std::vector<Note>& notes, const std::vector<std::pair<size_t, pugi::xml_node>>& elements,
		const KeyOf& keyOf, bool oneOpen)
	{
		auto drop = [](pugi::xml_node node)
		{
			pugi::xml_node parent = node.parent();
			parent.remove_child(node);
			// a <notations> left empty goes too
			if (std::string(parent.name()) == "notations" && !parent.first_child())
			{
				parent.parent().remove_child(parent);
			}
		};
		std::map<std::string, std::vector<size_t>> open; // (indexes into elements)
		std::vector<std::pair<size_t, size_t>> pairs;
		std::vector<size_t> unpaired;
		for (size_t e = 0; e < elements.size(); e++)
		{
			const std::string type = elements[e].second.attribute("type").value();
			const std::string key = keyOf(elements[e].first, elements[e].second);
			if (type == "start")
			{
				if (oneOpen && !open[key].empty())
				{
					unpaired.push_back(e);
				}
				else
				{
					open[key].push_back(e);
				}
			}
			else if (type == "stop")
			{
				if (!open[key].empty())
				{
					pairs.push_back({open[key].back(), e});
					open[key].pop_back();
				}
				else
				{
					unpaired.push_back(e);
				}
			}
		}
		for (const auto& [key, starts] : open)
		{
			unpaired.insert(unpaired.end(), starts.begin(), starts.end());
		}
		for (const auto& [start, stop] : pairs)
		{
			const bool startKept = notes[elements[start].first].kept;
			const bool stopKept = notes[elements[stop].first].kept;
			if (startKept != stopKept)
			{
				drop(startKept ? elements[start].second : elements[stop].second);
			}
		}
		// an end without a pair in the score: left as it is, except for slurs (see above)
		if (oneOpen)
		{
			for (size_t e : unpaired)
			{
				if (notes[elements[e].first].kept)
				{
					drop(elements[e].second);
				}
			}
		}
	}

	std::string PitchOf(pugi::xml_node note)
	{
		const pugi::xml_node pitch = note.child("pitch");
		return std::string(pitch.child_value("step")) + "/" + pitch.child_value("alter") + "/" + pitch.child_value("octave");
	}
}

// Only one staff of the part is left (see the header).
static void FilterStaff(pugi::xml_node part, int staff)
{
	// the notes in the order of the score, and which of them stay
	std::vector<Note> notes;
	for (pugi::xml_node measure : part.children("measure"))
	{
		for (pugi::xml_node note : measure.children("note"))
		{
			notes.push_back({note, StaffOf(note) == staff});
		}
	}

	// beams, tuplet brackets, slurs and ties that lose one of their notes (before the notes
	// are taken out)
	MendBeams(notes);
	std::vector<std::pair<size_t, pugi::xml_node>> tuplets, slurs, ties;
	for (size_t i = 0; i < notes.size(); i++)
	{
		for (pugi::xml_node notations : notes[i].node.children("notations"))
		{
			for (pugi::xml_node tuplet : notations.children("tuplet"))
			{
				tuplets.push_back({i, tuplet});
			}
			for (pugi::xml_node slur : notations.children("slur"))
			{
				slurs.push_back({i, slur});
			}
			for (pugi::xml_node tied : notations.children("tied"))
			{
				ties.push_back({i, tied});
			}
		}
		for (pugi::xml_node tie : notes[i].node.children("tie"))
		{
			ties.push_back({i, tie});
		}
	}
	MendSpans(notes, tuplets, [&](size_t i, pugi::xml_node node) { return VoiceOf(notes[i].node) + "#" + NumberOf(node); }, false);
	MendSpans(notes, slurs, [](size_t, pugi::xml_node node) { return NumberOf(node); }, true);
	// (a <tie> and a <tied> of a note are paired separately: each with its own kind)
	MendSpans(notes, ties, [&](size_t i, pugi::xml_node node) { return std::string(node.name()) + "#" + PitchOf(notes[i].node); }, false);

	// the measures: the other staff taken out
	const std::string keep = std::to_string(staff);
	for (pugi::xml_node measure : part.children("measure"))
	{
		std::vector<pugi::xml_node> children;
		for (pugi::xml_node child : measure.children())
		{
			children.push_back(child);
		}
		for (size_t c = 0; c < children.size(); c++)
		{
			pugi::xml_node child = children[c];
			const std::string name = child.name();
			if (name == "note")
			{
				if (StaffOf(child) == staff)
				{
					child.remove_child("staff");
					continue;
				}
				const bool chordNote = child.child("chord");
				const bool grace = child.child("grace");
				if (!chordNote && !grace)
				{
					// The first note of a chord (or a single note or a rest): its time is kept
					// by a <forward>, unless a note of the chord stays (cross-staff chord): that
					// becomes the first note.
					bool chordKept = false;
					for (size_t n = c + 1; n < children.size() && std::string(children[n].name()) == "note" &&
						children[n].child("chord"); n++)
					{
						if (StaffOf(children[n]) == staff)
						{
							children[n].remove_child("chord");
							chordKept = true;
							break;
						}
					}
					if (!chordKept && child.child("duration"))
					{
						pugi::xml_node forward = measure.insert_child_before("forward", child);
						forward.append_child("duration").text().set(child.child_value("duration"));
						if (child.child("voice"))
						{
							forward.append_child("voice").text().set(child.child_value("voice"));
						}
					}
				}
				measure.remove_child(child);
			}
			else if (name == "forward")
			{
				child.remove_child("staff");
			}
			else if (name == "direction" || name == "harmony" || name == "figured-bass")
			{
				if (child.child("staff"))
				{
					// (a tempo mark belongs to the whole score: it is kept with either staff)
					const bool tempo = name == "direction" &&
						(child.child("sound").attribute("tempo") || child.select_node(".//metronome"));
					if (StaffOf(child) != staff && !tempo)
					{
						measure.remove_child(child);
					}
					else
					{
						child.remove_child("staff");
					}
				}
			}
			else if (name == "attributes" || name == "print")
			{
				child.remove_child("staves");
				std::vector<pugi::xml_node> numbered;
				for (pugi::xml_node node : child.children())
				{
					if (node.attribute("number"))
					{
						numbered.push_back(node);
					}
				}
				for (pugi::xml_node node : numbered)
				{
					// (clef, key, time, staff-details, measure-style, transpose, staff-layout)
					if (node.attribute("number").value() != keep)
					{
						child.remove_child(node);
					}
					else
					{
						node.remove_attribute("number");
					}
				}
			}
		}
	}
}

Kind KindOf(const String& text)
{
	pugi::xml_document doc;
	const std::string utf8 = text.toStdString();
	return doc.load_buffer(utf8.data(), utf8.size()) ? KindOf(doc) : None;
}

String Filter(const String& text, int staff)
{
	if (staff != 1 && staff != 2 && staff != BothStaves)
	{
		return String();
	}
	pugi::xml_document doc;
	const std::string utf8 = text.toStdString();
	if (!doc.load_buffer(utf8.data(), utf8.size(), pugi::parse_default | pugi::parse_declaration | pugi::parse_doctype | pugi::parse_comments))
	{
		return String();
	}
	const Kind kind = KindOf(doc);
	if (kind == None || (staff == BothStaves && kind != FirstPart))
	{
		return String();
	}
	if (kind == FirstPart)
	{
		KeepFirstPart(doc);
	}
	pugi::xml_node part = doc.child("score-partwise").child("part");

	if (staff != BothStaves)
	{
		FilterStaff(part, staff);
	}

	struct Writer : pugi::xml_writer
	{
		std::string text;
		void write(const void* data, size_t size) override { text.append(static_cast<const char*>(data), size); }
	} writer;
	doc.save(writer, "  ", pugi::format_default, pugi::encoding_utf8);
	return String::fromUTF8(writer.text.data(), (int)writer.text.size());
}
}
