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
#include "GuiHelper.h"
#include "Presets.h"
//[/Headers]

#include "PlaybackComponent.h"


//[MiscUserDefs] You can add your own user definitions and misc code here...
//[/MiscUserDefs]

//==============================================================================
PlaybackComponent::PlaybackComponent (Settings& settings, PianoController& pianoController)
    : settings(settings), pianoController(pianoController)
{
    //[Constructor_pre] You can add your own custom stuff here..
    //[/Constructor_pre]

    songGroup.reset (new GroupComponent ("Song",
                                         TRANS("Song")));
    addAndMakeVisible (songGroup.get());
    songGroup->setTextLabelPosition (Justification::centred);

    songLabel.reset (new Label ("Song Label",
                                TRANS("Click here and select a Song")));
    addAndMakeVisible (songLabel.get());
    songLabel->setFont (Font (23.70f, Font::plain).withTypefaceStyle ("Regular"));
    songLabel->setJustificationType (Justification::centredLeft);
    songLabel->setEditable (false, false, false);
    songLabel->setColour (TextEditor::textColourId, Colours::black);
    songLabel->setColour (TextEditor::backgroundColourId, Colour (0x00000000));

    playbackGroup.reset (new GroupComponent ("Playback",
                                             TRANS("Playback")));
    addAndMakeVisible (playbackGroup.get());
    playbackGroup->setTextLabelPosition (Justification::centred);

    positionSlider.reset (new Slider ("Song Position slider"));
    addAndMakeVisible (positionSlider.get());
    positionSlider->setTooltip (TRANS("Song position"));
    positionSlider->setRange (1, 999, 1);
    positionSlider->setSliderStyle (Slider::LinearHorizontal);
    positionSlider->setTextBoxStyle (Slider::NoTextBox, true, 80, 20);
    positionSlider->addListener (this);

    positionLabel.reset (new Label ("Song Position Label",
                                    TRANS("001")));
    addAndMakeVisible (positionLabel.get());
    positionLabel->setTooltip (TRANS("Current measure"));
    positionLabel->setFont (Font (15.00f, Font::plain).withTypefaceStyle ("Regular"));
    positionLabel->setJustificationType (Justification::centredLeft);
    positionLabel->setEditable (false, false, false);
    positionLabel->setColour (TextEditor::textColourId, Colours::black);
    positionLabel->setColour (TextEditor::backgroundColourId, Colour (0x00000000));

    lengthLabel.reset (new Label ("Song Length Label",
                                  TRANS("001")));
    addAndMakeVisible (lengthLabel.get());
    lengthLabel->setTooltip (TRANS("Number of measures"));
    lengthLabel->setFont (Font (15.00f, Font::plain).withTypefaceStyle ("Regular"));
    lengthLabel->setJustificationType (Justification::centredRight);
    lengthLabel->setEditable (false, false, false);
    lengthLabel->setColour (TextEditor::textColourId, Colours::black);
    lengthLabel->setColour (TextEditor::backgroundColourId, Colour (0x00000000));

    playButton.reset (new ImageButton ("Play Button"));
    addAndMakeVisible (playButton.get());
    playButton->setTooltip (TRANS("Play/pause"));
    playButton->setButtonText (TRANS("Play"));
    playButton->addListener (this);

    playButton->setImages (false, true, true,
                           ImageCache::getFromMemory (BinaryData::buttonplay_png, BinaryData::buttonplay_pngSize), 1.000f, Colour (0x00000000),
                           Image(), 0.750f, Colour (0x00000000),
                           Image(), 1.000f, Colour (0x00000000));
    rewindButton.reset (new ImageButton ("Rewind Button"));
    addAndMakeVisible (rewindButton.get());
    rewindButton->setTooltip (TRANS("Jump to previous measure (hold for 1 s: to the beginning of the song)"));
    rewindButton->setButtonText (TRANS("Rewind"));
    rewindButton->addListener (this);

    rewindButton->setImages (false, true, true,
                             ImageCache::getFromMemory (BinaryData::buttonrewind_png, BinaryData::buttonrewind_pngSize), 1.000f, Colour (0x00000000),
                             Image(), 0.750f, Colour (0x00000000),
                             Image(), 1.000f, Colour (0x00000000));
    forwardButton.reset (new ImageButton ("Forward Button"));
    addAndMakeVisible (forwardButton.get());
    forwardButton->setTooltip (TRANS("Jump to next measure (hold for 1 s: to the last measure)"));
    forwardButton->setButtonText (TRANS("Play"));
    forwardButton->addListener (this);

    forwardButton->setImages (false, true, true,
                              ImageCache::getFromMemory (BinaryData::buttonfastforward_png, BinaryData::buttonfastforward_pngSize), 1.000f, Colour (0x00000000),
                              Image(), 0.750f, Colour (0x00000000),
                              Image(), 1.000f, Colour (0x00000000));
    chooseSongButton.reset (new ImageButton ("Choose Song Button"));
    addAndMakeVisible (chooseSongButton.get());
    chooseSongButton->setButtonText (TRANS("Choose"));
    chooseSongButton->addListener (this);

    chooseSongButton->setImages (false, true, true,
                                 ImageCache::getFromMemory (BinaryData::buttonexpand_png, BinaryData::buttonexpand_pngSize), 1.000f, Colour (0x00000000),
                                 Image(), 0.750f, Colour (0x00000000),
                                 Image(), 1.000f, Colour (0x00000000));
    backingPartButton.reset (new TextButton ("Backing Part Button"));
    addAndMakeVisible (backingPartButton.get());
    backingPartButton->setButtonText (TRANS("Backing"));
    backingPartButton->addListener (this);

    partLabel.reset (new Label ("Part Label",
                                TRANS("Part")));
    addAndMakeVisible (partLabel.get());
    partLabel->setTooltip (TRANS("Playback part"));
    partLabel->setFont (Font (15.00f, Font::plain).withTypefaceStyle ("Regular"));
    partLabel->setJustificationType (Justification::centredLeft);
    partLabel->setEditable (false, false, false);
    partLabel->setColour (TextEditor::textColourId, Colours::black);
    partLabel->setColour (TextEditor::backgroundColourId, Colour (0x00000000));

    leftPartButton.reset (new TextButton ("Left Part Button"));
    addAndMakeVisible (leftPartButton.get());
    leftPartButton->setButtonText (TRANS("Left"));
    leftPartButton->addListener (this);

    rightPartButton.reset (new TextButton ("Right Part Button"));
    addAndMakeVisible (rightPartButton.get());
    rightPartButton->setButtonText (TRANS("Right"));
    rightPartButton->addListener (this);

    guideButton.reset (new ImageButton ("Guide Button"));
    addAndMakeVisible (guideButton.get());
    guideButton->setTooltip (TRANS("Guide mode (wait for note; only with the piano's own player)"));
    guideButton->setButtonText (TRANS("Guide"));
    guideButton->addListener (this);

    guideButton->setImages (false, true, true,
                            ImageCache::getFromMemory (BinaryData::buttonguide_png, BinaryData::buttonguide_pngSize), 1.000f, Colour (0x00000000),
                            Image(), 0.750f, Colour (0x00000000),
                            Image(), 1.000f, Colour (0x00000000));
    loopButton.reset (new ImageButton ("Loop Button"));
    addAndMakeVisible (loopButton.get());
    loopButton->setTooltip (TRANS("Repeat selected fragment (click twice to select)"));
    loopButton->setButtonText (TRANS("A->B Loop"));
    loopButton->addListener (this);

    loopButton->setImages (false, true, true,
                           ImageCache::getFromMemory (BinaryData::buttonabloop_png, BinaryData::buttonabloop_pngSize), 1.000f, Colour (0x00000000),
                           Image(), 0.750f, Colour (0x00000000),
                           Image(), 1.000f, Colour (0x00000000));
    lightsButton.reset (new ImageButton ("Lights Button"));
    addAndMakeVisible (lightsButton.get());
    lightsButton->setTooltip (TRANS("Stream lights on/off (only with the piano's own player)"));
    lightsButton->setButtonText (TRANS("Lights"));
    lightsButton->addListener (this);

    lightsButton->setImages (false, true, true,
                             ImageCache::getFromMemory (BinaryData::buttonlights_png, BinaryData::buttonlights_pngSize), 1.000f, Colour (0x00000000),
                             Image(), 0.750f, Colour (0x00000000),
                             Image(), 1.000f, Colour (0x00000000));
    volumeTitleLabel.reset (new Label ("Volume Label",
                                       TRANS("Volume")));
    addAndMakeVisible (volumeTitleLabel.get());
    volumeTitleLabel->setTooltip (TRANS("Playback Volume"));
    volumeTitleLabel->setFont (Font (15.00f, Font::plain).withTypefaceStyle ("Regular"));
    volumeTitleLabel->setJustificationType (Justification::centredLeft);
    volumeTitleLabel->setEditable (false, false, false);
    volumeTitleLabel->setColour (TextEditor::textColourId, Colours::black);
    volumeTitleLabel->setColour (TextEditor::backgroundColourId, Colour (0x00000000));

    volumeSlider.reset (new Slider ("Volume Slider"));
    addAndMakeVisible (volumeSlider.get());
    volumeSlider->setTooltip (TRANS("Playback Volume"));
    volumeSlider->setRange (0, 127, 1);
    volumeSlider->setSliderStyle (Slider::LinearHorizontal);
    volumeSlider->setTextBoxStyle (Slider::NoTextBox, true, 80, 20);
    volumeSlider->addListener (this);

    volumeLabel.reset (new Label ("Volume Label",
                                  TRANS("100")));
    addAndMakeVisible (volumeLabel.get());
    volumeLabel->setTooltip (TRANS("Playback Volume"));
    volumeLabel->setFont (Font (15.00f, Font::plain).withTypefaceStyle ("Regular"));
    volumeLabel->setJustificationType (Justification::centredRight);
    volumeLabel->setEditable (false, false, false);
    volumeLabel->setColour (TextEditor::textColourId, Colours::black);
    volumeLabel->setColour (TextEditor::backgroundColourId, Colour (0x00000000));

    tempoTitleLabel.reset (new Label ("Tempo Label",
                                      TRANS("Tempo")));
    addAndMakeVisible (tempoTitleLabel.get());
    tempoTitleLabel->setTooltip (TRANS("Playback Tempo"));
    tempoTitleLabel->setFont (Font (15.00f, Font::plain).withTypefaceStyle ("Regular"));
    tempoTitleLabel->setJustificationType (Justification::centredLeft);
    tempoTitleLabel->setEditable (false, false, false);
    tempoTitleLabel->setColour (TextEditor::textColourId, Colours::black);
    tempoTitleLabel->setColour (TextEditor::backgroundColourId, Colour (0x00000000));

    tempoSlider.reset (new Slider ("Tempo Slider"));
    addAndMakeVisible (tempoSlider.get());
    tempoSlider->setTooltip (TRANS("Playback Tempo"));
    tempoSlider->setRange (5, 280, 1);
    tempoSlider->setSliderStyle (Slider::LinearHorizontal);
    tempoSlider->setTextBoxStyle (Slider::NoTextBox, true, 80, 20);
    tempoSlider->addListener (this);

    tempoLabel.reset (new Label ("Tempo Label",
                                 TRANS("128")));
    addAndMakeVisible (tempoLabel.get());
    tempoLabel->setTooltip (TRANS("Playback Tempo"));
    tempoLabel->setFont (Font (15.00f, Font::plain).withTypefaceStyle ("Regular"));
    tempoLabel->setJustificationType (Justification::centredRight);
    tempoLabel->setEditable (false, false, false);
    tempoLabel->setColour (TextEditor::textColourId, Colours::black);
    tempoLabel->setColour (TextEditor::backgroundColourId, Colour (0x00000000));

    transposeTitleLabel.reset (new Label ("Transpose Label",
                                          TRANS("Transpose")));
    addAndMakeVisible (transposeTitleLabel.get());
    transposeTitleLabel->setTooltip (TRANS("Playback Transpose"));
    transposeTitleLabel->setFont (Font (15.00f, Font::plain).withTypefaceStyle ("Regular"));
    transposeTitleLabel->setJustificationType (Justification::centredLeft);
    transposeTitleLabel->setEditable (false, false, false);
    transposeTitleLabel->setColour (TextEditor::textColourId, Colours::black);
    transposeTitleLabel->setColour (TextEditor::backgroundColourId, Colour (0x00000000));

    transposeSlider.reset (new Slider ("Transpose Slider"));
    addAndMakeVisible (transposeSlider.get());
    transposeSlider->setTooltip (TRANS("Playback Transpose"));
    transposeSlider->setRange (-12, 12, 1);
    transposeSlider->setSliderStyle (Slider::LinearHorizontal);
    transposeSlider->setTextBoxStyle (Slider::NoTextBox, true, 80, 20);
    transposeSlider->addListener (this);

    transposeLabel.reset (new Label ("Transpose Label",
                                     TRANS("0")));
    addAndMakeVisible (transposeLabel.get());
    transposeLabel->setTooltip (TRANS("Playback Transpose"));
    transposeLabel->setFont (Font (15.00f, Font::plain).withTypefaceStyle ("Regular"));
    transposeLabel->setJustificationType (Justification::centredRight);
    transposeLabel->setEditable (false, false, false);
    transposeLabel->setColour (TextEditor::textColourId, Colours::black);
    transposeLabel->setColour (TextEditor::backgroundColourId, Colour (0x00000000));

    playSourceLabel.reset (new Label ("Play Source Label",
                                      TRANS("Playback")));
    addAndMakeVisible (playSourceLabel.get());
    playSourceLabel->setTooltip (TRANS("Which player plays the song"));
    playSourceLabel->setFont (Font (15.00f, Font::plain).withTypefaceStyle ("Regular"));
    playSourceLabel->setJustificationType (Justification::centredLeft);
    playSourceLabel->setEditable (false, false, false);
    playSourceLabel->setColour (TextEditor::textColourId, Colours::black);
    playSourceLabel->setColour (TextEditor::backgroundColourId, Colour (0x00000000));

    networkPlaybackButton.reset (new ToggleButton ("Network Playback Button"));
    addAndMakeVisible (networkPlaybackButton.get());
    networkPlaybackButton->setTooltip (TRANS("The piano's own player plays the song (uploaded over USB or the network). Stream Lights and Guide work only with it; the speed cannot be set here."));
    networkPlaybackButton->setButtonText (TRANS("Piano's own player"));
    networkPlaybackButton->setRadioGroupId (1);
    networkPlaybackButton->addListener (this);

    usbPlaybackButton.reset (new ToggleButton ("USB Playback Button"));
    addAndMakeVisible (usbPlaybackButton.get());
    usbPlaybackButton->setTooltip (TRANS("ConPianist's own player plays the song with the piano's sound (USB). Stream Lights and Guide do not work here."));
    usbPlaybackButton->setButtonText (TRANS("Own player on the piano"));
    usbPlaybackButton->setRadioGroupId (1);
    usbPlaybackButton->addListener (this);

    midiDevicePlaybackButton.reset (new ToggleButton ("MIDI Device Playback Button"));
    addAndMakeVisible (midiDevicePlaybackButton.get());
    midiDevicePlaybackButton->setTooltip (TRANS("ConPianist's own player plays the song on the MIDI Out of the MIDI and Audio Settings (the built-in synthesizer, or another program or device). Stream Lights and Guide do not work here."));
    midiDevicePlaybackButton->setButtonText (TRANS("Own player on MIDI device"));
    midiDevicePlaybackButton->setRadioGroupId (1);
    midiDevicePlaybackButton->addListener (this);


    //[UserPreSize]
    livePlayLabel.reset (new Label ("Live Play Label", TRANS("Live Play")));
    addAndMakeVisible (livePlayLabel.get());
    livePlayLabel->setTooltip (TRANS("Where the virtual keyboard and MIDI In sound (the piano's own keys are not affected: they always play the piano's voices set on the Voice tab)"));
    livePlayLabel->setFont (Font (15.00f, Font::plain).withTypefaceStyle ("Regular"));
    livePlayLabel->setJustificationType (Justification::centredLeft);
    livePlayLabel->setEditable (false, false, false);

    livePianoButton.reset (new ToggleButton ("Live Piano Button"));
    addAndMakeVisible (livePianoButton.get());
    livePianoButton->setTooltip (TRANS("The virtual keyboard and MIDI In sound with the piano's own voices (Voice tab settings); needs the USB connection"));
    livePianoButton->setButtonText (TRANS("Piano (Voice tab)"));
    livePianoButton->setRadioGroupId (2);
    livePianoButton->addListener (this);

    liveMixerButton.reset (new ToggleButton ("Live Mixer Button"));
    addAndMakeVisible (liveMixerButton.get());
    liveMixerButton->setTooltip (TRANS("The virtual keyboard and MIDI In sound on the Mixer channels chosen for Live Play"));
    liveMixerButton->setButtonText (TRANS("Mixer channels"));
    liveMixerButton->setRadioGroupId (2);
    liveMixerButton->addListener (this);

    // the fourth player: from audio file (made here, before the first resized)
    audioPlaybackButton.reset(new ToggleButton("Audio Playback Button"));
    addAndMakeVisible(audioPlaybackButton.get());
    audioPlaybackButton->setButtonText(TRANS("Audio"));
    audioPlaybackButton->setRadioGroupId(1);
    audioPlaybackButton->setTooltip(TRANS("Own player from audio file") + ": " +
        TRANS("ConPianist's own player moves the score, and the recorded sound of the song is played (see Convert to FLAC in the Playlist). The speed and the transposition cannot be changed; the levels of the right hand, the left hand and the backing can, if they were recorded separately. Only for a song that has a recording: for another song the program chooses another player, and this one again for the next song with a recording."));
    audioPlaybackButton->onClick = [this]()
        {
            if (audioPlaybackButton->getToggleState())
            {
                this->settings.playbackSource = "audio"; // used again at the next start
                this->settings.Save();
                GuiHelper::CallAsync(this, [this](){this->pianoController.SetPlaybackSource(PianoController::psAudioFile);});
            }
        };

    playbackGroup->setColour(GroupComponent::outlineColourId, Colours::transparentBlack);
    playbackGroup->setText("");
    songGroup->setColour(GroupComponent::outlineColourId, Colours::transparentBlack);
    songGroup->setText("");
    //[/UserPreSize]

    setSize (290, 506);


    //[Constructor] You can add your own custom stuff here..
    const String speedTip = GuiHelper::TouchText(
        TRANS("Speed of the own player (on the piano or on a MIDI device) compared with the song's own tempo; the tempo changes of the song are kept; double click: 100%"),
        TRANS("Speed of the own player compared with the song's own tempo; the tempo changes of the song are kept; double touch: 100%"));
    // The Playback and the Live Play are buttons with short texts (see resized), the same on
    // the desktop and on the iPad: two rows of two for the Playback (Piano, Own; MIDI Out,
    // Audio), one row for the Live Play (Piano, Mixer). The long names begin the tooltips.
    for (ToggleButton* button : {networkPlaybackButton.get(), usbPlaybackButton.get(), midiDevicePlaybackButton.get(),
        livePianoButton.get(), liveMixerButton.get()})
    {
        button->setTooltip(button->getButtonText() + ": " + button->getTooltip()); // (the long name)
    }
    networkPlaybackButton->setButtonText(TRANS("Piano"));
    usbPlaybackButton->setButtonText(TRANS("Own"));
    midiDevicePlaybackButton->setButtonText(TRANS("MIDI Out"));
    livePianoButton->setButtonText(TRANS("Piano"));
    liveMixerButton->setButtonText(TRANS("Mixer"));
    for (ToggleButton* button : {networkPlaybackButton.get(), usbPlaybackButton.get(), midiDevicePlaybackButton.get(),
        audioPlaybackButton.get(), livePianoButton.get(), liveMixerButton.get()})
    {
        button->getProperties().set("push", true);   // (see LookAndFeel::drawToggleButton)
        button->getProperties().set("toggle", true); // orange when on, like the Part buttons
    }
    if (GuiHelper::TouchUi())
    {
        // iPad: the tooltips and the text that tell how something is done, for a finger
        // (they replace the texts set above)
        rewindButton->setTooltip(TRANS("One touch: back by a beat; two quick touches: to the beginning of the measure; hold for 1 s: to the beginning of the song"));
        forwardButton->setTooltip(TRANS("One touch: forward by a beat; two quick touches: to the next measure; hold for 1 s: to the last measure"));
        loopButton->setTooltip(TRANS("Repeat selected fragment (touch twice to select)"));
        songLabel->setText(TRANS("Touch here and select a Song"), NotificationType::dontSendNotification);
    }
    speedTitleLabel.setText(TRANS("Speed"), NotificationType::dontSendNotification);
    speedTitleLabel.setFont(Font(15.00f, Font::plain));
    speedTitleLabel.setJustificationType(Justification::centredLeft);
    speedLabel.setFont(Font(15.00f, Font::plain));
    speedLabel.setJustificationType(Justification::centredRight);
    speedSlider.setRange(PianoController::MinSpeed, PianoController::MaxSpeed, 1);
    speedSlider.setSliderStyle(Slider::LinearHorizontal);
    speedSlider.setTextBoxStyle(Slider::NoTextBox, true, 80, 20);
    speedSlider.onValueChange = [this]()
        {
            const int speed = roundToInt(speedSlider.getValue());
            speedLabel.setText(String(speed) + "%", NotificationType::dontSendNotification);
            if (speed != this->pianoController.GetSpeed())
            {
                this->pianoController.SetSpeed(speed);
            }
        };
    for (Component* component : {(Component*)&speedTitleLabel, (Component*)&speedSlider, (Component*)&speedLabel})
    {
        component->setHelpText(speedTip);
        addAndMakeVisible(component);
        component->addMouseListener(this, false);
    }
    speedTitleLabel.setTooltip(speedTip);
    speedLabel.setTooltip(speedTip);
    speedSlider.setTooltip(speedTip);
    // the levels of the parts of the recorded sound (in the order of PianoController::Part)
    const String partLevelTitles[NumPartLevels] = {TRANS("Right hand"), TRANS("Left hand"), TRANS("Backing")};
    const String partLevelTip = TRANS("The level of this part in the recorded sound: 70% is the default, about as loud as the MIDI Out; 100% is as recorded. A recording in one audio file has one level: the three sliders move together. Double click: 70%.");
    for (int part = 0; part < NumPartLevels; part++)
    {
        partLevelTitleLabel[part].setText(partLevelTitles[part], NotificationType::dontSendNotification);
        partLevelTitleLabel[part].setFont(Font(15.00f, Font::plain));
        partLevelTitleLabel[part].setJustificationType(Justification::centredLeft);
        partLevelLabel[part].setFont(Font(15.00f, Font::plain));
        partLevelLabel[part].setJustificationType(Justification::centredRight);
        partLevelSlider[part].setRange(0, 100, 1);
        partLevelSlider[part].setSliderStyle(Slider::LinearHorizontal);
        partLevelSlider[part].setTextBoxStyle(Slider::NoTextBox, true, 80, 20);
        partLevelSlider[part].onValueChange = [this, part]()
            {
                const int level = roundToInt(partLevelSlider[part].getValue());
                partLevelLabel[part].setText(String(level) + "%", NotificationType::dontSendNotification);
                this->pianoController.SetSongAudioLevel((PianoController::Part)part, level);
            };
        for (Component* component : {(Component*)&partLevelTitleLabel[part], (Component*)&partLevelSlider[part], (Component*)&partLevelLabel[part]})
        {
            component->setHelpText(partLevelTip);
            addChildComponent(component); // (shown only while the recorded sound is played)
            component->addMouseListener(this, false);
        }
        partLevelTitleLabel[part].setTooltip(partLevelTip);
        partLevelLabel[part].setTooltip(partLevelTip);
        partLevelSlider[part].setTooltip(partLevelTip);
    }
    updateEnabledControls();
    updateChannelState();
    updatePlaybackState(PianoController::apPosition);
    updatePlaybackState(PianoController::apPlayback);
    updatePlaybackState(PianoController::apTranspose);
    updatePlaybackState(PianoController::apTempo);
    updatePlaybackState(PianoController::apLoop);
    updatePlaybackSourceState();
    backingPartButton->getProperties().set("toggle", "yes");
    leftPartButton->getProperties().set("toggle", "yes");
    rightPartButton->getProperties().set("toggle", "yes");
    guideButton->getProperties().set("toggle", "yes");
    lightsButton->getProperties().set("toggle", "yes");
    loopButton->getProperties().set("toggle", "yes");
    pianoController.AddListener(this);
    songLabel->addMouseListener(this, false);
    songGroup->addMouseListener(this, true);
    lightsButton->addMouseListener(this, false);
    guideButton->addMouseListener(this, false);
    rewindButton->addMouseListener(this, false);
    forwardButton->addMouseListener(this, false);
    volumeTitleLabel->addMouseListener(this, false);
    volumeLabel->addMouseListener(this, false);
    volumeSlider->addMouseListener(this, false);
    tempoTitleLabel->addMouseListener(this, false);
    tempoLabel->addMouseListener(this, false);
    tempoSlider->addMouseListener(this, false);
    // not the transposition of the piano's own keys (Piano Room)
    const String transposeTip = TRANS("Transposes the song and Live Play (virtual keyboard, MIDI In). The piano's own keys are transposed in Piano Room.");
    transposeTitleLabel->setTooltip(transposeTip);
    transposeLabel->setTooltip(transposeTip);
    transposeSlider->setTooltip(transposeTip);
    transposeTitleLabel->addMouseListener(this, false);
    transposeLabel->addMouseListener(this, false);
    transposeSlider->addMouseListener(this, false);
    //[/Constructor]
}

