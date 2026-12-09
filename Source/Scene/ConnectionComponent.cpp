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
#include "LocalMidiConnector.h"
//[/Headers]

#include "ConnectionComponent.h"


//[MiscUserDefs] You can add your own user definitions and misc code here...
//[/MiscUserDefs]

//==============================================================================
ConnectionComponent::ConnectionComponent (Settings& settings)
    : settings(settings)
{
    //[Constructor_pre] You can add your own custom stuff here..
    //[/Constructor_pre]

    pianoIpLabel.reset (new Label ("Piano IP Label",
                                   TRANS("Piano IP Address")));
    addAndMakeVisible (pianoIpLabel.get());
    pianoIpLabel->setFont (Font (15.00f, Font::plain).withTypefaceStyle ("Regular"));
    pianoIpLabel->setJustificationType (Justification::centredRight);
    pianoIpLabel->setEditable (false, false, false);
    pianoIpLabel->setColour (TextEditor::textColourId, Colours::black);
    pianoIpLabel->setColour (TextEditor::backgroundColourId, Colour (0x00000000));

    pianoIpLabel->setBounds (128, 16, 144, 24);

    pianoIpEdit.reset (new TextEditor ("Piano IP Edit"));
    addAndMakeVisible (pianoIpEdit.get());
    pianoIpEdit->setMultiLine (false);
    pianoIpEdit->setReturnKeyStartsNewLine (false);
    pianoIpEdit->setReadOnly (false);
    pianoIpEdit->setScrollbarsShown (false);
    pianoIpEdit->setCaretVisible (true);
    pianoIpEdit->setPopupMenuEnabled (true);
    pianoIpEdit->setText (TRANS("192.168.0.79"));

    midiPortLabel.reset (new Label ("Midi Port Label",
                                    TRANS("Piano Midi Port")));
    addAndMakeVisible (midiPortLabel.get());
    midiPortLabel->setFont (Font (15.00f, Font::plain).withTypefaceStyle ("Regular"));
    midiPortLabel->setJustificationType (Justification::centredRight);
    midiPortLabel->setEditable (false, false, false);
    midiPortLabel->setColour (TextEditor::textColourId, Colours::black);
    midiPortLabel->setColour (TextEditor::backgroundColourId, Colour (0x00000000));

    midiPortLabel->setBounds (128, 56, 144, 24);

    midiPortComboBox.reset (new ComboBox ("Midi Port ComboBox"));
    addAndMakeVisible (midiPortComboBox.get());
    midiPortComboBox->setEditableText (false);
    midiPortComboBox->setJustificationType (Justification::centredLeft);
    midiPortComboBox->setTextWhenNothingSelected (String());
    midiPortComboBox->setTextWhenNoChoicesAvailable (TRANS("(no choices)"));
    midiPortComboBox->addListener (this);


    //[UserPreSize]
	pianoIpLabel->attachToComponent(pianoIpEdit.get(), true);
	midiPortLabel->attachToComponent(midiPortComboBox.get(), true);

	// MIDI device: used when the piano is not available, or when chosen in the
	// Playback section ("Own player on MIDI device")
	auto makeLabel = [this](std::unique_ptr<Label>& label, const String& text)
		{
			label.reset(new Label(String(), text));
			addAndMakeVisible(label.get());
			label->setFont(Font(15.00f, Font::plain).withTypefaceStyle("Regular"));
			label->setJustificationType(Justification::centredRight);
		};
	makeLabel(connectionLabel, TRANS("Connection"));
	connectionComboBox.reset(new ComboBox("Connection ComboBox"));
	addAndMakeVisible(connectionComboBox.get());
	// the ids are the values of Settings::ConnectionMode plus one
	connectionComboBox->addItem(TRANS("USB, otherwise network"), Settings::cmUsbThenNetwork + 1);
	connectionComboBox->addItem(TRANS("USB only"), Settings::cmUsbOnly + 1);
	connectionComboBox->addItem(TRANS("Network only"), Settings::cmNetworkOnly + 1);
	connectionComboBox->setTooltip(TRANS("USB, otherwise network: the piano is reached over USB if the cable is plugged in, otherwise at its IP address over Wi-Fi. USB only: without the cable there is no connection. Network only: always over Wi-Fi, also if the cable is plugged in."));
	connectionComboBox->addListener(this);
	connectionLabel->attachToComponent(connectionComboBox.get(), true);

	makeLabel(midiIn2Label, TRANS("MIDI In 2"));
	makeLabel(midiOutLabel, TRANS("MIDI Out"));
	midiIn2ComboBox.reset(new ComboBox("MIDI In 2 ComboBox"));
	midiOutComboBox.reset(new ComboBox("MIDI Out ComboBox"));
	addAndMakeVisible(midiIn2ComboBox.get());
	addAndMakeVisible(midiOutComboBox.get());
	midiIn2ComboBox->setTooltip(TRANS("Secondary MIDI input (e.g. a MIDI keyboard): when the own player plays on a MIDI device, it is played through to MIDI Out"));
	midiOutComboBox->setTooltip(TRANS("MIDI device (e.g. loopMIDI to a software instrument): used for playback when the piano is not available"));
	midiIn2Label->attachToComponent(midiIn2ComboBox.get(), true);
	midiOutLabel->attachToComponent(midiOutComboBox.get(), true);
	midiOutComboBox->addListener(this);

	// The built-in synthesizer is one of the MIDI Outs (on the iPad the first one), with
	// its SoundFont in the row below.
	makeLabel(soundFontLabel, TRANS("SoundFont"));
	soundFontComboBox.reset(new ComboBox("SoundFont ComboBox"));
	addAndMakeVisible(soundFontComboBox.get());
	soundFontLabel->attachToComponent(soundFontComboBox.get(), true);
	if (GuiHelper::TouchUi())
	{
		midiOutComboBox->setTooltip(TRANS("Where the own player plays when the piano is not available or MIDI Out is chosen: the built-in synthesizer, the ConPianist port (seen by synthesizer apps as a MIDI source), or a MIDI port of another app or device"));
		soundFontComboBox->setTooltip(TRANS("The sounds of the built-in synthesizer: the SoundFont of the program, or an .sf2 or .sf3 file copied into the SoundFonts folder of ConPianist (Files app)"));
	}
	else
	{
		midiOutComboBox->setTooltip(TRANS("MIDI device (e.g. loopMIDI to a software instrument) or the built-in synthesizer: used for playback when the piano is not available"));
		soundFontComboBox->setTooltip(TRANS("The sounds of the built-in synthesizer: the SoundFont of the program, or an .sf2 or .sf3 file copied into the SoundFonts folder of the data folder of ConPianist"));
	}

	load();
    //[/UserPreSize]

    setSize (400, 90);


    //[Constructor] You can add your own custom stuff here..
    // the OK button below the rows, in the middle (the window closes and saves with it)
    okButton.setButtonText (TRANS("OK"));
    okButton.onClick = [this]
    {
        if (DocumentWindow* window = findParentComponentOfClass<DocumentWindow>())
        {
            window->closeButtonPressed();
        }
    };
    addAndMakeVisible (okButton);
    // (six rows; 24 above the OK button, more than between the rows, and 12 below it)
    setSize (400, 240 + 24 + 26 + 12);
    if (GuiHelper::TouchUi())
    {
        // iPad: one MIDI In (the list of the port of the piano, see fillTouchMidiIn), so
        // MIDI In 2 is not shown. The rows are higher, for a finger (see resized).
        midiIn2ComboBox->setVisible (false);
        midiIn2Label->setVisible (false);
        midiPortLabel->setText (TRANS("MIDI In"), NotificationType::dontSendNotification);
        midiPortComboBox->setTooltip (TRANS("The MIDI input: the piano, or a MIDI keyboard used instead of the piano (it plays on the MIDI Out; Guide and Stream Lights need the piano). Automatic: the piano if it is there, else any MIDI keyboard"));
        // (the text of the address as large as in the lists, in the middle of its row)
        pianoIpEdit->setJustification (Justification::centredLeft);
        pianoIpEdit->applyFontToAllText (FontOptions (16.0f));
        // (20 above the OK button: the rows are 10 apart)
        setSize (440, TouchTop + 5 * TouchRowStep + 10 + TouchRowHeight + TouchTop);
    }
    //[/Constructor]
}

