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
#include "Presets.h"
#include "GuiHelper.h"
//[/Headers]

#include "ChannelComponent.h"


//[MiscUserDefs] You can add your own user definitions and misc code here...
//[/MiscUserDefs]

//==============================================================================
ChannelComponent::ChannelComponent (Settings& settings, PianoController& pianoController, PianoController::Channel channel, String title, bool showLabels, bool showMenu, bool shrinkMenu, bool scrollable)
    : settings(settings), pianoController(pianoController), channel(channel), title(title), showMenuRow(showMenu), shrinkMenu(shrinkMenu)
{
    //[Constructor_pre] You can add your own custom stuff here..
    //[/Constructor_pre]

    keyboardButton.reset (new ImageButton ("Keyboard Button"));
    addAndMakeVisible (keyboardButton.get());
    keyboardButton->setTooltip (TRANS("Live Play Channel"));
    keyboardButton->setButtonText (TRANS("Menu"));
    keyboardButton->addListener (this);

    keyboardButton->setImages (false, true, true,
                               ImageCache::getFromMemory (BinaryData::buttonkeyboardwide_png, BinaryData::buttonkeyboardwide_pngSize), 1.000f, Colour (0x00000000),
                               Image(), 0.750f, Colour (0x00000000),
                               Image(), 1.000f, Colour (0x00000000));
    keyboardButton->setBounds (11, 96, 48, 16);

    menuButton.reset (new ImageButton ("Menu Button"));
    addAndMakeVisible (menuButton.get());
    menuButton->setTooltip (TRANS("Context Menu"));
    menuButton->setButtonText (TRANS("Menu"));
    menuButton->addListener (this);

    menuButton->setImages (false, true, true,
                           ImageCache::getFromMemory (BinaryData::buttoncontextmenu_png, BinaryData::buttoncontextmenu_pngSize), 1.000f, Colour (0x00000000),
                           Image(), 0.750f, Colour (0x00000000),
                           Image(), 1.000f, Colour (0x00000000));
    menuButton->setBounds (4, 66, 28, 28);

    partLabel.reset (new Label ("Part Label",
                                TRANS("R")));
    addAndMakeVisible (partLabel.get());
    partLabel->setFont (Font (18.00f, Font::plain).withTypefaceStyle ("Regular"));
    partLabel->setJustificationType (Justification::centred);
    partLabel->setEditable (false, false, false);
    partLabel->setColour (Label::backgroundColourId, Colour (0xff42a2c8));
    partLabel->setColour (Label::textColourId, Colours::azure);
    partLabel->setColour (TextEditor::textColourId, Colours::black);
    partLabel->setColour (TextEditor::backgroundColourId, Colour (0x00000000));

    partLabel->setBounds (37, 69, 22, 21);

    panLabel.reset (new Label ("Pan Label",
                               TRANS("Pan")));
    addAndMakeVisible (panLabel.get());
    panLabel->setFont (Font (15.40f, Font::plain).withTypefaceStyle ("Regular"));
    panLabel->setJustificationType (Justification::centredLeft);
    panLabel->setEditable (false, false, false);
    panLabel->setColour (TextEditor::textColourId, Colours::black);
    panLabel->setColour (TextEditor::backgroundColourId, Colour (0x00000000));

    panLabel->setBounds (5, 90, 40, 24);

    menuButton2.reset (new ImageButton ("Menu Button"));
    addAndMakeVisible (menuButton2.get());
    menuButton2->setTooltip (TRANS("Context Menu"));
    menuButton2->setButtonText (TRANS("Menu"));
    menuButton2->addListener (this);

    menuButton2->setImages (false, true, true,
                            Image(), 1.000f, Colour (0x00000000),
                            Image(), 0.750f, Colour (0x00000000),
                            Image(), 1.000f, Colour (0x00000000));
    menuButton2->setBounds (33, 66, 28, 28);

    volumeSlider.reset (new Slider ("Volume Slider"));
    addAndMakeVisible (volumeSlider.get());
    volumeSlider->setRange (0, 127, 1);
    volumeSlider->setSliderStyle (Slider::LinearVertical);
    volumeSlider->setTextBoxStyle (Slider::TextBoxAbove, false, 50, 20);
    volumeSlider->setColour (Slider::textBoxOutlineColourId, Colour (0x80939d9f));
    volumeSlider->addListener (this);

    panSlider.reset (new Slider ("Pan Slider"));
    addAndMakeVisible (panSlider.get());
    panSlider->setRange (-63, 63, 1); // -64 is the random pan of XG (the middle)
    panSlider->setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    panSlider->setTextBoxStyle (Slider::TextBoxAbove, false, 50, 20);
    panSlider->setColour (Slider::textBoxHighlightColourId, Colour (0x6642a2c8));
    panSlider->setColour (Slider::textBoxOutlineColourId, Colour (0x80939d9f));
    panSlider->addListener (this);

    panSlider->setBounds (0, 122, 70, 76);

    reverbLabel.reset (new Label ("Reverb Label",
                                  TRANS("Reverb")));
    addAndMakeVisible (reverbLabel.get());
    reverbLabel->setFont (Font (15.40f, Font::plain).withTypefaceStyle ("Regular"));
    reverbLabel->setJustificationType (Justification::centredLeft);
    reverbLabel->setEditable (false, false, false);
    reverbLabel->setColour (TextEditor::textColourId, Colours::black);
    reverbLabel->setColour (TextEditor::backgroundColourId, Colour (0x00000000));

    reverbLabel->setBounds (5, 196, 65, 24);

    reverbSlider.reset (new Slider ("Reverb Slider"));
    addAndMakeVisible (reverbSlider.get());
    reverbSlider->setRange (0, 127, 1);
    reverbSlider->setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    reverbSlider->setTextBoxStyle (Slider::TextBoxAbove, false, 50, 20);
    reverbSlider->setColour (Slider::textBoxOutlineColourId, Colour (0x80939d9f));
    reverbSlider->addListener (this);

    reverbSlider->setBounds (0, 228, 70, 76);

    volumeLabel.reset (new Label ("Volume Label",
                                  TRANS("Volume")));
    addAndMakeVisible (volumeLabel.get());
    volumeLabel->setFont (Font (15.40f, Font::plain).withTypefaceStyle ("Regular"));
    volumeLabel->setJustificationType (Justification::centredLeft);
    volumeLabel->setEditable (false, false, false);
    volumeLabel->setColour (TextEditor::textColourId, Colours::black);
    volumeLabel->setColour (TextEditor::backgroundColourId, Colour (0x00000000));

    volumeLabel->setBounds (5, 304, 65, 24);

    titleButton.reset (new TextButton ("Title Button"));
    addAndMakeVisible (titleButton.get());
    titleButton->setButtonText (String());
    titleButton->addListener (this);

    titleButton->setBounds (2, 8, 66, 52);

    titleLabel.reset (new Label ("Title Label",
                                 TRANS("Ch. 1")));
    addAndMakeVisible (titleLabel.get());
    titleLabel->setFont (Font (15.60f, Font::plain).withTypefaceStyle ("Regular"));
    titleLabel->setJustificationType (Justification::centred);
    titleLabel->setEditable (false, false, false);
    titleLabel->setColour (TextEditor::textColourId, Colours::black);
    titleLabel->setColour (TextEditor::backgroundColourId, Colour (0x00000000));

    titleLabel->setBounds (2, 9, 66, 22);

    voiceLabel.reset (new Label ("Voice Label",
                                 TRANS("String Ensemble")));
    addAndMakeVisible (voiceLabel.get());
    voiceLabel->setFont (Font (14.00f, Font::plain).withTypefaceStyle ("Regular"));
    voiceLabel->setJustificationType (Justification::centred);
    voiceLabel->setEditable (false, false, false);
    voiceLabel->setColour (TextEditor::textColourId, Colours::black);
    voiceLabel->setColour (TextEditor::backgroundColourId, Colour (0x00000000));

    voiceLabel->setBounds (2, 33, 66, 22);


    //[UserPreSize]
    titleButton->getProperties().set("toggle", "yes");
    titleColour = titleLabel->findColour(Label::textColourId);
    octaveLabel.reset(new Label("Octave Label", String()));
    addChildComponent(octaveLabel.get());
    octaveLabel->setFont(Font(13.00f, Font::plain).withTypefaceStyle("Regular"));
    octaveLabel->setJustificationType(Justification::centred);
    octaveLabel->setBorderSize(BorderSize<int>(0));
    octaveLabel->setInterceptsMouseClicks(false, false);
    octaveLabel->setTooltip(TRANS("Live Play Octave"));
    octaveLabel->setBounds(49, 95, 20, 18);
    if (isMidiChannel())
    {
        // between the Reverb knob and the value of the Volume
        activityMeter.reset(new ActivityMeter());
        addAndMakeVisible(activityMeter.get());
        activityMeter->setInterceptsMouseClicks(false, false);
        activityMeter->setBounds(10, 315, 50, 10);
    }
    titleLabel->setText(title.startsWith("Ch. ") ? TRANS("Ch.") + title.substring(3) : TRANS(title),
        NotificationType::dontSendNotification);
	panLabel->setVisible(showLabels);
	reverbLabel->setVisible(showLabels);
	volumeLabel->setVisible(showLabels);
    menuButton->setVisible(showMenu);
    menuButton2->setVisible(showMenu);
    partLabel->setVisible(showMenu);

    if (shrinkMenu)
    {
    	int delta = 20;
		panLabel->setTopLeftPosition(panLabel->getX(), panLabel->getY() - delta);
		reverbLabel->setTopLeftPosition(reverbLabel->getX(), reverbLabel->getY() - delta);
		volumeLabel->setTopLeftPosition(volumeLabel->getX(), volumeLabel->getY() - delta);
		panSlider->setTopLeftPosition(panSlider->getX(), panSlider->getY() - delta);
		reverbSlider->setTopLeftPosition(reverbSlider->getX(), reverbSlider->getY() - delta);
	}
    //[/UserPreSize]

    setSize (70, 560);


    //[Constructor] You can add your own custom stuff here..
    titleLabel->addMouseListener(this, false);
    voiceLabel->addMouseListener(this, false);
    panSlider->addMouseListener(this, false);
    reverbSlider->addMouseListener(this, false);
    volumeSlider->addMouseListener(this, false);

    partLabel->getProperties().set("bg-status", "yes");

	panSlider->setViewportIgnoreDragFlag(true);
	reverbSlider->setViewportIgnoreDragFlag(true);
	volumeSlider->setViewportIgnoreDragFlag(true);

	panSlider->setScrollWheelEnabled(!scrollable);
	reverbSlider->setScrollWheelEnabled(!scrollable);
	volumeSlider->setScrollWheelEnabled(!scrollable);

    pianoController.AddListener(this);
    updateChannelState(PianoController::apActive);
    settings.addChangeListener(this);
    applySettings();
    //[/Constructor]
}