PlaybackComponent::~PlaybackComponent()
{
    //[Destructor_pre]. You can add your own custom destruction code here..
    pianoController.RemoveListener(this); // no more notifications while it is destroyed
    //[/Destructor_pre]

    songGroup = nullptr;
    songLabel = nullptr;
    playbackGroup = nullptr;
    positionSlider = nullptr;
    positionLabel = nullptr;
    lengthLabel = nullptr;
    playButton = nullptr;
    rewindButton = nullptr;
    forwardButton = nullptr;
    chooseSongButton = nullptr;
    backingPartButton = nullptr;
    partLabel = nullptr;
    leftPartButton = nullptr;
    rightPartButton = nullptr;
    guideButton = nullptr;
    loopButton = nullptr;
    lightsButton = nullptr;
    volumeTitleLabel = nullptr;
    volumeSlider = nullptr;
    volumeLabel = nullptr;
    tempoTitleLabel = nullptr;
    tempoSlider = nullptr;
    tempoLabel = nullptr;
    transposeTitleLabel = nullptr;
    transposeSlider = nullptr;
    transposeLabel = nullptr;
    playSourceLabel = nullptr;
    networkPlaybackButton = nullptr;
    usbPlaybackButton = nullptr;
    midiDevicePlaybackButton = nullptr;


    //[Destructor]. You can add your own custom destruction code here..
    //[/Destructor]
}