ConnectionComponent::~ConnectionComponent()
{
    //[Destructor_pre]. You can add your own custom destruction code here..
    save();
    //[/Destructor_pre]

    pianoIpLabel = nullptr;
    pianoIpEdit = nullptr;
    midiPortLabel = nullptr;
    midiPortComboBox = nullptr;


    //[Destructor]. You can add your own custom destruction code here..
    //[/Destructor]
}

//==============================================================================
void ConnectionComponent::paint (Graphics& g)
{
    //[UserPrePaint] Add your own custom painting code here..
    //[/UserPrePaint]

    g.fillAll (Colour (0xff323e44));

    //[UserPaint] Add your own custom painting code here..
    //[/UserPaint]
}

void ConnectionComponent::resized()
{
    //[UserPreResize] Add your own custom resize code here..
    //[/UserPreResize]

    pianoIpEdit->setBounds (proportionOfWidth (0.3997f), 16, 136, 24);
    midiPortComboBox->setBounds (proportionOfWidth (0.3997f), 56, proportionOfWidth (0.5428f), 24);
    //[UserResized] Add your own custom resize handling here..
    // the Connection row is below the IP address, the piano's port moves down one row
    connectionComboBox->setBounds (proportionOfWidth (0.3997f), 56, proportionOfWidth (0.5428f), 24);
    midiPortComboBox->setBounds (proportionOfWidth (0.3997f), 96, proportionOfWidth (0.5428f), 24);
    midiIn2ComboBox->setBounds (proportionOfWidth (0.3997f), 136, proportionOfWidth (0.5428f), 24);
    midiOutComboBox->setBounds (proportionOfWidth (0.3997f), 176, proportionOfWidth (0.5428f), 24);
    soundFontComboBox->setBounds (proportionOfWidth (0.3997f), 216, proportionOfWidth (0.5428f), 24);
    if (GuiHelper::TouchUi())
    {
        // iPad: five rows of the same height (the IP address too), MIDI In 2 is not shown
        const int x = proportionOfWidth (0.3997f);
        const int width = getWidth() - x - 16;
        int y = TouchTop;
        for (Component* row : {(Component*)pianoIpEdit.get(), (Component*)connectionComboBox.get(),
            (Component*)midiPortComboBox.get(), (Component*)midiOutComboBox.get(), (Component*)soundFontComboBox.get()})
        {
            row->setBounds (x, y, width, TouchRowHeight);
            y += TouchRowStep;
        }
        okButton.setBounds ((getWidth() - OkWidth) / 2, y + 10, OkWidth, TouchRowHeight);
    }
    else
    {
        okButton.setBounds ((getWidth() - OkWidth) / 2, getHeight() - 26 - 12, OkWidth, 26);
    }
    //[/UserResized]
}

