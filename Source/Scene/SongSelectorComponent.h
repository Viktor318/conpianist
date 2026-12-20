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
#include "PianoController.h"
#include "Presets.h"
#include "Playlist.h"
#include "Settings.h"
#include "GuiHelper.h"
#include "SongAudio.h"
#include <map>

// Song Selector: the folders of the songs folder on the left (the piano's own song
// categories, Bonus Songs, Music Library and the user's folders), the songs of the chosen
// folder on the right. The piano's own songs are loaded by the piano itself with network
// playback; with playback via USB or MIDI device only those can be loaded that have a MIDI
// file in their folder (named like the score, see Settings::GetSongMidi). The other folders
// list their MIDI files; their subfolders that have songs are shown in the tree as they
// are on the disk (a folder lists its own songs and those of its subfolders). The search
// looks in every folder (title and composer). The songs can be put into the playlist (see
// Playlist): the selected one, or all the songs listed, which are then played one after
// the other.
class SongSelectorComponent : public Component,
	public PianoController::Listener,
	public TableListBoxModel
{
public:
	SongSelectorComponent(Settings& settings, PianoController& pianoController);
	~SongSelectorComponent() override;

	void paint(Graphics& g) override;
	void resized() override;
	void PianoStateChanged(PianoController::Aspect aspect, PianoController::Channel channel) override;

	// Reads the folders again (called when the window is shown).
	void Refresh();
	// Shows the loaded song: its folder is opened and chosen in the tree, and its row is
	// selected in the list (without loading it again). False if it is not among the songs
	// (e.g. a MIDI file from outside the songs folder): then nothing changes.
	bool ShowCurrentSong();
	// Called by the tree when a folder is chosen ("Score/50 Popular/Pop" etc.).
	void FolderSelected(const String& folder);

	// TableListBoxModel
	int getNumRows() override;
	void paintRowBackground(Graphics& g, int rowNumber, int width, int height, bool rowIsSelected) override;
	void paintCell(Graphics& g, int rowNumber, int columnId, int width, int height, bool rowIsSelected) override;
	void cellDoubleClicked(int rowNumber, int columnId, const MouseEvent& event) override;
	void returnKeyPressed(int lastRowSelected) override;
	void selectedRowsChanged(int lastRowSelected) override;
	String getCellTooltip(int rowNumber, int columnId) override;

	// loads a MIDI file in the player (like the file dialog of the left panel)
	std::function<void(const File& file)> onLoadFile;
	// the file dialog of the left panel, for a song outside the songs folder
	std::function<void()> onOpenFile;
	// adds songs at the end of the playlist; play: they are played from the first one added
	std::function<void(const std::vector<Playlist::Item>& items, bool play)> onAddToPlaylist;

	static const int DefaultWidth = 952; // (the Title and the Composer as wide as before the BPM and Sound columns)
	static const int DefaultHeight = 520;
	static const int MinimumWidth = 680; // (the five buttons at the bottom are in one row)
	static const int MinimumHeight = 380;

private:
	class FolderItem;

	class TempoReader;

	class FileListing;

	enum Column { colNumber = 1, colTitle, colComposer, colScore, colTempo, colAudio };

	struct Entry
	{
		const Song* song = nullptr; // one of the piano's songs, or nullptr for a MIDI file
		File file;                  // the MIDI file (for a song of the piano: if there is one)
		File score;                 // the score next to it (if there is one)
		File pdf;                   // the PDF score (if there is one and PDFs can be shown)
		bool pdfFollows = false;    // the PDF score has its JSON file (the measures are followed)
		// the recordings of the song (see SongAudio::GetAvailable): in one file, in a file for
		// each part; the parts recorded, the dates of the recordings
		bool audioSingle = false;
		bool audioParts = false;
		bool audioPart[3] = {false, false, false};
		String audioSingleDate;
		String audioPartsDate;
		// the tempo at the beginning of the song (BPM), read in the background (see TempoReader);
		// 0: not known (yet), or there is no MIDI file
		double tempo = 0.0;
		String title;
		String composer;
		String folder;              // its folder in the tree ("Score/50 Popular/Pop" etc.)
		bool available = true;      // can be loaded with the current playback source
	};

	void ScanSongs();
	void UpdateFolderTree(const StringArray& diskFolders);
	void UpdateEntries();
	void UpdateInfo();
	void UpdateButtons();
	// play: playback starts when the song has been loaded (double click)
	void LoadSelected(bool play = false);
	void StartPendingPlayback();
	bool IsCurrentSong(const Entry& entry) const;
	static Playlist::Item PlaylistItem(const Entry& entry);
	bool IsPresetFolder(const String& folder) const;
	FolderItem* FindFolderItem(const String& folder) const;
	static File FindScore(const File& midiFile, FileListing& listing);
	static void SetPdf(Entry& entry, const File& pdf, FileListing& listing);
	void SetAudio(Entry& entry, FileListing& listing);
	static void DrawScoreLabel(Graphics& g, juce::Rectangle<float> area, const String& text, bool filled, Colour colour);
	// the labels of the Sound column: the MIDI file ("MID", in a frame), the recording in one
	// audio file ("AUD", in a frame), in an audio file for each part ("MAUD", filled)
	static constexpr float MidLabelWidth = 26.0f;
	static constexpr float AudLabelWidth = 28.0f;
	static constexpr float MaudLabelWidth = 36.0f;
	static constexpr int TempoColumnWidth = 48;
	static constexpr int AudioColumnWidth = 112;
	// The tempos of the songs shown are read in the background; asked when the list changes.
	std::unique_ptr<TempoReader> tempoReader;
	void ReadTempos();
	void TemposRead(const std::vector<std::pair<String, double>>& tempos);
	// the labels of the score formats in the Score column ("XML", "PDF")
	static constexpr float ScoreLabelWidth = 24.0f;
	static constexpr float ScoreLabelHeight = 13.0f;
	static constexpr float ScoreLabelGap = 4.0f;

	Settings& settings;
	PianoController& pianoController;

	TreeView folderTree;
	std::unique_ptr<FolderItem> rootItem;
	Label headerLabel;
	Label searchLabel;
	TextEditor searchEditor;
	TableListBox songTable{ {}, this };
	Label infoLabel;
	TextButton addToPlaylistButton;
	TextButton playAllButton;
	TextButton openFileButton;
	TextButton loadButton;
	TextButton closeButton;

	String currentFolder;
	// every song with its files, read once when the window is opened (see Refresh); the
	// list shows the ones in the chosen folder or matching the search
	std::vector<Entry> allEntries;
	bool scanned = false;
	// the fingerprints of the MIDI files with recordings (see SetAudio), kept while the
	// program runs: read again only if the file's size or modification time changed
	struct KnownFingerprint
	{
		int64 size = 0;
		Time modified;
		SongAudio::Fingerprint fingerprint;
	};
	std::map<String, KnownFingerprint> knownFingerprints;
	std::vector<Entry> entries;
	String message; // shown in the info line instead of the hint until the selection changes
	// a song loaded with a double click is played when the player reports it loaded
	// (only within a few seconds, so a failed load does not start a later song)
	bool playWhenLoaded = false;
	Time playRequestTime;
	Entry playEntry; // the song to be played when it is loaded

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SongSelectorComponent)
};

// The window of the Song Selector: it stays open after a song is loaded; it can be resized
// and minimised (e.g. to see the score), its position and size are remembered.
class SongSelectorWindow : public ToolWindow
{
public:
	SongSelectorWindow(Settings& settings, PianoController& pianoController);
	void moved() override;
	void resized() override;
	// Puts the window where it was the last time, with its size; false if that is not known
	// (or not on a screen any more).
	bool RestoreBounds();
	SongSelectorComponent* GetSelector() { return dynamic_cast<SongSelectorComponent*>(getContentComponent()); }

private:
	void StoreBounds();

	Settings& settings;
};