ChannelComponent::~ChannelComponent()
{
    //[Destructor_pre]. You can add your own custom destruction code here..
    pianoController.RemoveListener(this);
    settings.removeChangeListener(this);
    //[/Destructor_pre]

    octaveLabel = nullptr;
    activityMeter = nullptr;
    keyboardButton = nullptr;
    menuButton = nullptr;
    partLabel = nullptr;
    panLabel = nullptr;
    menuButton2 = nullptr;
    volumeSlider = nullptr;
    panSlider = nullptr;
    reverbLabel = nullptr;
    reverbSlider = nullptr;
    volumeLabel = nullptr;
    titleButton = nullptr;
    titleLabel = nullptr;
    voiceLabel = nullptr;


    //[Destructor]. You can add your own custom destruction code here..
    //[/Destructor]
}

//==============================================================================
void ChannelComponent::paint (Graphics& g)
{
    //[UserPrePaint] Add your own custom painting code here..
    //[/UserPrePaint]

    g.fillAll (Colour (0xff323e44));

    //[UserPaint] Add your own custom painting code here..
    //[/UserPaint]
}

void ChannelComponent::resized()
{
    //[UserPreResize] Add your own custom resize code here..
    //[/UserPreResize]

    volumeSlider->setBounds (0, 336, 70, getHeight() - 342);
    //[UserResized] Add your own custom resize handling here..
    if (shrinkMenu)
    {
    	int delta = 20;
		volumeSlider->setBounds(volumeSlider->getX(), volumeSlider->getY() - delta,
			volumeSlider->getWidth(), volumeSlider->getHeight() + delta);
	}
    layoutChorusRow();
    //[/UserResized]
}

