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

// The playlist: songs that are loaded and played one after the other (the Playlist
// window shows it; the songs get into it from the Song Selector). It belongs to the main
// window, so the songs go on while its window and the Song Selector are closed.
//
// A song is added at the end of the list (the same song may be in it more than once); the
// list can be reordered. While the series runs, the song that has ended is followed, after
// a short pause, by the next one that can be loaded. The series stops when the playback is
// stopped by hand before the end of a song, or when another song is loaded somewhere
// else; it can be continued from the current song. With the repeat of one song the song
// that has ended is played again; with the repeat of the list the first song follows the
// last one. The list and the repeat mode are kept in a file and read again at the next
// start (the list is not played then).
//
// The end of a song: the player stops by itself and goes back to the beginning of the
// song, as it does when it is stopped by hand. So the measure the playback was at is
// followed: a stop in the last two measures of the song is its end.
//
// Used on the message thread only. The state of the player is looked at by a timer while
// the series runs (not by the notifications of the player, which come from other threads
// and in an order that depends on the player).
class Playlist : private Timer
{
public:
	struct Item
	{
		String presetPath; // a song of the piano (PRESET:/SONG/...), else empty
		File file;         // the MIDI file (for a song of the piano: if there is one)
		String title;
		String composer;
	};

	// What the playlist needs of the player of the songs (see PlaylistPianoPlayer).
	class Player
	{
	public:
		virtual ~Player() = default;
		virtual String GetSongName() = 0;  // the path of the loaded song, as the player names it
		virtual bool IsSongLoaded() = 0;
		virtual bool IsPlaying() = 0;
		virtual int GetMeasure() = 0;      // of the playback position
		virtual int GetLastMeasure() = 0;  // the last measure of the loaded song
		// the piano's own player is used: it loads the piano's own songs by their path
		virtual bool IsPianoPlayer() = 0;
		virtual bool LoadPresetSong(const String& presetPath) = 0; // false: it cannot be loaded now
		virtual void LoadFile(const File& file) = 0;
		virtual void Play() = 0;
		virtual void Pause() = 0;
		// How many songs have been loaded so far (counted up when the player reports a
		// loaded song): tells a song that was just loaded from one loaded before.
		virtual int GetLoadCount() = 0;
		// The score of this song is not to be shown when it is loaded (its name as
		// GetSongName gives it); empty: every song has its score again.
		virtual void SetSongWithoutScore(const String& songName) = 0;
	};

	enum RepeatMode
	{
		rmOff = 0, // the series ends after the last song
		rmAll = 1, // the first song follows the last one
		rmOne = 2  // the song that has ended is played again
	};

	class Listener
	{
	public:
		virtual ~Listener() = default;
		// the list, the current song, the repeat mode or the state of the series has changed
		virtual void PlaylistChanged() = 0;
	};

	// songsDirectory: the files in it are stored by their path in it (the folder is at
	// another place on another device). storeFile: where the list is kept.
	Playlist(Player& player, const File& songsDirectory, const File& storeFile);
	~Playlist() override;

	void AddListener(Listener* listener) { m_listeners.add(listener); }
	void RemoveListener(Listener* listener) { m_listeners.remove(listener); }

	int GetNumItems() const { return (int)m_items.size(); }
	const Item& GetItem(int index) const { return m_items[(size_t)index]; }
	// The song that is played or loaded by the series, or was the last one: its index;
	// -1: none (also when it was removed from the list).
	int GetCurrent() const { return m_currentListed ? m_current : -1; }
	// The song can be loaded with the player used now.
	bool IsAvailable(int index) const;
	// The series runs: the songs follow one another.
	bool IsRunning() const { return m_state != stIdle; }

	// At the end of the list. Returns the index of the first one added.
	int Add(const std::vector<Item>& items);
	void Remove(int index);
	void Clear();
	// Moves a song up (-1) or down (+1); returns its new index.
	int Move(int index, int delta);

	// Loads and plays this song, and the series goes on from it.
	void PlayFrom(int index);
	// Continues the series: the current song goes on if it is still the loaded one, else
	// it is loaded again; without a current song the first one.
	void Start();
	// Stops the series; the song is paused if it is the one of the series.
	void Stop();
	// The next and the previous song that can be loaded (they do not repeat the song with
	// rmOne either); with rmAll the first song follows the last one, and the other way round.
	void Next();
	void Previous();

	RepeatMode GetRepeat() const { return m_repeat; }
	void SetRepeat(RepeatMode mode);

	void Save() const;
	void Load();
	// What the songs can be loaded with has changed (the listeners show the list again).
	void Refresh() { changed(); }

	static const int GapMs = 2000;          // the pause between two songs
	static const int LoadTimeoutMs = 20000; // a song that is not loaded by then is left out
	static const int StartDelayMs = 500;    // after the song is loaded (the player finishes loading)
	static const int StartTimeoutMs = 5000; // the playback has to start by then
	static const int EndMeasures = 2;       // a stop in the last ... measures is the end of the song

private:
	enum State
	{
		stIdle,     // the series does not run
		stLoading,  // the song was asked for; waiting until the player reports it loaded
		stStarting, // loaded and started; waiting until the player plays
		stPlaying,
		stGap       // the song has ended; the pause before the next one
	};

	Player& m_player;
	File m_songsDirectory;
	File m_storeFile;
	std::vector<Item> m_items;
	ListenerList<Listener> m_listeners;
	State m_state = stIdle;
	RepeatMode m_repeat = rmOff;
	int m_current = -1;           // see GetCurrent; after its song was removed: the one before it
	bool m_currentListed = false; // the current song is in the list (at m_current)
	Item m_playing;               // the song of the series (a copy: it may have been removed)
	uint32 m_stateTime = 0;       // when the state began
	int m_loadCount = 0;          // of the player, when the song was asked for
	uint32 m_loadedTime = 0;      // when the song was seen loaded; 0: not yet
	int m_lastMeasure = 0;        // the last measure of the song played
	int m_measure = 0;            // the measure the playback was at last

	void timerCallback() override;
	void setState(State state);
	void stopSeries(const char* reason);
	bool load(int index);
	// the next (step 1) or the previous (-1) song from "from" that can be loaded; -1: none
	int findAvailable(int from, int step) const;
	bool isLoaded(const Item& item) const;
	bool isAvailable(const Item& item) const;
	String songNameOf(const Item& item) const;
	void changed();

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Playlist)
};