//==============================================================================
void PlaybackComponent::paint (Graphics& g)
{
    //[UserPrePaint] Add your own custom painting code here..
    //[/UserPrePaint]

    g.fillAll (Colour (0xff323e44));

    {
        int x = 0, y = 0, width = getWidth() - 0, height = 58;
        Colour fillColour = Colour (0xff4e5b62);
        //[UserPaintCustomArguments] Customize the painting arguments here..
        //[/UserPaintCustomArguments]
        g.setColour (fillColour);
        g.fillRect (x, y, width, height);
    }

    {
        int x = -4, y = 156, width = getWidth() - -8, height = 1;
        Colour fillColour = Colour (0xff4e5b62);
        //[UserPaintCustomArguments] Customize the painting arguments here..
        //[/UserPaintCustomArguments]
        g.setColour (fillColour);
        g.fillRect (x, y, width, height);
    }

    {
        int x = getWidth() - 1, y = 0, width = 1, height = getHeight() - 0;
        Colour fillColour = Colour (0xff4e5b62);
        //[UserPaintCustomArguments] Customize the painting arguments here..
        //[/UserPaintCustomArguments]
        g.setColour (fillColour);
        g.fillRect (x, y, width, height);
    }

    //[UserPaint] Add your own custom painting code here..
    {
        int x = proportionOfWidth (0.5000f) - (2 / 2), y = transposeSlider->getY() + 4, width = 2, height = 4;
        g.setColour (Colour (0xabf0ffff));
        g.fillRect (x, y, width, height);
    }
    //[/UserPaint]
}

