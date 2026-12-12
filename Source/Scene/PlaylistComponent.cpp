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


#include "PlaylistComponent.h"

namespace
{
	// (the colours of the Song Selector)
	const Colour BackgroundColour(0xff323e44);
	const Colour ListColour(0xff263238);
	const Colour OutlineColour(0xff8e989a);
	const Colour SelectedColour(0xff42555d);
	const Colour OrangeColour(0xffee6c0a);
	const Colour GreyTextColour(0xffaab4ba);
	const Colour DimTextColour(0xff69737a);

	const int Margin = 10;
	const int RowHeight = 26;
	const int ButtonHeight = 30;
	const int ButtonGap = 8;
	const int InfoHeight = 20;
}

//==============================================================================
PlaylistPianoPlayer::PlaylistPianoPlayer(Settings& settings, PianoController& pianoController) :
	settings(settings), pianoController(pianoController)
{
	pianoController.AddListener(this);
}

PlaylistPianoPlayer::~PlaylistPianoPlayer()
{
	pianoController.RemoveListener(this);
	settings.songWithoutScore = String();
}

// (may come from any thread)
void PlaylistPianoPlayer::PianoStateChanged(PianoController::Aspect aspect, PianoController::Channel)
{
	if (aspect == PianoController::apSongLoaded)
	{
		loadCount++;
	}
	if (aspect == PianoController::apSongLoaded || aspect == PianoController::apSongName ||
		aspect == PianoController::apPlaybackSource || aspect == PianoController::apConnection)
	{
		MessageManager::callAsync([weak = WeakReference<PlaylistPianoPlayer>(this)]()
			{
				if (weak != nullptr && weak->onChanged)
				{
					weak->onChanged();
				}
			});
	}
}

//==============================================================================
void PlaylistComponent::RepeatButton::SetMode(Playlist::RepeatMode mode)
{
	m_mode = mode;
	// (a button that is on is orange, one that is off looks like the other buttons: see LookAndFeel)
	if (mode == Playlist::rmOff)
	{
		getProperties().remove("toggle");
	}
	else
	{
		getProperties().set("toggle", true);
	}
	setToggleState(mode != Playlist::rmOff, dontSendNotification);
	setTooltip(mode == Playlist::rmAll ? TRANS("Repeat: the whole list (click to change)") :
		mode == Playlist::rmOne ? TRANS("Repeat: one song (click to change)") : TRANS("Repeat: off (click to change)"));
	repaint();
}

void PlaylistComponent::RepeatButton::paintButton(Graphics& g, bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown)
{
	TextButton::paintButton(g, shouldDrawButtonAsHighlighted, shouldDrawButtonAsDown); // (the frame; it has no text)

	// the icon on a 22 x 22 grid, in the middle of the button
	Path arrows;
	arrows.startNewSubPath(4.0f, 11.0f);
	arrows.lineTo(4.0f, 9.0f);
	arrows.quadraticTo(4.0f, 6.0f, 7.0f, 6.0f);
	arrows.lineTo(17.0f, 6.0f);
	arrows.startNewSubPath(14.5f, 3.5f);
	arrows.lineTo(17.0f, 6.0f);
	arrows.lineTo(14.5f, 8.5f);
	arrows.startNewSubPath(18.0f, 11.0f);
	arrows.lineTo(18.0f, 13.0f);
	arrows.quadraticTo(18.0f, 16.0f, 15.0f, 16.0f);
	arrows.lineTo(5.0f, 16.0f);
	arrows.startNewSubPath(7.5f, 13.5f);
	arrows.lineTo(5.0f, 16.0f);
	arrows.lineTo(7.5f, 18.5f);

	const Rectangle<float> bounds = getLocalBounds().toFloat();
	const float scale = jmin(bounds.getWidth(), bounds.getHeight()) * 0.72f / 22.0f;
	const AffineTransform transform = AffineTransform::translation(-11.0f, -11.0f).scaled(scale)
		.translated(bounds.getCentreX(), bounds.getCentreY());
	const float alpha = !isEnabled() ? 0.4f : m_mode == Playlist::rmOff ? 0.55f : 1.0f;
	g.setColour(Colours::white.withAlpha(alpha));
	g.strokePath(arrows, PathStrokeType(1.7f, PathStrokeType::curved, PathStrokeType::rounded), transform);
	if (m_mode == Playlist::rmOne)
	{
		Path one;
		one.startNewSubPath(10.0f, 10.0f);
		one.lineTo(11.5f, 9.0f);
		one.lineTo(11.5f, 13.3f);
		g.strokePath(one, PathStrokeType(1.5f, PathStrokeType::mitered, PathStrokeType::rounded), transform);
	}
}