void ConnectionComponent::comboBoxChanged (ComboBox* comboBoxThatHasChanged)
{
    //[UsercomboBoxChanged_Pre]
	if (comboBoxThatHasChanged == connectionComboBox.get() || comboBoxThatHasChanged == midiOutComboBox.get())
	{
		updateEnabledFields();
		return;
	}
    //[/UsercomboBoxChanged_Pre]

    if (comboBoxThatHasChanged == midiPortComboBox.get())
    {
        //[UserComboBoxCode_midiPortComboBox] -- add your combo box handling code here..
        //[/UserComboBoxCode_midiPortComboBox]
    }

    //[UsercomboBoxChanged_Post]
    //[/UsercomboBoxChanged_Post]
}



//[MiscUserCode] You can add your own definitions of your custom methods or any other code here...
void ConnectionComponent::save()
{
	auto oldPianoIp = settings.pianoIp;
	auto oldMidiPort = settings.midiPort;
	auto oldConnectionMode = settings.connectionMode;

	auto oldMidiIn2 = settings.midiIn2;
	auto oldMidiOut = settings.midiOut;
	auto oldSoundFont = settings.soundFont;

	settings.pianoIp = pianoIpEdit->getText().trim(); // a pasted address may have spaces
	if (connectionComboBox->getSelectedId() >= 1)
	{
		settings.connectionMode = (Settings::ConnectionMode)(connectionComboBox->getSelectedId() - 1);
	}
	// nothing selected (should not happen): the setting is kept, not cleared
	if (GuiHelper::TouchUi())
	{
		// iPad: the one MIDI In is the port of the piano, or a keyboard instead of the piano
		if (midiPortComboBox->getSelectedId() >= 1)
		{
			const String name = midiPortComboBox->getSelectedId() == 1 ? String() : midiPortComboBox->getText();
			const bool piano = name.isEmpty() || MidiDeviceConnector::IsPianoPort(name);
			settings.midiPort = piano ? name : String(Settings::NoPianoPort);
			settings.midiIn2 = piano ? String() : name;
		}
	}
	else
	{
		if (midiPortComboBox->getSelectedId() >= 1)
		{
			settings.midiPort = midiPortComboBox->getSelectedId() == 1 ? "" : midiPortComboBox->getText();
		}
		settings.midiIn2 = midiIn2ComboBox->getSelectedId() <= 1 ? "" : midiIn2ComboBox->getText();
	}
	settings.midiOut = midiOutComboBox->getSelectedId() <= 1 ? String() : midiOutNames[midiOutComboBox->getSelectedId() - 2];
	settings.ApplyTouchMidiDefaults();
	if (soundFontComboBox && soundFontComboBox->getSelectedId() >= 1)
	{
		settings.soundFont = soundFontComboBox->getSelectedId() == 1 ? String() : soundFontComboBox->getText();
	}

	if (oldPianoIp != settings.pianoIp ||
		oldMidiPort != settings.midiPort ||
		oldConnectionMode != settings.connectionMode ||
		oldMidiIn2 != settings.midiIn2 ||
		oldMidiOut != settings.midiOut ||
		oldSoundFont != settings.soundFont)
	{
		settings.Save();
	}
}

