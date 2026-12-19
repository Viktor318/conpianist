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


#include "Playlist.h"

Playlist::Playlist(Player& player, const File& songsDirectory, const File& storeFile) :
	m_player(player), m_songsDirectory(songsDirectory), m_storeFile(storeFile)
{
}

Playlist::~Playlist()
{
	stopTimer();
}

void Playlist::changed()
{
	m_listeners.call([](Listener& listener) { listener.PlaylistChanged(); });
}

// The name the player gives the song when it is loaded.
String Playlist::songNameOf(const Item& item) const
{
	if (item.presetPath.isNotEmpty() && m_player.IsPianoPlayer())
	{
		return item.presetPath.fromFirstOccurrenceOf("PRESET:", false, false);
	}
	return item.file.getFullPathName();
}

bool Playlist::isLoaded(const Item& item) const
{
	const String songName = m_player.GetSongName();
	if (songName.isEmpty())
	{
		return false;
	}
	if (item.presetPath.isNotEmpty() &&
		songName.replaceCharacter('\\', '/') == item.presetPath.fromFirstOccurrenceOf("PRESET:", false, false))
	{
		return true;
	}
	return item.file != File() && File::isAbsolutePath(songName) && File(songName) == item.file;
}

bool Playlist::isAvailable(const Item& item) const
{
	if (item.presetPath.isNotEmpty() && m_player.IsPianoPlayer())
	{
		return true; // the piano has its own songs
	}
	return item.file != File() && item.file.existsAsFile();
}

bool Playlist::IsAvailable(int index) const
{
	return index >= 0 && index < GetNumItems() && isAvailable(m_items[(size_t)index]);
}

int Playlist::findAvailable(int from, int step) const
{
	for (int i = from; i >= 0 && i < GetNumItems(); i += step)
	{
		if (IsAvailable(i))
		{
			return i;
		}
	}
	return -1;
}

int Playlist::Add(const std::vector<Item>& items)
{
	const int first = GetNumItems();
	m_items.insert(m_items.end(), items.begin(), items.end());
	Save();
	changed();
	return first;
}

void Playlist::Remove(int index)
{
	if (index < 0 || index >= GetNumItems())
	{
		return;
	}
	m_items.erase(m_items.begin() + index);
	if (index < m_current)
	{
		m_current--;
	}
	else if (index == m_current)
	{
		// the current song: it goes on, the series too, the next one is the song that follows
		// it now. Or, if the current song is not in the list any more, the song before the
		// next one: the next one stays the same song.
		m_currentListed = false;
		m_current--;
	}
	Save();
	changed();
}

void Playlist::Clear()
{
	m_items.clear();
	m_current = -1;
	m_currentListed = false;
	Save();
	changed();
}

int Playlist::Move(int index, int delta)
{
	const int target = index + delta;
	if (index < 0 || index >= GetNumItems() || target < 0 || target >= GetNumItems() || delta == 0)
	{
		return index;
	}
	std::swap(m_items[(size_t)index], m_items[(size_t)target]);
	if (m_currentListed && m_current == index)
	{
		m_current = target;
	}
	else if (m_currentListed && m_current == target)
	{
		m_current = index;
	}
	else if (!m_currentListed && m_current >= 0)
	{
		// (the current song is not in the list: m_current is the song before the next one)
		if (m_current == index)
		{
			m_current = target;
		}
		else if (m_current == target)
		{
			m_current = index;
		}
	}
	Save();
	changed();
	return target;
}

void Playlist::setState(State state)
{
	m_state = state;
	m_stateTime = Time::getMillisecondCounter();
	if (state == stIdle)
	{
		stopTimer();
		m_player.SetSongWithoutScore(String());
	}
	else if (!isTimerRunning())
	{
		startTimer(100);
	}
}

void Playlist::stopSeries(const char* reason)
{
	if (m_state != stIdle)
	{
		Logger::writeToLog(String("Playlist: the series stopped (") + reason + ")");
		setState(stIdle);
		changed();
	}
}