//==============================================================================
PlaylistComponent::PlaylistComponent(Playlist& playlist) : playlist(playlist)
{
	previousButton.setButtonText(TRANS("Previous"));
	previousButton.setTooltip(TRANS("Plays the previous song of the playlist"));
	previousButton.onClick = [this]() { this->playlist.Previous(); };
	addAndMakeVisible(previousButton);

	playButton.getProperties().set("toggle", true); // (orange while the series runs)
	playButton.setTooltip(TRANS("Plays the songs of the playlist one after the other, from the current song; stops the series"));
	playButton.onClick = [this]()
		{
			if (this->playlist.IsRunning())
			{
				this->playlist.Stop();
			}
			else
			{
				this->playlist.Start();
			}
		};
	addAndMakeVisible(playButton);

	nextButton.setButtonText(TRANS("Next"));
	nextButton.setTooltip(TRANS("Plays the next song of the playlist"));
	nextButton.onClick = [this]() { this->playlist.Next(); };
	addAndMakeVisible(nextButton);

	// a click goes to the next repeat mode: off, the whole list, one song
	repeatButton.onClick = [this]()
		{
			const Playlist::RepeatMode mode = this->playlist.GetRepeat();
			this->playlist.SetRepeat(mode == Playlist::rmOff ? Playlist::rmAll :
				mode == Playlist::rmAll ? Playlist::rmOne : Playlist::rmOff);
		};
	addAndMakeVisible(repeatButton);

	counterLabel.setFont(Font(14.0f));
	counterLabel.setColour(Label::textColourId, GreyTextColour);
	counterLabel.setJustificationType(Justification::centredRight);
	addAndMakeVisible(counterLabel);

	// (the columns can be resized by dragging the line between them, as in the Song Selector)
	TableHeaderComponent& header = songTable.getHeader();
	header.addColumn("#", colNumber, 40, 30, 60, TableHeaderComponent::notSortable);
	header.addColumn(TRANS("Title"), colTitle, 280, 100, -1, TableHeaderComponent::notSortable);
	header.addColumn(TRANS("Composer"), colComposer, 150, 60, -1, TableHeaderComponent::notSortable);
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

	upButton.setButtonText(TRANS("Up"));
	upButton.setTooltip(TRANS("Moves the selected song up in the playlist"));
	upButton.onClick = [this]()
		{
			const int row = songTable.getSelectedRow();
			songTable.selectRow(this->playlist.Move(row, -1));
		};
	addAndMakeVisible(upButton);

	downButton.setButtonText(TRANS("Down"));
	downButton.setTooltip(TRANS("Moves the selected song down in the playlist"));
	downButton.onClick = [this]()
		{
			const int row = songTable.getSelectedRow();
			songTable.selectRow(this->playlist.Move(row, 1));
		};
	addAndMakeVisible(downButton);

	removeButton.setButtonText(TRANS("Remove"));
	removeButton.setTooltip(TRANS("Removes the selected song from the playlist (the file is not deleted)"));
	removeButton.onClick = [this]() { deleteKeyPressed(songTable.getSelectedRow()); };
	addAndMakeVisible(removeButton);

	clearButton.setButtonText(TRANS("Clear List"));
	clearButton.setTooltip(TRANS("Removes every song from the playlist (the files are not deleted)"));
	clearButton.onClick = [this]() { ClearList(); };
	addAndMakeVisible(clearButton);

	closeButton.setButtonText(TRANS("Close Window"));
	closeButton.onClick = [this]()
		{
			if (auto* window = findParentComponentOfClass<PlaylistWindow>())
			{
				window->closeButtonPressed();
			}
		};
	addAndMakeVisible(closeButton);

	infoLabel.setFont(Font(13.0f));
	infoLabel.setColour(Label::textColourId, GreyTextColour);
	infoLabel.setJustificationType(Justification::centredLeft);
	infoLabel.setMinimumHorizontalScale(0.8f);
	addAndMakeVisible(infoLabel);

	playlist.AddListener(this);
	setSize(DefaultWidth, DefaultHeight);
	PlaylistChanged();
}

PlaylistComponent::~PlaylistComponent()
{
	playlist.RemoveListener(this);
}