void ConnectionComponent::load()
{
	pianoIpEdit->setText(settings.pianoIp);
	connectionComboBox->setSelectedId(settings.connectionMode + 1, NotificationType::dontSendNotification);

	StringArray ports;
	for (auto& device : MidiInput::getAvailableDevices())
		ports.add(device.name);
	if (GuiHelper::TouchUi())
	{
		fillTouchMidiIn();
		fillMidiOut();
		fillSoundFonts();
		updateEnabledFields();
		return;
	}

	// "(automatic)": the program finds the piano's port by its name
	midiPortComboBox->addItem(TRANS("(automatic)"), 1);

	// The saved port of the piano is listed and stays selected even if it does not exist
	// now (the piano is switched off or not plugged in): otherwise nothing would be
	// selected, and closing the window would clear the setting.
	StringArray pianoPorts(ports);
	if (settings.midiPort.isNotEmpty())
	{
		pianoPorts.addIfNotAlreadyThere(settings.midiPort);
	}
	midiPortComboBox->addItemList(pianoPorts, 2);
	midiPortComboBox->setSelectedId(settings.midiPort.isEmpty() ? 1 : pianoPorts.indexOf(settings.midiPort) + 2,
		NotificationType::dontSendNotification);

	fillPorts(*midiIn2ComboBox, ports, settings.midiIn2);
	fillMidiOut();
	fillSoundFonts();

	updateEnabledFields();
}