void ChannelComponent::buttonClicked (Button* buttonThatWasClicked)
{
    //[UserbuttonClicked_Pre]
    //[/UserbuttonClicked_Pre]

    if (buttonThatWasClicked == keyboardButton.get())
    {
        //[UserButtonCode_keyboardButton] -- add your button handler code here..
        showMenu(buttonThatWasClicked);
        //[/UserButtonCode_keyboardButton]
    }
    else if (buttonThatWasClicked == menuButton.get())
    {
        //[UserButtonCode_menuButton] -- add your button handler code here..
        showMenu(buttonThatWasClicked);
        //[/UserButtonCode_menuButton]
    }
    else if (buttonThatWasClicked == menuButton2.get())
    {
        //[UserButtonCode_menuButton2] -- add your button handler code here..
        showMenu(buttonThatWasClicked);
        //[/UserButtonCode_menuButton2]
    }
    else if (buttonThatWasClicked == titleButton.get())
    {
        //[UserButtonCode_titleButton] -- add your button handler code here..
        //[/UserButtonCode_titleButton]
    }

    //[UserbuttonClicked_Post]
    //[/UserbuttonClicked_Post]
}

void ChannelComponent::sliderValueChanged (Slider* sliderThatWasMoved)
{
    //[UsersliderValueChanged_Pre]
    //[/UsersliderValueChanged_Pre]

    if (sliderThatWasMoved == volumeSlider.get())
    {
        //[UserSliderCode_volumeSlider] -- add your slider handling code here..
        inVolumeChange++;
		pianoController.SetVolume(channel, volumeSlider->getValue());
        //[/UserSliderCode_volumeSlider]
    }
    else if (sliderThatWasMoved == panSlider.get())
    {
        //[UserSliderCode_panSlider] -- add your slider handling code here..
        inPanChange++;
		pianoController.SetPan(channel, panSlider->getValue());
        //[/UserSliderCode_panSlider]
    }
    else if (sliderThatWasMoved == reverbSlider.get())
    {
        //[UserSliderCode_reverbSlider] -- add your slider handling code here..
        inReverbChange++;
		pianoController.SetReverb(channel, reverbSlider->getValue());
        //[/UserSliderCode_reverbSlider]
    }

    //[UsersliderValueChanged_Post]
    //[/UsersliderValueChanged_Post]
}



//[MiscUserCode] You can add your own definitions of your custom methods or any other code here...
void ChannelComponent::updateChannelState(PianoController::Aspect aspect)
{
	if (aspect == PianoController::apVolume && inVolumeChange && inVolumeChange--) return;
	if (aspect == PianoController::apPan && inPanChange && inPanChange--) return;
	if (aspect == PianoController::apReverb && inReverbChange && inReverbChange--) return;

	if (aspect == PianoController::apConnection)
	{
		inVolumeChange = 0;
		inPanChange = 0;
		inReverbChange = 0;
	}

	// A song channel not used in the song is either used for Live Play only (white frame,
	// its own voice and settings) or unused (grey; a click switches it on for Live Play).
	const bool ready = pianoController.IsReady();
	const bool liveOnly = isLiveOnlyChannel() && ready;
	const bool unused = isMidiChannel() && !pianoController.GetEnabled(channel) && !liveOnly;
	bool enabled = (pianoController.GetEnabled(channel) || liveOnly) && ready;
	bool active = pianoController.GetActive(channel) || liveOnly;

	titleButton->setEnabled(enabled);
	titleButton->setToggleState(enabled && active && !liveOnly, NotificationType::dontSendNotification);
	if (liveOnly != titleButton->getProperties().contains("live"))
	{
		if (liveOnly)
			titleButton->getProperties().set("live", "yes");
		else
			titleButton->getProperties().remove("live");
		titleButton->repaint();
	}

	// an unused channel stays clickable (the label receives the clicks), shown dimmed
	titleLabel->setEnabled(enabled || (unused && ready));
	titleLabel->setColour(Label::textColourId, liveOnly ? Colours::white :
		unused ? titleColour.withMultipliedAlpha(0.5f) : titleColour);

	voiceLabel->setText(enabled ? voiceTitle() : "", NotificationType::dontSendNotification);
	voiceLabel->setTooltip(voiceLabel->getText());

	panLabel->setEnabled(pianoController.IsReady());
	reverbLabel->setEnabled(pianoController.IsReady());
	volumeLabel->setEnabled(pianoController.IsReady());

	panSlider->setEnabled(enabled && active && channel != PianoController::chAuxIn);
	reverbSlider->setEnabled(enabled && active && channel != PianoController::chAuxIn);
	volumeSlider->setEnabled(enabled && active);

	panSlider->setValue(pianoController.GetPan(channel), NotificationType::dontSendNotification);
	reverbSlider->setValue(pianoController.GetReverb(channel), NotificationType::dontSendNotification);
	volumeSlider->setValue(pianoController.GetVolume(channel), NotificationType::dontSendNotification);

	if (chorusLabel != nullptr)
	{
		chorusLabel->setEnabled(pianoController.IsReady());
	}
	if (chorusSlider != nullptr)
	{
		// the chorus can be set while the piano can be asked for it (over USB), and it is known
		const int chorus = pianoController.GetChorus(channel);
		const bool available = pianoController.IsChorusAvailable(channel);
		chorusSlider->setEnabled(enabled && active && available && chorus >= 0);
		if (!chorusSlider->isMouseButtonDown(true))
		{
			chorusSlider->setValue(jmax(0, chorus), NotificationType::dontSendNotification);
		}
		chorusSlider->setTooltip(isMidiChannel() ?
			GuiHelper::TouchText(TRANS("The chorus of the channel (double click: the value of the song)"),
				TRANS("The chorus of the channel (double touch: the value of the song)")) :
			available ?
			GuiHelper::TouchText(TRANS("The chorus of the part (double click: the value of the voice)"),
				TRANS("The chorus of the part (double touch: the value of the voice)")) :
			TRANS("The chorus can be set while the piano is connected over USB"));
	}

	menuButton->setEnabled(enabled || (unused && ready));
	menuButton2->setEnabled(enabled || (unused && ready));
	keyboardButton->setEnabled(enabled);
	// Live Play on the piano's keyboard parts: the Mixer channels are not used now
	keyboardButton->setAlpha(pianoController.IsLivePlayOnPianoKeyboard() ? 0.35f : 1.0f);

	// the Live Play octave (if not 0) beside the keyboard icon, which moves to the left
	const int octave = isMidiChannel() ? pianoController.GetLiveOctave(channel) : 0;
	const bool showOctave = octave != 0 && settings.IsKeyboardChannel(channel - PianoController::chMidi0);
	octaveLabel->setText((octave > 0 ? "+" : "") + String(octave), NotificationType::dontSendNotification);
	octaveLabel->setVisible(showOctave);
	octaveLabel->setEnabled(enabled);
	octaveLabel->setAlpha(keyboardButton->getAlpha());
	keyboardButton->setTopLeftPosition(showOctave ? 2 : 11, keyboardButton->getY());

	partLabel->setText(pianoController.GetPartChannel(PianoController::paRight) == channel ? TRANS("R") : TRANS("L"),
		NotificationType::dontSendNotification);
	partLabel->setVisible(showMenuRow &&
		(pianoController.GetPartChannel(PianoController::paRight) == channel ||
		pianoController.GetPartChannel(PianoController::paLeft) == channel));
	partLabel->setEnabled(enabled && active);
}