// Asks the player for the song; false: it cannot be loaded.
bool Playlist::load(int index)
{
	if (!IsAvailable(index))
	{
		return false;
	}
	const Item item = m_items[(size_t)index];
	m_current = index;
	m_currentListed = true;
	m_playing = item;
	m_loadCount = m_player.GetLoadCount();
	m_loadedTime = 0;
	m_measure = 0;
	m_lastMeasure = 0;
	m_player.SetSongWithoutScore(songNameOf(item));
	setState(stLoading);
	Logger::writeToLog("Playlist: song " + String(index + 1) + " of " + String(GetNumItems()) + ": " + item.title);
	if (item.presetPath.isNotEmpty() && m_player.IsPianoPlayer())
	{
		if (!m_player.LoadPresetSong(item.presetPath))
		{
			return false;
		}
	}
	else
	{
		m_player.LoadFile(item.file);
	}
	changed();
	return true;
}

void Playlist::PlayFrom(int index)
{
	// (a song that cannot be loaded is left out, here too)
	for (int i = findAvailable(index, 1); i >= 0; i = findAvailable(i + 1, 1))
	{
		if (load(i))
		{
			return;
		}
	}
	stopSeries("no song can be loaded");
}

void Playlist::Start()
{
	if (m_state != stIdle)
	{
		return;
	}
	if (m_currentListed && m_current >= 0 && m_current < GetNumItems() && isLoaded(m_items[(size_t)m_current]) &&
		m_player.IsSongLoaded())
	{
		// the song of the series is still the loaded one (paused, or at its beginning): it goes on
		m_playing = m_items[(size_t)m_current];
		m_player.SetSongWithoutScore(songNameOf(m_playing));
		m_measure = m_player.GetMeasure();
		m_lastMeasure = m_player.GetLastMeasure();
		if (!m_player.IsPlaying())
		{
			m_player.Play();
		}
		setState(stStarting);
		changed();
		return;
	}
	PlayFrom(m_currentListed ? jmax(0, m_current) : m_current + 1);
}

void Playlist::Stop()
{
	if (m_state == stIdle)
	{
		return;
	}
	const bool playing = (m_state == stPlaying || m_state == stStarting) && isLoaded(m_playing) && m_player.IsPlaying();
	stopSeries("stopped in the playlist");
	if (playing)
	{
		m_player.Pause();
	}
}

void Playlist::Next()
{
	int index = findAvailable(m_current + 1, 1);
	if (index < 0 && m_repeat == rmAll)
	{
		index = findAvailable(0, 1); // after the last one: the first
	}
	PlayFrom(index >= 0 ? index : GetNumItems());
}

void Playlist::Previous()
{
	int index = findAvailable((m_currentListed ? m_current : m_current + 1) - 1, -1);
	if (index < 0 && m_repeat == rmAll)
	{
		index = findAvailable(GetNumItems() - 1, -1); // before the first one: the last
	}
	if (index >= 0)
	{
		PlayFrom(index);
	}
}

void Playlist::SetRepeat(RepeatMode mode)
{
	if (mode != m_repeat)
	{
		m_repeat = mode;
		Save();
		changed();
	}
}