void PlaybackComponent::resized()
{
    //[UserPreResize] Add your own custom resize code here..
    //[/UserPreResize]

    songGroup->setBounds (0, -8, getWidth() - 0, 70);
    songLabel->setBounds (0 + 12, (-8) + 16, (getWidth() - 0) - 59, 70 - 29);
    playbackGroup->setBounds (0, (-8) + 70 - 8, getWidth() - 0, 450);
    positionSlider->setBounds (0 + 48, ((-8) + 70 - 8) + 22, (getWidth() - 0) - 96, 24);
    positionLabel->setBounds (8, ((-8) + 70 - 8) + 24, 36, 20);
    lengthLabel->setBounds (0 + (getWidth() - 0) - 8 - 36, ((-8) + 70 - 8) + 24, 36, 20);
    playButton->setBounds (59, ((-8) + 70 - 8) + 60, 40, 28);
    rewindButton->setBounds (14, ((-8) + 70 - 8) + 60, 40, 28);
    forwardButton->setBounds (104, ((-8) + 70 - 8) + 60, 40, 28);
    chooseSongButton->setBounds (0 + (getWidth() - 0) - 20 - (20 / 2), (-8) + 25, 20, 24);
    backingPartButton->setBounds (14, ((-8) + 70 - 8) + 142, 86, 28);
    partLabel->setBounds (8, ((-8) + 70 - 8) + 110, 136, 24);
    leftPartButton->setBounds (103, ((-8) + 70 - 8) + 142, 86, 28);
    rightPartButton->setBounds (0 + 192, ((-8) + 70 - 8) + 142, 86, 28);
    guideButton->setBounds (0 + 193, ((-8) + 70 - 8) + 60, 40, 28);
    loopButton->setBounds (148, ((-8) + 70 - 8) + 60, 40, 28);
    lightsButton->setBounds (0 + 238, ((-8) + 70 - 8) + 60, 40, 28);
    volumeTitleLabel->setBounds (8, ((-8) + 70 - 8) + 282, 136, 24);
    volumeSlider->setBounds (0 + 8, ((-8) + 70 - 8) + 306, (getWidth() - 0) - 16, 24);
    volumeLabel->setBounds (getWidth() - 9 - 48, ((-8) + 70 - 8) + 282, 48, 24);
    tempoTitleLabel->setBounds (8, ((-8) + 70 - 8) + 338, 136, 24);
    tempoSlider->setBounds (0 + 8, ((-8) + 70 - 8) + 362, (getWidth() - 0) - 16, 24);
    tempoLabel->setBounds (getWidth() - 9 - 48, ((-8) + 70 - 8) + 338, 48, 24);
    transposeTitleLabel->setBounds (8, ((-8) + 70 - 8) + 394, 136, 24);
    transposeSlider->setBounds (0 + 8, ((-8) + 70 - 8) + 418, (getWidth() - 0) - 16, 24);
    transposeLabel->setBounds (getWidth() - 9 - 48, ((-8) + 70 - 8) + 394, 48, 24);
    playSourceLabel->setBounds (8, ((-8) + 70 - 8) + 182, 136, 24);
    networkPlaybackButton->setBounds (10, ((-8) + 70 - 8) + 206, 268, 24);
    usbPlaybackButton->setBounds (10, ((-8) + 70 - 8) + 230, 268, 24);
    midiDevicePlaybackButton->setBounds (10, ((-8) + 70 - 8) + 254, 268, 24);
    //[UserResized] Add your own custom resize handling here..
    // the Speed row under the Tempo, the Transpose row moves down
    const int playbackTop = (-8) + 70 - 8;
    speedTitleLabel.setBounds (8, playbackTop + 394, 136, 24);
    speedSlider.setBounds (8, playbackTop + 418, getWidth() - 16, 24);
    speedLabel.setBounds (getWidth() - 9 - 48, playbackTop + 394, 48, 24);
    transposeTitleLabel->setBounds (8, playbackTop + 450, 136, 24);
    transposeSlider->setBounds (8, playbackTop + 474, getWidth() - 16, 24);
    transposeLabel->setBounds (getWidth() - 9 - 48, playbackTop + 450, 48, 24);
    const bool touch = GuiHelper::TouchUi();
    if (touch)
    {
        // iPad: the buttons are larger, for a finger
        chooseSongButton->setBounds (getWidth() - 8 - 36, 10, 36, 36);
        songLabel->setBounds (12, 8, getWidth() - 12 - 48, 41);
        for (Button* button : {(Button*)rewindButton.get(), (Button*)playButton.get(), (Button*)forwardButton.get(),
            (Button*)loopButton.get(), (Button*)guideButton.get(), (Button*)lightsButton.get()})
        {
            button->setBounds (button->getX(), playbackTop + 56, button->getWidth(), 36);
        }
        for (Button* button : {(Button*)backingPartButton.get(), (Button*)leftPartButton.get(), (Button*)rightPartButton.get()})
        {
            button->setBounds (button->getX(), playbackTop + 139, button->getWidth(), 34);
        }
    }
    // The Playback: two rows of two buttons, as wide together as the three Part buttons and
    // as high as they are; then the Live Play: one row of two.
    const int rowHeight = touch ? 34 : 28;
    const int buttonGap = 3;
    const int left = backingPartButton->getX();
    const int width = rightPartButton->getRight() - left;
    const int halfWidth = (width - buttonGap) / 2;
    const int secondX = left + halfWidth + buttonGap;
    const int secondWidth = width - buttonGap - halfWidth;
    const int firstRow = playbackTop + 206;
    const int secondRow = firstRow + rowHeight + buttonGap;
    networkPlaybackButton->setBounds (left, firstRow, halfWidth, rowHeight);
    usbPlaybackButton->setBounds (secondX, firstRow, secondWidth, rowHeight);
    midiDevicePlaybackButton->setBounds (left, secondRow, halfWidth, rowHeight);
    audioPlaybackButton->setBounds (secondX, secondRow, secondWidth, rowHeight);
    // The sliders (Volume ... Transpose) follow, with more room above the Volume than
    // between the rows, so that they stand apart from the buttons.
    const int roomAboveVolume = 4 + 12;
    const int shift = secondRow + rowHeight + roomAboveVolume - (playbackTop + 282);
    for (Component* component : {(Component*)volumeTitleLabel.get(), (Component*)volumeSlider.get(), (Component*)volumeLabel.get(),
        (Component*)tempoTitleLabel.get(), (Component*)tempoSlider.get(), (Component*)tempoLabel.get(),
        (Component*)&speedTitleLabel, (Component*)&speedSlider, (Component*)&speedLabel,
        (Component*)transposeTitleLabel.get(), (Component*)transposeSlider.get(), (Component*)transposeLabel.get()})
    {
        component->setTopLeftPosition (component->getX(), component->getY() + shift);
    }
    // the levels of the parts of the recorded sound: in the rows of Tempo, Speed and Transpose
    Component* const rows[NumPartLevels][3] = {
        {tempoTitleLabel.get(), tempoSlider.get(), tempoLabel.get()},
        {&speedTitleLabel, &speedSlider, &speedLabel},
        {transposeTitleLabel.get(), transposeSlider.get(), transposeLabel.get()}};
    for (int part = 0; part < NumPartLevels; part++)
    {
        partLevelTitleLabel[part].setBounds (rows[part][0]->getBounds());
        partLevelSlider[part].setBounds (rows[part][1]->getBounds());
        partLevelLabel[part].setBounds (rows[part][2]->getBounds());
    }
    playbackGroup->setBounds (0, playbackTop, getWidth(), 506 + shift);
    const int liveTop = transposeSlider->getBottom() + 8;
    livePlayLabel->setBounds (8, liveTop, 136, 24);
    livePianoButton->setBounds (left, liveTop + 24, halfWidth, rowHeight);
    liveMixerButton->setBounds (secondX, liveTop + 24, secondWidth, rowHeight);
    //[/UserResized]
}

void PlaybackComponent::sliderValueChanged (Slider* sliderThatWasMoved)
{
    //[UsersliderValueChanged_Pre]
    //[/UsersliderValueChanged_Pre]

    if (sliderThatWasMoved == positionSlider.get())
    {
        //[UserSliderCode_positionSlider] -- add your slider handling code here..
        pianoController.SetPosition({(int)positionSlider->getValue(), 1});
        //[/UserSliderCode_positionSlider]
    }
    else if (sliderThatWasMoved == volumeSlider.get())
    {
        //[UserSliderCode_volumeSlider] -- add your slider handling code here..
        if (pianoController.IsSongAudioActive())
        {
            // the recorded sound: in percent (see PianoController::VolumeToPercent)
            const int percent = roundToInt(volumeSlider->getValue());
            volumeLabel->setText(String(percent) + "%", NotificationType::dontSendNotification);
            if (percent != pianoController.GetSongAudioVolume())
            {
                inVolumeChange++;
                pianoController.SetSongAudioVolume(percent);
            }
        }
        else
        {
        inVolumeChange++;
		volumeLabel->setText(String(volumeSlider->getValue()), NotificationType::dontSendNotification);
        pianoController.SetVolume(PianoController::chMidiMaster, volumeSlider->getValue());
        }
        //[/UserSliderCode_volumeSlider]
    }
    else if (sliderThatWasMoved == tempoSlider.get())
    {
        //[UserSliderCode_tempoSlider] -- add your slider handling code here..
        sliderTempo = tempoSlider->getValue();
		tempoLabel->setText(String(sliderTempo), NotificationType::dontSendNotification);
        pianoController.SetTempo(tempoSlider->getValue());
        //[/UserSliderCode_tempoSlider]
    }
    else if (sliderThatWasMoved == transposeSlider.get())
    {
        //[UserSliderCode_transposeSlider] -- add your slider handling code here..
        inTransposeChange++;
		transposeLabel->setText((transposeSlider->getValue() > 0 ? "+" : "") +
			String(transposeSlider->getValue()), NotificationType::dontSendNotification);
        pianoController.SetTranspose(transposeSlider->getValue());
        //[/UserSliderCode_transposeSlider]
    }

    //[UsersliderValueChanged_Post]
    //[/UsersliderValueChanged_Post]
}

void PlaybackComponent::buttonClicked (Button* buttonThatWasClicked)
{
    //[UserbuttonClicked_Pre]
    //[/UserbuttonClicked_Pre]

    if (buttonThatWasClicked == playButton.get())
    {
        //[UserButtonCode_playButton] -- add your button handler code here..
        pianoController.GetPlaying() ? pianoController.Pause() : pianoController.Play();
        //[/UserButtonCode_playButton]
    }
    else if (buttonThatWasClicked == rewindButton.get())
    {
        //[UserButtonCode_rewindButton] -- add your button handler code here..
        if (longPressDone)
        {
            longPressDone = false; // held: already jumped to the beginning
            return;
        }
        if (GuiHelper::TouchUi())
        {
            stepByTouch(rewindButton.get(), false);
            return;
        }
        pianoController.SetPosition({pianoController.GetPosition().measure -
        	(ModifierKeys::getCurrentModifiers().isShiftDown() ? 0 : 1),
        	(ModifierKeys::getCurrentModifiers().isShiftDown() ? pianoController.GetPosition().beat - 1 : 1)});
        //[/UserButtonCode_rewindButton]
    }
    else if (buttonThatWasClicked == forwardButton.get())
    {
        //[UserButtonCode_forwardButton] -- add your button handler code here..
        if (longPressDone)
        {
            longPressDone = false; // held: already jumped to the end
            return;
        }
        if (GuiHelper::TouchUi())
        {
            stepByTouch(forwardButton.get(), true);
            return;
        }
        const PianoController::Position position = pianoController.GetPosition();
        const bool beat = ModifierKeys::getCurrentModifiers().isShiftDown();
        // not past the last measure (see lastMeasure)
        const int measure = beat ? position.measure :
        	std::min(position.measure + 1, std::max(lastMeasure(), position.measure));
        pianoController.SetPosition({measure, beat ? position.beat + 1 : 1});
        //[/UserButtonCode_forwardButton]
    }
    else if (buttonThatWasClicked == chooseSongButton.get())
    {
        //[UserButtonCode_chooseSongButton] -- add your button handler code here..
        chooseSong();
        //[/UserButtonCode_chooseSongButton]
    }
    else if (buttonThatWasClicked == backingPartButton.get())
    {
        //[UserButtonCode_backingPartButton] -- add your button handler code here..
        pianoController.SetPart(PianoController::paBacking, !pianoController.GetPart(PianoController::paBacking));
        //[/UserButtonCode_backingPartButton]
    }
    else if (buttonThatWasClicked == leftPartButton.get())
    {
        //[UserButtonCode_leftPartButton] -- add your button handler code here..
        pianoController.SetPart(PianoController::paLeft, !pianoController.GetPart(PianoController::paLeft));
        //[/UserButtonCode_leftPartButton]
    }
    else if (buttonThatWasClicked == rightPartButton.get())
    {
        //[UserButtonCode_rightPartButton] -- add your button handler code here..
        pianoController.SetPart(PianoController::paRight, !pianoController.GetPart(PianoController::paRight));
        //[/UserButtonCode_rightPartButton]
    }
    else if (buttonThatWasClicked == guideButton.get())
    {
        //[UserButtonCode_guideButton] -- add your button handler code here..
        //[/UserButtonCode_guideButton]
    }
    else if (buttonThatWasClicked == loopButton.get())
    {
        //[UserButtonCode_loopButton] -- add your button handler code here..
        loopButtonClicked();
        //[/UserButtonCode_loopButton]
    }
    else if (buttonThatWasClicked == lightsButton.get())
    {
        //[UserButtonCode_lightsButton] -- add your button handler code here..
        //[/UserButtonCode_lightsButton]
    }
    else if (buttonThatWasClicked == networkPlaybackButton.get())
    {
        //[UserButtonCode_networkPlaybackButton] -- add your button handler code here..
        // only the chosen radio button (the others are notified when switched off);
        // asynchronously: loading the song again may take a moment
        if (networkPlaybackButton->getToggleState())
        {
            settings.playbackSource = "network"; // used again at the next start
            settings.Save();
            GuiHelper::CallAsync(this, [this](){pianoController.SetPlaybackSource(PianoController::psPiano);});
        }
        //[/UserButtonCode_networkPlaybackButton]
    }
    else if (buttonThatWasClicked == usbPlaybackButton.get())
    {
        //[UserButtonCode_usbPlaybackButton] -- add your button handler code here..
        if (usbPlaybackButton->getToggleState())
        {
            settings.playbackSource = "usb";
            settings.Save();
            GuiHelper::CallAsync(this, [this](){pianoController.SetPlaybackSource(PianoController::psLocal);});
        }
        //[/UserButtonCode_usbPlaybackButton]
    }
    else if (buttonThatWasClicked == midiDevicePlaybackButton.get())
    {
        //[UserButtonCode_midiDevicePlaybackButton] -- add your button handler code here..
        if (midiDevicePlaybackButton->getToggleState())
        {
            settings.playbackSource = "device";
            settings.Save();
            GuiHelper::CallAsync(this, [this](){pianoController.SetPlaybackSource(PianoController::psMidiDevice);});
        }
        //[/UserButtonCode_midiDevicePlaybackButton]
    }

    //[UserbuttonClicked_Post]
    // only the chosen radio button (the other one is notified when switched off)
    if (buttonThatWasClicked == livePianoButton.get() && livePianoButton->getToggleState())
    {
        setLivePlayOnPiano(true);
    }
    else if (buttonThatWasClicked == liveMixerButton.get() && liveMixerButton->getToggleState())
    {
        setLivePlayOnPiano(false);
    }
    //[/UserbuttonClicked_Post]
}