void ChannelComponent::setChorusRow(ChorusRow row, bool onlyIfItFits)
{
	chorusRow = row;
	chorusRowOnlyIfItFits = onlyIfItFits;
	chorusLabel = nullptr;
	chorusSlider = nullptr;
	if (row != crNone && reverbLabel->isVisible()) // (the strip that shows the names of the rows)
	{
		chorusLabel.reset(new Label("Chorus Label", TRANS("Chorus")));
		addAndMakeVisible(chorusLabel.get());
		chorusLabel->setFont(reverbLabel->getFont());
		chorusLabel->setJustificationType(Justification::centredLeft);
		chorusLabel->setEditable(false, false, false);
	}
	if (row == crKnob)
	{
		// as the Reverb knob
		chorusSlider.reset(new Slider("Chorus Slider"));
		addAndMakeVisible(chorusSlider.get());
		chorusSlider->setRange(PianoController::MinChorus, PianoController::MaxChorus, 1);
		chorusSlider->setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
		chorusSlider->setTextBoxStyle(Slider::TextBoxAbove, false, 50, 20);
		chorusSlider->setColour(Slider::textBoxOutlineColourId, Colour(0x80939d9f));
		chorusSlider->setViewportIgnoreDragFlag(true);
		chorusSlider->setScrollWheelEnabled(reverbSlider->isScrollWheelEnabled());
		chorusSlider->addMouseListener(this, false);
		chorusSlider->onValueChange = [this]()
			{
				const int chorus = roundToInt(chorusSlider->getValue());
				if (chorus != pianoController.GetChorus(channel))
				{
					pianoController.SetChorus(channel, chorus);
				}
			};
	}
	resized();
	updateChannelState(PianoController::apChorus);
}

// The Chorus row takes the place of the Volume, which moves down (see setChorusRow).
void ChannelComponent::layoutChorusRow()
{
	if (chorusRow == crNone)
	{
		return;
	}
	const int delta = shrinkMenu ? 20 : 0;
	// (before the strip has its height the row is taken as shown)
	const bool shown = !chorusRowOnlyIfItFits || getHeight() == 0 ||
		getHeight() - 342 + delta - ChorusRowHeight >= MinVolumeWithChorus;
	const int rowHeight = shown ? ChorusRowHeight : 0;
	if (chorusLabel != nullptr)
	{
		chorusLabel->setBounds(5, 305 - delta, 65, 24); // centred on the values of the knobs
		chorusLabel->setVisible(shown);
	}
	if (chorusSlider != nullptr)
	{
		chorusSlider->setBounds(0, 307 - delta, 70, 76); // 3 below the Reverb knob
		chorusSlider->setVisible(shown);
	}
	volumeLabel->setTopLeftPosition(volumeLabel->getX(), 304 - delta + rowHeight);
	if (activityMeter != nullptr)
	{
		activityMeter->setTopLeftPosition(activityMeter->getX(), 315 + rowHeight);
	}
	volumeSlider->setBounds(0, 336 - delta + rowHeight, 70, jmax(40, getHeight() - 342 + delta - rowHeight));
}

void ChannelComponent::applySettings()
{
	// shown on every Live Play channel, also when the virtual keyboard is hidden
	// (MIDI In plays on these channels, too)
	keyboardButton->setVisible(settings.IsKeyboardChannel(channel - PianoController::chMidi0));
	updateChannelState(PianoController::apActive); // live-only or unused channel
}

bool ChannelComponent::isMidiChannel() const
{
	return channel >= PianoController::chMidi1 && channel <= PianoController::chMidi16;
}

// Chosen for Live Play but not used in the song (checked with the settings, which change
// a moment before the Live Play channels of the controller).
bool ChannelComponent::isLiveOnlyChannel() const
{
	return isMidiChannel() && !pianoController.GetEnabled(channel) &&
		settings.IsKeyboardChannel(channel - PianoController::chMidi0);
}

void ChannelComponent::updateActivity()
{
	if (activityMeter == nullptr)
	{
		return;
	}
	const int width = roundToInt(pianoController.GetNoteActivity(channel) * (activityMeter->getWidth() - 2));
	// the song's notes are not heard (shown in grey) if the song (Master), the channel or
	// its part (Right, Left or Backing: the Part buttons) is switched off, as the own
	// player mutes them (PianoController::UpdateLocalMutes)
	const PianoController::Part part =
		pianoController.GetPartChannel(PianoController::paRight) == channel ? PianoController::paRight :
		pianoController.GetPartChannel(PianoController::paLeft) == channel ? PianoController::paLeft :
		PianoController::paBacking;
	const bool audible = pianoController.GetActive(PianoController::chMidiMaster) &&
		pianoController.GetActive(channel) && pianoController.GetPart(part);
	const bool muted = !audible && !isLiveOnlyChannel();
	if (width != activityMeter->width || muted != activityMeter->muted)
	{
		activityMeter->width = width;
		activityMeter->muted = muted;
		activityMeter->repaint();
	}
}

