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
#include "PianoController.h"
#include "Settings.h"
//[/Headers]



//==============================================================================
/**
                                                                    //[Comments]
    An auto-generated component, created by the Projucer.

    Describe your class and how it works here!
                                                                    //[/Comments]
*/
class ConnectionComponent  : public Component,
                             public ComboBox::Listener
{
public:
    //==============================================================================
    ConnectionComponent (Settings& settings);
    ~ConnectionComponent() override;

    //==============================================================================
    //[UserMethods]     -- You can add your own custom methods in this section.
	static void showDialog(Settings& settings);
	void save();
	void load();
    //[/UserMethods]

    void paint (Graphics& g) override;
    void resized() override;
    void comboBoxChanged (ComboBox* comboBoxThatHasChanged) override;



private:
    //[UserVariables]   -- You can add your own custom variables in this section.
	Settings& settings;
	// how the piano is reached (USB, network), below the IP address
	std::unique_ptr<Label> connectionLabel;
	std::unique_ptr<ComboBox> connectionComboBox;
	void updateEnabledFields();
	// MIDI device ports (independent of the piano's port)
	std::unique_ptr<Label> midiIn2Label;
	std::unique_ptr<ComboBox> midiIn2ComboBox;
	std::unique_ptr<Label> midiOutLabel;
	std::unique_ptr<ComboBox> midiOutComboBox;
	static void fillPorts(ComboBox& comboBox, const StringArray& ports, const String& selected);
	// The outputs of the MIDI Out list by the names they are saved by (item id - 2): the
	// built-in synthesizer and the port of the program are shown by other names.
	StringArray midiOutNames;
	void fillMidiOut();
	// iPad: the SoundFont of the built-in synthesizer (item 1: the one of the program,
	// then the files of the SoundFonts folder)
	std::unique_ptr<Label> soundFontLabel;
	std::unique_ptr<ComboBox> soundFontComboBox;
	void fillSoundFonts();
	// iPad: one MIDI In (in the place of the port of the piano): "(automatic)", the port
	// of the piano, or a MIDI keyboard used instead of the piano (see Settings::NoPiano)
	void fillTouchMidiIn();
	// The one button of the window: saves and closes, like the close button of the window.
	TextButton okButton;
	static const int OkWidth = 100;
	// iPad: the rows of the window
	static const int TouchTop = 16;
	static const int TouchRowHeight = 34;
	static const int TouchRowStep = 44;
    //[/UserVariables]

    //==============================================================================
    std::unique_ptr<Label> pianoIpLabel;
    std::unique_ptr<TextEditor> pianoIpEdit;
    std::unique_ptr<Label> midiPortLabel;
    std::unique_ptr<ComboBox> midiPortComboBox;


    //==============================================================================
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ConnectionComponent)
};

//[EndFile] You can add extra defines here...
//[/EndFile]

