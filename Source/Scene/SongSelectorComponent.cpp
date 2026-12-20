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

#include "SongSelectorComponent.h"
#include "GuiHelper.h"
#include "PdfDocument.h"
#include "LocalSongPlayer.h"
#include "SongAudio.h"

#include <algorithm>
#include <map>
#include <deque>

namespace
{
	const Colour BackgroundColour(0xff323e44);
	const Colour ListColour(0xff263238);       // the background of the tree and the list
	const Colour OutlineColour(0xff8e989a);
	const Colour SelectedColour(0xff42555d);   // the selected row of the list
	const Colour OrangeColour(0xffee6c0a);     // the colour of the buttons that are on
	const Colour GreyTextColour(0xffaab4ba);   // number, composer
	const Colour DimTextColour(0xff69737a);    // a song that cannot be loaded now

	const int Margin = 10;
	const int RowHeight = 26;

	// The tempos read while the program runs (see SongSelectorComponent::TempoReader): by the
	// path of the file, with its size and time, so a changed file is read again.
	struct CachedTempo
	{
		int64 size = 0;
		int64 modified = 0;
		double tempo = 0.0; // 0: the file cannot be read
	};
	CriticalSection& TempoCacheLock()
	{
		static CriticalSection lock;
		return lock;
	}
	std::map<String, CachedTempo>& TempoCache()
	{
		static std::map<String, CachedTempo> cache;
		return cache;
	}

	// "2026-12-17T21:30:05" -> "2026-12-17 21:30"
	String ShortDate(const String& iso)
	{
		return iso.substring(0, 16).replaceCharacter('T', ' ');
	}

	// the folder that is shown first: Score > 50 Popular > Pop
	const char* const DefaultFolder = "Score/50 Popular/Pop";

	// The Bonus songs of the Smart Pianist: their list (as downloaded from Yamaha, with the
	// songs' titles, composers and dates) is in their folder, next to the files named
	// after the titles.
	const char* const BonusFolder = "PDF Score/Bonus Songs";
	const char* const BonusListFile = "distributedPDF_list_v3.json";

	struct BonusSong
	{
		String title;
		String composer;
		String start; // date of publication (ISO 8601: sorts as text)
		int order = 0;  // position in the list
	};

	// The title as a file name, by the rule of the download script: without < > : " / \ | ? *,
	// repeated white space joined, without spaces and dots at the end.
	String BonusFileName(const String& title)
	{
		String name = title.removeCharacters("<>:\"/\\|?*");
		StringArray words = StringArray::fromTokens(name, " \t", "");
		words.removeEmptyStrings();
		name = words.joinIntoString(" ");
		while (name.endsWithChar('.') || name.endsWithChar(' '))
		{
			name = name.dropLastCharacters(1).trimEnd();
		}
		return name;
	}

	// The songs of the list by their file name (empty if there is no usable list).
	std::map<String, BonusSong> ReadBonusList(const File& folder)
	{
		std::map<String, BonusSong> songs;
		const File file = folder.getChildFile(BonusListFile);
		if (!file.existsAsFile())
		{
			return songs;
		}
		const var list = JSON::parse(file.loadFileAsString());
		if (const Array<var>* items = list.getArray())
		{
			int order = 0;
			for (const var& item : *items)
			{
				BonusSong song;
				song.title = item.getProperty("title", var()).toString().trim();
				song.composer = item.getProperty("composer", var()).toString().trim();
				song.start = item.getProperty("distribution_start_at", var()).toString();
				song.order = order++;
				const String name = BonusFileName(song.title);
				if (name.isNotEmpty())
				{
					songs[name] = song;
				}
			}
		}
		if (songs.empty())
		{
			Logger::writeToLog("Bonus songs: the list " + file.getFullPathName() + " could not be read");
		}
		return songs;
	}
}

//==============================================================================
// A folder in the tree; its unique name is its path in the songs folder.
class SongSelectorComponent::FolderItem : public TreeViewItem
{
public:
	FolderItem(SongSelectorComponent& owner, const String& path, const String& name, int depth, bool fromDisk = false) :
		owner(owner), path(path), name(name), depth(depth), fromDisk(fromDisk) {}

	const String& GetPath() const { return path; }
	// a subfolder found in the songs folder (not one of the fixed folders of the tree)
	bool IsFromDisk() const { return fromDisk; }

	// The item of a subfolder; created if it does not exist yet. disk: a subfolder found in
	// the songs folder: it is put among the others by its name, and it is closed at first
	// (many folders would make the tree long).
	FolderItem* GetChild(const String& childName, bool disk = false)
	{
		for (int i = 0; i < getNumSubItems(); i++)
		{
			auto* item = static_cast<FolderItem*>(getSubItem(i));
			if (item->name == childName)
			{
				return item;
			}
		}
		auto* item = new FolderItem(owner, path.isEmpty() ? childName : path + "/" + childName, childName, depth + 1, disk);
		int position = -1; // at the end
		if (disk)
		{
			for (int i = 0; i < getNumSubItems() && position < 0; i++)
			{
				auto* other = static_cast<FolderItem*>(getSubItem(i));
				if (other->fromDisk && other->name.compareNatural(childName) > 0)
				{
					position = i;
				}
			}
		}
		addSubItem(item, position);
		if (disk)
		{
			item->setOpen(false);
		}
		return item;
	}

	// Removes the subfolders found in the songs folder earlier that are not there any more
	// (paths: the folders to keep, each with the folders above it).
	void RemoveMissingDiskFolders(const StringArray& paths)
	{
		for (int i = getNumSubItems(); --i >= 0;)
		{
			auto* item = static_cast<FolderItem*>(getSubItem(i));
			if (item->fromDisk && !paths.contains(item->path))
			{
				removeSubItem(i);
			}
			else
			{
				item->RemoveMissingDiskFolders(paths);
			}
		}
	}

	bool mightContainSubItems() override { return getNumSubItems() > 0; }
	String getUniqueName() const override { return path; }
	// (iPad: high enough for a finger)
	int getItemHeight() const override { return GuiHelper::TouchUi() ? (int)GuiHelper::TouchListRowHeight : 24; }