//[MiscUserCode] You can add your own definitions of your custom methods or any other code here...
void PlaybackComponent::chooseSong()
{
	if (onChooseSong)
	{
		onChooseSong();
		return;
	}
	chooseSongFile();
}

void PlaybackComponent::loadSongFile(const File& file)
{
	songLabel->setText(TRANS("Loading..."), NotificationType::dontSendNotification);
	const URL url(file);
	GuiHelper::CallAsync(this, [=](){loadSong(url);});
}

void PlaybackComponent::chooseSongFile()
{
	GuiHelper::ShowFileOpenDialogAsync(TRANS("Please select the song you want to load..."),
		settings.workingDirectory, "*.mid",
		[this, self = Component::SafePointer<Component>(this)](const URL& url)
		{
			if (self == nullptr) return; // deleted meanwhile
			settings.workingDirectory = url.getLocalFile().getParentDirectory().getFullPathName();
			settings.Save();
			songLabel->setText(TRANS("Loading..."), NotificationType::dontSendNotification);
			GuiHelper::CallAsync(this, [=](){loadSong(url);});
		});
}

void PlaybackComponent::loadSong(const URL& url)
{
	// generate access token on sandboxed platforms (iOS)
	std::unique_ptr<InputStream> inp(url.createInputStream(false));

	File file(url.getLocalFile());
	MidiFile midiFile;
	if (inp == nullptr || !LocalSongPlayer::ReadMidiFile(*inp, midiFile))
	{
		songLabel->setText(TRANS("Error reading file"), NotificationType::dontSendNotification);
		return;
	}

	if (!pianoController.LoadSong(file))
	{
		songLabel->setText(TRANS("Error loading midi"), NotificationType::dontSendNotification);
		return;
	}

	// remembered for the next start (with USB playback the song is loaded again)
	settings.lastSong = file.getFullPathName();
	settings.Save();
}

void PlaybackComponent::PianoStateChanged(PianoController::Aspect aspect, PianoController::Channel channel)
{
	if (aspect == PianoController::apPosition || aspect == PianoController::apLength ||
		aspect == PianoController::apPlayback || aspect == PianoController::apTempo ||
		aspect == PianoController::apTranspose || aspect == PianoController::apLoop ||
		aspect == PianoController::apSongName)
	{
		GuiHelper::CallAsync(this, [=](){updatePlaybackState(aspect);});
	}
	else if (aspect == PianoController::apVolume && channel == PianoController::chMidiMaster)
	{
		// the counter is used on the message thread only (this may be another thread)
		GuiHelper::CallAsync(this, [=]()
			{
				if (inVolumeChange && inVolumeChange--) return;
				updateChannelState();
			});
	}
	else if (aspect == PianoController::apGuide || aspect == PianoController::apStreamLights ||
		aspect == PianoController::apPart)
	{
		GuiHelper::CallAsync(this, [=](){updateSettingsState();});
	}

	if (aspect == PianoController::apConnection || aspect == PianoController::apLength ||
		aspect == PianoController::apPlaybackSource || aspect == PianoController::apSongLoaded ||
		aspect == PianoController::apSongAudio)
	{
		GuiHelper::CallAsync(this, [=](){updateEnabledControls();});
	}

	if (aspect == PianoController::apPlaybackSource)
	{
		GuiHelper::CallAsync(this, [=](){updatePlaybackSourceState(); updateSettingsState();});
	}

	if (aspect == PianoController::apConnection)
	{
		GuiHelper::CallAsync(this, [=]()
			{
				inVolumeChange = 0;
				inTransposeChange = 0;
				sliderTempo = 0;
			});
	}
}

void PlaybackComponent::updatePlaybackState(PianoController::Aspect aspect)
{
	if (aspect == PianoController::apPosition)
	{
		positionLabel->setText(String::formatted("%03d", pianoController.GetPosition().measure),
			NotificationType::dontSendNotification);
		positionSlider->setValue(pianoController.GetPosition().measure, NotificationType::dontSendNotification);
	}
	else if (aspect == PianoController::apLength)
	{
		// with a score the song ends with the last measure of the score
		int songLength = pianoController.GetScoreEnd().measure > 0 ? lastMeasure() :
			pianoController.GetLength().measure > 0 ? pianoController.GetLength().measure : 1;
		lengthLabel->setText(String::formatted("%03d", songLength), NotificationType::dontSendNotification);
		positionSlider->setRange(1, std::max(songLength, 2), 1);
	}
	else if (aspect == PianoController::apPlayback)
	{
		playButton->setImages(false, true, true, ImageCache::getFromMemory(
				pianoController.GetPlaying() ? BinaryData::buttonpause_png : BinaryData::buttonplay_png,
				pianoController.GetPlaying() ? BinaryData::buttonpause_pngSize : BinaryData::buttonplay_pngSize),
				1.000f, Colour (0x00000000), Image(), 0.750f, Colour (0x00000000), Image(), 1.000f, Colour (0x00000000));
		playButton->setTooltip(pianoController.GetPlaying() ? TRANS("Pause") : TRANS("Play"));
	}
	else if (aspect == PianoController::apTempo)
	{
		if (sliderTempo > 0 && pianoController.GetTempo() != sliderTempo) return;
		sliderTempo = 0;
		tempoLabel->setText(String(pianoController.GetTempo()), NotificationType::dontSendNotification);
		tempoSlider->setValue(pianoController.GetTempo(), NotificationType::dontSendNotification);
		updateSpeedState();
	}
	else if (aspect == PianoController::apTranspose)
	{
		if (inTransposeChange && inTransposeChange--) return;
		transposeLabel->setText((pianoController.GetTranspose() > 0 ? "+" : "") +
			String(pianoController.GetTranspose()), NotificationType::dontSendNotification);
		transposeSlider->setValue(pianoController.GetTranspose(), NotificationType::dontSendNotification);
	}
	else if (aspect == PianoController::apLoop)
	{
		bool loopSet = pianoController.GetLoop().begin.measure > 0;
		bool loopHalf = pianoController.GetLoopStart().measure > 0;
		loopButton->setImages(false, true, true, ImageCache::getFromMemory(
			loopHalf ? BinaryData::buttonabloophalf_png : BinaryData::buttonabloop_png,
			loopHalf ? BinaryData::buttonabloophalf_pngSize : BinaryData::buttonabloop_pngSize),
			1.000f, Colour (0x00000000), Image(), 0.750f, Colour (0x00000000), Image(), 1.000f, Colour (0x00000000));
		loopButton->setToggleState(loopSet || loopHalf, NotificationType::dontSendNotification);
	}
	else if (aspect == PianoController::apSongName)
	{
		bool songLoaded = pianoController.GetSongName().isNotEmpty() &&
			pianoController.GetSongName() != "/SONG/NEW SONG" &&
			pianoController.GetSongName() != "\\SONG\\NEW SONG";
		// a song of the piano is shown with its title
		const String songPath = pianoController.GetSongName().replaceCharacter('\\', '/');
		const Song* presetSong = songPath.startsWith("/SONG/") ? Presets::FindSong("PRESET:" + songPath) : nullptr;
		songLabel->setText(!songLoaded ? GuiHelper::TouchText(TRANS("Click here and select a Song"), TRANS("Touch here and select a Song")) :
			presetSong != nullptr ? presetSong->title :
			File(pianoController.GetSongName()).getFileNameWithoutExtension(),
			NotificationType::dontSendNotification);
	}
}

void PlaybackComponent::updateChannelState()
{
	if (pianoController.IsSongAudioActive())
	{
		// the recorded sound: 0..100%, the whole way of the slider (127 of the others is 100%)
		const int percent = pianoController.GetSongAudioVolume();
		volumeSlider->setRange(0, 100, 1);
		volumeLabel->setText(String(percent) + "%", NotificationType::dontSendNotification);
		volumeSlider->setValue(percent, NotificationType::dontSendNotification);
		return;
	}
	volumeSlider->setRange(0, 127, 1);
	volumeLabel->setText(String(pianoController.GetVolume(PianoController::chMidiMaster)),
	 	NotificationType::dontSendNotification);
	volumeSlider->setValue(pianoController.GetVolume(PianoController::chMidiMaster),
		NotificationType::dontSendNotification);
}