void Playlist::timerCallback()
{
	const uint32 now = Time::getMillisecondCounter();
	const uint32 inState = now - m_stateTime;
	switch (m_state)
	{
		case stIdle:
			stopTimer();
			break;

		case stLoading:
			if (m_player.GetLoadCount() != m_loadCount && m_player.IsSongLoaded() && isLoaded(m_playing))
			{
				if (m_loadedTime == 0)
				{
					m_loadedTime = now;
				}
				else if (now - m_loadedTime >= (uint32)StartDelayMs)
				{
					// (a song loaded while another one was played may have been started by the player)
					if (!m_player.IsPlaying())
					{
						m_player.Play();
					}
					setState(stStarting);
				}
			}
			else if (inState > (uint32)LoadTimeoutMs)
			{
				Logger::writeToLog("Playlist: the song was not loaded in time, it is left out: " + m_playing.title);
				PlayFrom(m_current + 1);
			}
			break;

		case stStarting:
			if (!isLoaded(m_playing))
			{
				stopSeries("another song was loaded");
			}
			else if (m_player.IsPlaying())
			{
				m_lastMeasure = m_player.GetLastMeasure();
				m_measure = m_player.GetMeasure();
				setState(stPlaying);
				changed();
			}
			else if (inState > (uint32)StartTimeoutMs)
			{
				stopSeries("the playback did not start");
			}
			break;

		case stPlaying:
			if (!isLoaded(m_playing))
			{
				stopSeries("another song was loaded");
			}
			else if (m_player.IsPlaying())
			{
				m_measure = m_player.GetMeasure();
				const int last = m_player.GetLastMeasure();
				if (last > 0)
				{
					m_lastMeasure = last;
				}
			}
			else
			{
				const bool ended = m_lastMeasure > 0 && m_measure > m_lastMeasure - EndMeasures;
				Logger::writeToLog("Playlist: the playback stopped at measure " + String(m_measure) + " of " +
					String(m_lastMeasure) + (ended ? ": the end of the song" : ": stopped by hand"));
				if (ended)
				{
					setState(stGap);
					changed();
				}
				else
				{
					stopSeries("the playback was stopped");
				}
			}
			break;

		case stGap:
			if (!isLoaded(m_playing))
			{
				stopSeries("another song was loaded");
			}
			else if (m_player.IsPlaying())
			{
				stopSeries("the song was started again");
			}
			else if (inState >= (uint32)GapMs)
			{
				if (m_repeat == rmOne && m_currentListed)
				{
					// the same song again: it is at its beginning (see the end of a song), so it
					// is not loaded again
					Logger::writeToLog("Playlist: the song is repeated: " + m_playing.title);
					m_measure = 0;
					m_player.Play();
					setState(stStarting);
					changed();
					break;
				}
				bool loaded = false;
				for (int i = findAvailable(m_current + 1, 1); i >= 0 && !loaded; i = findAvailable(i + 1, 1))
				{
					loaded = load(i);
				}
				if (!loaded && m_repeat == rmAll)
				{
					// the list again from its beginning (if no song can be loaded, the series ends)
					for (int i = findAvailable(0, 1); i >= 0 && !loaded; i = findAvailable(i + 1, 1))
					{
						loaded = load(i);
					}
				}
				if (!loaded)
				{
					stopSeries("the end of the list");
				}
			}
			break;
	}
}

// The list as an XML file: a song of the piano by its path, a file in the songs folder by
// its path in that folder (the folder is elsewhere on another device), another file by
// its full path.
void Playlist::Save() const
{
	XmlElement root("Playlist");
	root.setAttribute("repeat", m_repeat == rmAll ? "all" : m_repeat == rmOne ? "one" : "off");
	for (const Item& item : m_items)
	{
		XmlElement* song = root.createNewChildElement("Song");
		song->setAttribute("title", item.title);
		if (item.composer.isNotEmpty())
		{
			song->setAttribute("composer", item.composer);
		}
		if (item.presetPath.isNotEmpty())
		{
			song->setAttribute("preset", item.presetPath);
		}
		if (item.file != File())
		{
			if (item.file.isAChildOf(m_songsDirectory))
			{
				song->setAttribute("songFile", item.file.getRelativePathFrom(m_songsDirectory).replaceCharacter('\\', '/'));
			}
			else
			{
				song->setAttribute("file", item.file.getFullPathName());
			}
		}
	}
	if (!root.writeTo(m_storeFile))
	{
		Logger::writeToLog("Playlist: cannot be saved: " + m_storeFile.getFullPathName());
	}
}

void Playlist::Load()
{
	m_items.clear();
	m_current = -1;
	m_currentListed = false;
	const std::unique_ptr<XmlElement> root = m_storeFile.existsAsFile() ? XmlDocument::parse(m_storeFile) : nullptr;
	if (root != nullptr && root->hasTagName("Playlist"))
	{
		const String repeat = root->getStringAttribute("repeat");
		m_repeat = repeat == "all" ? rmAll : repeat == "one" ? rmOne : rmOff;
		for (const XmlElement* song : root->getChildWithTagNameIterator("Song"))
		{
			Item item;
			item.title = song->getStringAttribute("title");
			item.composer = song->getStringAttribute("composer");
			item.presetPath = song->getStringAttribute("preset");
			const String inSongs = song->getStringAttribute("songFile");
			const String full = song->getStringAttribute("file");
			if (inSongs.isNotEmpty())
			{
				item.file = m_songsDirectory.getChildFile(inSongs);
			}
			else if (File::isAbsolutePath(full))
			{
				item.file = File(full);
			}
			if (item.presetPath.isNotEmpty() || item.file != File())
			{
				m_items.push_back(item);
			}
		}
	}
	changed();
}