	void paintItem(Graphics& g, int width, int height) override
	{
		g.setColour(Colours::white);
		g.setFont(Font(14.0f, depth <= 1 ? Font::bold : Font::plain));
		g.drawText(name, 4, 0, width - 6, height, Justification::centredLeft, true);
	}

	void paintOpenCloseButton(Graphics& g, const Rectangle<float>& area, Colour, bool) override
	{
		// a small white triangle: pointing down if the folder is open
		Path triangle;
		const float size = 8.0f;
		const auto c = area.getCentre();
		if (isOpen())
		{
			triangle.addTriangle(c.x - size / 2, c.y - size / 4, c.x + size / 2, c.y - size / 4, c.x, c.y + size / 3);
		}
		else
		{
			triangle.addTriangle(c.x - size / 4, c.y - size / 2, c.x - size / 4, c.y + size / 2, c.x + size / 3, c.y);
		}
		g.setColour(Colours::white.withAlpha(0.8f));
		g.fillPath(triangle);
	}

	void itemSelectionChanged(bool isNowSelected) override
	{
		if (isNowSelected)
		{
			owner.FolderSelected(path);
		}
	}

private:
	SongSelectorComponent& owner;
	String path;
	String name;
	int depth; // 1: the folders directly in the songs folder (the root item is 0)
	bool fromDisk;
};

//==============================================================================
//==============================================================================
// Reads the tempos of the songs shown, in the background (a few milliseconds a file): the
// list is shown at once, the tempos come a moment later. What is asked replaces what was
// asked before (the folder shown now comes first). Tempos read once are kept while the
// program runs (TempoCache).
class SongSelectorComponent::TempoReader : public Thread
{
public:
	explicit TempoReader(SongSelectorComponent& owner) : Thread("Song tempos"), owner(&owner)
	{
		startThread(Priority::low);
	}

	~TempoReader() override
	{
		signalThreadShouldExit();
		notify();
		stopThread(4000);
	}

	void Ask(const std::vector<File>& files)
	{
		{
			const ScopedLock lock(queueLock);
			queue.assign(files.begin(), files.end());
		}
		notify();
	}

	void run() override
	{
		std::vector<std::pair<String, double>> results;
		while (!threadShouldExit())
		{
			File file;
			bool more = false;
			{
				const ScopedLock lock(queueLock);
				if (!queue.empty())
				{
					file = queue.front();
					queue.pop_front();
					more = !queue.empty();
				}
			}
			if (file == File())
			{
				wait(-1);
				continue;
			}
			results.push_back({file.getFullPathName(), Read(file)});
			// shown in batches, and when nothing is left to read
			if (!more || results.size() >= 16)
			{
				Component::SafePointer<SongSelectorComponent> target = owner;
				MessageManager::callAsync([target, results]()
					{
						if (target != nullptr)
						{
							target->TemposRead(results);
						}
					});
				results.clear();
			}
		}
	}

	// The tempo at the beginning of the song; from the cache if the file has not changed.
	static double Read(const File& file)
	{
		const int64 size = file.getSize();
		const int64 modified = file.getLastModificationTime().toMilliseconds();
		const String path = file.getFullPathName();
		{
			const ScopedLock lock(TempoCacheLock());
			auto it = TempoCache().find(path);
			if (it != TempoCache().end() && it->second.size == size && it->second.modified == modified)
			{
				return it->second.tempo;
			}
		}
		const double tempo = LocalSongPlayer::ReadStartTempo(file);
		const ScopedLock lock(TempoCacheLock());
		TempoCache()[path] = {size, modified, tempo};
		return tempo;
	}

private:
	Component::SafePointer<SongSelectorComponent> owner;
	CriticalSection queueLock;
	std::deque<File> queue;
};