void PlaylistComponent::paint(Graphics& g)
{
	g.fillAll(BackgroundColour);
}

void PlaylistComponent::resized()
{
	// the buttons of the series at the top, the counter at the right
	previousButton.setBounds(Margin, Margin, 96, ButtonHeight);
	playButton.setBounds(previousButton.getRight() + ButtonGap, Margin, 120, ButtonHeight);
	nextButton.setBounds(playButton.getRight() + ButtonGap, Margin, 104, ButtonHeight);
	repeatButton.setBounds(nextButton.getRight() + ButtonGap, Margin, 40, ButtonHeight);
	counterLabel.setBounds(repeatButton.getRight() + ButtonGap, Margin, getWidth() - Margin - (repeatButton.getRight() + ButtonGap), ButtonHeight);

	// from the bottom: the info line, above it the buttons of the list
	const int infoY = getHeight() - Margin - InfoHeight;
	const int buttonY = infoY - 4 - ButtonHeight;
	infoLabel.setBounds(Margin - 4, infoY, getWidth() - 2 * Margin + 8, InfoHeight);
	upButton.setBounds(Margin, buttonY, 60, ButtonHeight);
	downButton.setBounds(upButton.getRight() + ButtonGap, buttonY, 60, ButtonHeight);
	removeButton.setBounds(downButton.getRight() + ButtonGap, buttonY, 104, ButtonHeight);
	clearButton.setBounds(removeButton.getRight() + ButtonGap, buttonY, 112, ButtonHeight);
	// (at the right edge, but never over the Clear List button)
	closeButton.setBounds(jmax(getWidth() - Margin - 108, clearButton.getRight() + ButtonGap), buttonY, 108, ButtonHeight);

	const int tableY = Margin + ButtonHeight + ButtonGap;
	songTable.setBounds(Margin, tableY, getWidth() - 2 * Margin, buttonY - ButtonGap - tableY);
}

void PlaylistComponent::PlaylistChanged()
{
	songTable.updateContent();
	if (songTable.getSelectedRow() >= playlist.GetNumItems())
	{
		songTable.selectRow(playlist.GetNumItems() - 1);
	}
	songTable.repaint();
	UpdateButtons();
	UpdateInfo();
}

void PlaylistComponent::UpdateButtons()
{
	const int count = playlist.GetNumItems();
	const int row = songTable.getSelectedRow();
	const bool running = playlist.IsRunning();
	playButton.setButtonText(running ? TRANS("Stop playing") : TRANS("Play"));
	playButton.setToggleState(running, dontSendNotification);
	playButton.setEnabled(running || count > 0);
	previousButton.setEnabled(count > 0);
	nextButton.setEnabled(count > 0);
	upButton.setEnabled(row > 0 && row < count);
	downButton.setEnabled(row >= 0 && row < count - 1);
	removeButton.setEnabled(row >= 0 && row < count);
	clearButton.setEnabled(count > 0);
	repeatButton.SetMode(playlist.GetRepeat());
}

void PlaylistComponent::UpdateInfo()
{
	const int count = playlist.GetNumItems();
	const int current = playlist.GetCurrent();
	counterLabel.setText((current >= 0 ? String(current + 1) : String("-")) + " / " + String(count), dontSendNotification);

	String text;
	if (count == 0)
	{
		text = TRANS("The playlist is empty: add songs to it in the Song Selector.");
	}
	else if (playlist.IsRunning() && current >= 0)
	{
		text = TRANS("Playing: SONGNAME").replace("SONGNAME", playlist.GetItem(current).title);
	}
	else
	{
		text = TRANS("Double click: plays the song at once. The grey songs cannot be loaded now.");
	}
	infoLabel.setText(text, dontSendNotification);
}

void PlaylistComponent::ClearList()
{
	AlertWindow::showAsync(MessageBoxOptions()
			.withIconType(MessageBoxIconType::QuestionIcon)
			.withTitle(TRANS("Playlist"))
			.withMessage(TRANS("Every song is removed from the playlist. Continue?"))
			.withButton(TRANS("Yes"), 1)
			.withButton(TRANS("Cancel"), 0)
			.withAssociatedComponent(this),
		[this, self = Component::SafePointer<Component>(this)](int button)
		{
			if (self != nullptr && button == 1)
			{
				playlist.Clear();
			}
		});
}

int PlaylistComponent::getNumRows()
{
	return playlist.GetNumItems();
}

