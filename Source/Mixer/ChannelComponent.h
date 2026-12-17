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
#include <JuceHeader.h>
#include "PianoController.h"
#include "Settings.h"
#include "GuiHelper.h"
//[/Headers]



//==============================================================================
/**
                                                                    //[Comments]
    An auto-generated component, created by the Projucer.

    Describe your class and how it works here!
                                                                    //[/Comments]
*/
class ChannelComponent  : public Component,
                          public PianoController::Listener,
                          public ChangeListener,
                          public Button::Listener,
                          public Slider::Listener
{
public:
    //==============================================================================
    ChannelComponent (Settings& settings, PianoController& pianoController, PianoController::Channel channel, String title, bool showLabels, bool showMenu, bool shrinkMenu, bool scrollable);
    ~ChannelComponent() override;

    //==============================================================================
    //[UserMethods]     -- You can add your own custom methods in this section.
	// The Chorus row, between the Reverb and the Volume (the Volume moves down by
	// ChorusRowHeight, so the window is to be that much higher): crNone: no row, as before;
	// crSpace: the row is left empty (this channel has no chorus, its neighbours have);
	// crKnob: the Chorus knob of the channel (see PianoController::GetChorus).
	// "onlyIfItFits": where the height is given (the Mixer panel of the main window), the
	// row is shown only while a Volume slider of MinVolumeWithChorus still fits under it;
	// in a lower strip everything is where it was without the row.
	enum ChorusRow { crNone, crSpace, crKnob };
	void setChorusRow(ChorusRow row, bool onlyIfItFits = false);
	// The knob only: its value is in the line of the "Chorus" label, which stands in the
	// strip of the labels (the row has no line of its own for the label, unlike Pan and Reverb,
	// where that line holds the menu buttons and the reverb type).
	static const int ChorusRowHeight = 76;
	static const int MinVolumeWithChorus = 80;
    String voiceTitle();
    void changeListenerCallback(ChangeBroadcaster* source) override { if (source == &settings) applySettings(); }
	void applySettings();
    void PianoStateChanged(PianoController::Aspect ap, PianoController::Channel ch) override
		{ if (ch == channel || ap == PianoController::apConnection || ap == PianoController::apPlaybackSource)
			GuiHelper::CallAsync(this, [=](){updateChannelState(ap);}); }
	void updateChannelState(PianoController::Aspect aspect);
    void mouseDoubleClick(const MouseEvent& event) override;
    void mouseUp(const MouseEvent& event) override;
	void showMenu(Button* button);
	void toggleChannel();
	void toggleLiveChannel();
	bool isMidiChannel() const;
	bool isLiveOnlyChannel() const;
	// Mixer channels 1..16: the meter follows the activity of the channel (called by the
	// Mixer's timer; repaints only if the meter has changed)
	void updateActivity();

	// The activity meter of a Mixer channel: a bar of blue gradient, its length the level
	// (see PianoController::GetNoteActivity); grey if the channel is muted.
	class ActivityMeter : public Component
	{
	public:
		int width = 0; // of the bar, in pixels
		bool muted = false;
		void paint(Graphics& g) override;
	};
    //[/UserMethods]

    void paint (Graphics& g) override;
    void resized() override;
    void buttonClicked (Button* buttonThatWasClicked) override;
    void sliderValueChanged (Slider* sliderThatWasMoved) override;



private:
    //[UserVariables]   -- You can add your own custom variables in this section.
    Settings& settings;
    PianoController& pianoController;
    PianoController::Channel channel;
    String title;
    bool showMenuRow;
    bool shrinkMenu;
    int inVolumeChange = 0;
    Colour titleColour; // the normal colour of the title (white: used for Live Play only)
    std::unique_ptr<Label> octaveLabel; // Live Play octave, beside the keyboard icon
    int inPanChange = 0;
    int inReverbChange = 0;
    std::unique_ptr<ActivityMeter> activityMeter; // Mixer channels 1..16 only
    ChorusRow chorusRow = crNone;
    bool chorusRowOnlyIfItFits = false;
    std::unique_ptr<Label> chorusLabel;   // only where the other rows have labels
    std::unique_ptr<Slider> chorusSlider; // crKnob only
    void layoutChorusRow();
    //[/UserVariables]

    //==============================================================================
    std::unique_ptr<ImageButton> keyboardButton;
    std::unique_ptr<ImageButton> menuButton;
    std::unique_ptr<Label> partLabel;
    std::unique_ptr<Label> panLabel;
    std::unique_ptr<ImageButton> menuButton2;
    std::unique_ptr<Slider> volumeSlider;
    std::unique_ptr<Slider> panSlider;
    std::unique_ptr<Label> reverbLabel;
    std::unique_ptr<Slider> reverbSlider;
    std::unique_ptr<Label> volumeLabel;
    std::unique_ptr<TextButton> titleButton;
    std::unique_ptr<Label> titleLabel;
    std::unique_ptr<Label> voiceLabel;


    //==============================================================================
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChannelComponent)
};

//[EndFile] You can add extra defines here...
//[/EndFile]