SongSelectorComponent::SongSelectorComponent(Settings& settings, PianoController& pianoController) :
	settings(settings), pianoController(pianoController)
{
	tempoReader = std::make_unique<TempoReader>(*this); // (before the first list is shown)
	// the folders: the tree is built from their paths
	rootItem = std::make_unique<FolderItem>(*this, String(), String(), 0);
	for (const String& folder : Presets::SongFolders())
	{
		FolderItem* item = rootItem.get();
		for (const String& part : StringArray::fromTokens(folder, "/", ""))
		{
			item = item->GetChild(part);
		}
	}
	folderTree.setRootItem(rootItem.get());
	folderTree.setRootItemVisible(false);
	folderTree.setDefaultOpenness(true);
	folderTree.setIndentSize(GuiHelper::TouchUi() ? 24 : 14); // iPad: larger arrows, for a finger
	folderTree.setColour(TreeView::backgroundColourId, ListColour);
	folderTree.setColour(TreeView::selectedItemBackgroundColourId, OrangeColour);
	folderTree.setColour(TreeView::linesColourId, Colours::transparentBlack);
	folderTree.setWantsKeyboardFocus(true);
	addAndMakeVisible(folderTree);

	headerLabel.setFont(Font(15.0f, Font::bold));
	headerLabel.setColour(Label::textColourId, Colours::white);
	headerLabel.setMinimumHorizontalScale(0.7f);
	addAndMakeVisible(headerLabel);

	searchLabel.setText(TRANS("Search"), dontSendNotification);
	searchLabel.setFont(Font(14.0f));
	searchLabel.setColour(Label::textColourId, GreyTextColour);
	searchLabel.setJustificationType(Justification::centredRight);
	addAndMakeVisible(searchLabel);

	searchEditor.setFont(Font(14.0f));
	searchEditor.setColour(TextEditor::backgroundColourId, ListColour);
	searchEditor.setColour(TextEditor::outlineColourId, OutlineColour);
	searchEditor.setTooltip(TRANS("Searches the title and the composer of the songs in every folder"));
	searchEditor.onTextChange = [this]()
		{
			songTable.deselectAllRows();
			UpdateEntries();
		};
	searchEditor.onEscapeKey = [this]() { searchEditor.clear(); UpdateEntries(); };
	searchEditor.onReturnKey = [this]()
		{
			// the first result is chosen; Enter in the list loads it
			if (!entries.empty())
			{
				songTable.selectRow(0);
				songTable.grabKeyboardFocus();
			}
		};
	addAndMakeVisible(searchEditor);

	TableHeaderComponent& header = songTable.getHeader();
	header.addColumn("#", colNumber, 40, 30, 60, TableHeaderComponent::notSortable);
	header.addColumn(TRANS("Title"), colTitle, 300, 100, -1, TableHeaderComponent::notSortable);
	header.addColumn("BPM", colTempo, TempoColumnWidth, TempoColumnWidth, TempoColumnWidth, TableHeaderComponent::notSortable);
	header.addColumn(TRANS("Composer"), colComposer, 220, 80, -1, TableHeaderComponent::notSortable);
	header.addColumn(TRANS("Sound"), colAudio, AudioColumnWidth, AudioColumnWidth, AudioColumnWidth, TableHeaderComponent::notSortable);
	header.addColumn(TRANS("Score"), colScore, 56, 56, 56, TableHeaderComponent::notSortable);
	header.setStretchToFitActive(true);
	header.setPopupMenuActive(false);
	header.setColour(TableHeaderComponent::backgroundColourId, ListColour);
	header.setColour(TableHeaderComponent::textColourId, GreyTextColour);
	header.setColour(TableHeaderComponent::outlineColourId, BackgroundColour.interpolatedWith(Colours::white, 0.25f));
	songTable.setHeaderHeight(24);
	songTable.setRowHeight(GuiHelper::TouchUi() ? (int)GuiHelper::TouchListRowHeight : RowHeight); // iPad: for a finger
	songTable.setColour(ListBox::backgroundColourId, ListColour);
	songTable.setColour(ListBox::outlineColourId, OutlineColour);
	songTable.setOutlineThickness(1);
	songTable.setMultipleSelectionEnabled(false);
	addAndMakeVisible(songTable);

	infoLabel.setFont(Font(13.0f));
	infoLabel.setColour(Label::textColourId, GreyTextColour);
	infoLabel.setJustificationType(Justification::centredLeft);
	infoLabel.setMinimumHorizontalScale(0.8f);
	addAndMakeVisible(infoLabel);

	addToPlaylistButton.setButtonText(TRANS("Add to Playlist"));
	addToPlaylistButton.setTooltip(TRANS("Adds the selected song at the end of the playlist"));
	addToPlaylistButton.onClick = [this]()
		{
			const int row = songTable.getSelectedRow();
			if (row >= 0 && row < (int)entries.size() && onAddToPlaylist)
			{
				onAddToPlaylist({PlaylistItem(entries[(size_t)row])}, false);
				message = TRANS("Added to the playlist: SONGNAME").replace("SONGNAME", entries[(size_t)row].title);
				UpdateInfo();
			}
		};
	addAndMakeVisible(addToPlaylistButton);

	playAllButton.setButtonText(TRANS("Play All"));
	playAllButton.setTooltip(TRANS("Adds the songs listed at the end of the playlist and plays them one after the other"));
	playAllButton.onClick = [this]()
		{
			if (!entries.empty() && onAddToPlaylist)
			{
				std::vector<Playlist::Item> items;
				for (const Entry& entry : entries)
				{
					items.push_back(PlaylistItem(entry));
				}
				onAddToPlaylist(items, true);
			}
		};
	addAndMakeVisible(playAllButton);

	openFileButton.setButtonText(TRANS("Open File..."));
	openFileButton.setTooltip(TRANS("Loads a MIDI file from another folder"));
	openFileButton.onClick = [this]() { if (onOpenFile) onOpenFile(); };
	addAndMakeVisible(openFileButton);

	loadButton.setButtonText(TRANS("Load"));
	loadButton.getProperties().set("toggle", true);
	loadButton.setToggleState(true, dontSendNotification);
	loadButton.onClick = [this]() { LoadSelected(); };
	addAndMakeVisible(loadButton);

	closeButton.setButtonText(TRANS("Close Window"));
	closeButton.onClick = [this]()
		{
			if (auto* window = findParentComponentOfClass<SongSelectorWindow>())
			{
				window->closeButtonPressed();
			}
		};
	addAndMakeVisible(closeButton);

	// the loaded song (a song of the piano or a MIDI file in the songs folder), otherwise
	// Score > 50 Popular > Pop
	if (!ShowCurrentSong())
	{
		if (FolderItem* item = FindFolderItem(DefaultFolder))
		{
			item->setSelected(true, true); // calls FolderSelected
		}
	}

	pianoController.AddListener(this);
	setSize(DefaultWidth, DefaultHeight);
}

SongSelectorComponent::~SongSelectorComponent()
{
	tempoReader = nullptr; // (stopped first: it reports to this component)
	pianoController.RemoveListener(this);
	folderTree.setRootItem(nullptr);
}

void SongSelectorComponent::paint(Graphics& g)
{
	g.fillAll(BackgroundColour);
	// the frame of the tree
	g.setColour(OutlineColour);
	g.drawRect(folderTree.getBounds().expanded(1), 1);
}

void SongSelectorComponent::resized()
{
	const int treeWidth = jlimit(180, 260, getWidth() * 30 / 100);
	// from the bottom: the info line, above it the buttons in one row
	const int bottomHeight = 30;
	const int infoHeight = 20;
	const int infoY = getHeight() - Margin - infoHeight;
	const int bottomY = infoY - 4 - bottomHeight;

	folderTree.setBounds(Margin + 1, Margin + 1, treeWidth - 2, bottomY - 2 * Margin - 2);

	const int listX = Margin + treeWidth + Margin;
	const int listWidth = getWidth() - listX - Margin;
	const int searchWidth = jmin(185, listWidth / 3);
	searchEditor.setBounds(getWidth() - Margin - searchWidth, Margin, searchWidth, 24);
	searchLabel.setBounds(searchEditor.getX() - 3 - 70, Margin - 1, 70, 26);
	headerLabel.setBounds(listX - 4, Margin - 1, searchLabel.getX() - 3 - (listX - 4), 26);
	songTable.setBounds(listX, Margin + 24 + 6, listWidth, bottomY - Margin - (Margin + 24 + 6));

	// the buttons of the playlist on the left, the others on the right
	addToPlaylistButton.setBounds(Margin, bottomY, 124, bottomHeight);
	playAllButton.setBounds(addToPlaylistButton.getRight() + 8, bottomY, 132, bottomHeight);
	closeButton.setBounds(getWidth() - Margin - 108, bottomY, 108, bottomHeight);
	loadButton.setBounds(closeButton.getX() - 8 - 104, bottomY, 104, bottomHeight);
	openFileButton.setBounds(loadButton.getX() - 8 - 130, bottomY, 130, bottomHeight);
	infoLabel.setBounds(Margin - 4, infoY, getWidth() - 2 * Margin + 8, infoHeight);
}