void PlaybackComponent::updateSettingsState()
{
	// Stream Lights and Guide are functions of the piano's own player
	bool pianoPlayer = pianoController.IsConnected() && !pianoController.IsLocalPlayback();
	guideButton->setToggleState(pianoController.GetGuide() && pianoPlayer, NotificationType::dontSendNotification);
	lightsButton->setToggleState(pianoController.GetStreamLights() && pianoPlayer, NotificationType::dontSendNotification);
	backingPartButton->setToggleState(pianoController.GetPart(PianoController::paBacking) && pianoController.IsReady(), NotificationType::dontSendNotification);
	leftPartButton->setToggleState(pianoController.GetPart(PianoController::paLeft) && pianoController.IsReady(), NotificationType::dontSendNotification);
	rightPartButton->setToggleState(pianoController.GetPart(PianoController::paRight) && pianoController.IsReady(), NotificationType::dontSendNotification);
}

void PlaybackComponent::updateEnabledControls()
{
	for (Component* co : getChildren())
	{
		co->setEnabled(pianoController.IsReady() && pianoController.IsSongLoaded());
	}

	// a general MIDI device (no piano) can also play songs
	songGroup->setEnabled(pianoController.IsReady());
	songLabel->setEnabled(pianoController.IsReady());
	chooseSongButton->setEnabled(pianoController.IsReady());

	// Stream Lights and Guide are functions of the piano's own player
	guideButton->setEnabled(guideButton->isEnabled() && !pianoController.IsLocalPlayback());
	lightsButton->setEnabled(lightsButton->isEnabled() && !pianoController.IsLocalPlayback());

	// the speed only with the own player (USB, MIDI device); grey with the piano's player
	const bool local = pianoController.IsLocalPlayback();
	for (Component* component : {(Component*)&speedTitleLabel, (Component*)&speedSlider, (Component*)&speedLabel})
	{
		component->setEnabled(component->isEnabled() && local);
	}
	updateSpeedState();

	// The recorded sound of the song: it has its own tempo and key, so the levels of its
	// parts stand in the rows of Tempo, Speed and Transpose. A part can be switched and set
	// only if the parts were recorded separately and the song has that part.
	const bool audio = pianoController.IsSongAudioActive();
	for (Component* component : {(Component*)tempoTitleLabel.get(), (Component*)tempoSlider.get(), (Component*)tempoLabel.get(),
		(Component*)&speedTitleLabel, (Component*)&speedSlider, (Component*)&speedLabel,
		(Component*)transposeTitleLabel.get(), (Component*)transposeSlider.get(), (Component*)transposeLabel.get()})
	{
		component->setVisible(!audio);
	}
	Button* const partButtons[NumPartLevels] = {rightPartButton.get(), leftPartButton.get(), backingPartButton.get()};
	const bool separate = pianoController.HasSongAudioParts();
	for (int part = 0; part < NumPartLevels; part++)
	{
		const bool has = audio && pianoController.HasSongAudioPart((PianoController::Part)part);
		// a recording in one file: the three sliders set its one level together; the parts
		// cannot be switched
		const bool settable = has || (audio && !separate);
		for (Component* component : {(Component*)&partLevelTitleLabel[part], (Component*)&partLevelSlider[part], (Component*)&partLevelLabel[part]})
		{
			component->setVisible(audio);
			component->setEnabled(settable);
		}
		if (audio && !has)
		{
			partButtons[part]->setEnabled(false);
		}
	}
	updatePartLevelState();
	updateChannelState(); // (the Volume: in percent while the recorded sound is played)

	// the player can be chosen also without a loaded song
	updatePlaybackSourceState();
}

void PlaybackComponent::updatePartLevelState()
{
	for (int part = 0; part < NumPartLevels; part++)
	{
		if (partLevelSlider[part].isMouseButtonDown())
		{
			continue; // being dragged: the value set is shown
		}
		const int level = pianoController.GetSongAudioLevel((PianoController::Part)part);
		partLevelSlider[part].setValue(level, NotificationType::dontSendNotification);
		partLevelLabel[part].setText(String(level) + "%", NotificationType::dontSendNotification);
	}
}

void PlaybackComponent::updateSpeedState()
{
	if (speedSlider.isMouseButtonDown())
	{
		return; // being dragged: the value set is shown
	}
	const int speed = pianoController.GetSpeed();
	speedSlider.setValue(speed, NotificationType::dontSendNotification);
	speedLabel.setText(String(speed) + "%", NotificationType::dontSendNotification);
}

void PlaybackComponent::updatePlaybackSourceState()
{
	const PianoController::PlaybackSource source = pianoController.GetPlaybackSource();
	networkPlaybackButton->setToggleState(source == PianoController::psPiano, NotificationType::dontSendNotification);
	usbPlaybackButton->setToggleState(source == PianoController::psLocal, NotificationType::dontSendNotification);
	midiDevicePlaybackButton->setToggleState(source == PianoController::psMidiDevice, NotificationType::dontSendNotification);
	networkPlaybackButton->setEnabled(pianoController.IsNetworkPlaybackAvailable());
	usbPlaybackButton->setEnabled(pianoController.IsLocalPlaybackAvailable());
	// from audio file: only if the loaded song has a recording (for a song without one the
	// program chooses another player, see PianoController::LoadSong)
	audioPlaybackButton->setToggleState(source == PianoController::psAudioFile, NotificationType::dontSendNotification);
	audioPlaybackButton->setEnabled(pianoController.SongHasAudio());
	playSourceLabel->setEnabled(pianoController.IsNetworkPlaybackAvailable() ||
		pianoController.IsLocalPlaybackAvailable() || pianoController.IsMidiDevicePlaybackAvailable());

	// Live Play: on the piano only if its second port is available (the Mixer otherwise)
	const bool onPiano = pianoController.IsLivePlayOnPianoKeyboard();
	livePianoButton->setToggleState(onPiano, NotificationType::dontSendNotification);
	liveMixerButton->setToggleState(!onPiano, NotificationType::dontSendNotification);
	livePianoButton->setEnabled(pianoController.IsLivePianoKeyboardAvailable());
	liveMixerButton->setEnabled(true);
	livePlayLabel->setEnabled(true);
}

// The choice is saved in the settings (and in registration memories); the scene applies
// it to the piano controller.
void PlaybackComponent::setLivePlayOnPiano(bool onPiano)
{
	settings.livePlayOnPiano = onPiano;
	settings.Save();
	settings.sendChangeMessage();
}

// Holding the rewind or forward button for a second jumps to the beginning or to the
// last measure of the song, still while the button is held.
void PlaybackComponent::mouseDown(const MouseEvent& event)
{
	if ((event.eventComponent == rewindButton.get() || event.eventComponent == forwardButton.get()) &&
		event.mods.isLeftButtonDown())
	{
		longPressDone = false;
		const int id = ++longPressId;
		const bool end = event.eventComponent == forwardButton.get();
		Component::SafePointer<PlaybackComponent> self(this);
		Timer::callAfterDelay(LongPressMs, [self, id, end]()
			{
				if (self != nullptr && self->longPressId == id)
				{
					self->longPressDone = true;
					self->jumpToSongEdge(end);
				}
			});
	}
}

void PlaybackComponent::jumpToSongEdge(bool end)
{
	if (!pianoController.IsSongLoaded())
	{
		return;
	}
	const int measure = end ? lastMeasure() : 1;
	pianoController.SetPosition({measure, 1});
}

// The last measure of the song that can be played (see PianoController::GetLastMeasure):
// with a score, its last measure.
// iPad: there is no Shift for the step by beats. A touch steps a beat, at once (it does
// not wait for a second touch); a second touch on the same button within DoubleTouchMs
// makes it a jump by measures, counted from the position before the first touch: back
// to the beginning of the measure (from its first beat: to the previous measure),
// forward to the next measure (not past the last one). A third quick touch begins anew.
void PlaybackComponent::stepByTouch(Button* button, bool forward)
{
	const uint32 now = Time::getMillisecondCounter();
	if (button == stepTouchButton && now - stepTouchTime <= (uint32)DoubleTouchMs)
	{
		stepTouchButton = nullptr;
		const PianoController::Position start = stepTouchStart;
		const int measure = forward ? std::min(start.measure + 1, std::max(lastMeasure(), start.measure)) :
			start.beat > 1 ? start.measure : start.measure - 1;
		pianoController.SetPosition({measure, 1});
		return;
	}
	const PianoController::Position position = pianoController.GetPosition();
	stepTouchButton = button;
	stepTouchTime = now;
	stepTouchStart = position;
	pianoController.SetPosition({position.measure, position.beat + (forward ? 1 : -1)});
}

int PlaybackComponent::lastMeasure()
{
	return pianoController.GetLastMeasure();
}

void PlaybackComponent::mouseUp(const MouseEvent& event)
{
	if (event.eventComponent == rewindButton.get() || event.eventComponent == forwardButton.get())
	{
		longPressId++; // released: a running timer does not jump any more
	}

	if (event.eventComponent == songGroup.get() ||
		event.eventComponent == songLabel.get())
	{
		chooseSong();
	}
	else if (event.eventComponent == lightsButton.get() && event.mods.isLeftButtonDown() &&
		(event.eventTime - event.mouseDownTime).inSeconds() < 0.8 && !menuShown)
	{
        pianoController.SetStreamLights(!pianoController.GetStreamLights());
	}
	else if (event.eventComponent == lightsButton.get() && !menuShown &&
		(event.mods.isPopupMenu() || (event.eventTime - event.mouseDownTime).inSeconds() >= 0.8))
	{
		showStreamLightsMenu();
	}
	else if (event.eventComponent == guideButton.get() && event.mods.isLeftButtonDown() &&
		(event.eventTime - event.mouseDownTime).inSeconds() < 0.8 && !menuShown)
	{
        pianoController.SetGuide(!pianoController.GetGuide());
	}
	else if (event.eventComponent == guideButton.get() && !menuShown &&
		(event.mods.isPopupMenu() || (event.eventTime - event.mouseDownTime).inSeconds() >= 0.8))
	{
		showGuideMenu();
	}
}