void ChannelComponent::ActivityMeter::paint(Graphics& g)
{
	const Rectangle<float> area = getLocalBounds().toFloat();
	g.setColour(Colour(0xff242d31));
	g.fillRect(area);
	g.setColour(Colour(0xff4e5b62));
	g.drawRect(area, 1.0f);
	if (width <= 0)
	{
		return;
	}
	const Rectangle<float> inner = area.reduced(1.0f);
	if (muted)
	{
		g.setColour(Colour(0xff8a9395));
	}
	else
	{
		// dark blue on the left, light blue at the end of a full bar
		g.setGradientFill(ColourGradient(Colour(0xff1f5f8a), inner.getX(), 0.0f,
			Colour(0xff6fd0f5), inner.getRight(), 0.0f, false));
	}
	g.fillRect(inner.withWidth((float)width));
}

// Switches the channel on or off for Live Play; the last Live Play channel stays on.
void ChannelComponent::toggleLiveChannel()
{
	const int bit = 1 << (channel - PianoController::chMidi0 - 1);
	const int channels = settings.keyboardChannels ^ bit;
	if (channels == 0)
	{
		AlertWindow::showMessageBoxAsync(MessageBoxIconType::InfoIcon, "ConPianist",
			TRANS("At least one Live Play channel must stay on."));
		return;
	}
	settings.keyboardChannels = channels;
	settings.Save();
}

void ChannelComponent::mouseDoubleClick(const MouseEvent& event)
{
	// a greyed out control is not reset either
	if (event.eventComponent == nullptr || !event.eventComponent->isEnabled())
	{
		return;
	}
	if (event.eventComponent == panSlider.get())
	{
		pianoController.ResetPan(channel);
	}
	else if (event.eventComponent == reverbSlider.get())
	{
		pianoController.ResetReverb(channel);
	}
	else if (chorusSlider != nullptr && event.eventComponent == chorusSlider.get())
	{
		pianoController.ResetChorus(channel);
	}
	else if (event.eventComponent == volumeSlider.get())
	{
		pianoController.ResetVolume(channel);
	}
}

void ChannelComponent::mouseUp(const MouseEvent& event)
{
	if ((event.eventComponent == titleLabel.get() || event.eventComponent == voiceLabel.get()) &&
		!event.mouseWasDraggedSinceMouseDown())
	{
        toggleChannel();
	}
}

// Menu item ids of the "Change Voice" submenu: VoiceMenuBase + index in Presets::Voices()
static const int VoiceMenuBase = 1000;

// The drum channel (10) plays drum kits only: a submenu with the drum kits of the piano
// (bank MSB 127). The percussion and SFX kits (MSB 126) cannot be used there: the piano
// replaces their bank with 127 and plays another kit.
static PopupMenu buildDrumKitsMenu(Voice* currentVoice)
{
	PopupMenu kitsMenu;
	PopupMenu categoryMenu;
	String category;

	auto flushCategory = [&]()
	{
		if (categoryMenu.getNumItems() > 0)
		{
			kitsMenu.addSubMenu(category, categoryMenu);
		}
		categoryMenu.clear();
	};

	VoiceList& voices = Presets::Voices();
	for (int i = 0; i < (int)voices.size(); i++)
	{
		Voice& vc = voices[i];
		if (((vc.num >> 16) & 0x7f) != 127)
		{
			continue; // not a kit
		}
		if (vc.category2 != category)
		{
			flushCategory();
			category = vc.category2;
		}
		categoryMenu.addItem(VoiceMenuBase + i, vc.title, true, &vc == currentVoice);
	}
	flushCategory();

	return kitsMenu;
}

// Menu item ids of the voices that are not on the panel: ExtraVoiceMenuBase + index in
// Presets::ExtraVoices()
static const int ExtraVoiceMenuBase = 3000;

// Adds the XG, GM2 and GS voices of the piano to the voices menu, each set as a submenu
// grouped by category (drums: the drum kits of the sets instead of their voices). The
// Mega Voices (made for the styles) are not offered.
static void addExtraVoicesMenus(PopupMenu& voicesMenu, int currentNum, bool drums)
{
	const std::vector<ExtraVoice>& voices = Presets::ExtraVoices();
	bool separator = false;
	for (const char* set : {"XG", "GM2", "GS"})
	{
		PopupMenu setMenu;
		PopupMenu categoryMenu;
		String category;
		bool setTicked = false;
		bool categoryTicked = false;

		auto flushCategory = [&]()
		{
			if (categoryMenu.getNumItems() > 0)
			{
				setMenu.addSubMenu(category, categoryMenu, true, Image(), categoryTicked);
			}
			categoryMenu.clear();
			categoryTicked = false;
		};

		for (int i = 0; i < (int)voices.size(); i++)
		{
			const ExtraVoice& vc = voices[i];
			if (String(vc.set) != set || vc.IsKit() != drums)
			{
				continue;
			}
			if (category != vc.category)
			{
				flushCategory();
				category = vc.category;
			}
			const bool ticked = vc.num == currentNum;
			categoryTicked = categoryTicked || ticked;
			setTicked = setTicked || ticked;
			categoryMenu.addItem(ExtraVoiceMenuBase + i, vc.title, true, ticked);
		}

		if (drums)
		{
			// a few kits: directly in the menu of the set
			if (categoryMenu.getNumItems() > 0)
			{
				setMenu = categoryMenu;
			}
		}
		else
		{
			flushCategory();
		}
		if (setMenu.getNumItems() > 0)
		{
			if (!separator)
			{
				voicesMenu.addSeparator();
				separator = true;
			}
			voicesMenu.addSubMenu(set, setMenu, true, Image(), setTicked);
		}
	}
}

// General MIDI voices (for devices that are not Yamaha pianos), grouped by families;
// on the drum channel the drum kits.
static PopupMenu buildGmVoicesMenu(int currentProgram, bool drums)
{
	PopupMenu voicesMenu;
	if (drums)
	{
		for (const auto& kit : Presets::GmDrumKits())
		{
			voicesMenu.addItem(VoiceMenuBase + kit.first, kit.second, true, kit.first == currentProgram);
		}
		return voicesMenu;
	}

	const StringArray& names = Presets::GmVoiceNames();
	for (int family = 0; family < 16; family++)
	{
		PopupMenu familyMenu;
		for (int program = family * 8; program < family * 8 + 8; program++)
		{
			familyMenu.addItem(VoiceMenuBase + program, names[program], true, program == currentProgram);
		}
		voicesMenu.addSubMenu(Presets::GmFamilies()[family], familyMenu, true, Image(),
			currentProgram >= family * 8 && currentProgram < family * 8 + 8);
	}
	return voicesMenu;
}