void SongSelectorComponent::PianoStateChanged(PianoController::Aspect aspect, PianoController::Channel)
{
	if (aspect == PianoController::apPlaybackSource || aspect == PianoController::apConnection)
	{
		GuiHelper::CallAsync(this, [this]() { UpdateEntries(); });
	}
	else if (aspect == PianoController::apSongName)
	{
		GuiHelper::CallAsync(this, [this]() { songTable.repaint(); });
	}
	else if (aspect == PianoController::apSongLoaded)
	{
		GuiHelper::CallAsync(this, [this]() { StartPendingPlayback(); });
	}
}

void SongSelectorComponent::StartPendingPlayback()
{
	if (!playWhenLoaded)
	{
		return;
	}
	if ((Time::getCurrentTime() - playRequestTime).inSeconds() > 20)
	{
		playWhenLoaded = false;
		return;
	}
	if (!IsCurrentSong(playEntry))
	{
		return; // another song was loaded meanwhile: it is not started (the asked one may come still)
	}
	playWhenLoaded = false;
	// a short delay lets the piano finish loading (and the song state be restored)
	// (another song may be loaded meanwhile, e.g. via network, where the piano reports the
	// songs one after the other: only the asked one is started)
	Timer::callAfterDelay(500, [self = Component::SafePointer<SongSelectorComponent>(this), entry = playEntry]()
		{
			if (self != nullptr && self->pianoController.IsSongLoaded() && !self->pianoController.GetPlaying() &&
				self->IsCurrentSong(entry))
			{
				self->pianoController.Play();
			}
		});
}

void SongSelectorComponent::Refresh()
{
	scanned = false; // files may have been added to the folders meanwhile
	UpdateEntries();
}

bool SongSelectorComponent::ShowCurrentSong()
{
	if (!scanned)
	{
		ScanSongs();
	}
	const auto current = std::find_if(allEntries.begin(), allEntries.end(),
		[this](const Entry& entry) { return IsCurrentSong(entry); });
	if (current == allEntries.end())
	{
		return false;
	}
	const Song* song = current->song;
	const File file = current->file;

	// its folder (or the nearest folder above it that is in the tree)
	String folder = current->folder;
	FolderItem* item = FindFolderItem(folder);
	while (item == nullptr && folder.isNotEmpty())
	{
		folder = folder.upToLastOccurrenceOf("/", false, false);
		item = FindFolderItem(folder);
	}
	if (item == nullptr || item == rootItem.get())
	{
		return false;
	}
	for (TreeViewItem* parent = item->getParentItem(); parent != nullptr; parent = parent->getParentItem())
	{
		parent->setOpen(true);
	}
	if (item->isSelected())
	{
		FolderSelected(folder); // (the search is ended, the list is shown again)
	}
	else
	{
		item->setSelected(true, true); // calls FolderSelected
	}

	int row = -1;
	for (int i = 0; i < (int)entries.size() && row < 0; i++)
	{
		if (entries[(size_t)i].song == song && (song != nullptr || entries[(size_t)i].file == file))
		{
			row = i;
		}
	}
	if (row >= 0)
	{
		songTable.selectRow(row);
	}
	// (scrolled again when the window has its size: when it is just being made, the tree and
	//  the list are not laid out yet)
	const String path = folder;
	auto scroll = [this, path, row]()
		{
			if (FolderItem* shown = FindFolderItem(path))
			{
				folderTree.scrollToKeepItemVisible(shown);
			}
			if (row >= 0 && row < (int)entries.size())
			{
				songTable.scrollToEnsureRowIsOnscreen(row);
			}
		};
	scroll();
	GuiHelper::CallAsync(this, scroll);
	return true;
}

void SongSelectorComponent::FolderSelected(const String& folder)
{
	currentFolder = folder;
	if (searchEditor.getText().isNotEmpty())
	{
		searchEditor.clear(); // choosing a folder ends the search
	}
	songTable.deselectAllRows();
	UpdateEntries();
	songTable.scrollToEnsureRowIsOnscreen(0);
}

bool SongSelectorComponent::IsPresetFolder(const String& folder) const
{
	for (const Song& song : Presets::Songs())
	{
		if (song.folder == folder)
		{
			return true;
		}
	}
	return false;
}

SongSelectorComponent::FolderItem* SongSelectorComponent::FindFolderItem(const String& folder) const
{
	FolderItem* item = rootItem.get();
	for (const String& part : StringArray::fromTokens(folder, "/", ""))
	{
		FolderItem* found = nullptr;
		for (int i = 0; i < item->getNumSubItems() && found == nullptr; i++)
		{
			auto* sub = static_cast<FolderItem*>(item->getSubItem(i));
			if (sub->GetPath().fromLastOccurrenceOf("/", false, false) == part)
			{
				found = sub;
			}
		}
		if (found == nullptr)
		{
			return nullptr;
		}
		item = found;
	}
	return item;
}

// The files of the folders read in one scan (see ScanSongs). A folder is listed once, with
// the names, sizes and modification times of its files, and the files are looked up in
// the list instead of asking the file system about each name (a song of the piano is looked
// for with up to five names and several extensions, which were thousands of questions at
// each opening). The rules are those of the file system: on Windows, macOS and iOS the
// case of the letters does not matter. A name with other than ASCII characters that is not
// in the list is asked from the file system after all: on macOS and iOS such a name may be
// written with its accents in another form than the one the folder gives back.
class SongSelectorComponent::FileListing
{
public:
	struct Info
	{
		int64 size = 0;
		Time modified;
	};

	// The file if it exists (as File::existsAsFile tells it), or nullptr.
	const Info* Find(const File& file)
	{
		const auto& folder = Folder(file.getParentDirectory());
		const auto it = folder.find(Key(file.getFileName()));
		if (it != folder.end())
		{
			return &it->second;
		}
		if (file.getFileName().containsOnly(AsciiCharacters()) || !file.existsAsFile())
		{
			return nullptr;
		}
		Info& info = asked[file.getFullPathName()];
		info.size = file.getSize();
		info.modified = file.getLastModificationTime();
		return &info;
	}

