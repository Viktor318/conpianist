/*
  ==============================================================================

  This is an automatically generated GUI class created by the Projucer!

  Be careful when adding custom code to these files, as only the code within
  the "//[xyz]" and "//[/xyz]" sections will be retained when the file is loaded
  and re-saved.

  Created with Projucer version: 5.4.7

  ------------------------------------------------------------------------------

  The Projucer is part of the JUCE library.
  Copyright (c) 2017 - ROLI Ltd.

  ==============================================================================
*/

//[Headers] You can add your own extra header files here...
#include "ConnectionComponent.h"
#include "BalanceComponent.h"
#include "RegistrationMemory.h"
#include "GuiHelper.h"
#include "FactoryOts.h"
#include "Presets.h"
//[/Headers]

#include "SceneComponent.h"


//[MiscUserDefs] You can add your own user definitions and misc code here...
static File PianoSongMidi(const Settings& settings, const String& songName); // see below

// A main menu item that looks like a section header (bold capitals, as NYELV / LANGUAGE)
// and opens a submenu: the languages are a part of the menu of their own, chosen in the
// submenu. JUCE has no such item, so it is a custom component: the header drawn by the look
// and feel, with the arrow of a submenu, highlighted like an item when the mouse is over it.
class HeaderSubMenuItem : public PopupMenu::CustomComponent
{
public:
	explicit HeaderSubMenuItem(const String& text) : PopupMenu::CustomComponent(false)
	{
		setName(text);
	}

	void getIdealSize(int& idealWidth, int& idealHeight) override
	{
		getLookAndFeel().getIdealPopupMenuSectionHeaderSizeWithOptions(getName(), -1,
			idealWidth, idealHeight, PopupMenu::Options());
		idealWidth += 20; // the arrow
	}

	void paint(Graphics& g) override
	{
		auto& lf = getLookAndFeel();
		if (isItemHighlighted())
		{
			g.setColour(lf.findColour(PopupMenu::highlightedBackgroundColourId));
			g.fillRect(getLocalBounds());
		}
		lf.drawPopupMenuSectionHeader(g, getLocalBounds().withTrimmedRight(20), getName());

		// the arrow, in the middle of the text (drawn in the lower part, as the headers)
		const Font font = lf.getPopupMenuFont();
		const float arrowH = 0.6f * font.getAscent();
		const float x = (float)getWidth() - arrowH - 8.0f;
		const float y = (float)getHeight() * 0.8f - font.getHeight() * 0.5f;
		Path arrow;
		arrow.startNewSubPath(x, y - arrowH * 0.5f);
		arrow.lineTo(x + arrowH * 0.6f, y);
		arrow.lineTo(x, y + arrowH * 0.5f);
		g.setColour(lf.findColour(PopupMenu::headerTextColourId));
		g.strokePath(arrow, PathStrokeType(2.0f));
	}
};

// The strip of the buttons of the top bar (see iconStrip): a viewport without scroll bars
// that tells when it was scrolled.
class IconStripViewport : public Viewport
{
public:
	std::function<void()> onScroll;

	IconStripViewport()
	{
		setScrollBarsShown(false, false, false, true);
	}

	void visibleAreaChanged(const Rectangle<int>&) override
	{
		if (onScroll)
		{
			onScroll();
		}
	}
};

// An arrow at an end of the strip: there are more buttons that way; a click scrolls there.
// It has the colour of the top bar, so the button under it does not show through.
class IconStripArrow : public Button
{
public:
	IconStripArrow(bool pointsLeft) : Button(pointsLeft ? "Scroll Left" : "Scroll Right"), left(pointsLeft) {}

	void paintButton(Graphics& g, bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override
	{
		g.fillAll(Colour(0xff323e44));
		const Rectangle<float> r = getLocalBounds().toFloat();
		const float cx = r.getCentreX(), cy = r.getCentreY();
		const float dx = left ? 2.5f : -2.5f;
		Path arrow;
		arrow.startNewSubPath(cx + dx, cy - 6.0f);
		arrow.lineTo(cx - dx, cy);
		arrow.lineTo(cx + dx, cy + 6.0f);
		g.setColour(Colours::white.withAlpha(shouldDrawButtonAsDown || shouldDrawButtonAsHighlighted ? 0.75f : 1.0f));
		g.strokePath(arrow, PathStrokeType(2.0f, PathStrokeType::curved, PathStrokeType::rounded));
	}

private:
	bool left;
};

// Remembers where the strip was when one of its buttons was pressed: a button released
// after the strip was dragged with it (iPad) is not clicked (see iconStripWasDragged).
class IconStripDragWatcher : public MouseListener
{
public:
	IconStripDragWatcher(Viewport& strip, int& downX) : strip(strip), downX(downX) {}

	void mouseDown(const MouseEvent&) override
	{
		downX = strip.getViewPositionX();
	}

private:
	Viewport& strip;
	int& downX;
};

// The "?" button of the top bar (iPad): a question mark in a circle; orange while the
// help mode is on.
class HelpButton : public Button
{
public:
	HelpButton() : Button("Help Button") {}

	void paintButton(Graphics& g, bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override
	{
		// (as large as the icons of the other buttons of the top bar, less the room of its line)
		const float diameter = (float)GuiHelper::TopBarGlyphSize() - 2.0f;
		const Rectangle<float> circle = getLocalBounds().toFloat().withSizeKeepingCentre(diameter, diameter);
		const bool on = getToggleState();
		if (on)
		{
			g.setColour(Colour(0xFFEE6C0A));
			g.fillEllipse(circle);
		}
		else
		{
			g.setColour(Colours::white.withAlpha(shouldDrawButtonAsDown || shouldDrawButtonAsHighlighted ? 0.75f : 1.0f));
			g.drawEllipse(circle.reduced(1.0f), 2.0f);
		}
		g.setColour(on ? Colours::black : Colours::white);
		g.setFont(Font(FontOptions(diameter * 0.75f, Font::bold)));
		g.drawText("?", circle, Justification::centred);
	}
};

// The help mode (iPad): it covers the whole main window, with the tool windows shown in
// it, and takes every touch, so nothing below it is pressed. The touched control (or
// the nearest parent of it that has a tooltip) is framed, and its tooltip is shown in a
// bubble beside it. Only the "?" button stays free: it switches the mode off.
class HelpOverlay : public Component
{
public:
	HelpOverlay(Component& host, Component& freeButton) : host(host), freeButton(freeButton)
	{
		setAlwaysOnTop(true);
	}

	bool hitTest(int x, int y) override
	{
		return !host.getLocalArea(&freeButton, freeButton.getLocalBounds()).contains(x, y);
	}

	void mouseDown(const MouseEvent& event) override
	{
		target = nullptr;
		text.clear();
		for (Component* c = componentAt(host, event.getEventRelativeTo(&host).getPosition()); c != nullptr && c != &host;
			c = c->getParentComponent())
		{
			if (TooltipClient* client = dynamic_cast<TooltipClient*>(c))
			{
				const String tip = client->getTooltip();
				if (tip.isNotEmpty())
				{
					target = c;
					text = tip;
					break;
				}
			}
		}
		repaint();
	}

	void paint(Graphics& g) override
	{
		if (target == nullptr || text.isEmpty())
		{
			return;
		}
		const Rectangle<int> frame = getLocalArea(target.getComponent(), target->getLocalBounds()).expanded(2);
		g.setColour(Colour(0xFFEE6C0A));
		g.drawRect(frame, 2);

		AttributedString string;
		string.setJustification(Justification::centredLeft);
		string.append(text, Font(FontOptions(15.0f)), Colours::white);
		TextLayout layout;
		layout.createLayout(string, (float)BubbleTextWidth);
		const int width = roundToInt(std::ceil(layout.getWidth())) + 2 * BubblePadding;
		const int height = roundToInt(std::ceil(layout.getHeight())) + 2 * BubblePadding;

		// beside the control: on its right, else on its left, else below it, else above it;
		// always inside the window
		const Rectangle<int> area = getLocalBounds().reduced(6);
		Rectangle<int> bubble(frame.getRight() + BubbleGap, frame.getCentreY() - height / 2, width, height);
		if (bubble.getRight() > area.getRight())
		{
			bubble.setX(frame.getX() - BubbleGap - width);
		}
		if (bubble.getX() < area.getX())
		{
			bubble.setPosition(frame.getCentreX() - width / 2, frame.getBottom() + BubbleGap);
			if (bubble.getBottom() > area.getBottom())
			{
				bubble.setY(frame.getY() - BubbleGap - height);
			}
		}
		bubble = bubble.constrainedWithin(area);

		g.setColour(Colour(0xFF1B2327));
		g.fillRoundedRectangle(bubble.toFloat(), 6.0f);
		g.setColour(Colour(0xFFEE6C0A));
		g.drawRoundedRectangle(bubble.toFloat().reduced(0.75f), 6.0f, 1.5f);
		layout.draw(g, bubble.reduced(BubblePadding).toFloat());
	}

private:
	// The deepest visible component at the point (in the coordinates of the parent) that
	// would take a click there; this overlay is left out.
	Component* componentAt(Component& parent, juce::Point<int> point)
	{
		for (int i = parent.getNumChildComponents(); --i >= 0;)
		{
			Component* child = parent.getChildComponent(i);
			if (child == this || !child->isVisible() || !child->getBounds().contains(point))
			{
				continue;
			}
			const juce::Point<int> local = point - child->getPosition();
			if (child->hitTest(local.x, local.y))
			{
				Component* inner = componentAt(*child, local);
				return inner != nullptr ? inner : child;
			}
		}
		return nullptr;
	}

	static const int BubbleTextWidth = 300;
	static const int BubblePadding = 12;
	static const int BubbleGap = 10;

	Component& host;
	Component& freeButton;
	Component::SafePointer<Component> target;
	String text;
};

// A thin bar on the upper edge of the virtual keyboard: dragging it with the mouse
// changes the height of the keyboard, a double click restores the default height.
class KeyboardResizer : public Component
{
public:
	std::function<int()> getHeightFunc;
	std::function<void(int height, bool save)> setHeightFunc;
	std::function<void()> resetFunc;

	KeyboardResizer()
	{
		setMouseCursor(MouseCursor::UpDownResizeCursor);
		setRepaintsOnMouseActivity(true);
	}

	void paint(Graphics& g) override
	{
		if (isMouseOverOrDragging())
		{
			g.setColour(Colour(0x80EE6C0A));
			g.fillRect(0, getHeight() / 2 - 1, getWidth(), 3);
		}
	}

	void mouseDown(const MouseEvent&) override
	{
		startHeight = getHeightFunc();
	}

	void mouseDrag(const MouseEvent& event) override
	{
		// dragging upwards makes the keyboard higher
		setHeightFunc(startHeight - event.getDistanceFromDragStartY(), false);
	}

	void mouseUp(const MouseEvent& event) override
	{
		if (event.mouseWasDraggedSinceMouseDown())
		{
			setHeightFunc(getHeightFunc(), true);
		}
	}

	void mouseDoubleClick(const MouseEvent&) override
	{
		resetFunc();
	}

private:
	int startHeight = 0;
};
// The import runs on its own thread; meanwhile a small window shows how much is done
// (it is modal: nothing else can be changed until it is ready).
class FactoryOtsImportTask : public ThreadWithProgressWindow
{
public:
	FactoryOtsImportTask(const File& stylesFolder, const File& factoryFolder, Component* centre,
		std::function<void(const FactoryOts::Result&)> onDone) :
		ThreadWithProgressWindow(TRANS("Import factory OTS"), true, false, 10000, String(), centre),
		stylesFolder(stylesFolder), factoryFolder(factoryFolder), onDone(std::move(onDone))
	{
		setStatusMessage(TRANS("Reading factory OTS data"));
	}

	void run() override
	{
		result = FactoryOts::Import(stylesFolder, factoryFolder, [this](double done) { setProgress(done); },
			[this]() { return threadShouldExit(); });
	}

	void threadComplete(bool) override
	{
		if (onDone)
		{
			onDone(result);
		}
		delete this;
	}

private:
	const File stylesFolder;
	const File factoryFolder;
	std::function<void(const FactoryOts::Result&)> onDone;
	FactoryOts::Result result;
};

// Saves songs of the piano (for personal use only) on its own thread, with a small window
// showing how far it got; the songs are downloaded by their path, or, if the piano does not
// give them that way, each is loaded into the piano's player and downloaded from there.
class SongDownloadTask : public ThreadWithProgressWindow
{
public:
	struct Summary
	{
		int saved = 0;
		int failed = 0;
		bool cancelled = false;
	};

	SongDownloadTask(PianoController& pianoController, Settings& settings, std::vector<const Song*> songs,
		Component* centre, std::function<void(const Summary&)> onDone) :
		ThreadWithProgressWindow(TRANS("Saving songs from the piano"), true, true, 10000, TRANS("Cancel"), centre),
		pianoController(pianoController), settings(settings), songs(std::move(songs)), onDone(std::move(onDone))
	{
	}

	void run() override
	{
		enum { modeUnknown, modePath, modeLoad } mode = modeUnknown;
		for (size_t i = 0; i < songs.size(); i++)
		{
			if (threadShouldExit())
			{
				summary.cancelled = true;
				break;
			}
			const Song& song = *songs[i];
			setStatusMessage(TRANS("TITLE (NUMBER/TOTAL)").replace("TITLE", song.title)
				.replace("NUMBER", String((int)i + 1)).replace("TOTAL", String((int)songs.size())));
			setProgress((double)i / (double)songs.size());

			MemoryBlock data;
			SysExSongDownloader::Result result = SysExSongDownloader::Result::Failed;
			if (mode != modeLoad)
			{
				result = pianoController.DownloadSongByPath(song.path, data);
				// the piano must have given the asked song, not the one loaded in its player
				const String fileName = song.path.fromLastOccurrenceOf("/", false, false);
				const String given = pianoController.GetSongDownloader().GetPianoPath().replaceCharacter('\\', '/');
				if (result == SysExSongDownloader::Result::Success && !given.endsWithIgnoreCase(fileName))
				{
					Logger::writeToLog("Saving songs: asked for " + song.path + ", the piano gave " + given);
					result = SysExSongDownloader::Result::Rejected;
				}
				if (result == SysExSongDownloader::Result::Success)
				{
					mode = modePath;
				}
				else if (mode == modeUnknown)
				{
					Logger::writeToLog("Saving songs: the piano does not give a song by its path, loading each");
					mode = modeLoad;
				}
			}
			if (mode == modeLoad && LoadInPiano(song))
			{
				result = pianoController.DownloadSongByPath(String(), data);
			}

			const File file = settings.GetNewSongMidi(song);
			if (result == SysExSongDownloader::Result::Success && file.getParentDirectory().createDirectory() &&
				file.replaceWithData(data.getData(), data.getSize()))
			{
				summary.saved++;
				Logger::writeToLog("Song from the piano saved: " + file.getFullPathName());
			}
			else
			{
				summary.failed++;
				Logger::writeToLog("Song from the piano not saved: " + song.path + " (" + song.title + ")");
			}
		}
	}

	void threadComplete(bool userPressedCancel) override
	{
		summary.cancelled = summary.cancelled || userPressedCancel;
		if (onDone)
		{
			onDone(summary);
		}
		delete this;
	}

private:
	PianoController& pianoController;
	Settings& settings;
	const std::vector<const Song*> songs;
	std::function<void(const Summary&)> onDone;
	Summary summary;