String ChannelComponent::voiceTitle()
{
	if (pianoController.IsMidiDevicePlayback())
	{
		return Presets::GmVoiceTitle(pianoController.GetVoice(channel),
			channel == PianoController::chMidi10);
	}
	return Presets::VoiceTitle(pianoController.GetVoice(channel));
}

void ChannelComponent::showMenu(Button* button)
{
	PopupMenu menu;
	const bool generic = pianoController.IsMidiDevicePlayback();
	const bool songChannel = pianoController.GetEnabled(channel);
	const bool liveOnly = isLiveOnlyChannel();

	menu.addSectionHeader(TRANS("CHANNEL") + " " + String(channel - PianoController::chMidi0));
	if (songChannel)
	{
		menu.addItem(1, TRANS("Select Only This Channel"));
	}
	// Live Play (virtual keyboard, MIDI In): several channels can be chosen
	menu.addItem(2, TRANS("Live Play on This Channel"), true,
		settings.IsKeyboardChannel(channel - PianoController::chMidi0));

	if (!songChannel && !liveOnly)
	{
		// not used: it can only be switched on for Live Play
		GuiHelper::ShowMenuAsync(menu, button,
			[this, self = Component::SafePointer<Component>(this)](int result)
			{
				if (self != nullptr && result == 2) toggleLiveChannel();
			});
		return;
	}

	if (channel != PianoController::chMidi10 &&
		settings.IsKeyboardChannel(channel - PianoController::chMidi0))
	{
		// the octave of the notes played live on this channel (not of the song)
		auto octaveText = [](int value) { return value > 0 ? "+" + String(value) : String(value); };
		const int octave = pianoController.GetLiveOctave(channel);
		PopupMenu octaveMenu;
		for (int value = -2; value <= 2; value++)
		{
			octaveMenu.addItem(602 + value, octaveText(value), true, value == octave);
		}
		menu.addSubMenu(TRANS("Live Play Octave") + ": " + octaveText(octave), octaveMenu);
	}
	if (songChannel)
	{
		// the parts belong to the song (not to a channel used for Live Play only)
		bool right = pianoController.GetPartChannel(PianoController::paRight) == channel;
		bool left = pianoController.GetPartChannel(PianoController::paLeft) == channel;
		PopupMenu partMenu;
		partMenu.addItem(200, TRANS("Right"), true, right);
		partMenu.addItem(201, TRANS("Left"), true, left);
		partMenu.addItem(202, TRANS("Backing"), true, !right && !left);
		menu.addSubMenu(TRANS("Part") + ": " + (right ? TRANS("Right") : left ? TRANS("Left") : TRANS("Backing")), partMenu);
	}

	menu.addSectionHeader(TRANS("VOICE"));
	if (generic)
	{
		// General MIDI voices; the keyboard voices (Main, Layer, Left) belong to the piano
		const String currentVoice = pianoController.GetVoice(channel);
		menu.addSubMenu(TRANS("Change Voice"), buildGmVoicesMenu(
			currentVoice.isEmpty() ? -1 : (currentVoice.getIntValue() & 0x7f),
			channel == PianoController::chMidi10));
	}
	else
	{
		// change the voice of this song channel on the piano
		const String voice = pianoController.GetVoice(channel);
		const int currentNum = voice.isEmpty() || voice.startsWith("PRESET:") ? -1 : voice.getIntValue();
		// a voice that is not on the panel is ticked in its own set, not at the panel
		// voice that is the nearest to it
		Voice* currentVoice = Presets::FindExtraVoice(currentNum) ? nullptr : Presets::FindVoice(voice);
		const bool drums = channel == PianoController::chMidi10;
		PopupMenu voicesMenu = drums ? buildDrumKitsMenu(currentVoice) : GuiHelper::BuildVoicesMenu(currentVoice, VoiceMenuBase);
		if (!drums)
		{
			// On the drum channel the piano replaces the bank of the GM2 and GS kits (MSB 120,
			// 118) with 127 and plays its own kit of that program, so they are not offered.
			addExtraVoicesMenus(voicesMenu, currentNum, false);
		}
		menu.addSubMenu(TRANS("Change Voice"), voicesMenu);
	}

	const PianoController::Channel parts[] = {PianoController::chMain, PianoController::chLayer, PianoController::chLeft};
	const char* partNames[] = {"Main", "Layer", "Left Hand"};

	if (channel != PianoController::chMidi10)
	{
		// the voice, volume, pan, reverb and octave of a keyboard part (Voice tab)
		PopupMenu takeMenu;
		bool canTake = false;
		for (int i = 0; i < 3; i++)
		{
			const bool known = pianoController.CanTakeKeyboardPart(parts[i]);
			canTake = canTake || known;
			const String partVoice = Presets::VoiceTitle(pianoController.GetVoice(parts[i]));
			takeMenu.addItem(300 + parts[i], TRANS(partNames[i]) + (known ? " (" + partVoice + ")" : String()), known);
		}
		// (without the piano the parts hold the last known or the default voices only)
		menu.addSubMenu(TRANS("Take Voice from"), takeMenu, canTake && pianoController.IsConnected());
	}

	if (!generic)
	{
		// the voice of this channel for a keyboard part (Voice tab)
		// The keyboard parts take the voices of the panel only: for an XG, GM2 or GS voice
		// the panel voice that is the nearest to it is used, and its name is shown. If
		// there is none, the submenu is disabled.
		Voice* panelVoice = Presets::FindVoice(pianoController.GetVoice(channel));
		const bool nearest = panelVoice != nullptr && panelVoice->title != voiceTitle();
		PopupMenu giveMenu;
		for (int i = 0; i < 3; i++)
		{
			giveMenu.addItem(100 + parts[i], TRANS(partNames[i]) +
				(nearest ? " (" + panelVoice->title + ")" : String()));
		}
		menu.addSubMenu(TRANS("Use Voice for"), giveMenu, panelVoice != nullptr);
	}

	// voice, volume, pan, reverb and octave back to the song's (or the default) values
	menu.addSeparator();
	menu.addItem(3, TRANS("Reset Channel"));


	GuiHelper::ShowMenuAsync(menu, button,
		[this, self = Component::SafePointer<Component>(this)](int result)
		{
			if (self == nullptr) return; // deleted meanwhile
			if (result >= VoiceMenuBase && pianoController.IsMidiDevicePlayback())
			{
				// General MIDI: bank 0, program number
				pianoController.SetSongChannelVoice(channel, (result - VoiceMenuBase) & 0x7f);
				return;
			}
			if (result >= ExtraVoiceMenuBase)
			{
				const std::vector<ExtraVoice>& voices = Presets::ExtraVoices();
				const int index = result - ExtraVoiceMenuBase;
				if (index < (int)voices.size())
				{
					pianoController.SetSongChannelVoice(channel, voices[index].num);
				}
				return;
			}
			if (result >= VoiceMenuBase)
			{
				VoiceList& voices = Presets::Voices();
				int index = result - VoiceMenuBase;
				if (index < (int)voices.size())
				{
					pianoController.SetSongChannelVoice(channel, voices[index].num);
				}
				return;
			}

			int group = result / 100;

			if (result == 1)
			{
				for (PianoController::Channel ch : PianoController::MidiChannels)
				{
					pianoController.SetActive(ch, ch == channel);
				}
			}
			else if (result == 2)
			{
				toggleLiveChannel();
			}
			else if (result == 3)
			{
				// asks first: protects against an accidental click
				AlertWindow::showAsync(MessageBoxOptions()
						.withIconType(MessageBoxIconType::QuestionIcon)
						.withTitle("ConPianist")
						.withMessage(TRANS("All settings of this channel will be reset. Continue?"))
						.withButton(TRANS("Yes"), 1)
						.withButton(TRANS("Cancel"), 0),
					[this, self](int button)
					{
						if (self != nullptr && button == 1)
						{
							pianoController.ResetChannelSettings(channel);
						}
					});
			}
			else if (group == 6)
			{
				pianoController.SetLiveOctave(channel, result - 602);
			}
			else if (group == 3)
			{
				pianoController.TakeKeyboardPart(channel, PianoController::Channel(result - 300));
			}
			else if (group == 1)
			{
				Voice* vc = Presets::FindVoice(pianoController.GetVoice(channel));
				if (vc)
				{
					pianoController.SetVoice(PianoController::Channel(result - 100), vc->path);
				}
			}
			else if (group == 2)
			{
				bool playng = pianoController.GetPlaying();
				PianoController::Position pos = pianoController.GetPosition();

				if (playng)
				{
					// part cannot be changed during playback
					pianoController.Pause();
				}

				if (result == 200)
				{
					if (pianoController.GetPartChannel(PianoController::paLeft) == channel)
					{
						pianoController.SetPartChannel(PianoController::paLeft, PianoController::chMidi0);
					}
					pianoController.SetPartChannel(PianoController::paRight, channel);
				}
				else if (result == 201)
				{
					if (pianoController.GetPartChannel(PianoController::paRight) == channel)
					{
						pianoController.SetPartChannel(PianoController::paRight, PianoController::chMidi0);
					}
					pianoController.SetPartChannel(PianoController::paLeft, channel);
				}
				else if (result == 202)
				{
					pianoController.SetPartChannel(
						pianoController.GetPartChannel(PianoController::paLeft) == channel ?
							PianoController::paLeft : PianoController::paRight,
						PianoController::chMidi0);
				}

				if (playng)
				{
					pianoController.SetPosition(pos);
					pianoController.Play();
				}
			}
		});
}