	bool Exists(const File& file)
	{
		return Find(file) != nullptr;
	}

	// it exists and is not empty
	bool Usable(const File& file)
	{
		const Info* info = Find(file);
		return info != nullptr && info->size > 0;
	}

	// The files of a folder and of its subfolders matching the wildcards, in the order
	// File::findChildFiles gives them; the folders are listed at the same time.
	Array<File> FindRecursively(const File& directory, const StringArray& wildcards)
	{
		Array<File> found;
		folders[directory.getFullPathName()]; // (listed even if it has no files)
		for (const DirectoryEntry& entry : RangedDirectoryIterator(directory, true, "*", File::findFiles))
		{
			const File file = entry.getFile();
			folders[file.getParentDirectory().getFullPathName()][Key(file.getFileName())] =
				{entry.getFileSize(), entry.getModificationTime()};
			for (const String& wildcard : wildcards)
			{
				if (file.getFileName().matchesWildcard(wildcard, !File::areFileNamesCaseSensitive()))
				{
					found.add(file);
					break;
				}
			}
		}
		return found;
	}

private:
	using Names = std::map<String, Info>; // the key of a file name -> its information

	static String Key(const String& name)
	{
		return File::areFileNamesCaseSensitive() ? name : name.toLowerCase();
	}

	static const String& AsciiCharacters()
	{
		static const String characters = []()
			{
				String all;
				for (juce_wchar c = 1; c < 128; c++)
				{
					all += String::charToString(c);
				}
				return all;
			}();
		return characters;
	}

	// the files of a folder (only of the folder itself), listed at the first question
	const Names& Folder(const File& directory)
	{
		const String path = directory.getFullPathName();
		auto it = folders.find(path);
		if (it == folders.end())
		{
			it = folders.emplace(path, Names()).first;
			for (const DirectoryEntry& entry : RangedDirectoryIterator(directory, false, "*", File::findFiles))
			{
				it->second[Key(entry.getFile().getFileName())] = {entry.getFileSize(), entry.getModificationTime()};
			}
		}
		return it->second;
	}

	std::map<String, Names> folders; // the full path of a folder -> its files
	std::map<String, Info> asked;    // the files asked from the file system (full path)
};

// The score of a MIDI file: a file with the same name and the extension .musicxml, .xml
// or .mxl (as the Score tab looks for it).
File SongSelectorComponent::FindScore(const File& midiFile, FileListing& listing)
{
	for (const char* extension : {".musicxml", ".xml", ".mxl"})
	{
		const File score = midiFile.withFileExtension(extension);
		if (listing.Usable(score))
		{
			return score;
		}
	}
	return {};
}

// The PDF score of an entry (as the Score tab looks for it), only where PDFs can be shown;
// its measures are followed if the JSON file of the score is next to it.
void SongSelectorComponent::SetPdf(Entry& entry, const File& pdf, FileListing& listing)
{
	if (PdfDocument::IsAvailable() && listing.Usable(pdf))
	{
		entry.pdf = pdf;
		entry.pdfFollows = listing.Exists(pdf.withFileExtension(".json"));
	}
}

// The recordings of an entry (see SongAudio::GetAvailable; the MIDI file is read only if
// the song has an info file, and only if it changed since it was read the last time).
void SongSelectorComponent::SetAudio(Entry& entry, FileListing& listing)
{
	if (entry.file == File() || !listing.Exists(SongAudio::GetInfoFile(entry.file)))
	{
		return;
	}
	const SongAudio::Available available = SongAudio::GetAvailable(entry.file, [this, &entry, &listing]()
		{
			const FileListing::Info* info = listing.Find(entry.file);
			if (info == nullptr)
			{
				return SongAudio::GetFingerprint(entry.file); // (it has just been removed)
			}
			KnownFingerprint& known = knownFingerprints[entry.file.getFullPathName()];
			if (!known.fingerprint.IsValid() || known.size != info->size || known.modified != info->modified)
			{
				known.size = info->size;
				known.modified = info->modified;
				known.fingerprint = SongAudio::GetFingerprint(entry.file);
			}
			return known.fingerprint;
		});
	entry.audioSingle = available.single;
	entry.audioParts = available.parts;
	for (int part = 0; part < SongAudio::NumParts; part++)
	{
		entry.audioPart[part] = available.parts && available.info.parts.parts[part];
	}
	entry.audioSingleDate = available.single ? ShortDate(available.info.single.date) : String();
	entry.audioPartsDate = available.parts ? ShortDate(available.info.parts.date) : String();
}

