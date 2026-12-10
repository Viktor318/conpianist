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
	// Connection Settings (Main menu): how the piano is reached, the same on every system:
	// the IP address, the connection mode and the MIDI port of the piano. (The MIDI In, the
	// MIDI Out and the SoundFont are in the MIDI and Audio Settings, see MidiAudioSettings.)
	Settings& settings;
	// how the piano is reached (USB, network), below the IP address
	std::unique_ptr<Label> connectionLabel;
	std::unique_ptr<ComboBox> connectionComboBox;
	void updateEnabledFields();
	// The ports of the port list by their names (item id - 2; item 1 is "(automatic)"):
	// only the ports the piano can be controlled through (MidiDeviceConnector::
	// GetPianoPorts), and the port that is set even if it is not there now.
	StringArray portNames;
	StringArray availablePorts; // as they were when the list was filled
	void fillPorts(const String& selected);
	String selectedPort() const; // "" for "(automatic)"
	// Below the list, with "(automatic)": the port the program has found. The window
	// follows the ports while it is open (the piano is switched on, the cable is plugged in).
	Label chosenPortLabel;
	Label chosenPortValue;
	void updateChosenPort();
	struct PortTimer : public Timer
	{
		std::function<void()> onTimer;
		void timerCallback() override { if (onTimer) onTimer(); }
	};
	PortTimer portTimer;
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