// iPad: "(automatic)", then the MIDI inputs of the system (not the port of the program).
// What is set is shown even if it is not there now.
void ConnectionComponent::fillTouchMidiIn()
{
	StringArray names;
	for (auto& device : MidiInput::getAvailableDevices())
	{
		if (device.name != MidiDeviceConnector::VirtualPortName)
		{
			names.addIfNotAlreadyThere(device.name);
		}
	}
	const String selected = settings.NoPiano() ? settings.midiIn2 : settings.midiPort;
	if (selected.isNotEmpty() && selected != MidiDeviceConnector::AutoInput)
	{
		names.addIfNotAlreadyThere(selected);
	}
	midiPortComboBox->addItem(TRANS("(automatic)"), 1);
	midiPortComboBox->addItemList(names, 2);
	const int index = names.indexOf(selected);
	midiPortComboBox->setSelectedId(index < 0 ? 1 : index + 2, NotificationType::dontSendNotification);
}

// Item 1 is "(none)"; on the iPad it is not there (there is always a MIDI Out). The
// built-in synthesizer comes first, on the iPad the port of the program after it. The
// output that is set is shown even if it is not available now.
void ConnectionComponent::fillMidiOut()
{
	midiOutNames.clear();
	midiOutNames.add(MidiDeviceConnector::BuiltInSynthOutput);
	if (GuiHelper::TouchUi() && MidiDeviceConnector::HasVirtualPorts())
	{
		midiOutNames.add(MidiDeviceConnector::VirtualPortOutput);
	}
	for (auto& device : MidiOutput::getAvailableDevices())
	{
		// (the port of the program is seen by the system too: it is in the list already)
		if (!(GuiHelper::TouchUi() && device.name == MidiDeviceConnector::VirtualPortName))
		{
			midiOutNames.addIfNotAlreadyThere(device.name);
		}
	}
	if (settings.midiOut.isNotEmpty())
	{
		midiOutNames.addIfNotAlreadyThere(settings.midiOut);
	}
	if (!GuiHelper::TouchUi())
	{
		midiOutComboBox->addItem(TRANS("(none)"), 1);
	}
	for (int i = 0; i < midiOutNames.size(); i++)
	{
		midiOutComboBox->addItem(MidiDeviceConnector::GetDisplayName(midiOutNames[i]), i + 2);
	}
	const int index = midiOutNames.indexOf(settings.midiOut);
	// (iPad: the first one, the built-in synthesizer, if none is set)
	midiOutComboBox->setSelectedId(settings.midiOut.isEmpty() || index < 0 ? (GuiHelper::TouchUi() ? 2 : 1) : index + 2,
		NotificationType::dontSendNotification);
}

void ConnectionComponent::fillSoundFonts()
{
	const File folder = settings.GetSoundFontsDirectory();
	folder.createDirectory(); // (so it is there in the Files app, to copy the files into)
	StringArray names;
	for (const File& file : folder.findChildFiles(File::findFiles, false, "*.sf2;*.sf3"))
	{
		names.add(file.getFileName());
	}
	names.sortNatural();
	if (settings.soundFont.isNotEmpty())
	{
		names.addIfNotAlreadyThere(settings.soundFont);
	}
	soundFontComboBox->addItem(TRANS("NAME (built-in)").replace("NAME", Settings::BuiltInSoundFontName), 1);
	soundFontComboBox->addItemList(names, 2);
	const int index = names.indexOf(settings.soundFont);
	soundFontComboBox->setSelectedId(settings.soundFont.isEmpty() || index < 0 ? 1 : index + 2, NotificationType::dontSendNotification);
}