// Reads the songs of the folders: the piano's own songs with their MIDI files and scores,
// and the MIDI files of the other folders with their subfolders (a song is in the folder
// its file is in; the subfolders that have songs are shown in the tree). The folders are
// read only here, not each time the list changes (e.g. at each key typed in the search),
// each folder once (see FileListing).
void SongSelectorComponent::ScanSongs()
{
	allEntries.clear();
	StringArray diskFolders; // the subfolders with songs, each with the folders above it
	FileListing listing;
	const auto usable = [&listing](const File& file) { return listing.Usable(file); };

	for (const Song& song : Presets::Songs())
	{
		Entry entry;
		entry.song = &song;
		entry.title = song.title;
		entry.composer = song.composer;
		entry.folder = song.folder;
		entry.file = settings.GetSongMidi(song, usable);
		entry.score = settings.GetSongScore(song, usable);
		SetPdf(entry, settings.GetSongPdf(song, usable), listing);
		SetAudio(entry, listing);
		allEntries.push_back(entry);
	}

	const File songsDirectory = settings.GetSongsDirectory();
	for (const String& folder : Presets::SongFolders())
	{
		if (IsPresetFolder(folder))
		{
			continue;
		}
		const File directory = songsDirectory.getChildFile(folder);
		Array<File> files = listing.FindRecursively(directory, {"*.mid", "*.midi"});
		// the folder of a file in the tree: "Music Library/Hymns/2026"
		auto treeFolder = [&folder, &directory](const File& file)
			{
				const File parent = file.getParentDirectory();
				if (parent == directory || !parent.isAChildOf(directory))
				{
					return folder;
				}
				return folder + "/" + parent.getRelativePathFrom(directory).replaceCharacter('\\', '/');
			};
		// the songs of the folder itself first, then those of its subfolders, folder by folder
		std::sort(files.begin(), files.end(), [&treeFolder](const File& a, const File& b)
			{
				const int byFolder = treeFolder(a).compareNatural(treeFolder(b));
				return byFolder != 0 ? byFolder < 0 : a.getFileName().compareNatural(b.getFileName()) < 0;
			});

		// the Bonus songs with their titles and composers from their list, in the order
		// of their publication; the files that are not in the list come after them
		const std::map<String, BonusSong> bonus = folder == BonusFolder ?
			ReadBonusList(directory) : std::map<String, BonusSong>();
		auto bonusSong = [&bonus, &directory](const File& file) -> const BonusSong*
			{
				if (file.getParentDirectory() != directory)
				{
					return nullptr;
				}
				auto it = bonus.find(file.getFileNameWithoutExtension());
				return it == bonus.end() ? nullptr : &it->second;
			};
		if (!bonus.empty())
		{
			std::stable_sort(files.begin(), files.end(), [&bonusSong](const File& a, const File& b)
				{
					const BonusSong* sa = bonusSong(a);
					const BonusSong* sb = bonusSong(b);
					if (sa == nullptr || sb == nullptr)
					{
						return sa != nullptr && sb == nullptr;
					}
					return sa->start != sb->start ? sa->start < sb->start : sa->order < sb->order;
				});
		}

		for (const File& file : files)
		{
			Entry entry;
			entry.file = file;
			entry.title = file.getFileNameWithoutExtension();
			if (const BonusSong* song = bonusSong(file))
			{
				entry.title = song->title;
				entry.composer = song->composer;
			}
			entry.folder = treeFolder(file);
			entry.score = FindScore(file, listing);
			SetPdf(entry, file.withFileExtension(".pdf"), listing);
			SetAudio(entry, listing);
			allEntries.push_back(entry);

			// its subfolder, and the subfolders above it, for the tree
			for (String path = entry.folder; path.length() > folder.length() && !diskFolders.contains(path);
				path = path.upToLastOccurrenceOf("/", false, false))
			{
				diskFolders.add(path);
			}
		}
	}
	scanned = true;
	UpdateFolderTree(diskFolders);
}

// The subfolders found in the songs folder are put in the tree, and those that are not
// there any more are taken out of it. If the chosen folder was one of those, the nearest
// folder above it that is still there is chosen instead (without reading the songs again:
// the caller shows the songs of currentFolder after this).
void SongSelectorComponent::UpdateFolderTree(const StringArray& diskFolders)
{
	if (rootItem == nullptr)
	{
		return;
	}
	rootItem->RemoveMissingDiskFolders(diskFolders);
	StringArray sorted(diskFolders);
	sorted.sortNatural(); // (a folder comes before its subfolders)
	for (const String& path : sorted)
	{
		FolderItem* item = rootItem.get();
		String walked;
		for (const String& part : StringArray::fromTokens(path, "/", ""))
		{
			walked = walked.isEmpty() ? part : walked + "/" + part;
			// (the fixed folders of the tree exist already; what is below them is from the disk)
			FolderItem* found = FindFolderItem(walked);
			item = found != nullptr ? found : item->GetChild(part, true);
		}
	}

	String folder = currentFolder;
	while (folder.isNotEmpty() && FindFolderItem(folder) == nullptr)
	{
		folder = folder.upToLastOccurrenceOf("/", false, false);
	}
	if (folder != currentFolder && folder.isNotEmpty())
	{
		currentFolder = folder;
		if (FolderItem* item = FindFolderItem(folder))
		{
			item->setSelected(true, true, dontSendNotification);
		}
	}
}

void SongSelectorComponent::UpdateEntries()
{
	if (!scanned)
	{
		ScanSongs();
	}

	// the selected song stays selected if it is still in the list (the same song of the
	// piano or the same file: two songs may have the same title)
	const int selected = songTable.getSelectedRow();
	const bool hadSelection = selected >= 0 && selected < (int)entries.size();
	const Song* selectedSong = hadSelection ? entries[selected].song : nullptr;
	const File selectedFile = hadSelection ? entries[selected].file : File();

	entries.clear();
	const String search = searchEditor.getText().trim();
	const bool searching = search.isNotEmpty();
	const bool pianoPlayback = pianoController.GetPlaybackSource() == PianoController::psPiano;

	for (const Entry& song : allEntries)
	{
		const bool inFolder = searching || (currentFolder.isNotEmpty() &&
			(song.folder == currentFolder || song.folder.startsWith(currentFolder + "/")));
		if (!inFolder ||
			(searching && !song.title.containsIgnoreCase(search) && !song.composer.containsIgnoreCase(search)))
		{
			continue;
		}
		Entry entry = song;
		entry.available = song.song == nullptr || pianoPlayback || song.file != File();
		entries.push_back(entry);
	}

	if (searching)
	{
		headerLabel.setText(TRANS("Search results") + " (" + String((int)entries.size()) + ")", dontSendNotification);
	}
	else
	{
		headerLabel.setText(currentFolder.replace("/", String(CharPointer_UTF8("  \xe2\x80\xba  "))), dontSendNotification);
	}

	songTable.updateContent();
	songTable.deselectAllRows();
	if (hadSelection)
	{
		for (int i = 0; i < (int)entries.size(); i++)
		{
			if (entries[i].song == selectedSong && (selectedSong != nullptr || entries[i].file == selectedFile))
			{
				songTable.selectRow(i);
				break;
			}
		}
	}
	songTable.repaint();
	message.clear();
	UpdateInfo();
	UpdateButtons();
	ReadTempos();
}

// The tempos of the songs shown that are not known yet are read in the background.
void SongSelectorComponent::ReadTempos()
{
	std::vector<File> files;
	for (const Entry& entry : entries)
	{
		if (entry.file != File() && entry.tempo == 0.0)
		{
			files.push_back(entry.file);
		}
	}
	if (tempoReader != nullptr)
	{
		tempoReader->Ask(files);
	}
}