	// The piano loads the song (asked on the message thread); true when it reports it. A song
	// that is loaded already is not loaded again (the piano would refuse to give it while it
	// loads it again). If the piano does not report the song in 5 seconds (e.g. it was still
	// busy and dropped the request), it is asked again.
	bool LoadInPiano(const Song& song)
	{
		const String path = song.path.fromFirstOccurrenceOf("PRESET:", false, false);
		auto loaded = [this, &path]()
			{
				return pianoController.IsSongLoaded() && pianoController.GetSongName().replaceCharacter('\\', '/') == path;
			};
		if (loaded())
		{
			return true;
		}

		PianoController* controller = &pianoController;
		const String songPath = song.path;
		const uint32 start = Time::getMillisecondCounter();
		uint32 lastRequest = 0;
		bool first = true;
		while (Time::getMillisecondCounter() - start < 15000)
		{
			if (threadShouldExit())
			{
				return false;
			}
			if (first || Time::getMillisecondCounter() - lastRequest >= 5000)
			{
				if (!first)
				{
					Logger::writeToLog("Saving songs: asking the piano again to load " + song.path);
				}
				first = false;
				lastRequest = Time::getMillisecondCounter();
				MessageManager::callAsync([controller, songPath]() { controller->LoadPresetSong(songPath); });
			}
			if (loaded())
			{
				Thread::sleep(500); // the piano sends the song's settings after loading it
				return true;
			}
			Thread::sleep(100);
		}
		Logger::writeToLog("Saving songs: the piano did not load " + song.path);
		return false;
	}
};

//[/MiscUserDefs]

//==============================================================================
SceneComponent::SceneComponent (Settings& settings)
    : settings(settings)
{
    //[Constructor_pre] You can add your own custom stuff here..
    // on the iPad the tool windows are shown inside the main window, in this component
    ToolWindow::SetHost(this);
    //[/Constructor_pre]

    topbarPanel.reset (new GroupComponent ("Top Bar",
                                           TRANS("Top Bar")));
    addAndMakeVisible (topbarPanel.get());
    topbarPanel->setTextLabelPosition (Justification::centred);

    playbackPanel.reset (new Component());
    addAndMakeVisible (playbackPanel.get());
    playbackPanel->setName ("Playback Panel");

    largeContentPanel.reset (new Component());
    addAndMakeVisible (largeContentPanel.get());
    largeContentPanel->setName ("Large Content");

    muteButton.reset (new ImageButton ("Mute Button"));
    addAndMakeVisible (muteButton.get());
    muteButton->setTooltip (TRANS("Local Control on/off"));
    muteButton->setButtonText (TRANS("Mute"));
    muteButton->addListener (this);

    muteButton->setImages (false, true, true,
                           ImageCache::getFromMemory (BinaryData::buttonvolume_png, BinaryData::buttonvolume_pngSize), 1.000f, Colour (0x00000000),
                           Image(), 0.750f, Colour (0x00000000),
                           Image(), 1.000f, Colour (0x00000000));
    zoomInButton.reset (new ImageButton ("Zoom In UI Button"));
    addAndMakeVisible (zoomInButton.get());
    zoomInButton->setTooltip (TRANS("Zoom in the user interface (the score has its own zoom: Ctrl+mouse wheel)"));
    zoomInButton->setButtonText (TRANS("Mute"));
    zoomInButton->addListener (this);

    zoomInButton->setImages (false, true, true,
                             ImageCache::getFromMemory (BinaryData::buttonzoomin_png, BinaryData::buttonzoomin_pngSize), 1.000f, Colour (0x00000000),
                             Image(), 0.750f, Colour (0x00000000),
                             Image(), 1.000f, Colour (0x00000000));
    zoomOutButton.reset (new ImageButton ("Zoom Out UI Button"));
    addAndMakeVisible (zoomOutButton.get());
    zoomOutButton->setTooltip (TRANS("Zoom out the user interface (the score has its own zoom: Ctrl+mouse wheel)"));
    zoomOutButton->setButtonText (TRANS("Mute"));
    zoomOutButton->addListener (this);

    zoomOutButton->setImages (false, true, true,
                              ImageCache::getFromMemory (BinaryData::buttonzoomout_png, BinaryData::buttonzoomout_pngSize), 1.000f, Colour (0x00000000),
                              Image(), 0.750f, Colour (0x00000000),
                              Image(), 1.000f, Colour (0x00000000));
    keyboardPanel.reset (new Component());
    addAndMakeVisible (keyboardPanel.get());
    keyboardPanel->setName ("Keyboard Panel");

    keyboardButton.reset (new ImageButton ("Virtual Keyboard Button"));
    addAndMakeVisible (keyboardButton.get());
    keyboardButton->setTooltip (TRANS("Virtual Keyboard"));
    keyboardButton->setButtonText (TRANS("Virtual Keyboard"));
    keyboardButton->addListener (this);

    keyboardButton->setImages (false, true, true,
                               ImageCache::getFromMemory (BinaryData::buttonkeyboard_png, BinaryData::buttonkeyboard_pngSize), 1.000f, Colour (0x00000000),
                               Image(), 0.750f, Colour (0x00000000),
                               Image(), 1.000f, Colour (0x00000000));
    balanceButton.reset (new ImageButton ("Balance Button"));
    addAndMakeVisible (balanceButton.get());
    balanceButton->setTooltip (TRANS("Balance"));
    balanceButton->setButtonText (TRANS("Balance"));
    balanceButton->addListener (this);

    balanceButton->setImages (false, true, true,
                              ImageCache::getFromMemory (BinaryData::buttonbalance_png, BinaryData::buttonbalance_pngSize), 1.000f, Colour (0x00000000),
                              Image(), 0.750f, Colour (0x00000000),
                              Image(), 1.000f, Colour (0x00000000));
    voiceButton.reset (new TextButton ("Voice Button"));
    addAndMakeVisible (voiceButton.get());
    voiceButton->setTooltip (TRANS("Voice Selection"));
    voiceButton->setButtonText (TRANS("Voice"));
    voiceButton->addListener (this);

    scoreButton.reset (new TextButton ("Score Button"));
    addAndMakeVisible (scoreButton.get());
    scoreButton->setTooltip (TRANS("Score View"));
    scoreButton->setButtonText (TRANS("Score"));
    scoreButton->addListener (this);

    statusLabel.reset (new Label ("Status Label",
                                  TRANS("Looking for the instrument")));
    addAndMakeVisible (statusLabel.get());
    statusLabel->setFont (Font (15.00f, Font::plain).withTypefaceStyle ("Regular"));
    statusLabel->setJustificationType (Justification::centredLeft);
    statusLabel->setEditable (false, false, false);
    statusLabel->setColour (TextEditor::textColourId, Colours::black);
    statusLabel->setColour (TextEditor::backgroundColourId, Colour (0x00000000));

    statusLabel->setBounds (48, 11, 240, 24);

    mixerButton.reset (new TextButton ("Mixer Button"));
    addAndMakeVisible (mixerButton.get());
    mixerButton->setTooltip (TRANS("Channel Mixer"));
    mixerButton->setButtonText (TRANS("Mixer"));
    mixerButton->addListener (this);

    menuButton.reset (new ImageButton ("Menu Button"));
    addAndMakeVisible (menuButton.get());
    menuButton->setTooltip (TRANS("Main Menu"));
    menuButton->setButtonText (TRANS("Menu"));
    menuButton->addListener (this);

    menuButton->setImages (false, true, true,
                           ImageCache::getFromMemory (BinaryData::buttonmenu_png, BinaryData::buttonmenu_pngSize), 1.000f, Colour (0x00000000),
                           Image(), 0.750f, Colour (0x00000000),
                           Image(), 1.000f, Colour (0x00000000));
    menuButton->setBounds (8, 8, 32, 28);


    //[UserPreSize]
    topbarPanel->setColour(GroupComponent::outlineColourId, Colours::transparentBlack);
    topbarPanel->setText("");

	playbackComponent.reset(new PlaybackComponent(settings, pianoController));
	playbackComponent->onChooseSong = [this]() { showSongSelector(true); };
	// a song of the piano is played from its MIDI file when the player is switched
	pianoController.findSongFile = [this](const String& songName) { return PianoSongMidi(this->settings, songName); };
	pianoController.findPianoSong = [this](const File& file)
		{
			const File songs = this->settings.GetSongsDirectory();
			for (const Song& song : Presets::Songs())
			{
				// only the songs of the folder of the file are looked at
				if (file.getParentDirectory() == songs.getChildFile(song.folder) &&
					this->settings.GetSongMidi(song) == file)
				{
					return song.path;
				}
			}
			return String();
		};
	playbackViewport.reset(new Viewport());
	GuiHelper::KeepSlidersFromScrolling(*playbackComponent); // iPad: dragging a slider does not scroll the panel
	playbackViewport->setViewedComponent(playbackComponent.get(), false);
	playbackViewport->setScrollBarsShown(true, false);
	playbackViewport->setScrollBarThickness(GuiHelper::TouchUi() ? (int)GuiHelper::TouchScrollBarWidth : 8); // iPad: for a finger
	playbackPanel->addAndMakeVisible(playbackViewport.get());

	keyboardComponent.reset(new KeyboardComponent(settings, pianoController));
	keyboardPanel->addAndMakeVisible(keyboardComponent.get());

	voiceComponent.reset(new VoiceComponent(settings, pianoController));
	scoreComponent.reset(ScoreComponent::Create(settings, pianoController));
	mixerComponent.reset(new MixerComponent(settings, pianoController));
	largeContentPanel->addChildComponent(voiceComponent.get());
    largeContentPanel->addChildComponent(scoreComponent.get());
	largeContentPanel->addChildComponent(mixerComponent.get());
	voiceButton->getProperties().set("tab", "yes");
	scoreButton->getProperties().set("tab", "yes");
	mixerButton->getProperties().set("tab", "yes");
    keyboardButton->getProperties().set("toggle", "yes");

    KeyboardResizer* resizer = new KeyboardResizer();
    resizer->getHeightFunc = [this]() { return getKeyboardHeight(); };
    resizer->setHeightFunc = [this](int height, bool save) { setKeyboardHeight(height, save); };
    resizer->resetFunc = [this]() { setKeyboardHeight(DefaultKeyboardHeight, true); };
    keyboardResizer.reset(resizer);
    addChildComponent(keyboardResizer.get());
    //[/UserPreSize]

    setSize (850, 550);


    //[Constructor] You can add your own custom stuff here..
	songSelectorButton.reset(new TopBarButton("Song Selector Button", TopBarButton::iconSongs));
	addAndMakeVisible(songSelectorButton.get());
	songSelectorButton->setTooltip(TRANS("Song Selector"));
	songSelectorButton->onClick = [this]() { showSongSelector(); };
	songSelectorButton->setBounds(getWidth() - 360 - 32, 8, 32, 28);
	// the playlist: read from its file (not played); its songs are loaded like those of the
	// Song Selector
	playlistPlayer = std::make_unique<PlaylistPianoPlayer>(settings, pianoController);
	playlistPlayer->onLoadFile = [this](const File& file) { playbackComponent->loadSongFile(file); };
	playlist = std::make_unique<Playlist>(*playlistPlayer, settings.GetSongsDirectory(),
		settings.GetLastStateFile().getSiblingFile("Playlist.xml"));
	playlist->Load();
	playlistPlayer->onChanged = [this]() { if (playlist) playlist->Refresh(); };
	// the converter of the songs: its report is shown here when a run has ended (the
	// Playlist window may be closed by then)
	converterHost = std::make_unique<PlaylistConverterHost>(pianoController, *playlistPlayer,
		[this]() -> AudioRecorder& { return getAudioRecorder(); });
	converterHost->onShowAudioSettings = [this]() { showAudioInput(true); };
	songConverter = std::make_unique<SongConverter>(*converterHost);
	songConverter->onFinished = [this](const SongConverter::Report& report)
		{
			const String inputName = converterHost->GetInputName(); // (known while it is open)
			converterHost->Close();
			pianoController.SongAudioChanged(); // (the Audio button of the left panel)
			chooseDefaultPlaybackSource();      // (not asked during the conversion)
			if (songSelectorWindow != nullptr)
			{
				if (SongSelectorComponent* selector = songSelectorWindow->GetSelector())
				{
					selector->Refresh(); // the new recordings in the Sound column
				}
			}
			if (report.noTestSound)
			{
				PlaylistComponent::ShowInputWarning(
					TRANS("The test note of the piano has not arrived on the audio input, so the conversion has not begun.") + "\n\n" +
					TRANS("Audio input: INPUTNAME").replace("INPUTNAME", inputName) + "\n\n" +
					TRANS("Check that the audio input of the piano is chosen, and that its level is not turned down."),
					*converterHost, this);
				return;
			}
			AlertWindow::showAsync(MessageBoxOptions()
					.withIconType(MessageBoxIconType::InfoIcon)
					.withTitle(TRANS("Convert to FLAC"))
					.withMessage(PlaylistComponent::ReportText(report))
					.withButton(TRANS("OK"), 1)
					.withAssociatedComponent(this),
				nullptr);
		};
	playlistButton.reset(new TopBarButton("Playlist Button", TopBarButton::iconPlaylist));
	addAndMakeVisible(playlistButton.get());
	playlistButton->setTooltip(TRANS("Playlist (L)"));
	playlistButton->onClick = [this]() { showPlaylist(); };
	playlistButton->setBounds(getWidth() - 360 - 32, 8, 32, 28); // (placed by layoutTopBar)
	recorderButton.reset(new TopBarButton("Recorder Button", TopBarButton::iconRecord));
	addAndMakeVisible(recorderButton.get());
	recorderButton->setTooltip(TRANS("Recording"));
	recorderButton->onClick = [this]() { showRecorder(); };
	recorderButton->setBounds(getWidth() - 325 - 32, 8, 32, 28);
	accompanimentButton.reset(new TopBarButton("Accompaniment Button", TopBarButton::iconAccompaniment));
	addAndMakeVisible(accompanimentButton.get());
	accompanimentButton->setTooltip(TRANS("Accompaniment"));
	accompanimentButton->onClick = [this]() { showAccompaniment(); };
	accompanimentButton->setBounds(getWidth() - 290 - 32, 8, 32, 28);
	otsButton.reset(new TopBarButton("OTS Button", TopBarButton::iconOts));
	addAndMakeVisible(otsButton.get());
	otsButton->setTooltip(TRANS("OTS (own settings of the style)"));
	otsButton->onClick = [this]() { showOts(); };
	otsButton->setBounds(getWidth() - 255 - 32, 8, 32, 28);
	styleMixerButton.reset(new TopBarButton("Style Mixer Button", TopBarButton::iconStyleMixer));
	addAndMakeVisible(styleMixerButton.get());
	styleMixerButton->setTooltip(TRANS("Accompaniment mixer"));
	styleMixerButton->onClick = [this]() { showStyleMixer(); };
	styleMixerButton->setBounds(getWidth() - 220 - 32, 8, 32, 28);
	// right of the Balance button (a tuning fork)
	pianoRoomButton.reset(new ImageButton("Piano Room Button"));
	addAndMakeVisible(pianoRoomButton.get());
	pianoRoomButton->setTooltip(TRANS("Piano Room"));
	pianoRoomButton->setImages(false, true, true,
		ImageCache::getFromMemory(BinaryData::buttontune_png, BinaryData::buttontune_pngSize), 1.000f, Colour(0x00000000),
		Image(), 0.750f, Colour(0x00000000),
		Image(), 1.000f, Colour(0x00000000));
	pianoRoomButton->onClick = [this]() { showPianoRoom(); };
	pianoRoomButton->setBounds(getWidth() - 150 - 32, 8, 32, 28);
	if (GuiHelper::TouchUi())
	{
		// iPad: the help mode, in the place of the tooltips (the rightmost button)
		helpButton.reset(new HelpButton());
		addAndMakeVisible(helpButton.get());
		helpButton->setTooltip(TRANS("Help mode: touch a control to see what it does"));
		helpButton->onClick = [this]() { setHelpMode(helpOverlay == nullptr); };
	}
	createIconStrip();
	// the folders of the own OTS files of the styles (see OneTouchSettings)
	OneTouchSettings::CreateFolders(settings.GetLastStateFile().getSiblingFile("OTS"));
	// the keyboard shortcuts of the Accompaniment window work in every window (see
	// AccompanimentComponent::HandleShortcut)
	shortcutKeys.handler = [this](const KeyPress& key)
		{
			// L: the Playlist window
			if (!key.getModifiers().isAnyModifierKeyDown() && CharacterFunctions::toLowerCase(key.getTextCharacter()) == 'l')
			{
				togglePlaylist();
				return true;
			}
			AccompanimentComponent* content = accompanimentWindow ?
				dynamic_cast<AccompanimentComponent*>(accompanimentWindow->getContentComponent()) : nullptr;
			return content != nullptr && content->HandleShortcut(key);
		};
	scoreKeys.handler = [this](const KeyPress& key)
		{
			// not while a text is typed (e.g. a name in the main window)
			if (dynamic_cast<TextEditor*>(Component::getCurrentlyFocusedComponent()) != nullptr)
			{
				return false;
			}
			return scoreComponent != nullptr && scoreComponent->isVisible() && scoreComponent->HandleKey(key);
		};
	// the Accompaniment window (not shown) holds the OTS: OTS Link works from the start.
	// By then this component is in the main window: the shortcuts are added to that too.
	GuiHelper::CallAsync(this, [this]()
		{
			accompaniment();
			Component* mainWindow = getTopLevelComponent();
			if (mainWindow != this && shortcutMainWindow == nullptr)
			{
				addShortcutKeys(*mainWindow);
				mainWindow->addKeyListener(&scoreKeys);
				shortcutMainWindow = mainWindow;
			}
		});
	pianoConnector.startThread();
    pianoController.SetPianoConnector(&pianoConnector);
    pianoController.AddListener(this);
    midiDevice.SetSynth(&soundFontSynth);
    pianoController.SetSongAudioPlayer(&songAudioPlayer);
    pianoController.sendToMidiDevice = [this](const MidiMessage& message) { midiDevice.Send(message); };
    pianoController.sendToBuiltInSynth = [this](const MidiMessage& message) { midiDevice.SendToSynth(message); };
    pianoController.sendToPianoKeyboard = [this](const MidiMessage& message)
    	{
    		if (pianoKeyboardShared) midiDevice.Send(message); else pianoKeyboardPort.Send(message);
    	};
    midiDevice.onIncoming = [this](const MidiMessage& message) { pianoController.IncomingMidiDeviceMessage(message); };
    pianoController.onSongUploadFailed = [this]()
    	{
    		usbUploadFailed = true;
    		AlertWindow::showMessageBoxAsync(MessageBoxIconType::WarningIcon, "ConPianist",
    			TRANS("The song could not be uploaded to the piano. Playback continues with ConPianist's own player."));
    	};
    settings.addChangeListener(this);
	applySettings();
	updateSettingsState();

	switchLargePanel(scoreButton.get());

	startTimer(250);
    //[/Constructor]
}

SceneComponent::~SceneComponent()
{
    //[Destructor_pre]. You can add your own custom destruction code here..
    pianoController.RemoveListener(this); // no more notifications while it is destroyed
    settings.removeChangeListener(this);
    // an import of the factory OTS still running (the program exits, e.g. Windows is shut
    // down): it stops before it changes anything, and its window is closed
    if (importTask != nullptr)
    {
        delete importTask;
        importTask = nullptr;
        Logger::writeToLog("Exit: the import of the factory OTS was stopped");
    }
    // saving songs from the piano: stopped (the files saved so far are kept)
    if (downloadTask != nullptr)
    {
        delete downloadTask;
        downloadTask = nullptr;
        Logger::writeToLog("Exit: saving songs from the piano was stopped");
    }
    if (shortcutMainWindow != nullptr)
    {
        shortcutMainWindow->removeKeyListener(&shortcutKeys);
        shortcutMainWindow->removeKeyListener(&scoreKeys);
    }
    // the steps of the exit are logged with their time, to find a slow one
    const uint32 exitStart = Time::getMillisecondCounter();
    const auto logStep = [exitStart](const char* step)
        {
            Logger::writeToLog(String("Exit: ") + step + " (" + String(Time::getMillisecondCounter() - exitStart) + " ms)");
        };
    logStep("start");
    // A song played by the piano (network playback) would go on after the program is
    // closed: it is stopped, and the program waits (at most 2 s) until the piano confirms
    // it, because the connections are closed below.
    if (pianoController.StopPianoSongOnExit())
    {
        const uint32 start = Time::getMillisecondCounter();
        while (!pianoConnector.IsIdle() && Time::getMillisecondCounter() - start < 2000)
        {
            Thread::sleep(10);
        }
        logStep("song of the piano stopped");
    }
    recorderWindow = nullptr;
    accompanimentWindow = nullptr;
    styleMixerWindow = nullptr;
    balanceWindow = nullptr;
    pianoRoomWindow = nullptr;
    songSelectorWindow = nullptr;
    playlistWindow = nullptr;
    if (songConverter)
    {
        songConverter->onFinished = nullptr; // (no report while the window is destroyed)
        songConverter->Cancel();
    }
    songConverter = nullptr;  // (after the Playlist window, before its host)
    converterHost = nullptr;  // (before the player of the playlist and the audio devices)
    playlist = nullptr;       // (after its window, before its player)
    playlistPlayer = nullptr;
    audioInputWindow = nullptr;
    pianoController.SetSongAudioPlayer(nullptr);
    audioRecorder = nullptr; // (after its windows: closes the audio devices; the built-in synthesizer plays no more)
    if (iconPanel)
    {
        iconPanel->removeMouseListener(iconStripDragWatcher.get());
    }
    styleMixerButton = nullptr;
    accompanimentButton = nullptr;
    otsButton = nullptr;
    helpOverlay = nullptr;
    helpButton = nullptr;
    pianoRoomButton = nullptr;
    recorderButton = nullptr;
    songSelectorButton = nullptr;
    playlistButton = nullptr;
    saveLastState(); // restored at the next start
    logStep("state saved");
    // MIDI In is closed first (the output stays open), so no more notes arrive;
    // then the notes still held there or on the virtual keyboard are released
    midiDevice.SetPorts("", midiDevice.GetOutputName());
    midiDevice.onIncoming = nullptr;
    pianoController.ReleaseLive();
    pianoController.ShutdownLocalPlayer();
    pianoController.sendToPianoKeyboard = nullptr;
    logStep("players stopped");
    pianoKeyboardPort.SetPorts("", "");
    midiDevice.SetPorts("", "");
    logStep("MIDI ports closed");
    pianoConnector.SetMidiConnector(nullptr); // nothing is sent to the connectors any more
    if (rtpMidiConnector)
    {
		rtpMidiConnector->stopThread(3000);
		logStep("network connection closed");
	}
	pianoConnector.stopThread(1000);
	logStep("connections closed");
	// the piano's MIDI port (USB) is closed here, so that its time is logged: closing the
	// port of a piano switched off meanwhile may take Windows several seconds
	midiConnector = nullptr;
	localMidiConnector = nullptr;
	for (auto& device : MidiInput::getAvailableDevices())
	{
		audioDeviceManager.setMidiInputDeviceEnabled(device.identifier, false);
	}
	audioDeviceManager.setDefaultMidiOutputDevice("");
	logStep("piano MIDI port closed");

    //[/Destructor_pre]

    topbarPanel = nullptr;
    playbackPanel = nullptr;
    largeContentPanel = nullptr;
    muteButton = nullptr;
    zoomInButton = nullptr;
    zoomOutButton = nullptr;
    keyboardPanel = nullptr;
    keyboardButton = nullptr;
    balanceButton = nullptr;
    voiceButton = nullptr;
    scoreButton = nullptr;
    statusLabel = nullptr;
    mixerButton = nullptr;
    menuButton = nullptr;


    //[Destructor]. You can add your own custom destruction code here..
    logStep("windows deleted");
    // the panels are deleted here (not with the members), so that their time is logged
    playbackViewport = nullptr;
    playbackComponent = nullptr;
    logStep("playback panel deleted");
    scoreComponent = nullptr;
    logStep("score deleted");
    voiceComponent = nullptr;
    mixerComponent = nullptr;
    keyboardComponent = nullptr;
    logStep("other panels deleted");
    audioDeviceManager.closeAudioDevice();
    logStep("audio device closed");
    //[/Destructor]
}

//==============================================================================
void SceneComponent::paint (Graphics& g)
{
    //[UserPrePaint] Add your own custom painting code here..
    if (!builtInSynthAllowed && !builtInSynthStartScheduled && isShowing())
    {
        // (The first paint of the main window on the screen: now the built-in synthesizer
        // may start. The component is painted once before the window exists, too: that
        // paint does not count.)
        builtInSynthStartScheduled = true;
        Component::SafePointer<SceneComponent> safeThis (this);
        Timer::callAfterDelay (BuiltInSynthStartDelayMs, [safeThis]
        {
            if (safeThis != nullptr)
            {
                safeThis->builtInSynthAllowed = true;
                safeThis->updateBuiltInSynth();
                safeThis->updatePlaybackAvailability();
            }
        });
    }
    //[/UserPrePaint]

    g.fillAll (Colour (0xff323e44));

    {
        int x = 0, y = 43, width = getWidth() - 0, height = 1;
        Colour fillColour = Colour (0xff4e5b62);
        //[UserPaintCustomArguments] Customize the painting arguments here..
        //[/UserPaintCustomArguments]
        g.setColour (fillColour);
        g.fillRect (x, y, width, height);
    }

    //[UserPaint] Add your own custom painting code here..
    //[/UserPaint]
}

void SceneComponent::resized()
{
    //[UserPreResize] Add your own custom resize code here..
    //[/UserPreResize]

    topbarPanel->setBounds (0, -8, getWidth() - 0, 52);
    playbackPanel->setBounds (0, (-8) + 52, 290, getHeight() - 111);
    largeContentPanel->setBounds (0 + 290, (-8) + 52, getWidth() - 290, getHeight() - 111);
    muteButton->setBounds (getWidth() - 80 - 32, 8, 32, 28);
    zoomInButton->setBounds (getWidth() - 10 - 32, 8, 32, 28);
    zoomOutButton->setBounds (getWidth() - 45 - 32, 8, 32, 28);
    keyboardPanel->setBounds (0, getHeight() - 67, getWidth() - 0, 67);
    keyboardButton->setBounds (getWidth() - 115 - 32, 8, 32, 28);
    balanceButton->setBounds (getWidth() - 185 - 32, 8, 32, 28);
    voiceButton->setBounds (0 + 378, (-8) + 18, 80, 34);
    scoreButton->setBounds (0 + 298, (-8) + 18, 80, 34);
    mixerButton->setBounds (0 + 458, (-8) + 18, 80, 34);
    //[UserResized] Add your own custom resize handling here..
    if (iconStrip) // created after the first layout
    {
        layoutTopBar();
        if (helpOverlay)
        {
            helpOverlay->setBounds(getLocalBounds());
        }
    }
    // the height of the virtual keyboard can be changed by the user
    const int keyboardHeight = getKeyboardHeight();
    keyboardPanel->setBounds (0, getHeight() - keyboardHeight, getWidth(), keyboardHeight);
    const int contentHeight = getHeight() - 44 - (keyboardPanel->isVisible() ? keyboardHeight : 0);
    playbackPanel->setBounds(playbackPanel->getX(), playbackPanel->getY(), playbackPanel->getWidth(), contentHeight);
    largeContentPanel->setBounds(largeContentPanel->getX(), largeContentPanel->getY(), largeContentPanel->getWidth(), contentHeight);
    keyboardResizer->setBounds(0, keyboardPanel->getY() - GetKeyboardResizerHeight() / 2, getWidth(), GetKeyboardResizerHeight());
    keyboardResizer->setVisible(keyboardPanel->isVisible());
    keyboardResizer->toFront(false);
    ToolWindow::HostResized(); // the tool windows shown inside the main window stay in it
	// the left panel scrolls if it is lower than its controls need
	playbackViewport->setBounds(0, 0, playbackPanel->getWidth(), playbackPanel->getHeight());
	const bool scroll = playbackPanel->getHeight() < PlaybackComponent::GetMinimumHeight();
	playbackComponent->setSize(playbackPanel->getWidth() - (scroll ? playbackViewport->getScrollBarThickness() : 0),
		jmax(playbackPanel->getHeight(), PlaybackComponent::GetMinimumHeight()));
    keyboardComponent->setBounds(0, 0, keyboardPanel->getWidth(), keyboardPanel->getHeight());

	if (voiceComponent->isVisible())
	{
		voiceComponent->setBounds(0, 0, largeContentPanel->getWidth(), largeContentPanel->getHeight());
	}
	if (scoreComponent->isVisible())
	{
    	scoreComponent->setBounds(0, 0, largeContentPanel->getWidth(), largeContentPanel->getHeight());
	}
	if (mixerComponent->isVisible())
	{
		mixerComponent->setBounds(0, 0, largeContentPanel->getWidth(), largeContentPanel->getHeight());
	}
    //[/UserResized]
}

void SceneComponent::buttonClicked (Button* buttonThatWasClicked)
{
    //[UserbuttonClicked_Pre]
    if (buttonThatWasClicked->getParentComponent() == iconPanel.get() && iconPanel != nullptr && iconStripWasDragged())
    {
        return; // the strip of the top bar was dragged with the button: not a click
    }
    //[/UserbuttonClicked_Pre]

    if (buttonThatWasClicked == muteButton.get())
    {
        //[UserButtonCode_muteButton] -- add your button handler code here..
        pianoController.SetLocalControl(!pianoController.GetLocalControl());
        //[/UserButtonCode_muteButton]
    }
    else if (buttonThatWasClicked == zoomInButton.get())
    {
        //[UserButtonCode_zoomInButton] -- add your button handler code here..
        zoomUi(true);
        //[/UserButtonCode_zoomInButton]
    }
    else if (buttonThatWasClicked == zoomOutButton.get())
    {
        //[UserButtonCode_zoomOutButton] -- add your button handler code here..
        zoomUi(false);
        //[/UserButtonCode_zoomOutButton]
    }
    else if (buttonThatWasClicked == keyboardButton.get())
    {
        //[UserButtonCode_keyboardButton] -- add your button handler code here..
        toggleKeyboard();
        //[/UserButtonCode_keyboardButton]
    }
    else if (buttonThatWasClicked == balanceButton.get())
    {
        //[UserButtonCode_balanceButton] -- add your button handler code here..
		showBalance();
        //[/UserButtonCode_balanceButton]
    }
    else if (buttonThatWasClicked == voiceButton.get())
    {
        //[UserButtonCode_voiceButton] -- add your button handler code here..
		switchLargePanel(buttonThatWasClicked);
        //[/UserButtonCode_voiceButton]
    }
    else if (buttonThatWasClicked == scoreButton.get())
    {
        //[UserButtonCode_scoreButton] -- add your button handler code here..
		switchLargePanel(buttonThatWasClicked);
        //[/UserButtonCode_scoreButton]
    }
    else if (buttonThatWasClicked == mixerButton.get())
    {
        //[UserButtonCode_mixerButton] -- add your button handler code here..
		switchLargePanel(buttonThatWasClicked);
        //[/UserButtonCode_mixerButton]
    }
    else if (buttonThatWasClicked == menuButton.get())
    {
        //[UserButtonCode_menuButton] -- add your button handler code here..
        showMenu();
        //[/UserButtonCode_menuButton]
    }

    //[UserbuttonClicked_Post]
    //[/UserbuttonClicked_Post]
}



//[MiscUserCode] You can add your own definitions of your custom methods or any other code here...
void SceneComponent::PianoStateChanged(PianoController::Aspect aspect, PianoController::Channel channel)
{
	if (aspect == PianoController::apConnection || aspect == PianoController::apLocalControl)
	{
		GuiHelper::CallAsync(this, [=](){updateSettingsState();});
	}
	if (aspect == PianoController::apConnection && pianoController.IsConnected())
	{
		GuiHelper::CallAsync(this, [=]()
			{
				pianoController.Sync();
				connectedSince = Time::getCurrentTime();
				restorePianoState();
				pianoController.RestoreLiveChannels(); // Live Play channels not used in the song
				updatePlaybackAvailability();
				chooseDefaultPlaybackSource();
			});
	}
	else if (aspect == PianoController::apActive && channel == PianoController::chLeft)
	{
		GuiHelper::CallAsync(this, [=](){updateKeyboard();});
	}
	else if (aspect == PianoController::apSongLoaded)
	{
		GuiHelper::CallAsync(this, [=](){loadSongState();});
	}
	else if (aspect == PianoController::apPlaybackSource)
	{
		GuiHelper::CallAsync(this, [=]()
			{
				updateBuiltInSynth(); // (the audio output: open for the recorded sound of the songs)
				updateSettingsState();
			});
	}
	else if (aspect == PianoController::apPlayback)
	{
		// a switch back to the chosen player that waited for the end of playback; the state
		// is asked later, not here (see PianoController::NotifyChangedLater)
		GuiHelper::CallAsync(this, [=]()
			{
				if (!pianoController.GetPlaying())
				{
					chooseDefaultPlaybackSource();
				}
			});
	}
}

void SceneComponent::updateSettingsState()
{
	bool mute = !pianoController.GetLocalControl() && pianoController.IsConnected();
	muteButton->setImages(false, true, true, GuiHelper::TopBarIcon(
			mute ? BinaryData::buttonmute_png : BinaryData::buttonvolume_png,
			mute ? BinaryData::buttonmute_pngSize : BinaryData::buttonvolume_pngSize),
			1.000f, Colour (0x00000000), Image(), 0.750f, Colour (0x00000000), Image(), 1.000f, Colour (0x00000000));

	balanceButton->setEnabled(pianoController.IsConnected());
	if (pianoRoomButton)
	{
		pianoRoomButton->setEnabled(pianoController.IsConnected());
	}
	if (styleMixerButton)
	{
		styleMixerButton->setEnabled(pianoController.IsConnected());
	}
	keyboardButton->setEnabled(pianoController.IsReady());
	muteButton->setEnabled(pianoController.IsConnected());
}

void SceneComponent::showMenu()
{
	PopupMenu menu;
	menu.addSectionHeader(TRANS("INSTRUMENT"));
	if (pianoController.IsConnected())
	{
		menu.addItem(10, pianoController.GetModel() + " " + String(CharPointer_UTF8("\xe2\x80\xa2")) + " " + TRANS("Firmware") + " " + pianoController.GetVersion(), false, false);
	}
	menu.addItem(1, TRANS("Connection Settings"));
	menu.addItem(4, TRANS("Reset Connection"));
	// these two talk to the piano: grey without it
	menu.addItem(2, TRANS("Resync State from Piano"), pianoController.IsConnected());
	menu.addItem(3, TRANS("Reset Piano to Default State"), pianoController.IsConnected());
	menu.addSectionHeader(TRANS("REGISTRATION MEMORY"));
	// (usable without the piano too: the file holds the channels of the Mixer and of the
	// live play as well, hence the general name)
	menu.addItem(101, TRANS("Load State"));
	menu.addItem(102, TRANS("Save State"));
	// (the Recording, Accompaniment and OTS windows are opened by the icons of the top bar)
	menu.addSectionHeader(TRANS("TOOLS"));
	menu.addItem(401, TRANS("Import factory OTS"));
	menu.addItem(402, TRANS("MIDI and Audio Settings"));
	// saving the piano's songs (over USB, with the piano's player): the loaded song, or the
	// missing songs of a folder; the menu shows how many are missing
	const bool canDownload = canDownloadFromPiano();
	const String loadedPath = pianoController.GetSongName().replaceCharacter('\\', '/');
	PopupMenu exportMenu;
	exportMenu.addItem(403, TRANS("Save the song from the piano"), canDownload && pianoController.IsSongLoaded() &&
		loadedPath.startsWith("/SONG/") && Presets::FindSong("PRESET:" + loadedPath) != nullptr);
	std::vector<std::pair<String, String>> downloadFolders; // category, group ("": the whole category)
	{
		PopupMenu folders;
		StringArray categories;
		for (const Song& song : Presets::Songs())
		{
			categories.addIfNotAlreadyThere(song.category);
		}
		auto missing = [this](const String& category, const String& group)
			{
				int count = 0;
				for (const Song& song : Presets::Songs())
				{
					if (song.category == category && (group.isEmpty() || song.group == group) &&
						!settings.GetSongMidi(song).existsAsFile())
					{
						count++;
					}
				}
				return count;
			};
		for (const String& category : categories)
		{
			PopupMenu groups;
			StringArray names;
			for (const Song& song : Presets::Songs())
			{
				if (song.category == category)
				{
					names.addIfNotAlreadyThere(song.group);
				}
			}
			const int all = missing(category, String());
			downloadFolders.push_back({category, String()});
			groups.addItem(500 + (int)downloadFolders.size() - 1, TRANS("The whole category") + " (" +
				TRANS("missing: NUMBER").replace("NUMBER", String(all)) + ")", canDownload && all > 0);
			for (const String& group : names)
			{
				const int count = missing(category, group);
				downloadFolders.push_back({category, group});
				groups.addItem(500 + (int)downloadFolders.size() - 1, group + " (" +
					TRANS("missing: NUMBER").replace("NUMBER", String(count)) + ")", canDownload && count > 0);
			}
			folders.addSubMenu(category, groups, canDownload);
		}
		exportMenu.addSubMenu(TRANS("Save a folder from the piano"), folders, canDownload);
	}
	menu.addSubMenu(TRANS("Export"), exportMenu, pianoController.IsConnected() && !networkConnection);
	// the languages: a header of their own (in both languages in Hungarian, "NYELV /
	// LANGUAGE", so it can be found in either) that opens them in a submenu. The language
	// names are intentionally not translated: each is shown in its own language.
	PopupMenu languageMenu;
	languageMenu.addItem(201, "English", true, settings.GetEffectiveLanguage() == "en");
	languageMenu.addItem(202, "Magyar", true, settings.GetEffectiveLanguage() == "hu");
	PopupMenu::Item languageItem(TRANS("LANGUAGE"));
	languageItem.subMenu = std::make_unique<PopupMenu>(languageMenu);
	languageItem.customComponent = new HeaderSubMenuItem(TRANS("LANGUAGE"));
	menu.addItem(std::move(languageItem));
	menu.addSectionHeader(TRANS("ABOUT"));
	menu.addItem(998, TRANS("Version:") + " \t" + JUCEApplication::getInstance()->getApplicationVersion(), false, false);
	menu.addItem(999, TRANS("Homepage"));
	menu.addItem(997, TRANS("About ConPianist"));
#if JUCE_IOS
	// the iPad has no close button: the way out that asks about an unsaved recording and
	// waits for the audio to be saved, like the close button on the computer (closing the
	// program in the app switcher ends it at once)
	menu.addSeparator();
	menu.addItem(996, TRANS("Exit"));
#endif

	GuiHelper::ShowMenuAsync(menu, menuButton.get(),
		[this, downloadFolders, self = Component::SafePointer<Component>(this)](int result)
		{
			if (self == nullptr) return; // deleted meanwhile
			if (result >= 500 && result < 500 + (int)downloadFolders.size())
			{
				const auto& folder = downloadFolders[(size_t)(result - 500)];
				downloadPianoFolder(folder.first, folder.second);
				return;
			}
			switch (result)
			{
				case 1:
					ConnectionComponent::showDialog(settings);
					break;
				case 2:
					GuiHelper::CallAsync(this, [=](){pianoController.Sync();});
					break;
				case 3:
					GuiHelper::CallAsync(this, [=](){pianoController.Reset();});
					break;
				case 4:
					resetConnection();
					break;
				case 101:
					loadState();
					break;
				case 102:
					saveState();
					break;
				case 201:
				case 202:
					changeLanguage(result == 202 ? "hu" : "en");
					break;
				case 401:
					importFactoryOts();
					break;
				case 402:
					showAudioInput();
					break;
				case 403:
					downloadPianoSong();
					break;

				case 997:
					showAbout();
					break;
				case 996:
					JUCEApplication::getInstance()->systemRequestedQuit();
					break;
				case 999:
					URL("https://github.com/Viktor318/conpianist").launchInDefaultBrowser();
					break;
			}
		});
}

void SceneComponent::timerCallback()
{
	checkConnection();
}

void SceneComponent::checkConnection()
{
	if (!midiConnector->IsConnected())
	{
		pianoController.Disconnect();
	}

	Time curTime = Time::getCurrentTime();

	// the MIDI device may be started later (e.g. loopMIDI): try to open it every 2 s
	if (++midiDeviceRefreshCounter % 8 == 0)
	{
		midiDevice.Refresh();
		updatePianoKeyboardPort(false); // the piano may be switched on or plugged in later
		checkUsbPortAppeared();
	}
	updatePlaybackAvailability();
	checkPianoAvailability(curTime);
	restoreSongInPiano(curTime);

	if (pianoController.IsConnected())
	{
		searchSince = Time(); // (the next search begins when the connection is lost)
	}
	if (!pianoController.IsConnected())
	{
		String prefix = midiConnector->IsConnected() ? TRANS("Connecting to the instrument") : TRANS("Looking for the instrument");
		// the time of the search is counted anew when the piano's port appears or disappears
		// (plugged in: "Connecting..." is shown again while the piano is being connected)
		const bool portThere = networkConnection || midiConnector->IsConnected();
		if (searchSince.toMilliseconds() == 0 || portThere != searchPortThere)
		{
			searchPortThere = portThere;
			searchSince = curTime;
		}
		String status = statusLabel->getText();
		if (pianoController.IsMidiDevicePlayback())
		{
			// playing on the MIDI device; the piano is still looked for in the background
			status = midiDeviceStatus();
		}
		else if ((curTime - searchSince).inMilliseconds() >= (portThere ? PianoUnavailableMs : PianoUnavailableNoPortMs))
		{
			// not found for a while: said plainly, without the running dots (see PianoUnavailableMs)
			status = TRANS("The piano is not available");
		}
		else if (status.startsWith(prefix) && status.length() < prefix.length() + 10)
		{
			status += ".";
		}
		else
		{
			status = prefix;
		}
		statusLabel->setText(status, NotificationType::dontSendNotification);
		statusLabel->setColour(Label::textColourId, Colours::white);

		if (midiConnector->IsConnected() && pianoConnector.QueueSize() == 0)
		{
			pianoController.Connect();
		}

		if ((pianoConnector.GetAttempt() > 2 && (curTime - pianoConnector.GetStallTime()).inSeconds() > ResetStalledInterval) ||
			(curTime - lastResetTime).inSeconds() > ResetConnectingInterval)
		{
			resetMidiConnector();
		}
	}
	else if (pianoConnector.GetAttempt() > 2 && (curTime - pianoConnector.GetStallTime()).inSeconds() > ResetStalledInterval)
	{
		resetMidiConnector();
	}
	else
	{
		int queueSize = pianoConnector.QueueSize();
		if (queueSize > 0)
		{
			String status = statusLabel->getText();
			int pos = status.indexOf(".");
			int numDots = pos == -1 ? 0 : status.length() - pos;
			numDots = numDots < 10 ? numDots + 1 : 0;
			status = TRANS("Exchanging NUMBER messages").replace("NUMBER", String(queueSize)) + String::repeatedString(".", numDots);
			statusLabel->setText(status, NotificationType::dontSendNotification);
		}
		else
		{
			// with MIDI device playback the device is shown (the piano is connected too)
			statusLabel->setText(pianoController.IsMidiDevicePlayback() ?
				midiDeviceStatus() :
				networkConnection ? TRANS("Connected (Network)") : TRANS("Connected (USB)"),
				NotificationType::dontSendNotification);
		}
		bool stalled = queueSize > 0 && pianoConnector.GetAttempt() > 1 &&
			(curTime - pianoConnector.GetStallTime()).inSeconds() > IndicateStalledInterval;
		statusLabel->setColour(Label::textColourId, stalled ? Colours::red : Colours::white);
	}
}

void SceneComponent::applySettings()
{
	if (currentPianoIp != settings.pianoIp ||
		currentMidiPort != settings.midiPort ||
		currentConnectionMode != settings.connectionMode ||
		!midiConnector)
	{
		resetMidiConnector();
		currentPianoIp = settings.pianoIp;
		currentMidiPort = settings.midiPort;
		currentConnectionMode = settings.connectionMode;
		updatePlaybackSource();
	}

	if (currentMidiIn2 != settings.midiIn2 || currentMidiOut != settings.midiOut || currentSoundFont != settings.soundFont ||
		currentAudioSource != settings.audioSource)
	{
		currentMidiIn2 = settings.midiIn2;
		currentMidiOut = settings.midiOut;
		currentSoundFont = settings.soundFont;
		currentAudioSource = settings.audioSource;
		midiDevice.SetPorts(settings.midiIn2, settings.midiOut);
		updateBuiltInSynth();
		updatePlaybackAvailability();
	}

	// the port may change with the piano's port or the MIDI Out; Live Play setting
	updatePianoKeyboardPort(false);

	float scale = settings.zoomUi;
	scale = std::min(std::max(scale, 0.25f), 4.0f);
	scale = round(scale * 20) / 20;
	Desktop::getInstance().setGlobalScaleFactor(scale);

#if JUCE_ANDROID || JUCE_IOS
	if (getParentComponent())
	{
		Rectangle<int> r = Desktop::getInstance().getDisplays().getMainDisplay().userArea;
		Component* win = (DocumentWindow*)getParentComponent();
		win->setBounds(r.getX(), r.getY(), r.getWidth(), r.getHeight());
	}
#endif

	updateKeyboard();
}

void SceneComponent::resetMidiConnector()
{
	Logger::writeToLog(midiConnector ? "Reset Midi-Connector" : "Init Midi-Connector");

	pianoController.Disconnect();
	pianoConnector.ClearQueue();

	// Nothing is sent to the old connector any more (a message being sent is waited
	// for), then the old connector is stopped and deleted, and only then is the new
	// one created: the two never run at the same time.
	// The RTP thread is stopped before its listener is cleared, so it cannot be passing
	// on received messages meanwhile.
	pianoConnector.SetMidiConnector(nullptr);
	if (rtpMidiConnector)
	{
		rtpMidiConnector->stopThread(3000);
	}
	if (midiConnector)
	{
		midiConnector->SetListener(nullptr);
	}
	midiConnector = nullptr;
	rtpMidiConnector.reset();
	localMidiConnector.reset();

	// USB comes first, if it is allowed and the piano's port is there; the network is used
	// if it is allowed and there is no USB; otherwise there is no connection (a USB
	// connector without a port: the piano is not available until its port appears)
	const String port = settings.connectionMode != Settings::cmNetworkOnly ? findAvailablePianoPort() : String();
	const bool useNetwork = port.isEmpty() && settings.connectionMode != Settings::cmUsbOnly;
	usbPort = useNetwork ? String() : port;
	networkConnection = useNetwork;
	Logger::writeToLog("Connection (" + Settings::ConnectionModeName(settings.connectionMode) + "): " +
		(useNetwork ? "network, " + settings.pianoIp :
		port.isNotEmpty() ? "USB, " + port :
		"none, the piano's MIDI port " + (settings.midiPort.isEmpty() ? String("(automatic)") : settings.midiPort) +
		" is not available"));

	pianoController.SetRemoteIp(settings.pianoIp);
	pianoController.SetUsbConnection(!useNetwork);

	if (useNetwork)
	{
		rtpMidiConnector = std::make_unique<RtpMidiConnector>(settings.pianoIp, settings.rtpLogging);
		midiConnector = rtpMidiConnector.get();
		pianoConnector.SetMidiConnector(midiConnector);
		rtpMidiConnector->startThread();
	}
	else
	{
		// the ports of the system, for finding the piano's ports on a new system (e.g. the iPad)
		StringArray inputs, outputs;
		for (auto& device : MidiInput::getAvailableDevices()) inputs.add(device.name);
		for (auto& device : MidiOutput::getAvailableDevices()) outputs.add(device.name);
		Logger::writeToLog("MIDI port: " + port + "; inputs: " + inputs.joinIntoString(", ") +
			"; outputs: " + outputs.joinIntoString(", "));

		// The ports are closed first and opened again: after the USB cable was unplugged
		// and plugged in again, the device usually has the same identifier, and JUCE would
		// keep the old (no longer working) port open instead of opening it again.
		for (auto& device : MidiInput::getAvailableDevices())
		{
			audioDeviceManager.setMidiInputDeviceEnabled(device.identifier, false);
		}
		audioDeviceManager.setDefaultMidiOutputDevice("");

		// only the input with the same name as the output is used (the piano has one of
		// each; a general MIDI device may have no input)
		for (auto& device : MidiInput::getAvailableDevices())
		{
			audioDeviceManager.setMidiInputDeviceEnabled(device.identifier, port.isNotEmpty() && device.name == port);
		}
		String outputId;
		for (auto& device : MidiOutput::getAvailableDevices())
		{
			if (port.isNotEmpty() && device.name == port)
			{
				outputId = device.identifier;
			}
		}
		audioDeviceManager.setDefaultMidiOutputDevice(outputId);
		localMidiConnector = std::make_unique<LocalMidiConnector>(&audioDeviceManager);
		midiConnector = localMidiConnector.get();
		pianoConnector.SetMidiConnector(midiConnector);
	}

	// opened again too (after unplugging the USB cable the old port does not work)
	updatePianoKeyboardPort(true);

	lastResetTime = Time::getCurrentTime();
}

// The piano's second MIDI port, next to its first one (the USB port in use). Its name
// depends on the system and the driver, e.g. "CSP-170" and "CSP-170-2", "CSP-170-1" and
// "CSP-170-2", "CSP-170" and "MIDIOUT2 (CSP-170)", on the iPad "CSP-170 1 port" and
// "CSP-170 2 port": the name of the first port without its number ("CSP-170"), followed
// or enclosed by the number 2.
String SceneComponent::findPianoKeyboardPort() const
{
	const String port = usbPort;
	if (port == "")
	{
		return String(); // network or no connection: no second port
	}

	String base = port;
	if (base.startsWith("MIDIOUT1 (") || base.startsWith("MIDIIN1 ("))
	{
		base = base.fromFirstOccurrenceOf("(", false, false).upToLastOccurrenceOf(")", false, false);
	}
	else if (base.endsWith("-1") || base.endsWith(" 1"))
	{
		base = base.dropLastCharacters(2);
	}
	else if (base.endsWithIgnoreCase(" 1 port"))
	{
		base = base.dropLastCharacters(7);
	}
	base = base.trim();

	for (auto& device : MidiOutput::getAvailableDevices())
	{
		const String name = device.name;
		if (name == port || !name.contains(base))
		{
			continue;
		}
		// what remains without the base name must be the number 2 (with separators)
		const String rest = name.replace(base, "").removeCharacters(" -_()[]:#");
		if (rest == "2" || rest.equalsIgnoreCase("MIDIOUT2") || rest.equalsIgnoreCase("Port2") ||
			rest.equalsIgnoreCase("2port"))
		{
			return name;
		}
	}
	return String();
}

// Opens the piano's second port (again, if "reopen") and tells the piano controller
// whether Live Play can sound on the piano's own keyboard parts.
void SceneComponent::updatePianoKeyboardPort(bool reopen)
{
	const String name = findPianoKeyboardPort();
	const bool shared = name.isNotEmpty() && name == settings.midiOut;
	pianoKeyboardShared = shared;

	const String portName = shared ? String() : name;
	if (portName != pianoKeyboardPortName || reopen)
	{
		pianoKeyboardPortName = portName;
		pianoKeyboardPort.SetPorts("", "");
		pianoKeyboardPort.SetPorts("", portName);
	}
	else if (portName.isNotEmpty())
	{
		pianoKeyboardPort.Refresh();
	}

	const bool available = name.isNotEmpty() &&
		(shared ? midiDevice.IsOutputOpen() : pianoKeyboardPort.IsOutputOpen());
	if (available != pianoController.IsLivePianoKeyboardAvailable() || reopen)
	{
		Logger::writeToLog("Piano keyboard port: " + (name.isEmpty() ? String("not found (piano port: ") +
			usbPort + ")" : name + (available ? " available" : " cannot be opened")));
	}
	pianoController.SetLivePianoKeyboard(settings.livePlayOnPiano, available);
}

// Decides which player plays the songs, after the start and after the connection
// settings were changed. The piano's own player is preferred, because only it supports
// Stream Lights and Guide; the song is uploaded to it over USB or the network.
void SceneComponent::updatePlaybackSource()
{
	usbUploadFailed = false;
	pianoMissing = false;

	updatePlaybackAvailability();
	chooseDefaultPlaybackSource();
}

// Menu "Reset Connection": opens the piano's connection (USB or network, see
// resetMidiConnector) and the MIDI device's ports (MIDI Out, MIDI In) again and checks
// again which outputs are available.
void SceneComponent::resetConnection()
{
	Logger::writeToLog("Reset connection");

	resetMidiConnector();

	// a port of a device that was unplugged and plugged in again does not work any more
	midiDevice.SetPorts("", "");
	midiDevice.SetPorts(settings.midiIn2, settings.midiOut);
	midiDevice.Refresh();
	updateBuiltInSynth();

	usbUploadFailed = false;
	pianoMissing = false;

	lastAvailability = -1;
	updatePlaybackAvailability();
}

// The built-in synthesizer is in use while it is the MIDI Out: its SoundFont is loaded (on
// a thread of its own: the MIDI device becomes available when it is loaded, see
// updatePlaybackAvailability) and the audio output is open. On the iPad the audio output
// is open with any MIDI Out, silent: a program that plays no sound is stopped by the
// system in the background, and nothing would be sent to the synthesizer app in front.
void SceneComponent::updateBuiltInSynth()
{
	if (!builtInSynthAllowed)
	{
		return; // (at the start: after the main window has been painted, see paint)
	}
	const bool synth = settings.midiOut == MidiDeviceConnector::BuiltInSynthOutput;
#if JUCE_IOS
	const bool output = settings.midiOut.isNotEmpty();
#else
	const bool output = synth;
#endif
	if (synth)
	{
		soundFontSynth.LoadInBackground(settings.GetSoundFontFile(), settings.GetBuiltInSoundFont());
	}
	// The recorded sound of the songs needs the audio output too; the synthesizer sounds
	// with it (the Live Play on the Mixer channels, a song without a recording).
	const bool audioFile = pianoController.GetPlaybackSource() == PianoController::psAudioFile;
	if (output || audioFile || audioRecorder)
	{
		songAudioPlayer.SetNext(audioFile && output ? &soundFontSynth : nullptr);
		getAudioRecorder().SetOutputPlayer(audioFile ? (AudioIODeviceCallback*)&songAudioPlayer : output ? &soundFontSynth : nullptr);
		// the audio recording takes the sound of the synthesizer if that was chosen in the
		// Audio tab of the MIDI and Audio Settings (only while the synthesizer is the MIDI Out)
		getAudioRecorder().SetSynthSource(settings.SynthIsAudioSource() ? &soundFontSynth : nullptr);
	}
#if !JUCE_IOS
	// Desktop: the synthesizer can be chosen without its SoundFont being there (a build
	// without the Resources folder) or without an audio output; said once for each problem.
	String problem;
	if (synth && !settings.GetSoundFontFile().existsAsFile() && !settings.GetBuiltInSoundFont().existsAsFile())
	{
		problem = TRANS("The SoundFont of the built-in synthesizer was not found:") + "\n" + settings.GetBuiltInSoundFont().getFullPathName();
	}
	else if (synth && !getAudioRecorder().IsOutputOpen())
	{
		problem = TRANS("The built-in synthesizer has no audio output: the default audio device of the system could not be opened.");
	}
	if (problem != builtInSynthProblem)
	{
		builtInSynthProblem = problem;
		if (problem.isNotEmpty())
		{
			Logger::writeToLog("Built-in synthesizer: " + problem.replace("\n", " "));
			AlertWindow::showMessageBoxAsync(MessageBoxIconType::WarningIcon, "ConPianist", problem);
		}
	}
#endif
}

// The status of the playback on the MIDI device. iPad: the name of the device is not
// shown (it is seen in the MIDI and Audio Settings).
String SceneComponent::midiDeviceStatus()
{
	if (pianoController.GetPlaybackSource() == PianoController::psAudioFile)
	{
		return TRANS("Audio file instead of MIDI"); // the recorded sound of the song
	}
	return GuiHelper::TouchUi() ? TRANS("Output: MIDI Out") :
		TRANS("MIDI device: NAME").replace("NAME", MidiDeviceConnector::GetDisplayName(midiDevice.GetOutputName()));
}

// Which players can be chosen now.
void SceneComponent::updatePlaybackAvailability()
{
	const bool connected = pianoController.IsConnected();
	const bool usb = connected && !networkConnection;
	// the piano's own player: the song is uploaded over the network, or over USB
	const bool network = connected && (networkConnection || !usbUploadFailed);
	const bool device = midiDevice.IsOutputOpen();
	const int availability = (network ? 1 : 0) + (usb ? 2 : 0) + (device ? 4 : 0);
	if (availability != lastAvailability)
	{
		lastAvailability = availability;
		pianoController.SetPlaybackAvailability(network, usb, device);
		chooseDefaultPlaybackSource();
	}
}

// The player chosen by the user (saved in the settings, also used at the next start).
PianoController::PlaybackSource SceneComponent::getPreferredPlaybackSource() const
{
	return settings.playbackSource == "usb" ? PianoController::psLocal :
		settings.playbackSource == "device" ? PianoController::psMidiDevice :
		settings.playbackSource == "audio" ? PianoController::psAudioFile :
		PianoController::psPiano;
}

// Chooses the player, whenever the available players change: the one chosen by the
// user, if it is available; otherwise another one, until the chosen one is available
// again. With the piano: its own player (network) or ConPianist's own player (USB);
// without the piano the MIDI device is chosen a few seconds later (see
// checkPianoAvailability).
void SceneComponent::chooseDefaultPlaybackSource()
{
	const PianoController::PlaybackSource preferred = getPreferredPlaybackSource();
	const bool network = pianoController.IsNetworkPlaybackAvailable();
	const bool usb = pianoController.IsLocalPlaybackAvailable();

	if (pianoController.IsSourceHeld())
	{
		return; // Convert to FLAC has chosen the player: asked again when it has ended
	}

	PianoController::PlaybackSource source;
	if (preferred == PianoController::psMidiDevice && pianoController.IsMidiDevicePlaybackAvailable())
	{
		source = PianoController::psMidiDevice;
	}
	else if (preferred == PianoController::psAudioFile && (!pianoController.IsSongLoaded() || pianoController.SongHasAudio()))
	{
		// (needs neither the piano nor a MIDI device; without a song: the song of the last
		// state is loaded, and the player is chosen for it, see PianoController::LoadSong)
		source = PianoController::psAudioFile;
	}
	else if (preferred == PianoController::psAudioFile)
	{
		// the loaded song has no recording: the best player available for it, until a song
		// with a recording is loaded
		source = pianoController.GetAudioFallbackSource();
		if (source == PianoController::psAudioFile)
		{
			return;
		}
	}
	else if (!pianoController.IsConnected())
	{
		return;
	}
	else if (preferred == PianoController::psLocal && usb)
	{
		source = PianoController::psLocal;
	}
	else if (network)
	{
		source = PianoController::psPiano;
	}
	else if (usb)
	{
		source = PianoController::psLocal;
	}
	else
	{
		return;
	}

	const PianoController::PlaybackSource current = pianoController.GetPlaybackSource();
	const bool currentAvailable = current == PianoController::psPiano ? network :
		current == PianoController::psLocal ? usb :
		current == PianoController::psAudioFile ? true : pianoController.IsMidiDevicePlaybackAvailable();
	if (source != current && currentAvailable && pianoController.GetPlaying())
	{
		// the player works: it is not switched during playback, only when it stops
		return;
	}

	if (source != current)
	{
		pianoController.SetPlaybackSource(source, source != preferred);
	}

	if (source != PianoController::psPiano)
	{
		loadLastSong();
	}
}

// If the piano is not available (switched off, not connected) for a few seconds, the
// songs are played on the MIDI device (MIDI Out). When the piano is available again,
// its player is used again, unless the user has chosen the MIDI device.
void SceneComponent::checkPianoAvailability(Time curTime)
{
	if (pianoController.IsConnected())
	{
		pianoMissing = false;
		return;
	}

	if (!pianoMissing)
	{
		pianoMissing = true;
		pianoMissingSince = curTime;
	}

	const int delay = networkConnection ? PianoMissingDelayNetworkMs :
		midiConnector != nullptr && midiConnector->IsConnected() ? PianoMissingDelayUsbMs : PianoMissingDelayUsbNoPortMs;
	if ((curTime - pianoMissingSince).inMilliseconds() < delay || pianoController.IsMidiDevicePlayback())
	{
		return;
	}

	if (midiDevice.IsOutputOpen())
	{
		Logger::writeToLog("Piano not available, playing on MIDI device " + MidiDeviceConnector::GetDisplayName(midiDevice.GetOutputName()));
		pianoController.SetPlaybackSource(PianoController::psMidiDevice, true);
		loadLastSong();
		updateSettingsState();
	}
	else if (!noMidiOutMessageShown && !soundFontSynth.IsLoading()) // (the built-in synthesizer: when its SoundFont is loaded)
	{
		noMidiOutMessageShown = true;
		AlertWindow::showMessageBoxAsync(MessageBoxIconType::InfoIcon, "ConPianist",
			TRANS("The piano is not available, and the MIDI Out (NAME) cannot be opened either. Choose another MIDI Out in the MIDI and Audio Settings.")
				.replace("NAME", MidiDeviceConnector::GetDisplayName(settings.midiOut)));
	}
}

// The chosen port, if it is there; with "(automatic)" the first port of a piano (see
// MidiDeviceConnector::FindPianoPort).
String SceneComponent::findAvailablePianoPort() const
{
	return MidiDeviceConnector::FindPianoPort(settings.midiPort);
}

// Called every 2 seconds: if USB is allowed but not in use (network, or no connection),
// the connection is set up again as soon as the piano's port is there.
void SceneComponent::checkUsbPortAppeared()
{
	if (settings.connectionMode == Settings::cmNetworkOnly || usbPort.isNotEmpty())
	{
		return;
	}
	const String port = findAvailablePianoPort();
	if (port.isNotEmpty())
	{
		Logger::writeToLog("The piano's MIDI port " + port + " is available: connecting over USB");
		resetConnection();
		updatePlaybackSource();
	}
}

// The path of one of the piano's own songs ("/SONG/Popular/Pop/Pop01.S000.mid"; the piano
// reports it with the separator of the system), or empty for a file.
static String PianoSongPath(const String& songName)
{
	const String path = songName.replaceCharacter('\\', '/');
	return path.startsWith("/SONG/") ? path : String();
}

// Two song names are the same song: the same song of the piano or the same file.
// (On Windows "\SONG\..." would count as an absolute path, so the piano's songs come first.)
static bool IsSameSong(const String& a, const String& b)
{
	if (PianoSongPath(a).isNotEmpty() || PianoSongPath(b).isNotEmpty())
	{
		return PianoSongPath(a) == PianoSongPath(b);
	}
	return File::isAbsolutePath(a) && File::isAbsolutePath(b) && File(a) == File(b);
}

// The MIDI file of one of the piano's own songs in its folder (for playback via USB or
// MIDI device, see Settings::GetSongMidi), or a non-existing file.
static File PianoSongMidi(const Settings& settings, const String& songName)
{
	const String path = PianoSongPath(songName);
	const Song* song = path.isNotEmpty() ? Presets::FindSong("PRESET:" + path) : nullptr;
	return song != nullptr ? settings.GetSongMidi(*song) : File();
}

// With ConPianist's own player the song is not kept by the piano, so the last song
// is loaded again: at the start the song of the last state (restored with its
// settings, see loadSongState), later the last loaded song (with its registration memory).
void SceneComponent::loadLastSong()
{
	if (!pianoController.IsLocalPlayback() || pianoController.IsSongLoaded())
	{
		return;
	}

	String song = songStateRestored ? String() : getLastStateSong();
	if (song.isEmpty())
	{
		song = settings.lastSong;
	}
	if (PianoSongPath(song).isNotEmpty())
	{
		// one of the piano's own songs: its MIDI file in its folder, as the Load button of
		// the Song Selector loads it; nothing if it has none
		const File midi = PianoSongMidi(settings, song);
		if (!midi.existsAsFile())
		{
			songStateRestored = true;
			return;
		}
		song = midi.getFullPathName();
	}

	if (File::isAbsolutePath(song) && File(song).existsAsFile())
	{
		pianoController.LoadSong(File(song));
	}
	else
	{
		songStateRestored = true; // nothing to restore
	}
}

// The song saved in the last state (full path), or empty.
String SceneComponent::getLastStateSong() const
{
	const File file = settings.GetLastStateFile();
	return file.existsAsFile() ? RegistrationMemory::GetSongName(file) : String();
}

// Restores the piano's own settings of the last state (voices, balance, Piano Room,
// accompaniment), once, when the piano is connected for the first time.
void SceneComponent::restorePianoState()
{
	if (pianoStateRestored)
	{
		return;
	}
	pianoStateRestored = true;

	const File file = settings.GetLastStateFile();
	if (file.existsAsFile())
	{
		Logger::writeToLog("Restoring the piano settings of the last state");
		RegistrationMemory::Options opts;
		opts.songname = false;
		opts.mixer = false;
		opts.playback = false;
		opts.settings = false;
		opts.key = false; // at the start the key of the settings file is used
		RegistrationMemory regmem(pianoController, settings, opts, file);
		regmem.Load();
	}
}

// Restores the settings of the song of the last state (Mixer, Playback panel, position).
// The song starts at its own tempo, in its own key, with its own channels for the hands
// and with all its parts on: those are set for practising, not for the next start (as the
// piano's own player does, see resetSongSettings).
void SceneComponent::restoreSongState()
{
	const File file = settings.GetLastStateFile();
	if (file.existsAsFile())
	{
		Logger::writeToLog("Restoring the song settings of the last state");
		RegistrationMemory::Options opts;
		opts.songname = false;
		opts.voices = false;
		opts.balance = false;
		opts.pianoroom = false;
		opts.settings = false;
		opts.style = false;
		opts.practice = false;
		RegistrationMemory regmem(pianoController, settings, opts, file);
		regmem.Load();
	}
}

// The settings of the loaded song from the beginning: its own tempo and volume, no
// transposition, no A-B loop, all parts on. (The Mixer channels are set by the song.)
void SceneComponent::resetSongSettings()
{
	Logger::writeToLog("The song of the piano starts with its own settings");
	pianoController.ResetTempo();
	pianoController.ResetVolume(PianoController::chMidiMaster);
	pianoController.SetTranspose(0);
	pianoController.ResetLoop();
	for (PianoController::Part part : {PianoController::paRight, PianoController::paLeft, PianoController::paBacking})
	{
		pianoController.SetPart(part, true);
	}
}

// With the piano's own player, the song of the last state is loaded into the piano at the
// start, unless the piano still has it. This is done after the piano's state was read.
void SceneComponent::restoreSongInPiano(Time curTime)
{
	if (songStateRestored || songRestoreRequested || !pianoController.IsConnected() ||
		pianoController.IsLocalPlayback() ||
		pianoConnector.QueueSize() > 0 || (curTime - connectedSince).inMilliseconds() < 1500)
	{
		return;
	}
	songRestoreRequested = true;

	// a file, or one of the piano's own songs (loaded by its path, see the Song Selector)
	const String song = getLastStateSong();
	const String pianoSong = PianoSongPath(song);
	if (pianoSong.isEmpty() && (!File::isAbsolutePath(song) || !File(song).existsAsFile()))
	{
		songStateRestored = true; // nothing to restore
		return;
	}

	// one of the piano's own songs is always loaded again, as with the Load button of the
	// Song Selector, whatever the piano has now; its settings: see loadSongState
	if (pianoSong.isNotEmpty())
	{
		Logger::writeToLog("Loading the piano's song of the last state");
		if (!pianoController.LoadPresetSong("PRESET:" + pianoSong))
		{
			songStateRestored = true;
		}
		return;
	}

	const String loaded = pianoController.IsSongLoaded() ? pianoController.GetSongName() : String();
	if (IsSameSong(loaded, song))
	{
		// the piano still has the song
		songStateRestored = true;
		restoreSongState();
		return;
	}

	Logger::writeToLog("Loading the song of the last state");
	pianoController.LoadSong(File(song)); // its settings: see loadSongState
}

// Saves the current state, restored at the next start. Parts that were not known in
// this session (the piano was not connected, the song was not loaded yet) are kept
// from the previously saved state.
void SceneComponent::saveLastState()
{
	const File file = settings.GetLastStateFile();
	RegistrationMemory regmem(pianoController, settings, {}, file);
	std::unique_ptr<XmlElement> state = regmem.CreateXml();

	std::unique_ptr<XmlElement> previous = file.existsAsFile() ? XmlDocument::parse(file) : nullptr;
	if (previous)
	{
		auto keep = [](XmlElement& parent, const XmlElement* previousParent, const String& name)
			{
				if (XmlElement* el = parent.getChildByName(name))
				{
					parent.removeChildElement(el, true);
				}
				if (const XmlElement* old = previousParent ? previousParent->getChildByName(name) : nullptr)
				{
					parent.addChildElement(new XmlElement(*old));
				}
			};
		XmlElement* channels = state->getChildByName("Channels");
		if (!channels)
		{
			channels = state->createNewChildElement("Channels");
		}
		const XmlElement* previousChannels = previous->getChildByName("Channels");

		if (!pianoStateRestored)
		{
			keep(*state, previous.get(), "Voices");
			keep(*state, previous.get(), "PianoRoom");
			keep(*state, previous.get(), "Style");
			for (const char* name : {"Main", "Left", "Layer", "Mic", "AuxIn"})
			{
				keep(*channels, previousChannels, name);
			}
		}
		// A recording listened back in the Recording window (a temporary file) is not the
		// song of the last state: the song loaded before it is kept, with its settings.
		const bool temporarySong = Settings::IsTemporaryFile(pianoController.GetSongName());
		if (!songStateRestored || temporarySong)
		{
			keep(*state, previous.get(), "Song");
			keep(*state, previous.get(), "Playback");
			keep(*channels, previousChannels, "MidiMaster");
			for (int i = 1; i <= 16; i++)
			{
				keep(*channels, previousChannels, "Midi" + String(i));
			}
		}
		if (!pianoStateRestored && !songStateRestored)
		{
			// the Live Play channels were not restored in this session either
			keep(*state, previous.get(), "LiveOctaves");
			keep(*state, previous.get(), "LiveChannels");
		}
	}

	file.getParentDirectory().createDirectory();
	if (!state->writeTo(file))
	{
		Logger::writeToLog("Cannot save the last state: " + file.getFullPathName());
	}
}

// Saves the state a little later (after a song was loaded and its settings applied),
// so that it is not lost if the program does not end normally.
void SceneComponent::scheduleLastStateSave()
{
	Component::SafePointer<SceneComponent> self(this);
	Timer::callAfterDelay(3000, [self]()
		{
			if (self != nullptr)
			{
				self->saveLastState();
			}
		});
}

void SceneComponent::zoomUi(bool zoomIn)
{
	float scale = Desktop::getInstance().getGlobalScaleFactor();
	scale += zoomIn ? + 0.05 : -0.05;
	scale = std::min(std::max(scale, 0.25f), 4.0f);
	scale = round(scale * 20) / 20;

	settings.zoomUi = scale;
	settings.Save();
}

void SceneComponent::toggleKeyboard()
{
	if (keyboardPanel->isVisible() && voiceComponent->isVisible() &&
		pianoController.GetActive(PianoController::chLeft))
	{
		keyboardManuallyHidden = true;
	}

	settings.keyboardVisible = !keyboardPanel->isVisible();
	settings.Save();
}

void SceneComponent::updateKeyboard()
{
	keyboardButton->setToggleState(settings.keyboardVisible, NotificationType::dontSendNotification);
	bool keyboardMustBeShown = settings.keyboardVisible ||
		(voiceComponent->isVisible() && pianoController.GetActive(PianoController::chLeft) && !keyboardManuallyHidden);
	if (keyboardPanel->isVisible() != keyboardMustBeShown ||
		keyboardComponent->GetSplitMode() != voiceComponent->isVisible())
	{
		keyboardComponent->SetSplitMode(voiceComponent->isVisible());
		keyboardPanel->setVisible(keyboardMustBeShown);
		keyboardButton->setToggleState(keyboardPanel->isVisible(), NotificationType::dontSendNotification);
		resized();
    }
}

// The keyboard can be made higher only as long as the keys can grow with it, i.e. the
// whole 88-key keyboard still fits into the width of the window (the keys keep their
// proportions, see KeyboardComponent::resized), and at most up to half of the window.
// It cannot be lower than the default height.
int SceneComponent::getMaxKeyboardHeight() const
{
	const int DefaultKeyWidth = 16; // as in KeyboardComponent
	const int NumWhiteKeys = 52;
	const int fullWidthHeight = DefaultKeyboardHeight * getWidth() / (DefaultKeyWidth * NumWhiteKeys);
	int maxHeight = std::min(fullWidthHeight, getHeight() / 2);
	if (GuiHelper::TouchUi())
	{
		// iPad: and only as high as the whole left panel still fits above it (it does not
		// have to be scrolled); 44: the top bar
		maxHeight = std::min(maxHeight, getHeight() - 44 - PlaybackComponent::GetMinimumHeight());
	}
	return std::max(DefaultKeyboardHeight, maxHeight);
}

// The top bar after its buttons were created: the image buttons get their icons in the
// common size, and the buttons between the tabs and the zoom buttons move into the strip.
void SceneComponent::createIconStrip()
{
	const auto setIcon = [](ImageButton& button, const void* data, int size)
		{
			button.setImages(false, true, true, GuiHelper::TopBarIcon(data, size), 1.000f, Colour(0x00000000),
				Image(), 0.750f, Colour(0x00000000), Image(), 1.000f, Colour(0x00000000));
		};
	if (GuiHelper::TouchUi())
	{
		// (the tooltips of the zoom buttons tell how the score is zoomed)
		zoomInButton->setTooltip(TRANS("Zoom in the user interface (the score has its own zoom: pinch it with two fingers)"));
		zoomOutButton->setTooltip(TRANS("Zoom out the user interface (the score has its own zoom: pinch it with two fingers)"));
	}
	setIcon(*menuButton, BinaryData::buttonmenu_png, BinaryData::buttonmenu_pngSize);
	setIcon(*zoomInButton, BinaryData::buttonzoomin_png, BinaryData::buttonzoomin_pngSize);
	setIcon(*zoomOutButton, BinaryData::buttonzoomout_png, BinaryData::buttonzoomout_pngSize);
	setIcon(*muteButton, BinaryData::buttonvolume_png, BinaryData::buttonvolume_pngSize);
	setIcon(*keyboardButton, BinaryData::buttonkeyboard_png, BinaryData::buttonkeyboard_pngSize);
	setIcon(*balanceButton, BinaryData::buttonbalance_png, BinaryData::buttonbalance_pngSize);
	setIcon(*pianoRoomButton, BinaryData::buttontune_png, BinaryData::buttontune_pngSize);

	IconStripViewport* strip = new IconStripViewport();
	iconStrip.reset(strip);
	iconPanel.reset(new Component());
	addAndMakeVisible(iconStrip.get());
	// (the buttons are moved from the top bar into the panel of the strip, in their order)
	for (Button* button : {(Button*)songSelectorButton.get(), (Button*)playlistButton.get(), (Button*)recorderButton.get(),
		(Button*)accompanimentButton.get(),
		(Button*)otsButton.get(), (Button*)styleMixerButton.get(), (Button*)balanceButton.get(), (Button*)pianoRoomButton.get(),
		(Button*)keyboardButton.get(), (Button*)muteButton.get()})
	{
		iconPanel->addAndMakeVisible(button);
		// the buttons with a click function (the others are handled in buttonClicked)
		if (button->onClick)
		{
			const std::function<void()> click = button->onClick;
			button->onClick = [this, click]()
				{
					if (!iconStripWasDragged())
					{
						click();
					}
				};
		}
	}
	iconStrip->setViewedComponent(iconPanel.get(), false);
	iconStripDragWatcher.reset(new IconStripDragWatcher(*iconStrip, iconStripDownX));
	iconPanel->addMouseListener(iconStripDragWatcher.get(), true);

	iconScrollLeft.reset(new IconStripArrow(true));
	iconScrollRight.reset(new IconStripArrow(false));
	addChildComponent(iconScrollLeft.get());
	addChildComponent(iconScrollRight.get());
	const int step = GuiHelper::TopBarButtonSize() + GuiHelper::TopBarButtonGap;
	iconScrollLeft->onClick = [this, step]() { iconStrip->setViewPosition(iconStrip->getViewPositionX() - step, 0); };
	iconScrollRight->onClick = [this, step]() { iconStrip->setViewPosition(iconStrip->getViewPositionX() + step, 0); };
	strip->onScroll = [this]() { updateIconStripArrows(); };

	layoutTopBar();
}

// The buttons of the top bar: squares of the same size (GuiHelper::TopBarButtonSize) in
// the middle of the height of the bar. From the right: the "?" button (iPad), the zoom
// buttons, then the strip, which ends at the tabs.
void SceneComponent::layoutTopBar()
{
	const int size = GuiHelper::TopBarButtonSize();
	const int gap = GuiHelper::TopBarButtonGap;
	const int barHeight = 44; // the part of the top bar that is seen
	const int y = (barHeight - size) / 2;
	const int margin = GuiHelper::TouchUi() ? 8 : 10;

	menuButton->setBounds(margin - 2, y, size, size);
	statusLabel->setBounds(menuButton->getRight() + 8, 11, 290 - (menuButton->getRight() + 8) - 2, 24);

	int x = getWidth() - margin;
	for (Button* button : {helpButton.get(), (Button*)zoomInButton.get(), (Button*)zoomOutButton.get()})
	{
		if (button != nullptr)
		{
			x -= size;
			button->setBounds(x, y, size, size);
			x -= gap;
		}
	}

	const int count = iconPanel->getNumChildComponents();
	const int contentWidth = count * (size + gap) - gap;
	const int stripLeft = mixerButton->getRight() + 8;
	const int stripWidth = jmax(0, jmin(contentWidth, x - stripLeft));
	iconPanel->setSize(contentWidth, barHeight);
	for (int i = 0; i < count; i++)
	{
		iconPanel->getChildComponent(i)->setBounds(i * (size + gap), y, size, size);
	}
	iconStrip->setBounds(x - stripWidth, 0, stripWidth, barHeight);
	iconScrollLeft->setBounds(iconStrip->getX(), y, 14, size);
	iconScrollRight->setBounds(iconStrip->getRight() - 14, y, 14, size);
	updateIconStripArrows();
}

void SceneComponent::updateIconStripArrows()
{
	if (iconStrip == nullptr || iconScrollLeft == nullptr)
	{
		return;
	}
	const int position = iconStrip->getViewPositionX();
	const int hidden = iconPanel->getWidth() - iconStrip->getWidth();
	iconScrollLeft->setVisible(hidden > 0 && position > 0);
	iconScrollRight->setVisible(hidden > 0 && position < hidden);
	iconScrollLeft->toFront(false);
	iconScrollRight->toFront(false);
}

bool SceneComponent::iconStripWasDragged() const
{
	return iconStrip != nullptr && std::abs(iconStrip->getViewPositionX() - iconStripDownX) > 3;
}

void SceneComponent::setHelpMode(bool on)
{
	if (helpButton == nullptr)
	{
		return;
	}
	helpButton->setToggleState(on, dontSendNotification);
	if (on && helpOverlay == nullptr)
	{
		helpOverlay.reset(new HelpOverlay(*this, *helpButton));
		addAndMakeVisible(helpOverlay.get());
		helpOverlay->setBounds(getLocalBounds());
		helpOverlay->toFront(false); // above the tool windows shown in the main window
	}
	else if (!on)
	{
		helpOverlay = nullptr;
	}
}

int SceneComponent::getKeyboardHeight() const
{
	return jlimit(DefaultKeyboardHeight, getMaxKeyboardHeight(), settings.keyboardHeight);
}

void SceneComponent::setKeyboardHeight(int height, bool save)
{
	height = jlimit(DefaultKeyboardHeight, getMaxKeyboardHeight(), height);
	if (height != settings.keyboardHeight)
	{
		settings.keyboardHeight = height;
		resized();
	}
	if (save)
	{
		settings.Save();
	}
}

void SceneComponent::switchLargePanel(Button* button)
{
	voiceComponent->setVisible(button == voiceButton.get());
	scoreComponent->setVisible(button == scoreButton.get());
	mixerComponent->setVisible(button == mixerButton.get());

	voiceButton->setToggleState(button == voiceButton.get(), NotificationType::dontSendNotification);
	scoreButton->setToggleState(button == scoreButton.get(), NotificationType::dontSendNotification);
	mixerButton->setToggleState(button == mixerButton.get(), NotificationType::dontSendNotification);

	resized();
	updateKeyboard();
}

void SceneComponent::saveState()
{
	// Offered next to the loaded song if it is a MIDI file (then it is loaded with the song
	// next time), otherwise in the folder of the piano states. (A song of the piano has no
	// file: its name, e.g. "\SONG\...", is not a path; it was taken as one on the desktop.)
	String initialLocation = settings.memoryDirectory + File::getSeparatorString() + "Untitled.conmem";
	const String songname = pianoController.GetSongName();
	if (File::isAbsolutePath(songname) && File(songname).existsAsFile())
	{
		initialLocation = File(songname).withFileExtension(".conmem").getFullPathName();
	}

	GuiHelper::ShowFileSaveDialogAsync(TRANS("Please select the name for registration memory file..."),
		initialLocation, "*.conmem",
		[this, self = Component::SafePointer<Component>(this)](const URL& url)
		{
			if (self == nullptr) return; // deleted meanwhile
			settings.memoryDirectory = url.getLocalFile().getParentDirectory().getFullPathName();
			settings.Save();
			GuiHelper::CallAsync(this, [=](){
				// generate access token on sandboxed platforms (iOS)
				std::unique_ptr<OutputStream> outp(url.createOutputStream());
				outp.reset();

				RegistrationMemory::Options opts;
				RegistrationMemory regmem(pianoController, settings, opts, url.getLocalFile());
				if (!regmem.Save())
				{
					Logger::writeToLog("Cannot save the registration memory: " + url.getLocalFile().getFullPathName());
					AlertWindow::showMessageBoxAsync(MessageBoxIconType::WarningIcon, "ConPianist",
						TRANS("The registration memory could not be saved:") + "\n" + url.getLocalFile().getFullPathName());
				}
			});
		});
}

void SceneComponent::loadState()
{
	GuiHelper::ShowFileOpenDialogAsync(TRANS("Please select the registration memory file to load..."),
		settings.memoryDirectory, "*.conmem",
		[this, self = Component::SafePointer<Component>(this)](const URL& url)
		{
			if (self == nullptr) return; // deleted meanwhile
			settings.memoryDirectory = url.getLocalFile().getParentDirectory().getFullPathName();
			settings.Save();
			GuiHelper::CallAsync(this, [=](){
				// generate access token on sandboxed platforms (iOS)
				std::unique_ptr<InputStream> inp(url.createInputStream(false));

				RegistrationMemory regmem(pianoController, settings, {}, url.getLocalFile());
				regmem.Load();
			});
    	});
}

// Main menu "About ConPianist": the purpose and the main functions of the program,
// its authors and license, in the language of the user interface.
void SceneComponent::showAbout()
{
	const String version = JUCEApplication::getInstance()->getApplicationVersion();
	const String text = settings.GetEffectiveLanguage() == "hu" ?
		String(CharPointer_UTF8(
		"Vez\xc3\xa9" "rl\xc5\x91" "program Yamaha Clavinova CSP digit\xc3\xa1" "lis zongor\xc3\xa1" "khoz (fejlesztve \xc3\xa9" "s tesztelve: CSP-170), a Yamaha Smart Pianist alkalmaz\xc3\xa1" "s alternat\xc3\xad" "v\xc3\xa1" "ja Windowsra \xc3\xa9" "s iPadre.\n"
		"\n"
		"MIRE J\xc3\x93" "?\n"
		"A zongora hangsz\xc3\xad" "neinek, kever\xc5\x91" "j\xc3\xa9" "nek \xc3\xa9" "s Piano Room be\xc3\xa1" "ll\xc3\xad" "t\xc3\xa1" "sainak kezel\xc3\xa9" "se; MIDI-dalok lej\xc3\xa1" "tsz\xc3\xa1" "sa kott\xc3\xa1" "val, gyakorl\xc3\xa1" "shoz (sz\xc3\xb3" "lamok, temp\xc3\xb3" ", transzpon\xc3\xa1" "l\xc3\xa1" "s, ism\xc3\xa9" "tl\xc3\xa9" "s); k\xc3\xad" "s\xc3\xa9" "ret \xc3\xa9" "s OTS; MIDI- \xc3\xa9" "s hangfelv\xc3\xa9" "tel.\n"
		"\n"
		"KAPCSOLAT\n"
		"USB-n (ez az els\xc5\x91" "dleges) vagy h\xc3\xa1" "l\xc3\xb3" "zaton. A program zongora n\xc3\xa9" "lk\xc3\xbc" "l is haszn\xc3\xa1" "lhat\xc3\xb3" ".\n"
		"\n"
		"LEJ\xc3\x81" "TSZ\xc3\x81" "S\n"
		"\xe2\x80\x93" " A zongora lej\xc3\xa1" "tsz\xc3\xb3" "ja: a dal a zongor\xc3\xa1" "ban sz\xc3\xb3" "l (Stream Lights, Seg\xc3\xa9" "d).\n"
		"\xe2\x80\x93" " Saj\xc3\xa1" "t lej\xc3\xa1" "tsz\xc3\xb3" " a zongor\xc3\xa1" "n: a ConPianist j\xc3\xa1" "tssza a dalt a zongora hangjain.\n"
		"\xe2\x80\x93" " Saj\xc3\xa1" "t lej\xc3\xa1" "tsz\xc3\xb3" " MIDI-eszk\xc3\xb6" "z\xc3\xb6" "n: a dal a MIDI Outon sz\xc3\xb3" "l, zongora n\xc3\xa9" "lk\xc3\xbc" "l is.\n"
		"\xe2\x80\x93 Audio: a dal zongor\xc3\xa1r\xc3\xb3l felvett hangja sz\xc3\xb3l, zongora n\xc3\xa9lk\xc3\xbcl is (felv\xc3\xa9tel: Lej\xc3\xa1tsz\xc3\xa1si lista).\n"
		"Kotta: MusicXML, \xc3\xa9" "s PDF \xc3\xbc" "temk\xc3\xb6" "vet\xc3\xa9" "ssel.\n"
		"\n"
		"BE\xc3\x89" "P\xc3\x8d" "TETT SZINTETIZ\xc3\x81" "TOR\n"
		"Az alap\xc3\xa9" "rtelmezett MIDI Out: SoundFont hangk\xc3\xa9" "szlettel sz\xc3\xb3" "laltatja meg a dalokat, a zongora XG-dalait is. Saj\xc3\xa1" "t hangk\xc3\xa9" "szlet is bet\xc3\xb6" "lthet\xc5\x91" ".\n"
		"\n"
		"\xc3\x89" "L\xc5\x90" " J\xc3\x81" "T\xc3\x89" "K\n"
		"A virtu\xc3\xa1" "lis billenty\xc5\xb1" "zet \xc3\xa9" "s a MIDI In a zongora saj\xc3\xa1" "t hangj\xc3\xa1" "n vagy a Kever\xc5\x91" " csatorn\xc3\xa1" "in sz\xc3\xb3" "l.\n"
		"\n"
		"K\xc3\x89" "SZ\xc3\x8d" "T\xc5\x90" "K\n"
		"Eredeti program: Andrey Prygunkov (hugbug/conpianist)\n"
		"Fork \xc3\xa9" "s tov\xc3\xa1" "bbfejleszt\xc3\xa9" "s: Viktor Oszk\xc3\xb3" " (Viktor318/conpianist)\n"
		"\n"
		"LICENC\n"
		"GNU General Public License v3. Felhaszn\xc3\xa1" "lt k\xc3\xb6" "nyvt\xc3\xa1" "rak: JUCE, Lomse, Arduino AppleMIDI Library, PDFium, TinySoundFont2. Be\xc3\xa9" "p\xc3\xad" "tett hangk\xc3\xa9" "szlet: GeneralUser GS (S. Christian Collins).")) :
		String(CharPointer_UTF8(
		"Control app for Yamaha Clavinova CSP digital pianos (developed and tested with the CSP-170), an alternative to Yamaha's Smart Pianist app for Windows and iPad.\n"
		"\n"
		"WHAT IS IT FOR?\n"
		"Managing the piano's voices, mixer and Piano Room settings; playing MIDI songs with scores for practice (parts, tempo, transpose, loop); accompaniment and OTS; MIDI and audio recording.\n"
		"\n"
		"CONNECTION\n"
		"Via USB (preferred) or the network. The program can be used without the piano, too.\n"
		"\n"
		"PLAYBACK\n"
		"- The piano's player: the song is played inside the piano (Stream Lights, Guide).\n"
		"- Own player on the piano: ConPianist plays the song with the piano's voices.\n"
		"- Own player on a MIDI device: the song is played on the MIDI Out, even without the piano.\n"
		"- Audio: the song's sound recorded from the piano is played, even without the piano (recording: Playlist).\n"
		"Scores: MusicXML, and PDF with bar following.\n"
		"\n"
		"BUILT-IN SYNTHESIZER\n"
		"The default MIDI Out: it plays the songs with a SoundFont, the piano's XG songs included. Your own SoundFont can be loaded, too.\n"
		"\n"
		"LIVE PLAY\n"
		"The virtual keyboard and MIDI In sound with the piano's own voices or on the Mixer channels.\n"
		"\n"
		"AUTHORS\n"
		"Original program: Andrey Prygunkov (hugbug/conpianist)\n"
		"Fork and further development: Viktor Oszk\xc3\xb3" " (Viktor318/conpianist)\n"
		"\n"
		"LICENSE\n"
		"GNU General Public License v3. Libraries used: JUCE, Lomse, Arduino AppleMIDI Library, PDFium, TinySoundFont2. Bundled SoundFont: GeneralUser GS (S. Christian Collins)."));
	AlertWindow::showMessageBoxAsync(MessageBoxIconType::NoIcon, "ConPianist " + version, text);
}

// The Recording window is not modal: it stays open (on top) while the program is used.
void SceneComponent::showRecorder()
{
	if (!recorderWindow)
	{
		recorderWindow = std::make_unique<RecorderWindow>(settings, pianoController, getAudioRecorder());
		addShortcutKeys(*recorderWindow);
		if (!recorderWindow->RestorePosition())
		{
			recorderWindow->centreAroundComponent(this, recorderWindow->getWidth(), recorderWindow->getHeight());
		}
	}
	recorderWindow->setVisible(true);
	recorderWindow->setMinimised(false); // opened from the menu while it is minimised
	recorderWindow->toFront(true);
}

// The Accompaniment window is not modal either; its keyboard shortcuts work in every
// window of the program, also while it is hidden.
AccompanimentComponent* SceneComponent::accompaniment()
{
	if (!accompanimentWindow)
	{
		accompanimentWindow = std::make_unique<AccompanimentWindow>(settings, pianoController);
		addShortcutKeys(*accompanimentWindow);
		if (AccompanimentComponent* content = dynamic_cast<AccompanimentComponent*>(accompanimentWindow->getContentComponent()))
		{
			content->SetWindowShortcuts(&shortcutKeys); // for its OTS window
		}
		if (!accompanimentWindow->RestorePosition())
		{
			accompanimentWindow->centreAroundComponent(this, accompanimentWindow->getWidth(), accompanimentWindow->getHeight());
		}
	}
	return dynamic_cast<AccompanimentComponent*>(accompanimentWindow->getContentComponent());
}

void SceneComponent::showAccompaniment()
{
	accompaniment();
	accompanimentWindow->setVisible(true);
	accompanimentWindow->setMinimised(false); // opened from the menu while it is minimised
	accompanimentWindow->toFront(true);
	if (Component* content = accompanimentWindow->getContentComponent())
	{
		content->grabKeyboardFocus();
	}
}

// The OTS window belongs to the Accompaniment window (it shows the own settings of its
// style): that one is created first if needed, but it is not shown.
void SceneComponent::showOts()
{
	if (AccompanimentComponent* content = accompaniment())
	{
		content->ShowOts();
	}
}

// Songs can be saved from the piano over USB, with the piano's own player.
bool SceneComponent::canDownloadFromPiano()
{
	return pianoController.IsConnected() && !networkConnection && !pianoController.IsLocalPlayback() &&
		downloadTask == nullptr;
}

void SceneComponent::downloadPianoSong()
{
	const String songPath = pianoController.GetSongName().replaceCharacter('\\', '/');
	const Song* song = songPath.startsWith("/SONG/") ? Presets::FindSong("PRESET:" + songPath) : nullptr;
	if (song == nullptr)
	{
		return;
	}

	MemoryBlock data;
	const SysExSongDownloader::Result result = pianoController.DownloadPianoSong(data);
	const SysExSongDownloader& downloader = pianoController.GetSongDownloader();
	if (result != SysExSongDownloader::Result::Success)
	{
		String text;
		if (result == SysExSongDownloader::Result::Rejected)
		{
			text = TRANS("The piano did not give the song (result code CODE).")
				.replace("CODE", String(downloader.GetResultCode()));
			if (downloader.IsProtected())
			{
				text += " " + TRANS("The piano marks it as protected.");
			}
		}
		else if (result == SysExSongDownloader::Result::NoAnswer)
		{
			text = TRANS("The piano did not answer the request.");
		}
		else
		{
			text = TRANS("The piano stopped answering during the transfer.");
		}
		AlertWindow::showMessageBoxAsync(MessageBoxIconType::WarningIcon, "ConPianist", text);
		return;
	}

	// an existing file (e.g. an original MIDI file) is replaced only if confirmed
	const File existing = settings.GetSongMidi(*song);
	if (existing.existsAsFile())
	{
		AlertWindow::showAsync(MessageBoxOptions()
				.withIconType(MessageBoxIconType::QuestionIcon)
				.withTitle("ConPianist")
				.withMessage(TRANS("The file already exists: FILE. Replace it?").replace("FILE", existing.getFullPathName()))
				.withButton(TRANS("Replace"), 1)
				.withButton(TRANS("Cancel"), 0)
				.withAssociatedComponent(this),
			[this, existing, data, self = Component::SafePointer<Component>(this)](int button)
			{
				if (self != nullptr && button == 1)
				{
					writeDownloadedSong(existing, data);
				}
			});
		return;
	}
	writeDownloadedSong(settings.GetNewSongMidi(*song), data);
}

void SceneComponent::writeDownloadedSong(const File& file, const MemoryBlock& data)
{
	if (file.getParentDirectory().createDirectory() && file.replaceWithData(data.getData(), data.getSize()))
	{
		Logger::writeToLog("Song from the piano saved: " + file.getFullPathName());
		if (songSelectorWindow)
		{
			if (SongSelectorComponent* selector = songSelectorWindow->GetSelector())
			{
				selector->Refresh();
			}
		}
		AlertWindow::showMessageBoxAsync(MessageBoxIconType::InfoIcon, "ConPianist",
			TRANS("The song was saved: FILE (SIZE bytes).")
				.replace("FILE", file.getFullPathName()).replace("SIZE", String((int64)data.getSize())));
	}
	else
	{
		AlertWindow::showMessageBoxAsync(MessageBoxIconType::WarningIcon, "ConPianist",
			TRANS("The file could not be saved: FILE").replace("FILE", file.getFullPathName()));
	}
}

// The missing songs of a folder (group) or a whole category of the piano; the existing
// files are kept. Afterwards the song loaded before is loaded again.
void SceneComponent::downloadPianoFolder(const String& category, const String& group)
{
	if (!canDownloadFromPiano())
	{
		return;
	}
	std::vector<const Song*> songs;
	int existing = 0;
	for (const Song& song : Presets::Songs())
	{
		if (song.category == category && (group.isEmpty() || song.group == group))
		{
			if (settings.GetSongMidi(song).existsAsFile())
			{
				existing++;
			}
			else
			{
				songs.push_back(&song);
			}
		}
	}
	if (songs.empty())
	{
		return;
	}
	Logger::writeToLog("Saving songs from the piano: " + category + (group.isEmpty() ? String() : " / " + group) +
		", " + String((int)songs.size()) + " missing, " + String(existing) + " already there");

	const String previousSong = pianoController.IsSongLoaded() ? pianoController.GetSongName() : String();
	auto* task = new SongDownloadTask(pianoController, settings, songs, this,
		[this, existing, previousSong, self = Component::SafePointer<Component>(this)](const SongDownloadTask::Summary& summary)
		{
			if (self == nullptr)
			{
				return;
			}
			downloadTask = nullptr; // it deletes itself

			// the song loaded before: one of the piano's songs, or an uploaded file
			const String path = previousSong.replaceCharacter('\\', '/');
			if (path.startsWith("/SONG/"))
			{
				pianoController.LoadPresetSong("PRESET:" + path);
			}
			else if (previousSong.isNotEmpty() && File::isAbsolutePath(previousSong) && File(previousSong).existsAsFile())
			{
				pianoController.LoadSong(File(previousSong));
			}

			if (songSelectorWindow)
			{
				if (SongSelectorComponent* selector = songSelectorWindow->GetSelector())
				{
					selector->Refresh();
				}
			}

			String text = TRANS("Saved: SAVED songs, failed: FAILED, already there: EXISTING.")
				.replace("SAVED", String(summary.saved)).replace("FAILED", String(summary.failed))
				.replace("EXISTING", String(existing));
			if (summary.cancelled)
			{
				text += " " + TRANS("The saving was stopped.");
			}
			if (summary.failed > 0)
			{
				text += " " + TRANS("The songs that were not saved are listed in the log.");
			}
			AlertWindow::showMessageBoxAsync(summary.failed > 0 ? MessageBoxIconType::WarningIcon : MessageBoxIconType::InfoIcon,
				"ConPianist", text);
		});
	downloadTask = task;
	task->launchThread();
}

void SceneComponent::importFactoryOts()
{
	AlertWindow::showAsync(MessageBoxOptions()
			.withIconType(MessageBoxIconType::QuestionIcon)
			.withTitle(TRANS("Import factory OTS"))
			.withMessage(TRANS("The factory OTS are read again from the style files. The previous factory OTS are replaced, the own OTS do not change. Continue?"))
			.withButton(TRANS("Yes"), 1)
			.withButton(TRANS("Cancel"), 0)
			.withAssociatedComponent(this),
		[this, self = Component::SafePointer<Component>(this)](int button)
		{
			if (self != nullptr && button == 1)
			{
				runFactoryOtsImport();
			}
		});
}

void SceneComponent::runFactoryOtsImport()
{
	AccompanimentComponent* content = accompaniment();
	if (content == nullptr)
	{
		return;
	}
	const File stylesFolder = settings.GetLastStateFile().getSiblingFile("Styles");
	auto* task = new FactoryOtsImportTask(stylesFolder, content->GetOts().GetFactoryFolder(), this,
		[this, stylesFolder, self = Component::SafePointer<Component>(this)](const FactoryOts::Result& result)
		{
			if (self != nullptr)
			{
				importTask = nullptr; // it deletes itself
				factoryOtsImported(result, stylesFolder);
			}
		});
	importTask = task;
	task->launchThread();
}

void SceneComponent::factoryOtsImported(const FactoryOts::Result& result, const File& stylesFolder)
{
	String message;
	if (!result.sourcesFound)
	{
		Logger::writeToLog("Factory OTS: no style files in " + stylesFolder.getFullPathName());
		message = TRANS("No style files were found. Copy them into the folders CVP-809, CVP-709, Genos, PSR-SX900, PSR-SX700, PSR-SX600, PSR-S970 and PSR-S950 of this folder: FOLDER")
			.replace("FOLDER", stylesFolder.getFullPathName());
	}
	else
	{
		Logger::writeToLog("Factory OTS: " + String(result.styles) + " styles, " + String(result.settings) +
			" settings read, " + String(result.skipped) + " left out, " + String(result.missing) +
			" styles without a style file, " + String(result.failed) + " not written" +
			(result.replaced ? "" : ", the previous factory OTS are kept"));
		for (const String& line : result.details)
		{
			Logger::writeToLog("Factory OTS: " + line);
		}
		if (AccompanimentComponent* content = accompaniment())
		{
			content->GetOts().ReloadFactory();
		}
		if (!result.replaced && result.styles == 0)
		{
			// nothing read or written (e.g. an empty folder of a model)
			message = TRANS("No factory OTS could be read or written: the previous ones are kept.");
		}
		else if (!result.replaced)
		{
			message = TRANS("The factory OTS could not be replaced (a file may be open in another program).");
		}
		else
		{
			message = TRANS("Read: STYLES styles, SETTINGS factory OTS.").replace("STYLES", String(result.styles))
					.replace("SETTINGS", String(result.settings));
		}
		if (result.skipped > 0)
		{
			message << "\n" << TRANS("Left for a later version: NUMBER OTS (a voice is not on the CSP-170).")
				.replace("NUMBER", String(result.skipped));
		}
		message << "\n" << TRANS("The details are in the log file.");
	}
	AlertWindow::showAsync(MessageBoxOptions()
			.withIconType(MessageBoxIconType::InfoIcon)
			.withTitle(TRANS("Import factory OTS"))
			.withMessage(message)
			.withButton("OK", 0)
			.withAssociatedComponent(this),
		nullptr);
}

// The Song Selector stays open after a song is loaded; it can be minimised to see the score.
// When it is made, it shows the loaded song (see SongSelectorComponent).
void SceneComponent::showSongSelector(bool showSong)
{
	if (!songSelectorWindow)
	{
		songSelectorWindow = std::make_unique<SongSelectorWindow>(settings, pianoController);
		addShortcutKeys(*songSelectorWindow);
		if (!songSelectorWindow->RestoreBounds())
		{
			songSelectorWindow->centreAroundComponent(this, songSelectorWindow->getWidth(), songSelectorWindow->getHeight());
		}
		if (SongSelectorComponent* selector = songSelectorWindow->GetSelector())
		{
			selector->onLoadFile = [this](const File& file) { playbackComponent->loadSongFile(file); };
			selector->onOpenFile = [this]() { playbackComponent->chooseSongFile(); };
			selector->onAddToPlaylist = [this](const std::vector<Playlist::Item>& items, bool play)
				{
					const int first = playlist->Add(items);
					if (play)
					{
						showPlaylist();
						playlist->PlayFrom(first);
					}
				};
		}
	}
	else if (SongSelectorComponent* selector = songSelectorWindow->GetSelector())
	{
		selector->Refresh(); // files may have been added to the folders meanwhile
		if (showSong)
		{
			selector->ShowCurrentSong();
		}
	}
	songSelectorWindow->setVisible(true);
	songSelectorWindow->setMinimised(false);
	songSelectorWindow->toFront(true);
}

// The Playlist window: the playlist itself belongs to the main window (see playlist).
void SceneComponent::showPlaylist()
{
	if (!playlistWindow)
	{
		playlistWindow = std::make_unique<PlaylistWindow>(settings, *playlist, *songConverter, *converterHost);
		addShortcutKeys(*playlistWindow);
		if (!playlistWindow->RestoreBounds())
		{
			playlistWindow->centreAroundComponent(this, playlistWindow->getWidth(), playlistWindow->getHeight());
		}
	}
	else
	{
		playlist->Refresh(); // (a file of a song may have been added or removed meanwhile)
	}
	playlistWindow->setVisible(true);
	playlistWindow->setMinimised(false);
	playlistWindow->toFront(true);
}

void SceneComponent::togglePlaylist()
{
	if (playlistWindow && playlistWindow->isVisible() && !playlistWindow->isMinimised())
	{
		playlistWindow->closeButtonPressed();
	}
	else
	{
		showPlaylist();
	}
}

void SceneComponent::showStyleMixer()
{
	if (!styleMixerWindow)
	{
		styleMixerWindow = std::make_unique<StyleMixerWindow>(settings, pianoController);
		addShortcutKeys(*styleMixerWindow);
		if (!styleMixerWindow->RestorePosition())
		{
			styleMixerWindow->centreAroundComponent(this, styleMixerWindow->getWidth(), styleMixerWindow->getHeight());
		}
	}
	styleMixerWindow->setVisible(true);
	styleMixerWindow->setMinimised(false); // opened again while it is minimised
	styleMixerWindow->toFront(true);
}

// The MIDI and Audio Settings window (Main menu, Tools): the MIDI In, the MIDI Out and the
// SoundFont, and the audio input for the audio recording. Not modal, like the other
// windows; its audio device is open only while its Audio tab is shown.
void SceneComponent::showAudioInput(bool audioTab)
{
	if (!audioInputWindow)
	{
		audioInputWindow = std::make_unique<MidiAudioSettingsWindow>(settings, getAudioRecorder());
		addShortcutKeys(*audioInputWindow);
		if (!audioInputWindow->RestorePosition())
		{
			audioInputWindow->centreAroundComponent(this, audioInputWindow->getWidth(), audioInputWindow->getHeight());
		}
	}
	if (audioTab)
	{
		audioInputWindow->ShowAudioTab();
	}
	audioInputWindow->setVisible(true);
	audioInputWindow->setMinimised(false); // opened again while it is minimised
	audioInputWindow->toFront(true);
}

// The Piano Room window is not modal: it can stay open while playing. It is opened by
// its button in the top bar.
void SceneComponent::showPianoRoom()
{
	if (!pianoRoomWindow)
	{
		pianoRoomWindow = std::make_unique<PianoRoomWindow>(settings, pianoController);
		addShortcutKeys(*pianoRoomWindow);
		if (!pianoRoomWindow->RestorePosition())
		{
			pianoRoomWindow->centreAroundComponent(this, pianoRoomWindow->getWidth(), pianoRoomWindow->getHeight());
		}
	}
	pianoRoomWindow->setVisible(true);
	pianoRoomWindow->setMinimised(false); // opened again while it is minimised
	pianoRoomWindow->toFront(true);
}

void SceneComponent::showBalance()
{
	if (!balanceWindow)
	{
		balanceWindow = std::make_unique<BalanceWindow>(settings, pianoController);
		addShortcutKeys(*balanceWindow);
		if (!balanceWindow->RestorePosition())
		{
			balanceWindow->centreAroundComponent(this, balanceWindow->getWidth(), balanceWindow->getHeight());
		}
	}
	balanceWindow->setVisible(true);
	balanceWindow->setMinimised(false); // opened again while it is minimised
	balanceWindow->toFront(true);
}

AudioRecorder& SceneComponent::getAudioRecorder()
{
	if (!audioRecorder)
	{
		audioRecorder = std::make_unique<AudioRecorder>(settings);
	}
	return *audioRecorder;
}

void SceneComponent::requestExit()
{
	Logger::writeToLog("Exit requested");
	// The audio of a recording is being saved: the saving is not broken off (the audio
	// would be lost), the program exits when it is done.
	if (recorderWindow && recorderWindow->GetRecorderComponent().IsSavingAudio())
	{
		showRecorder();
		recorderWindow->GetRecorderComponent().QuitAfterAudioSave();
		return;
	}
	// (the audio counts too: it can be unsaved while the MIDI recording is saved)
	const bool unsavedAudio = recorderWindow && recorderWindow->GetRecorderComponent().HasUnsavedAudio();
	if (!pianoController.GetRecorder().IsUnsaved() && !unsavedAudio)
	{
		JUCEApplication::quit();
		return;
	}

	AlertWindow::showAsync(MessageBoxOptions()
			.withIconType(MessageBoxIconType::WarningIcon)
			.withTitle("ConPianist")
			.withMessage(TRANS("There is a recording that has not been saved. Exit without saving it?"))
			.withButton(TRANS("Exit"), 1)
			.withButton(TRANS("Cancel"), 0)
			.withAssociatedComponent(this),
		[this, self = Component::SafePointer<Component>(this)](int result)
		{
			if (self == nullptr)
			{
				return;
			}
			if (result == 1)
			{
				JUCEApplication::quit();
			}
			else
			{
				showRecorder(); // to save it
			}
		});
}

void SceneComponent::changeLanguage(const String& language)
{
	if (language == settings.GetEffectiveLanguage())
	{
		return;
	}

	settings.language = language;
	settings.Save();

	// The UI texts are translated when the components are created, so the new
	// language takes effect on the next start. The message is shown in both
	// languages, because the user may not understand the current one.
	AlertWindow::showMessageBoxAsync(MessageBoxIconType::InfoIcon, "ConPianist",
		String(CharPointer_UTF8("The new language will be applied after restarting ConPianist.\n\nAz \xc3\xba" "j nyelv a ConPianist \xc3\xba" "jraind\xc3\xad" "t\xc3\xa1" "sa ut\xc3\xa1" "n l\xc3\xa9" "p \xc3\xa9" "letbe.")));
}

void SceneComponent::loadSongState()
{
	const bool switched = pianoController.TakeSkipRegistrationMemory();
	const String song = pianoController.GetSongName();
	if (PianoSongPath(song).isNotEmpty() && settings.lastSong != song)
	{
		// the last loaded song is one of the piano's own songs: with USB or MIDI device
		// playback its MIDI file is loaded, not an earlier file
		settings.lastSong = song;
		settings.Save();
	}

	if (!songStateRestored)
	{
		// the first song after the start: if it is the song of the last state, its
		// settings are restored instead of its own registration memory
		songStateRestored = true;
		const String lastSong = getLastStateSong();
		if (PianoSongPath(lastSong).isNotEmpty())
		{
			// one of the piano's own songs (with USB or MIDI device playback from its MIDI
			// file): it starts as if it was loaded with the Load button of the Song
			// Selector, with its own settings; only a registration memory next to the
			// MIDI file is loaded (as for every song)
			const File lastSongMidi = PianoSongMidi(settings, lastSong);
			if (IsSameSong(song, lastSong) ||
				(lastSongMidi.existsAsFile() && File::isAbsolutePath(song) && File(song) == lastSongMidi))
			{
				const File conmem = PianoSongPath(song).isEmpty() ? File(song).withFileExtension(".conmem") : File();
				if (conmem.existsAsFile() && conmem.getSize() > 0)
				{
					RegistrationMemory regmem(pianoController, settings, {}, conmem);
					regmem.Load();
				}
				else
				{
					resetSongSettings();
				}
				scheduleLastStateSave();
				return;
			}
		}
		else if (IsSameSong(song, lastSong))
		{
			restoreSongState();
			scheduleLastStateSave();
			return;
		}
	}

	if (switched)
	{
		// the player was switched: the settings from before the switch are kept
		return;
	}

	if (PianoSongPath(song).isEmpty() && File::isAbsolutePath(song))
	{
		File file = File(song).withFileExtension(".conmem");
		if (file.existsAsFile() && file.getSize() > 0)
		{
			RegistrationMemory regmem(pianoController, settings, {}, file);
			regmem.Load();
		}
	}
	scheduleLastStateSave();
}
//[/MiscUserCode]


//==============================================================================
#if 0
/*  -- Projucer information section --

    This is where the Projucer stores the metadata that describe this GUI layout, so
    make changes in here at your peril!

BEGIN_JUCER_METADATA

<JUCER_COMPONENT documentType="Component" className="SceneComponent" componentName=""
                 parentClasses="public Component, public PianoController::Listener, public ChangeListener, public Timer"
                 constructorParams="Settings&amp; settings" variableInitialisers="settings(settings)"
                 snapPixels="8" snapActive="1" snapShown="1" overlayOpacity="0.330"
                 fixedSize="0" initialWidth="850" initialHeight="550">
  <BACKGROUND backgroundColour="ff323e44">
    <RECT pos="0 43 0M 1" fill="solid: ff4e5b62" hasStroke="0"/>
  </BACKGROUND>
  <GROUPCOMPONENT name="Top Bar" id="69305d91c2150486" memberName="topbarPanel"
                  virtualName="" explicitFocusOrder="0" pos="0 -8 0M 52" title="Top Bar"
                  textpos="36"/>
  <GENERICCOMPONENT name="Playback Panel" id="cf6dcbcdc3b17ace" memberName="playbackPanel"
                    virtualName="" explicitFocusOrder="0" pos="0 52 290 111M" posRelativeY="69305d91c2150486"
                    class="Component" params=""/>
  <GENERICCOMPONENT name="Large Content" id="5d00b51e97f2c31f" memberName="largeContentPanel"
                    virtualName="" explicitFocusOrder="0" pos="0R 52 290M 111M" posRelativeX="cf6dcbcdc3b17ace"
                    posRelativeY="69305d91c2150486" class="Component" params=""/>
  <IMAGEBUTTON name="Mute Button" id="ca510a4be11fdde2" memberName="muteButton"
               virtualName="" explicitFocusOrder="0" pos="80Rr 8 32 28" posRelativeX="c7b94b60aa96c6e2"
               posRelativeY="c7b94b60aa96c6e2" tooltip="Local Control on/off"
               buttonText="Mute" connectedEdges="0" needsCallback="1" radioGroupId="0"
               keepProportions="1" resourceNormal="BinaryData::buttonvolume_png"
               opacityNormal="1.0" colourNormal="0" resourceOver="" opacityOver="0.75"
               colourOver="0" resourceDown="" opacityDown="1.0" colourDown="0"/>
  <IMAGEBUTTON name="Zoom In UI Button" id="8f2ba3f851b38bd8" memberName="zoomInButton"
               virtualName="" explicitFocusOrder="0" pos="10Rr 8 32 28" posRelativeX="c7b94b60aa96c6e2"
               posRelativeY="c7b94b60aa96c6e2" tooltip="Zoom in the user interface (the score has its own zoom: Ctrl+mouse wheel)" buttonText="Mute"
               connectedEdges="0" needsCallback="1" radioGroupId="0" keepProportions="1"
               resourceNormal="BinaryData::buttonzoomin_png" opacityNormal="1.0"
               colourNormal="0" resourceOver="" opacityOver="0.75" colourOver="0"
               resourceDown="" opacityDown="1.0" colourDown="0"/>
  <IMAGEBUTTON name="Zoom Out UI Button" id="9c93ecb0c87ce0c4" memberName="zoomOutButton"
               virtualName="" explicitFocusOrder="0" pos="45Rr 8 32 28" posRelativeX="c7b94b60aa96c6e2"
               posRelativeY="c7b94b60aa96c6e2" tooltip="Zoom out the user interface (the score has its own zoom: Ctrl+mouse wheel)" buttonText="Mute"
               connectedEdges="0" needsCallback="1" radioGroupId="0" keepProportions="1"
               resourceNormal="BinaryData::buttonzoomout_png" opacityNormal="1.0"
               colourNormal="0" resourceOver="" opacityOver="0.75" colourOver="0"
               resourceDown="" opacityDown="1.0" colourDown="0"/>
  <GENERICCOMPONENT name="Keyboard Panel" id="d578dbfb8bf47c83" memberName="keyboardPanel"
                    virtualName="" explicitFocusOrder="0" pos="0 0Rr 0M 67" class="Component"
                    params=""/>
  <IMAGEBUTTON name="Virtual Keyboard Button" id="802f8ad4daaeee49" memberName="keyboardButton"
               virtualName="" explicitFocusOrder="0" pos="115Rr 8 32 28" posRelativeX="c7b94b60aa96c6e2"
               posRelativeY="c7b94b60aa96c6e2" tooltip="Virtual Keyboard" buttonText="Virtual Keyboard"
               connectedEdges="0" needsCallback="1" radioGroupId="0" keepProportions="1"
               resourceNormal="BinaryData::buttonkeyboard_png" opacityNormal="1.0"
               colourNormal="0" resourceOver="" opacityOver="0.75" colourOver="0"
               resourceDown="" opacityDown="1.0" colourDown="0"/>
  <IMAGEBUTTON name="Balance Button" id="b26d1a0a73e9171c" memberName="balanceButton"
               virtualName="" explicitFocusOrder="0" pos="185Rr 8 32 28" tooltip="Balance"
               buttonText="Balance" connectedEdges="0" needsCallback="1" radioGroupId="0"
               keepProportions="1" resourceNormal="BinaryData::buttonbalance_png"
               opacityNormal="1.0" colourNormal="0" resourceOver="" opacityOver="0.75"
               colourOver="0" resourceDown="" opacityDown="1.0" colourDown="0"/>
  <TEXTBUTTON name="Voice Button" id="f0432a7d7961584d" memberName="voiceButton"
              virtualName="" explicitFocusOrder="0" pos="378 18 80 34" posRelativeX="69305d91c2150486"
              posRelativeY="69305d91c2150486" tooltip="Voice Selection" buttonText="Voice"
              connectedEdges="0" needsCallback="1" radioGroupId="0"/>
  <TEXTBUTTON name="Score Button" id="470fdf4dc9f8f0cd" memberName="scoreButton"
              virtualName="" explicitFocusOrder="0" pos="298 18 80 34" posRelativeX="69305d91c2150486"
              posRelativeY="69305d91c2150486" tooltip="Score View" buttonText="Score"
              connectedEdges="0" needsCallback="1" radioGroupId="0"/>
  <LABEL name="Status Label" id="71086bde8935001" memberName="statusLabel"
         virtualName="" explicitFocusOrder="0" pos="48 11 240 24" edTextCol="ff000000"
         edBkgCol="0" labelText="Looking for the instrument" editableSingleClick="0"
         editableDoubleClick="0" focusDiscardsChanges="0" fontname="Default font"
         fontsize="15.0" kerning="0.0" bold="0" italic="0" justification="33"/>
  <TEXTBUTTON name="Mixer Button" id="e43c013391cb868" memberName="mixerButton"
              virtualName="" explicitFocusOrder="0" pos="458 18 80 34" posRelativeX="69305d91c2150486"
              posRelativeY="69305d91c2150486" tooltip="Channel Mixer" buttonText="Mixer"
              connectedEdges="0" needsCallback="1" radioGroupId="0"/>
  <IMAGEBUTTON name="Menu Button" id="c87eaad1c0559e4c" memberName="menuButton"
               virtualName="" explicitFocusOrder="0" pos="8 8 32 28" posRelativeX="c7b94b60aa96c6e2"
               posRelativeY="c7b94b60aa96c6e2" tooltip="Main Menu" buttonText="Menu"
               connectedEdges="0" needsCallback="1" radioGroupId="0" keepProportions="1"
               resourceNormal="BinaryData::buttonmenu_png" opacityNormal="1.0"
               colourNormal="0" resourceOver="" opacityOver="0.75" colourOver="0"
               resourceDown="" opacityDown="1.0" colourDown="0"/>
</JUCER_COMPONENT>

END_JUCER_METADATA
*/
#endif


//[EndFile] You can add extra defines here...
//[/EndFile]