// The IP address is not used with "USB only", the piano's port not with "Network only".
void ConnectionComponent::updateEnabledFields()
{
	const int mode = connectionComboBox->getSelectedId() - 1;
	const bool network = mode != Settings::cmUsbOnly;
	const bool usb = mode != Settings::cmNetworkOnly;
	pianoIpEdit->setEnabled(network);
	pianoIpLabel->setEnabled(network);
	// (iPad: the MIDI In is the input of a keyboard too, it is needed in every mode)
	midiPortComboBox->setEnabled(usb || GuiHelper::TouchUi());
	midiPortLabel->setEnabled(usb || GuiHelper::TouchUi());
	if (soundFontComboBox)
	{
		// the SoundFont belongs to the built-in synthesizer
		const int id = midiOutComboBox->getSelectedId();
		const bool synth = id >= 2 && midiOutNames[id - 2] == MidiDeviceConnector::BuiltInSynthOutput;
		soundFontComboBox->setEnabled(synth);
		soundFontLabel->setEnabled(synth);
	}
}

// Item 1 is "(none)"; a port that is not available now is still shown if it is set,
// so that the setting is not lost (e.g. loopMIDI is not running at the moment).
void ConnectionComponent::fillPorts(ComboBox& comboBox, const StringArray& ports, const String& selected)
{
	StringArray items(ports);
	if (selected.isNotEmpty())
	{
		items.addIfNotAlreadyThere(selected);
	}
	comboBox.addItem(TRANS("(none)"), 1);
	comboBox.addItemList(items, 2);
	const int index = items.indexOf(selected);
	comboBox.setSelectedId(selected.isEmpty() || index < 0 ? 1 : index + 2, NotificationType::dontSendNotification);
}

void ConnectionComponent::showDialog(Settings& settings)
{
	GuiHelper::ShowDialogAsync(new ConnectionComponent(settings), TRANS("Connection Settings"));
}
//[/MiscUserCode]


//==============================================================================
#if 0
/*  -- Projucer information section --

    This is where the Projucer stores the metadata that describe this GUI layout, so
    make changes in here at your peril!

BEGIN_JUCER_METADATA

<JUCER_COMPONENT documentType="Component" className="ConnectionComponent" componentName=""
                 parentClasses="public Component" constructorParams="Settings&amp; settings"
                 variableInitialisers="settings(settings)" snapPixels="8" snapActive="1"
                 snapShown="1" overlayOpacity="0.330" fixedSize="0" initialWidth="400"
                 initialHeight="90">
  <BACKGROUND backgroundColour="ff323e44"/>
  <LABEL name="Piano IP Label" id="a2bb47b511220552" memberName="pianoIpLabel"
         virtualName="" explicitFocusOrder="0" pos="128 16 144 24" edTextCol="ff000000"
         edBkgCol="0" labelText="Piano IP Address" editableSingleClick="0"
         editableDoubleClick="0" focusDiscardsChanges="0" fontname="Default font"
         fontsize="15.0" kerning="0.0" bold="0" italic="0" justification="34"/>
  <TEXTEDITOR name="Piano IP Edit" id="83358b622e96ec09" memberName="pianoIpEdit"
              virtualName="" explicitFocusOrder="0" pos="39.972% 16 136 24"
              initialText="192.168.0.79" multiline="0" retKeyStartsLine="0"
              readonly="0" scrollbars="0" caret="1" popupmenu="1"/>
  <LABEL name="Midi Port Label" id="75ce146a83116b83" memberName="midiPortLabel"
         virtualName="" explicitFocusOrder="0" pos="128 56 144 24" edTextCol="ff000000"
         edBkgCol="0" labelText="Piano Midi Port" editableSingleClick="0"
         editableDoubleClick="0" focusDiscardsChanges="0" fontname="Default font"
         fontsize="15.0" kerning="0.0" bold="0" italic="0" justification="34"/>
  <COMBOBOX name="Midi Port ComboBox" id="d5a3cb7506a2d491" memberName="midiPortComboBox"
            virtualName="" explicitFocusOrder="0" pos="39.972% 56 54.278% 24"
            editable="0" layout="33" items="" textWhenNonSelected="" textWhenNoItems="(no choices)"/>
</JUCER_COMPONENT>

END_JUCER_METADATA
*/
#endif


//[EndFile] You can add extra defines here...
//[/EndFile]