// (message thread) Tempos read by the TempoReader: put into the list (-1: cannot be read).
void SongSelectorComponent::TemposRead(const std::vector<std::pair<String, double>>& tempos)
{
	std::map<String, double> byPath(tempos.begin(), tempos.end());
	for (std::vector<Entry>* list : {&allEntries, &entries})
	{
		for (Entry& entry : *list)
		{
			if (entry.file != File() && entry.tempo == 0.0)
			{
				auto it = byPath.find(entry.file.getFullPathName());
				if (it != byPath.end())
				{
					entry.tempo = it->second > 0.0 ? it->second : -1.0;
				}
			}
		}
	}
	songTable.repaint();
}

void SongSelectorComponent::UpdateInfo()
{
	String text;
	if (message.isNotEmpty())
	{
		text = message;
	}
	else
	{
		switch (pianoController.GetPlaybackSource())
		{
			case PianoController::psPiano:
				text = TRANS("Piano's own player: every song of the piano can be chosen.");
				break;
			case PianoController::psLocal:
				text = TRANS("Own player on the piano: the grey songs have no MIDI file in their folder.");
				break;
			case PianoController::psMidiDevice:
				text = TRANS("Own player on MIDI device: the grey songs have no MIDI file in their folder.");
				break;
			case PianoController::psAudioFile:
				text = TRANS("Own player from audio file: the grey songs have no MIDI file in their folder.");
				break;
		}
		text += "  " + GuiHelper::TouchText(TRANS("Double click = load"), TRANS("Double touch = load"));
	}
	infoLabel.setText(text, dontSendNotification);
}

void SongSelectorComponent::UpdateButtons()
{
	const int row = songTable.getSelectedRow();
	loadButton.setEnabled(row >= 0 && row < (int)entries.size() && entries[row].available);
	addToPlaylistButton.setEnabled(row >= 0 && row < (int)entries.size());
	playAllButton.setEnabled(!entries.empty());
}

// The song as an item of the playlist.
Playlist::Item SongSelectorComponent::PlaylistItem(const Entry& entry)
{
	Playlist::Item item;
	if (entry.song != nullptr)
	{
		item.presetPath = entry.song->path;
	}
	item.file = entry.file;
	item.title = entry.title;
	item.composer = entry.composer;
	return item;
}

bool SongSelectorComponent::IsCurrentSong(const Entry& entry) const
{
	const String songName = pianoController.GetSongName();
	if (songName.isEmpty())
	{
		return false;
	}
	if (entry.song != nullptr &&
		songName.replaceCharacter('\\', '/') == entry.song->path.fromFirstOccurrenceOf("PRESET:", false, false))
	{
		return true;
	}
	return entry.file != File() && File::isAbsolutePath(songName) && File(songName) == entry.file;
}

void SongSelectorComponent::LoadSelected(bool play)
{
	playWhenLoaded = false;
	const int row = songTable.getSelectedRow();
	if (row < 0 || row >= (int)entries.size())
	{
		return;
	}
	const Entry& entry = entries[row];
	if (!entry.available)
	{
		return;
	}
	playWhenLoaded = play;
	playRequestTime = Time::getCurrentTime();
	playEntry = entry;

	if (entry.song != nullptr && pianoController.GetPlaybackSource() == PianoController::psPiano)
	{
		// the piano loads its own song
		if (!pianoController.LoadPresetSong(entry.song->path))
		{
			playWhenLoaded = false;
			message = TRANS("The piano is not connected.");
			UpdateInfo();
		}
		return;
	}

	if (onLoadFile)
	{
		onLoadFile(entry.file);
	}
}

int SongSelectorComponent::getNumRows()
{
	return (int)entries.size();
}

void SongSelectorComponent::paintRowBackground(Graphics& g, int rowNumber, int width, int height, bool rowIsSelected)
{
	if (rowIsSelected && rowNumber >= 0 && rowNumber < (int)entries.size())
	{
		g.setColour(entries[rowNumber].available ? SelectedColour : SelectedColour.withAlpha(0.5f));
		g.fillRoundedRectangle(2.0f, 1.0f, width - 4.0f, height - 2.0f, 3.0f);
	}
}

void SongSelectorComponent::paintCell(Graphics& g, int rowNumber, int columnId, int width, int height, bool)
{
	if (rowNumber < 0 || rowNumber >= (int)entries.size())
	{
		return;
	}
	const Entry& entry = entries[rowNumber];
	const bool current = IsCurrentSong(entry);
	const Colour mainColour = !entry.available ? DimTextColour : current ? OrangeColour : Colours::white;
	const Colour sideColour = !entry.available ? DimTextColour : GreyTextColour;

	switch (columnId)
	{
		case colNumber:
			g.setColour(sideColour);
			g.setFont(Font(14.0f));
			g.drawText(String(rowNumber + 1), 6, 0, width - 8, height, Justification::centredLeft, true);
			break;
		case colTitle:
			g.setColour(mainColour);
			g.setFont(Font(14.0f, current ? Font::bold : Font::plain));
			g.drawText(entry.title, 3, 0, width - 6, height, Justification::centredLeft, true);
			break;
		case colComposer:
			g.setColour(sideColour);
			g.setFont(Font(13.0f));
			g.drawText(entry.composer, 3, 0, width - 6, height, Justification::centredLeft, true);
			break;
		case colTempo:
			if (entry.tempo > 0.0)
			{
				g.setColour(sideColour);
				g.setFont(Font(13.0f));
				g.drawText(String(roundToInt(entry.tempo)), 0, 0, width - 8, height, Justification::centredRight, false);
			}
			break;
		case colAudio:
		{
			// three places, always the same: the MIDI file ("MID", in a frame), the recording in
			// one audio file ("AUD", in a frame), in an audio file for each part ("MAUD", filled)
			const Colour colour = entry.available ? Colours::white : DimTextColour;
			const float gap = ScoreLabelGap;
			float x = (width - (MidLabelWidth + AudLabelWidth + MaudLabelWidth + 2 * gap)) / 2.0f;
			const float top = (height - ScoreLabelHeight) / 2.0f;
			if (entry.file != File())
			{
				DrawScoreLabel(g, {x, top, MidLabelWidth, ScoreLabelHeight}, "MID", false, colour);
			}
			x += MidLabelWidth + gap;
			if (entry.audioSingle)
			{
				DrawScoreLabel(g, {x, top, AudLabelWidth, ScoreLabelHeight}, "AUD", false, colour);
			}
			x += AudLabelWidth + gap;
			if (entry.audioParts)
			{
				DrawScoreLabel(g, {x, top, MaudLabelWidth, ScoreLabelHeight}, "MAUD", true, colour);
			}
			break;
		}
		case colScore:
		{
			// two places, always the same: the MusicXML score on the left ("XML" in a frame),
			// the PDF score on the right ("PDF", filled)
			const Colour colour = entry.available ? Colours::white : DimTextColour;
			const float left = (width - 2 * ScoreLabelWidth - ScoreLabelGap) / 2.0f;
			const float top = (height - ScoreLabelHeight) / 2.0f;
			if (entry.score != File())
			{
				DrawScoreLabel(g, {left, top, ScoreLabelWidth, ScoreLabelHeight}, "XML", false, colour);
			}
			if (entry.pdf != File())
			{
				DrawScoreLabel(g, {left + ScoreLabelWidth + ScoreLabelGap, top, ScoreLabelWidth, ScoreLabelHeight},
					"PDF", true, colour);
			}
			break;
		}
	}
}