void PlaylistComponent::paintRowBackground(Graphics& g, int rowNumber, int width, int height, bool rowIsSelected)
{
	if (rowIsSelected && rowNumber >= 0 && rowNumber < playlist.GetNumItems())
	{
		g.setColour(playlist.IsAvailable(rowNumber) ? SelectedColour : SelectedColour.withAlpha(0.5f));
		g.fillRoundedRectangle(2.0f, 1.0f, width - 4.0f, height - 2.0f, 3.0f);
	}
}

void PlaylistComponent::paintCell(Graphics& g, int rowNumber, int columnId, int width, int height, bool)
{
	if (rowNumber < 0 || rowNumber >= playlist.GetNumItems())
	{
		return;
	}
	const Playlist::Item& item = playlist.GetItem(rowNumber);
	const bool available = playlist.IsAvailable(rowNumber);
	const bool current = rowNumber == playlist.GetCurrent();
	const Colour mainColour = !available ? DimTextColour : current ? OrangeColour : Colours::white;
	const Colour sideColour = !available ? DimTextColour : current ? OrangeColour : GreyTextColour;

	switch (columnId)
	{
		case colNumber:
			g.setColour(sideColour);
			g.setFont(Font(14.0f, current ? Font::bold : Font::plain));
			g.drawText(String(rowNumber + 1), 6, 0, width - 8, height, Justification::centredLeft, true);
			break;
		case colTitle:
			g.setColour(mainColour);
			g.setFont(Font(14.0f, current ? Font::bold : Font::plain));
			g.drawText(item.title, 3, 0, width - 6, height, Justification::centredLeft, true);
			break;
		case colComposer:
			g.setColour(!available ? DimTextColour : GreyTextColour);
			g.setFont(Font(13.0f));
			g.drawText(item.composer, 3, 0, width - 6, height, Justification::centredLeft, true);
			break;
	}
}

void PlaylistComponent::cellDoubleClicked(int rowNumber, int, const MouseEvent&)
{
	if (playlist.IsAvailable(rowNumber))
	{
		playlist.PlayFrom(rowNumber);
	}
}

void PlaylistComponent::returnKeyPressed(int lastRowSelected)
{
	if (playlist.IsAvailable(lastRowSelected))
	{
		playlist.PlayFrom(lastRowSelected);
	}
}

void PlaylistComponent::deleteKeyPressed(int lastRowSelected)
{
	if (lastRowSelected >= 0 && lastRowSelected < playlist.GetNumItems())
	{
		playlist.Remove(lastRowSelected);
		// (the song that came into its place is selected: several can be removed in a row)
		songTable.selectRow(jmin(lastRowSelected, playlist.GetNumItems() - 1));
	}
}

void PlaylistComponent::selectedRowsChanged(int)
{
	UpdateButtons();
}

//==============================================================================
PlaylistWindow::PlaylistWindow(Settings& settings, Playlist& playlist) :
	ToolWindow(TRANS("Playlist"), Colour(0xff323e44)),
	settings(settings)
{
	setContentOwned(new PlaylistComponent(playlist), true);
	setResizable(true, !isUsingNativeTitleBar());
	// (the limits are those of the window with its frame and title bar, which the system
	// draws: with the allowance the content is not smaller than its minimum size)
	setResizeLimits(PlaylistComponent::MinimumWidth + FrameWidthAllowance, PlaylistComponent::MinimumHeight + FrameHeightAllowance, 10000, 10000);
}

// The position and the size are remembered (saved with the settings when the program exits).
void PlaylistWindow::StoreBounds()
{
	if (isShowing() && !isMinimised() && getX() > -10000 && getY() > -10000)
	{
		settings.playlistWindowBounds = getBounds();
	}
}

void PlaylistWindow::moved()
{
	DocumentWindow::moved();
	StoreBounds();
}

void PlaylistWindow::resized()
{
	DocumentWindow::resized();
	StoreBounds();
}

bool PlaylistWindow::RestoreBounds()
{
	const Rectangle<int> bounds = settings.playlistWindowBounds;
	if (!Settings::IsWindowPosUsable(bounds.getPosition(), bounds.getWidth()) ||
		bounds.getWidth() < PlaylistComponent::MinimumWidth / 2 || bounds.getHeight() < PlaylistComponent::MinimumHeight / 2)
	{
		return false;
	}
	setBounds(bounds);
	return true;
}