void PlaybackComponent::mouseDoubleClick(const MouseEvent& event)
{
	if (event.eventComponent == volumeSlider.get() ||
		event.eventComponent == volumeTitleLabel.get() ||
		event.eventComponent == volumeLabel.get())
	{
		pianoController.ResetVolume(PianoController::chMidiMaster);
	}
	else if (event.eventComponent == tempoSlider.get() ||
		event.eventComponent == tempoTitleLabel.get() ||
		event.eventComponent == tempoLabel.get())
	{
		// the song's own tempo (with the own player also the speed 100%)
		pianoController.ResetTempo();
	}
	else if ((event.eventComponent == &speedSlider || event.eventComponent == &speedTitleLabel ||
		event.eventComponent == &speedLabel) && speedSlider.isEnabled())
	{
		pianoController.SetSpeed(PianoController::DefaultSpeed);
	}
	else if (event.eventComponent == transposeSlider.get() ||
		event.eventComponent == transposeTitleLabel.get() ||
		event.eventComponent == transposeLabel.get())
	{
		pianoController.SetTranspose(PianoController::DefaultTranspose);
	}
	else
	{
		// the level of a part of the recorded sound: as recorded
		for (int part = 0; part < NumPartLevels; part++)
		{
			if ((event.eventComponent == &partLevelSlider[part] || event.eventComponent == &partLevelTitleLabel[part] ||
				event.eventComponent == &partLevelLabel[part]) && partLevelSlider[part].isEnabled())
			{
				pianoController.SetSongAudioLevel((PianoController::Part)part, PianoController::DefaultAudioLevel);
				return;
			}
		}
	}
}

void PlaybackComponent::loopButtonClicked()
{
	bool loopSet = pianoController.GetLoop().begin.measure > 0;
	bool loopHalf = pianoController.GetLoopStart().measure > 0;

	if (loopSet)
	{
		pianoController.ResetLoop();
	}
	else if (loopHalf && pianoController.GetLoopStart() == pianoController.GetPosition())
	{
		pianoController.SetLoopStart({0,0});
	}
	else if (loopHalf)
	{
		pianoController.SetLoop({pianoController.GetLoopStart(), pianoController.GetPosition()});
	}
	else
	{
		pianoController.SetLoopStart(pianoController.GetPosition());
	}
}

void PlaybackComponent::showStreamLightsMenu()
{
	PopupMenu menu;
	menu.addSectionHeader(TRANS("STREAM LIGHTS SPEED"));
	menu.addItem(1, TRANS("Fast"), true, pianoController.GetStreamFast());
	menu.addItem(2, TRANS("Slow"), true, !pianoController.GetStreamFast());

	menuShown = true;

	GuiHelper::ShowMenuAsync(menu, lightsButton.get(),
		[this, self = Component::SafePointer<Component>(this)](int result)
		{
			if (self == nullptr) return; // deleted meanwhile
			menuShown = false;

			if (result > 0)
			{
				pianoController.SetStreamFast(result == 1);
			}
		});

	menuShown = false;
}

void PlaybackComponent::showGuideMenu()
{
	PopupMenu menu;
	menu.addSectionHeader(TRANS("GUIDE TYPE"));
	menu.addItem(100 + PianoController::gtCorrectKey, TRANS("Correct Key"), true, pianoController.GetGuideType() == PianoController::gtCorrectKey);
	menu.addItem(100 + PianoController::gtAnyKey, TRANS("Any Key"), true, pianoController.GetGuideType() == PianoController::gtAnyKey);
	menu.addItem(100 + PianoController::gtYourTempo, TRANS("Your Tempo"), true, pianoController.GetGuideType() == PianoController::gtYourTempo);

	menuShown = true;

	GuiHelper::ShowMenuAsync(menu, guideButton.get(),
		[this, self = Component::SafePointer<Component>(this)](int result)
		{
			if (self == nullptr) return; // deleted meanwhile
			menuShown = false;

			if (result > 0)
			{
				pianoController.SetGuideType((PianoController::GuideType)(result - 100));
			}
		});

	menuShown = false;
}
//[/MiscUserCode]