// A small label of a score format: the text in a rounded frame, or (filled) in the dark colour
// of the list on a rounded area of the colour.
void SongSelectorComponent::DrawScoreLabel(Graphics& g, juce::Rectangle<float> area, const String& text,
	bool filled, Colour colour)
{
	g.setColour(colour);
	if (filled)
	{
		g.fillRoundedRectangle(area, 2.5f);
		g.setColour(ListColour);
	}
	else
	{
		g.drawRoundedRectangle(area.reduced(0.6f), 2.5f, 1.2f);
	}
	g.setFont(FontOptions(9.5f, Font::bold));
	g.drawText(text, area, Justification::centred, false);
}

void SongSelectorComponent::cellDoubleClicked(int rowNumber, int, const MouseEvent&)
{
	songTable.selectRow(rowNumber);
	LoadSelected(true);
	if (playWhenLoaded)
	{
		// the song is being loaded and will start: the window is closed (hidden, as with
		// the Close button), so that the score can be seen; the song is still started
		if (auto* window = findParentComponentOfClass<SongSelectorWindow>())
		{
			window->closeButtonPressed();
		}
	}
}

void SongSelectorComponent::returnKeyPressed(int)
{
	LoadSelected();
}

void SongSelectorComponent::selectedRowsChanged(int)
{
	message.clear();
	UpdateInfo();
	UpdateButtons();
}

String SongSelectorComponent::getCellTooltip(int rowNumber, int columnId)
{
	if (rowNumber < 0 || rowNumber >= (int)entries.size())
	{
		return {};
	}
	const Entry& entry = entries[rowNumber];
	if (columnId == colTempo && entry.tempo > 0.0)
	{
		return TRANS("The tempo at the beginning of the song (BPM), from its MIDI file");
	}
	if (columnId == colAudio && entry.file != File())
	{
		StringArray files;
		files.add(TRANS("MIDI file") + " (MID)");
		if (entry.audioSingle)
		{
			files.add(TRANS("recorded in one audio file") + " (AUD, " + entry.audioSingleDate + ")");
		}
		if (entry.audioParts)
		{
			StringArray parts;
			const char* const names[SongAudio::NumParts] = {"right hand", "left hand", "backing"};
			for (int part = 0; part < SongAudio::NumParts; part++)
			{
				if (entry.audioPart[part])
				{
					parts.add(TRANS(names[part]));
				}
			}
			files.add(TRANS("recorded in an audio file for each part") + ": " + parts.joinIntoString(", ") +
				" (MAUD, " + entry.audioPartsDate + ")");
		}
		return files.joinIntoString("; ");
	}
	if (columnId == colScore && (entry.score != File() || entry.pdf != File()))
	{
		StringArray scores;
		if (entry.score != File())
		{
			scores.add(TRANS("MusicXML score"));
		}
		if (entry.pdf != File())
		{
			scores.add(entry.pdfFollows ? TRANS("PDF score with bar following") : TRANS("PDF score (without bar following)"));
		}
		return scores.joinIntoString(", ");
	}
	if (!entry.available)
	{
		return TRANS("There is no MIDI file for this song in its folder; the piano's own songs can be played with the piano's own player");
	}
	if (searchEditor.getText().trim().isNotEmpty())
	{
		// where the song was found
		const String folder = entry.song != nullptr ? entry.song->folder :
			entry.file.getParentDirectory().getRelativePathFrom(settings.GetSongsDirectory()).replaceCharacter('\\', '/');
		return folder.replace("/", String(CharPointer_UTF8(" \xe2\x80\xba ")));
	}
	return {};
}

//==============================================================================
SongSelectorWindow::SongSelectorWindow(Settings& settings, PianoController& pianoController) :
	ToolWindow(TRANS("Song Selector"), Colour(0xff323e44)),
	settings(settings)
{
	setContentOwned(new SongSelectorComponent(settings, pianoController), true);
	setResizable(true, !isUsingNativeTitleBar());
	setResizeLimits(SongSelectorComponent::MinimumWidth, SongSelectorComponent::MinimumHeight, 10000, 10000);
}

// The position and the size are remembered (saved with the settings when the program exits).
void SongSelectorWindow::StoreBounds()
{
	if (isShowing() && !isMinimised() && getX() > -10000 && getY() > -10000)
	{
		settings.songSelectorWindowBounds = getBounds();
	}
}

void SongSelectorWindow::moved()
{
	DocumentWindow::moved();
	StoreBounds();
}

void SongSelectorWindow::resized()
{
	DocumentWindow::resized();
	StoreBounds();
}

bool SongSelectorWindow::RestoreBounds()
{
	const Rectangle<int> bounds = settings.songSelectorWindowBounds;
	if (!Settings::IsWindowPosUsable(bounds.getPosition(), bounds.getWidth()) ||
		bounds.getWidth() < SongSelectorComponent::MinimumWidth / 2 || bounds.getHeight() < SongSelectorComponent::MinimumHeight / 2)
	{
		return false;
	}
	setBounds(bounds);
	return true;
}
