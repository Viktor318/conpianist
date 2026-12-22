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

#pragma once

//[Headers]     -- You can add your own extra header files here --
#include "../JuceLibraryCode/JuceHeader.h"
#include "GuiHelper.h"
#include "PianoController.h"
#include "PlaybackComponent.h"
#include "VoiceComponent.h"
#include "ScoreComponent.h"
#include "MixerComponent.h"
#include "KeyboardComponent.h"
#include "LocalMidiConnector.h"
#include "RtpMidiConnector.h"
#include "SeqPianoConnector.h"
#include "Settings.h"
#include "RecorderComponent.h"
#include "AccompanimentComponent.h"
#include "StyleMixerComponent.h"
#include "BalanceComponent.h"
#include "PianoRoomComponent.h"
#include "SongSelectorComponent.h"
#include "PlaylistComponent.h"
#include "MidiAudioSettings.h"
#include "AudioRecorder.h"
#include "SongAudioPlayer.h"
#include "FactoryOts.h"
//[/Headers]



//==============================================================================
/**
                                                                    //[Comments]
    An auto-generated component, created by the Projucer.

    Describe your class and how it works here!
                                                                    //[/Comments]
*/
class SceneComponent  : public Component,
                        public PianoController::Listener,
                        public ChangeListener,
                        public Timer,
                        public Button::Listener
{
public:
    //==============================================================================
    SceneComponent (Settings& settings);
    ~SceneComponent() override;

    //==============================================================================
    //[UserMethods]     -- You can add your own custom methods in this section.
    void changeListenerCallback(ChangeBroadcaster* source) override { if (source == &settings) applySettings(); }
    void PianoStateChanged(PianoController::Aspect aspect, PianoController::Channel channel) override;
	void updateSettingsState();
	void showMenu();
	void timerCallback() override;
	void applySettings();
	void checkConnection();
	void zoomUi(bool zoomIn);
    void toggleKeyboard();
    void updateKeyboard();
	void switchLargePanel(Button* button);
	void saveState();
	void loadState();
	void loadSongState();
	void changeLanguage(const String& language);
	void showAbout();
	void showRecorder();
	void showAccompaniment();
	void showOts();
	// The Accompaniment window, created (not shown) if it does not exist yet: it holds the
	// OTS of the styles, and OTS Link works while it exists.
	class AccompanimentComponent* accompaniment();
	// Main menu, Tools: the factory OTS are read from the style files (after asking).
	void importFactoryOts();
	// For personal use only: saves the song of the piano loaded in its player into its
	// folder in the Songs folder (named as the program looks for it), if the piano gives it
	// (over USB); and all missing songs of a folder (or a category) of the piano.
	void downloadPianoSong();
	void writeDownloadedSong(const File& file, const MemoryBlock& data);
	void downloadPianoFolder(const String& category, const String& group);
	bool canDownloadFromPiano();
	class SongDownloadTask* downloadTask = nullptr;
	void runFactoryOtsImport();
	void factoryOtsImported(const FactoryOts::Result& result, const File& stylesFolder);
	// the import running (it deletes itself when it is ready; deleted at exit if it is not)
	class FactoryOtsImportTask* importTask = nullptr;
	void showStyleMixer();
	void showBalance();
	void showPianoRoom();
	void showAudioInput(bool audioTab = false);
	// showSong: the loaded song is shown in it (a click on the song's name); otherwise it is
	// opened where it was left (the Song Selector button of the top bar)
	void showSongSelector(bool showSong = false);
	void showPlaylist();
	// (the L key) shows the Playlist window, or closes it if it is shown
	void togglePlaylist();
	void resetMidiConnector();
	void updatePlaybackSource();
	// The piano's MIDI port that is available now: the chosen one, or (automatic) the
	// first port of a CSP piano; empty if there is none.
	String findAvailablePianoPort() const;
	// the connection in use (see resetMidiConnector): the piano's USB port, or the network
	String usbPort;
	bool networkConnection = false;
	// with the network or without a connection: a USB connection is chosen as soon as
	// the piano's port appears (the cable is plugged in, the piano is switched on)
	void checkUsbPortAppeared();
	void loadLastSong();
	void updatePlaybackAvailability();
	void checkPianoAvailability(Time curTime);
	void chooseDefaultPlaybackSource();
	PianoController::PlaybackSource getPreferredPlaybackSource() const;
	String getLastStateSong() const;
	void restorePianoState();
	void restoreSongState();
	void resetSongSettings();
	void restoreSongInPiano(Time curTime);
	void saveLastState();
	void scheduleLastStateSave();
	void resetConnection();
	int getKeyboardHeight() const;
	int getMaxKeyboardHeight() const;
	void setKeyboardHeight(int height, bool save);
    //[/UserMethods]

    void paint (Graphics& g) override;
    void resized() override;
    void buttonClicked (Button* buttonThatWasClicked) override;
    // Quits the program; asks first if there is a recording that has not been saved.
    void requestExit();



private:
    //[UserVariables]   -- You can add your own custom variables in this section.
    // Logs when it is deleted: the members are deleted in reverse order, so these two show
    // the time of deleting the audio device manager, and of the members declared after it
    struct ExitLogStep
    {
        const char* step;
        ~ExitLogStep() { Logger::writeToLog(String("Exit: ") + step); }
    };
    ExitLogStep audioDeviceManagerDeleted{"audio device manager deleted"};
    AudioDeviceManager audioDeviceManager;
    ExitLogStep membersDeleted{"piano controller and connections deleted"};
    PianoController pianoController;
	SeqPianoConnector pianoConnector;
    std::unique_ptr<PlaybackComponent> playbackComponent;
    std::unique_ptr<Viewport> playbackViewport; // the left panel scrolls if the window is low
    std::unique_ptr<VoiceComponent> voiceComponent;
    std::unique_ptr<ScoreComponent> scoreComponent;
    std::unique_ptr<MixerComponent> mixerComponent;
    std::unique_ptr<KeyboardComponent> keyboardComponent;
    // The keyboard shortcuts of the Accompaniment window in every window of the program
    // (added to each window; declared before the windows, so it is deleted after them)
    struct ShortcutKeys : public KeyListener
    {
        std::function<bool(const KeyPress&)> handler;
        bool keyPressed(const KeyPress& key, Component*) override { return handler && handler(key); }
    };
    ShortcutKeys shortcutKeys;
    Component::SafePointer<Component> shortcutMainWindow; // the main window it was added to
    void addShortcutKeys(Component& window) { window.addKeyListener(&shortcutKeys); }
    // the zoom and navigation keys of the score, only in the main window, while the Score
    // tab is shown (also when the score does not have the keyboard focus)
    ShortcutKeys scoreKeys;
    // the audio input shared by the Recording and the MIDI and Audio Settings window; created when
    // one of them is first opened (before the windows, so it is deleted after them)
    std::unique_ptr<AudioRecorder> audioRecorder;
    AudioRecorder& getAudioRecorder();
    std::unique_ptr<RecorderWindow> recorderWindow; // Recording window, created when first opened
    std::unique_ptr<AccompanimentWindow> accompanimentWindow; // likewise
    std::unique_ptr<StyleMixerWindow> styleMixerWindow; // Accompaniment mixer window, likewise
    std::unique_ptr<BalanceWindow> balanceWindow; // Balance window, likewise
    std::unique_ptr<PianoRoomWindow> pianoRoomWindow; // Piano Room window, likewise
    std::unique_ptr<SongSelectorWindow> songSelectorWindow; // Song Selector window, likewise
    // The playlist and its player belong to the main window (the series goes on while the
    // Playlist window is closed); the window is created when first opened.
    std::unique_ptr<PlaylistPianoPlayer> playlistPlayer;
    std::unique_ptr<Playlist> playlist;
    std::unique_ptr<PlaylistWindow> playlistWindow;
    // The converter of the songs (the "Convert to FLAC" of the Playlist window) belongs to
    // the main window too: its run goes on while the Playlist window is closed.
    std::unique_ptr<PlaylistConverterHost> converterHost;
    std::unique_ptr<SongConverter> songConverter;
    std::unique_ptr<MidiAudioSettingsWindow> audioInputWindow; // MIDI and Audio Settings window, likewise
    // top bar buttons created in code, from left to right; then come the Balance button
    // (created by the Projucer) and the Piano Room button
    std::unique_ptr<TopBarButton> songSelectorButton;
    std::unique_ptr<TopBarButton> playlistButton; // (right of the Song Selector button)
    std::unique_ptr<TopBarButton> recorderButton;
    std::unique_ptr<TopBarButton> accompanimentButton;
    std::unique_ptr<TopBarButton> otsButton;
    std::unique_ptr<TopBarButton> styleMixerButton;
    std::unique_ptr<ImageButton> pianoRoomButton;
    // iPad (GuiHelper::TouchUi): the tooltips do not appear there (no mouse to hover with).
    // The "?" button of the top bar switches the help mode: a touched control shows its
    // tooltip in a bubble beside it, and does nothing else (see HelpOverlay).
    std::unique_ptr<Button> helpButton;
    // The buttons of the top bar between the tabs and the zoom buttons are in a strip
    // that scrolls sideways when they do not all fit (a narrow window, a large zoom): they
    // do not run over the tabs. The zoom buttons (and on the iPad the "?" button) are not
    // in it: they are always there, so the zoom can always be changed back. An arrow at
    // an end of the strip shows that there are more buttons that way; the strip is scrolled
    // with a finger (iPad), with the mouse wheel, or by clicking an arrow.
    std::unique_ptr<Viewport> iconStrip;
    std::unique_ptr<Component> iconPanel;
    std::unique_ptr<Button> iconScrollLeft;
    std::unique_ptr<Button> iconScrollRight;
    std::unique_ptr<MouseListener> iconStripDragWatcher;
    int iconStripDownX = 0; // the position of the strip when a button of it was pressed
    void createIconStrip();
    void layoutTopBar();
    void updateIconStripArrows();
    bool iconStripWasDragged() const;
    std::unique_ptr<Component> helpOverlay;
    void setHelpMode(bool on);
	std::unique_ptr<LocalMidiConnector> localMidiConnector;
	std::unique_ptr<RtpMidiConnector> rtpMidiConnector;
	MidiConnector* midiConnector = nullptr;
	String currentPianoIp;
	String currentMidiPort;
	Settings::ConnectionMode currentConnectionMode = Settings::cmUsbThenNetwork;
	Settings& settings;
	bool keyboardManuallyHidden = false;
	Time lastResetTime;
	const static int IndicateStalledInterval = 2; // seconds
	const static int ResetStalledInterval = 10; // seconds
	const static int ResetConnectingInterval = 15; // seconds
	const static int DefaultKeyboardHeight = 67;
	const static int KeyboardResizerHeight = 7;
	// (iPad: thicker, so that a finger can take it)
	static int GetKeyboardResizerHeight() { return GuiHelper::TouchUi() ? 16 : KeyboardResizerHeight; }
	std::unique_ptr<Component> keyboardResizer;
	// MIDI device (MIDI Out, MIDI In): used for playback when the piano is not
	// available for this time (USB / network connection), or when chosen by the user
	// The built-in synthesizer: the MIDI Out of the MIDI device when it is chosen there
	// (see MidiDeviceConnector::BuiltInSynthOutput, updateBuiltInSynth).
	SoundFontSynth soundFontSynth;
	// The player of the recorded sound of the songs ("Audio" of the left panel): the
	// callback of the audio output while that player is chosen, with the synthesizer
	// behind it if that is in use too (see updateBuiltInSynth).
	SongAudioPlayer songAudioPlayer;
	String currentSoundFont;
	String currentAudioSource;
	MidiDeviceConnector midiDevice;
	// The piano's second MIDI port (e.g. "CSP-170-2", with a USB connection): it plays the
	// piano's own keyboard parts (Voice tab), used for Live Play. If it is also the MIDI
	// Out, the MIDI device's port is used ("shared").
	MidiDeviceConnector pianoKeyboardPort;
	String pianoKeyboardPortName;
	std::atomic<bool> pianoKeyboardShared { false };
	String findPianoKeyboardPort() const;
	void updatePianoKeyboardPort(bool reopen);
	// how long the piano is waited for before the playback goes to the MIDI device:
	// - USB, the port of the piano does not exist (switched off, not plugged in);
	// - USB, the port exists but the piano has not answered yet;
	// - network: it cannot be seen whether the piano is there, only that it has not answered.
	// If the piano arrives later, the playback goes back to it (chooseDefaultPlaybackSource).
	const static int PianoMissingDelayUsbNoPortMs = 500;
	const static int PianoMissingDelayUsbMs = 1500;
	const static int PianoMissingDelayNetworkMs = 5000;
	// After this time without the piano the status says "The piano is not available"
	// (no more "Looking for the instrument..."): soon if the piano's port is not there (it is
	// known at once), later if the port is there but the piano does not answer. The piano is
	// still looked for in the background, and it is connected when it appears.
	void updateBuiltInSynth();
	String builtInSynthProblem; // the problem of the built-in synthesizer that was last reported (desktop)
	// Desktop: at the start of the program the main window is shown first, the audio
	// output of the built-in synthesizer is opened (and its SoundFont is loaded) only
	// after the window has been painted (see paint and updateBuiltInSynth): opening the
	// audio device takes about half a second, and a program that shows its window that
	// late may not be let to the front by Windows.
#if JUCE_IOS
	bool builtInSynthAllowed = true;
#else
	bool builtInSynthAllowed = false;
#endif
	bool builtInSynthStartScheduled = false;
	static const int BuiltInSynthStartDelayMs = 250; // after the first paint of the main window
	String midiDeviceStatus();
	const static int PianoUnavailableNoPortMs = 3000;
	const static int PianoUnavailableMs = 8000;
	bool searchPortThere = false; // the piano's port was there at the last look
	Time searchSince;             // the search began, or the port appeared or disappeared (0: connected)
	// a song could not be uploaded over USB: the piano's player is not offered until the
	// connection is set up again
	bool usbUploadFailed = false;
	bool pianoMissing = false;
	Time pianoMissingSince;
	bool noMidiOutMessageShown = false;
	int midiDeviceRefreshCounter = 0;
	String currentMidiIn2;
	String currentMidiOut;
	int lastAvailability = -1;
	// The state when the program was closed (LastState.conmem) is restored in two parts:
	// the piano's settings when the piano is connected, the song and its settings when
	// the song is loaded again.
	bool pianoStateRestored = false;
	bool songStateRestored = false;
	bool songRestoreRequested = false;
	Time connectedSince;
    //[/UserVariables]

    //==============================================================================
    std::unique_ptr<GroupComponent> topbarPanel;
    std::unique_ptr<Component> playbackPanel;
    std::unique_ptr<Component> largeContentPanel;
    std::unique_ptr<ImageButton> muteButton;
    std::unique_ptr<ImageButton> zoomInButton;
    std::unique_ptr<ImageButton> zoomOutButton;
    std::unique_ptr<Component> keyboardPanel;
    std::unique_ptr<ImageButton> keyboardButton;
    std::unique_ptr<ImageButton> balanceButton;
    std::unique_ptr<TextButton> voiceButton;
    std::unique_ptr<TextButton> scoreButton;
    std::unique_ptr<Label> statusLabel;
    std::unique_ptr<TextButton> mixerButton;
    std::unique_ptr<ImageButton> menuButton;


    //==============================================================================
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SceneComponent)
};

//[EndFile] You can add extra defines here...
//[/EndFile]