//==============================================================================
#if 0
/*  -- Projucer information section --

    This is where the Projucer stores the metadata that describe this GUI layout, so
    make changes in here at your peril!

BEGIN_JUCER_METADATA

<JUCER_COMPONENT documentType="Component" className="PlaybackComponent" componentName=""
                 parentClasses="public Component, public PianoController::Listener"
                 constructorParams="Settings&amp; settings, PianoController&amp; pianoController"
                 variableInitialisers="settings(settings), pianoController(pianoController)"
                 snapPixels="8" snapActive="1" snapShown="1" overlayOpacity="0.330"
                 fixedSize="0" initialWidth="290" initialHeight="506">
  <BACKGROUND backgroundColour="ff323e44">
    <RECT pos="0 0 0M 58" fill="solid: ff4e5b62" hasStroke="0"/>
    <RECT pos="-4 156 -8M 1" fill="solid: ff4e5b62" hasStroke="0"/>
    <RECT pos="1R 0 1 0M" fill="solid: ff4e5b62" hasStroke="0"/>
  </BACKGROUND>
  <GROUPCOMPONENT name="Song" id="4e6df4a0ae6e851b" memberName="songGroup" virtualName=""
                  explicitFocusOrder="0" pos="0 -8 0M 70" title="Song" textpos="36"/>
  <LABEL name="Song Label" id="8682794e760bce8" memberName="songLabel"
         virtualName="" explicitFocusOrder="0" pos="12 16 59M 29M" posRelativeX="4e6df4a0ae6e851b"
         posRelativeY="4e6df4a0ae6e851b" posRelativeW="4e6df4a0ae6e851b"
         posRelativeH="4e6df4a0ae6e851b" edTextCol="ff000000" edBkgCol="0"
         labelText="Click here and select a Song" editableSingleClick="0"
         editableDoubleClick="0" focusDiscardsChanges="0" fontname="Default font"
         fontsize="23.7" kerning="0.0" bold="0" italic="0" justification="33"/>
  <GROUPCOMPONENT name="Playback" id="c7b94b60aa96c6e2" memberName="playbackGroup"
                  virtualName="" explicitFocusOrder="0" pos="0 8R 0M 450" posRelativeY="4e6df4a0ae6e851b"
                  title="Playback" textpos="36"/>
  <SLIDER name="Song Position slider" id="3f9d3a942dcf1d69" memberName="positionSlider"
          virtualName="" explicitFocusOrder="0" pos="48 22 96M 24" posRelativeX="c7b94b60aa96c6e2"
          posRelativeY="c7b94b60aa96c6e2" posRelativeW="c7b94b60aa96c6e2"
          tooltip="Song position" min="1.0" max="999.0" int="1.0" style="LinearHorizontal"
          textBoxPos="NoTextBox" textBoxEditable="0" textBoxWidth="80"
          textBoxHeight="20" skewFactor="1.0" needsCallback="1"/>
  <LABEL name="Song Position Label" id="17ac2967e993dc43" memberName="positionLabel"
         virtualName="" explicitFocusOrder="0" pos="8 24 36 20" posRelativeY="c7b94b60aa96c6e2"
         tooltip="Current measure" edTextCol="ff000000" edBkgCol="0" labelText="001"
         editableSingleClick="0" editableDoubleClick="0" focusDiscardsChanges="0"
         fontname="Default font" fontsize="15.0" kerning="0.0" bold="0"
         italic="0" justification="33"/>
  <LABEL name="Song Length Label" id="537604aa6486f948" memberName="lengthLabel"
         virtualName="" explicitFocusOrder="0" pos="8Rr 24 36 20" posRelativeX="c7b94b60aa96c6e2"
         posRelativeY="c7b94b60aa96c6e2" tooltip="Number of measures"
         edTextCol="ff000000" edBkgCol="0" labelText="001" editableSingleClick="0"
         editableDoubleClick="0" focusDiscardsChanges="0" fontname="Default font"
         fontsize="15.0" kerning="0.0" bold="0" italic="0" justification="34"/>
  <IMAGEBUTTON name="Play Button" id="e85b378cc3166e44" memberName="playButton"
               virtualName="" explicitFocusOrder="0" pos="59 60 40 28" posRelativeY="c7b94b60aa96c6e2"
               tooltip="Play/pause" buttonText="Play" connectedEdges="0" needsCallback="1"
               radioGroupId="0" keepProportions="1" resourceNormal="BinaryData::buttonplay_png"
               opacityNormal="1.0" colourNormal="0" resourceOver="" opacityOver="0.75"
               colourOver="0" resourceDown="" opacityDown="1.0" colourDown="0"/>
  <IMAGEBUTTON name="Rewind Button" id="e7074d9d71bdc0e6" memberName="rewindButton"
               virtualName="" explicitFocusOrder="0" pos="14 60 40 28" posRelativeY="c7b94b60aa96c6e2"
               tooltip="Jump to previous measure (hold for 1 s: to the beginning of the song)" buttonText="Rewind" connectedEdges="0"
               needsCallback="1" radioGroupId="0" keepProportions="1" resourceNormal="BinaryData::buttonrewind_png"
               opacityNormal="1.0" colourNormal="0" resourceOver="" opacityOver="0.75"
               colourOver="0" resourceDown="" opacityDown="1.0" colourDown="0"/>
  <IMAGEBUTTON name="Forward Button" id="80a800a526f191f0" memberName="forwardButton"
               virtualName="" explicitFocusOrder="0" pos="104 60 40 28" posRelativeY="c7b94b60aa96c6e2"
               tooltip="Jump to next measure (hold for 1 s: to the last measure)" buttonText="Play" connectedEdges="0"
               needsCallback="1" radioGroupId="0" keepProportions="1" resourceNormal="BinaryData::buttonfastforward_png"
               opacityNormal="1.0" colourNormal="0" resourceOver="" opacityOver="0.75"
               colourOver="0" resourceDown="" opacityDown="1.0" colourDown="0"/>
  <IMAGEBUTTON name="Choose Song Button" id="290d61a1138635c0" memberName="chooseSongButton"
               virtualName="" explicitFocusOrder="0" pos="20Rc 25 20 24" posRelativeX="4e6df4a0ae6e851b"
               posRelativeY="4e6df4a0ae6e851b" buttonText="Choose" connectedEdges="0"
               needsCallback="1" radioGroupId="0" keepProportions="1" resourceNormal="BinaryData::buttonexpand_png"
               opacityNormal="1.0" colourNormal="0" resourceOver="" opacityOver="0.75"
               colourOver="0" resourceDown="" opacityDown="1.0" colourDown="0"/>
  <TEXTBUTTON name="Backing Part Button" id="c44e73ef2ac29304" memberName="backingPartButton"
              virtualName="" explicitFocusOrder="0" pos="14 142 86 28" posRelativeY="c7b94b60aa96c6e2"
              buttonText="Backing" connectedEdges="0" needsCallback="1" radioGroupId="0"/>
  <LABEL name="Part Label" id="35efabd1f34f8989" memberName="partLabel"
         virtualName="" explicitFocusOrder="0" pos="8 110 136 24" posRelativeY="c7b94b60aa96c6e2"
         tooltip="Playback part" edTextCol="ff000000" edBkgCol="0" labelText="Part"
         editableSingleClick="0" editableDoubleClick="0" focusDiscardsChanges="0"
         fontname="Default font" fontsize="15.0" kerning="0.0" bold="0"
         italic="0" justification="33"/>
  <TEXTBUTTON name="Left Part Button" id="e9e1457f74b6fe2f" memberName="leftPartButton"
              virtualName="" explicitFocusOrder="0" pos="103 142 86 28" posRelativeY="c7b94b60aa96c6e2"
              buttonText="Left" connectedEdges="0" needsCallback="1" radioGroupId="0"/>
  <TEXTBUTTON name="Right Part Button" id="7413d6f9d0d8d631" memberName="rightPartButton"
              virtualName="" explicitFocusOrder="0" pos="192 142 86 28" posRelativeX="c7b94b60aa96c6e2"
              posRelativeY="c7b94b60aa96c6e2" buttonText="Right" connectedEdges="0"
              needsCallback="1" radioGroupId="0"/>
  <IMAGEBUTTON name="Guide Button" id="21ab7b81d08c0a5a" memberName="guideButton"
               virtualName="" explicitFocusOrder="0" pos="193 60 40 28" posRelativeX="c7b94b60aa96c6e2"
               posRelativeY="c7b94b60aa96c6e2" tooltip="Guide mode (wait for note; only with the piano's own player)"
               buttonText="Guide" connectedEdges="0" needsCallback="1" radioGroupId="0"
               keepProportions="1" resourceNormal="BinaryData::buttonguide_png"
               opacityNormal="1.0" colourNormal="0" resourceOver="" opacityOver="0.75"
               colourOver="0" resourceDown="" opacityDown="1.0" colourDown="0"/>
  <IMAGEBUTTON name="Loop Button" id="f6f613d6939aee17" memberName="loopButton"
               virtualName="" explicitFocusOrder="0" pos="148 60 40 28" posRelativeY="c7b94b60aa96c6e2"
               tooltip="Repeat selected fragment (click twice to select)" buttonText="A-&gt;B Loop"
               connectedEdges="0" needsCallback="1" radioGroupId="0" keepProportions="1"
               resourceNormal="BinaryData::buttonabloop_png" opacityNormal="1.0"
               colourNormal="0" resourceOver="" opacityOver="0.75" colourOver="0"
               resourceDown="" opacityDown="1.0" colourDown="0"/>
  <IMAGEBUTTON name="Lights Button" id="ca510a4be11fdde2" memberName="lightsButton"
               virtualName="" explicitFocusOrder="0" pos="238 60 40 28" posRelativeX="c7b94b60aa96c6e2"
               posRelativeY="c7b94b60aa96c6e2" tooltip="Stream lights on/off (only with the piano's own player)"
               buttonText="Lights" connectedEdges="0" needsCallback="1" radioGroupId="0"
               keepProportions="1" resourceNormal="BinaryData::buttonlights_png"
               opacityNormal="1.0" colourNormal="0" resourceOver="" opacityOver="0.75"
               colourOver="0" resourceDown="" opacityDown="1.0" colourDown="0"/>
  <LABEL name="Volume Label" id="e9b9fa2403da7aeb" memberName="volumeTitleLabel"
         virtualName="" explicitFocusOrder="0" pos="8 282 136 24" posRelativeY="c7b94b60aa96c6e2"
         tooltip="Playback Volume" edTextCol="ff000000" edBkgCol="0" labelText="Volume"
         editableSingleClick="0" editableDoubleClick="0" focusDiscardsChanges="0"
         fontname="Default font" fontsize="15.0" kerning="0.0" bold="0"
         italic="0" justification="33"/>
  <SLIDER name="Volume Slider" id="1d5558a1e15fd965" memberName="volumeSlider"
          virtualName="" explicitFocusOrder="0" pos="8 306 16M 24" posRelativeX="c7b94b60aa96c6e2"
          posRelativeY="c7b94b60aa96c6e2" posRelativeW="c7b94b60aa96c6e2"
          tooltip="Playback Volume" min="0.0" max="127.0" int="1.0" style="LinearHorizontal"
          textBoxPos="NoTextBox" textBoxEditable="0" textBoxWidth="80"
          textBoxHeight="20" skewFactor="1.0" needsCallback="1"/>
  <LABEL name="Volume Label" id="e81fccf91e43f02a" memberName="volumeLabel"
         virtualName="" explicitFocusOrder="0" pos="9Rr 282 48 24" posRelativeY="c7b94b60aa96c6e2"
         tooltip="Playback Volume" edTextCol="ff000000" edBkgCol="0" labelText="100"
         editableSingleClick="0" editableDoubleClick="0" focusDiscardsChanges="0"
         fontname="Default font" fontsize="15.0" kerning="0.0" bold="0"
         italic="0" justification="34"/>
  <LABEL name="Tempo Label" id="41de6fa00dd29466" memberName="tempoTitleLabel"
         virtualName="" explicitFocusOrder="0" pos="8 338 136 24" posRelativeY="c7b94b60aa96c6e2"
         tooltip="Playback Tempo" edTextCol="ff000000" edBkgCol="0" labelText="Tempo"
         editableSingleClick="0" editableDoubleClick="0" focusDiscardsChanges="0"
         fontname="Default font" fontsize="15.0" kerning="0.0" bold="0"
         italic="0" justification="33"/>
  <SLIDER name="Tempo Slider" id="be0f7ca0a1c6df9a" memberName="tempoSlider"
          virtualName="" explicitFocusOrder="0" pos="8 362 16M 24" posRelativeX="c7b94b60aa96c6e2"
          posRelativeY="c7b94b60aa96c6e2" posRelativeW="c7b94b60aa96c6e2"
          tooltip="Playback Tempo" min="5.0" max="280.0" int="1.0" style="LinearHorizontal"
          textBoxPos="NoTextBox" textBoxEditable="0" textBoxWidth="80"
          textBoxHeight="20" skewFactor="1.0" needsCallback="1"/>
  <LABEL name="Tempo Label" id="cc3c03127fcd4516" memberName="tempoLabel"
         virtualName="" explicitFocusOrder="0" pos="9Rr 338 48 24" posRelativeY="c7b94b60aa96c6e2"
         tooltip="Playback Tempo" edTextCol="ff000000" edBkgCol="0" labelText="128"
         editableSingleClick="0" editableDoubleClick="0" focusDiscardsChanges="0"
         fontname="Default font" fontsize="15.0" kerning="0.0" bold="0"
         italic="0" justification="34"/>
  <LABEL name="Transpose Label" id="f18234a2e2a92be" memberName="transposeTitleLabel"
         virtualName="" explicitFocusOrder="0" pos="8 394 136 24" posRelativeY="c7b94b60aa96c6e2"
         tooltip="Playback Transpose" edTextCol="ff000000" edBkgCol="0"
         labelText="Transpose" editableSingleClick="0" editableDoubleClick="0"
         focusDiscardsChanges="0" fontname="Default font" fontsize="15.0"
         kerning="0.0" bold="0" italic="0" justification="33"/>
  <SLIDER name="Transpose Slider" id="b5af11eac08beef4" memberName="transposeSlider"
          virtualName="" explicitFocusOrder="0" pos="8 418 16M 24" posRelativeX="c7b94b60aa96c6e2"
          posRelativeY="c7b94b60aa96c6e2" posRelativeW="c7b94b60aa96c6e2"
          tooltip="Playback Transpose" min="-12.0" max="12.0" int="1.0"
          style="LinearHorizontal" textBoxPos="NoTextBox" textBoxEditable="0"
          textBoxWidth="80" textBoxHeight="20" skewFactor="1.0" needsCallback="1"/>
  <LABEL name="Transpose Label" id="de60858318a22ee1" memberName="transposeLabel"
         virtualName="" explicitFocusOrder="0" pos="9Rr 394 48 24" posRelativeY="c7b94b60aa96c6e2"
         tooltip="Playback Transpose" edTextCol="ff000000" edBkgCol="0"
         labelText="0" editableSingleClick="0" editableDoubleClick="0"
         focusDiscardsChanges="0" fontname="Default font" fontsize="15.0"
         kerning="0.0" bold="0" italic="0" justification="34"/>
  <LABEL name="Play Source Label" id="5b1f0c2d7a9e4c31" memberName="playSourceLabel"
         virtualName="" explicitFocusOrder="0" pos="8 182 136 24" posRelativeY="c7b94b60aa96c6e2"
         tooltip="Which player plays the song" edTextCol="ff000000" edBkgCol="0"
         labelText="Playback" editableSingleClick="0" editableDoubleClick="0"
         focusDiscardsChanges="0" fontname="Default font" fontsize="15.0"
         kerning="0.0" bold="0" italic="0" justification="33"/>
  <TOGGLEBUTTON name="Network Playback Button" id="8d3e6a4b2c1f5e70" memberName="networkPlaybackButton"
                virtualName="" explicitFocusOrder="0" pos="10 206 268 24" posRelativeY="c7b94b60aa96c6e2"
                tooltip="The piano's own player plays the song (uploaded over USB or the network). Stream Lights and Guide work only with it; the speed cannot be set here."
                buttonText="Piano's own player" connectedEdges="0" needsCallback="1"
                radioGroupId="1" state="1"/>
  <TOGGLEBUTTON name="USB Playback Button" id="e27c9b58f4a0d613" memberName="usbPlaybackButton"
                virtualName="" explicitFocusOrder="0" pos="10 230 268 24" posRelativeY="c7b94b60aa96c6e2"
                tooltip="ConPianist's own player plays the song with the piano's sound (USB). Stream Lights and Guide do not work here."
                buttonText="Own player on the piano" connectedEdges="0" needsCallback="1" radioGroupId="1"
                state="0"/>
  <TOGGLEBUTTON name="MIDI Device Playback Button" id="4c9a7e21b6d05f38" memberName="midiDevicePlaybackButton"
                virtualName="" explicitFocusOrder="0" pos="10 254 268 24" posRelativeY="c7b94b60aa96c6e2"
                tooltip="ConPianist's own player plays the song on the MIDI Out of the MIDI and Audio Settings (the built-in synthesizer, or another program or device). Stream Lights and Guide do not work here."
                buttonText="Own player on MIDI device" connectedEdges="0" needsCallback="1"
                radioGroupId="1" state="0"/>
</JUCER_COMPONENT>

END_JUCER_METADATA
*/
#endif


//[EndFile] You can add extra defines here...
//[/EndFile]