void ChannelComponent::toggleChannel()
{
	// using "shrinkMenu" to detect if we in Mixer dialog (not in Balance dialog)
	if (channel == PianoController::chMidiMaster && !shrinkMenu)
	{
		bool allChannelsActive = true;
		for (PianoController::Channel ch : PianoController::MidiChannels)
		{
			allChannelsActive = allChannelsActive &&
				(pianoController.GetActive(ch) || !pianoController.GetEnabled(ch));
		}
		for (PianoController::Channel ch : PianoController::MidiChannels)
		{
			pianoController.SetActive(ch, !allChannelsActive);
		}
	}
	else if (isMidiChannel() && !pianoController.GetEnabled(channel))
	{
		// not used in the song: switched on or off for Live Play
		if (pianoController.IsReady())
		{
			toggleLiveChannel();
		}
	}
	else if (channel != PianoController::chAuxIn)
	{
       	pianoController.SetActive(channel, !pianoController.GetActive(channel));
	}
}
//[/MiscUserCode]


//==============================================================================
#if 0
/*  -- Projucer information section --

    This is where the Projucer stores the metadata that describe this GUI layout, so
    make changes in here at your peril!

BEGIN_JUCER_METADATA

<JUCER_COMPONENT documentType="Component" className="ChannelComponent" componentName=""
                 parentClasses="public Component, public PianoController::Listener, public ChangeListener"
                 constructorParams="Settings&amp; settings, PianoController&amp; pianoController, PianoController::Channel channel, String title, bool showLabels, bool showMenu, bool shrinkMenu, bool scrollable"
                 variableInitialisers="settings(settings), pianoController(pianoController), channel(channel), title(title), showMenuRow(showMenu), shrinkMenu(shrinkMenu)"
                 snapPixels="8" snapActive="1" snapShown="1" overlayOpacity="0.330"
                 fixedSize="0" initialWidth="70" initialHeight="560">
  <BACKGROUND backgroundColour="ff323e44"/>
  <IMAGEBUTTON name="Keyboard Button" id="311be94902dadf45" memberName="keyboardButton"
               virtualName="" explicitFocusOrder="0" pos="11 96 48 16" posRelativeX="f4f376ddb622016f"
               posRelativeY="c7b94b60aa96c6e2" tooltip="Live Play Channel"
               buttonText="Menu" connectedEdges="0" needsCallback="1" radioGroupId="0"
               keepProportions="1" resourceNormal="BinaryData::buttonkeyboardwide_png"
               opacityNormal="1.0" colourNormal="0" resourceOver="" opacityOver="0.75"
               colourOver="0" resourceDown="" opacityDown="1.0" colourDown="0"/>
  <IMAGEBUTTON name="Menu Button" id="c87eaad1c0559e4c" memberName="menuButton"
               virtualName="" explicitFocusOrder="0" pos="4 66 28 28" posRelativeX="f4f376ddb622016f"
               posRelativeY="c7b94b60aa96c6e2" tooltip="Context Menu" buttonText="Menu"
               connectedEdges="0" needsCallback="1" radioGroupId="0" keepProportions="1"
               resourceNormal="BinaryData::buttoncontextmenu_png" opacityNormal="1.0"
               colourNormal="0" resourceOver="" opacityOver="0.75" colourOver="0"
               resourceDown="" opacityDown="1.0" colourDown="0"/>
  <LABEL name="Part Label" id="857779c04097ab5b" memberName="partLabel"
         virtualName="" explicitFocusOrder="0" pos="37 69 22 21" posRelativeX="f4f376ddb622016f"
         bkgCol="ff42a2c8" textCol="fff0ffff" edTextCol="ff000000" edBkgCol="0"
         labelText="R" editableSingleClick="0" editableDoubleClick="0"
         focusDiscardsChanges="0" fontname="Default font" fontsize="18.0"
         kerning="0.0" bold="0" italic="0" justification="36"/>
  <LABEL name="Pan Label" id="83fd07e9ba9100c1" memberName="panLabel"
         virtualName="" explicitFocusOrder="0" pos="5 90 40 24" edTextCol="ff000000"
         edBkgCol="0" labelText="Pan" editableSingleClick="0" editableDoubleClick="0"
         focusDiscardsChanges="0" fontname="Default font" fontsize="15.4"
         kerning="0.0" bold="0" italic="0" justification="33"/>
  <IMAGEBUTTON name="Menu Button" id="8656dae8fdb73033" memberName="menuButton2"
               virtualName="" explicitFocusOrder="0" pos="33 66 28 28" posRelativeX="f4f376ddb622016f"
               posRelativeY="c7b94b60aa96c6e2" tooltip="Context Menu" buttonText="Menu"
               connectedEdges="0" needsCallback="1" radioGroupId="0" keepProportions="1"
               resourceNormal="" opacityNormal="1.0" colourNormal="0" resourceOver=""
               opacityOver="0.75" colourOver="0" resourceDown="" opacityDown="1.0"
               colourDown="0"/>
  <SLIDER name="Volume Slider" id="9ebc7097d295b7c9" memberName="volumeSlider"
          virtualName="" explicitFocusOrder="0" pos="0 336 70 342M" textboxoutline="80939d9f"
          min="0.0" max="127.0" int="1.0" style="LinearVertical" textBoxPos="TextBoxAbove"
          textBoxEditable="1" textBoxWidth="50" textBoxHeight="20" skewFactor="1.0"
          needsCallback="1"/>
  <SLIDER name="Pan Slider" id="6dc8f196b2d9dabf" memberName="panSlider"
          virtualName="" explicitFocusOrder="0" pos="0 122 70 76" textboxhighlight="6642a2c8"
          textboxoutline="80939d9f" min="-63.0" max="63.0" int="1.0" style="RotaryHorizontalVerticalDrag"
          textBoxPos="TextBoxAbove" textBoxEditable="1" textBoxWidth="50"
          textBoxHeight="20" skewFactor="1.0" needsCallback="1"/>
  <LABEL name="Reverb Label" id="5ba2a16ed7ba194a" memberName="reverbLabel"
         virtualName="" explicitFocusOrder="0" pos="5 196 65 24" edTextCol="ff000000"
         edBkgCol="0" labelText="Reverb" editableSingleClick="0" editableDoubleClick="0"
         focusDiscardsChanges="0" fontname="Default font" fontsize="15.4"
         kerning="0.0" bold="0" italic="0" justification="33"/>
  <SLIDER name="Reverb Slider" id="ebd0ba792eb80390" memberName="reverbSlider"
          virtualName="" explicitFocusOrder="0" pos="0 228 70 76" textboxoutline="80939d9f"
          min="0.0" max="127.0" int="1.0" style="RotaryHorizontalVerticalDrag"
          textBoxPos="TextBoxAbove" textBoxEditable="1" textBoxWidth="50"
          textBoxHeight="20" skewFactor="1.0" needsCallback="1"/>
  <LABEL name="Volume Label" id="3a0483b1c68cf176" memberName="volumeLabel"
         virtualName="" explicitFocusOrder="0" pos="5 304 65 24" edTextCol="ff000000"
         edBkgCol="0" labelText="Volume" editableSingleClick="0" editableDoubleClick="0"
         focusDiscardsChanges="0" fontname="Default font" fontsize="15.4"
         kerning="0.0" bold="0" italic="0" justification="33"/>
  <TEXTBUTTON name="Title Button" id="3c4e14578c159f0c" memberName="titleButton"
              virtualName="" explicitFocusOrder="0" pos="2 8 66 52" posRelativeX="f4f376ddb622016f"
              posRelativeY="56427593ca278ddd" buttonText="" connectedEdges="0"
              needsCallback="1" radioGroupId="0"/>
  <LABEL name="Title Label" id="8ce81ddb03d15af6" memberName="titleLabel"
         virtualName="" explicitFocusOrder="0" pos="2 9 66 22" edTextCol="ff000000"
         edBkgCol="0" labelText="Ch. 1" editableSingleClick="0" editableDoubleClick="0"
         focusDiscardsChanges="0" fontname="Default font" fontsize="15.6"
         kerning="0.0" bold="0" italic="0" justification="36"/>
  <LABEL name="Voice Label" id="f5cfadfb4d3d78c7" memberName="voiceLabel"
         virtualName="" explicitFocusOrder="0" pos="2 33 66 22" edTextCol="ff000000"
         edBkgCol="0" labelText="String Ensemble" editableSingleClick="0"
         editableDoubleClick="0" focusDiscardsChanges="0" fontname="Default font"
         fontsize="14.0" kerning="0.0" bold="0" italic="0" justification="36"/>
</JUCER_COMPONENT>

END_JUCER_METADATA
*/
#endif


//[EndFile] You can add extra defines here...
//[/EndFile]

