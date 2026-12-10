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
	midiPortComboBox->setTooltip(TRANS("The MIDI port of the piano over USB. Automatic: the program finds the port of the piano by its name, the port it has found is shown below. Only the ports of a piano are listed"));

	auto setUpLabel = [this](Label& label, const String& text, Justification justification)
		{
			addAndMakeVisible(label);
			label.setText(text, NotificationType::dontSendNotification);
			label.setFont(Font(15.00f, Font::plain).withTypefaceStyle("Regular"));
			label.setJustificationType(justification);
		};
	connectionLabel.reset(new Label());
	setUpLabel(*connectionLabel, TRANS("Connection mode"), Justification::centredRight);
	connectionComboBox.reset(new ComboBox("Connection ComboBox"));
	addAndMakeVisible(connectionComboBox.get());
	// the ids are the values of Settings::ConnectionMode plus one
	connectionComboBox->addItem(TRANS("USB, otherwise network"), Settings::cmUsbThenNetwork + 1);
	connectionComboBox->addItem(TRANS("USB only"), Settings::cmUsbOnly + 1);
	connectionComboBox->addItem(TRANS("Network only"), Settings::cmNetworkOnly + 1);
	connectionComboBox->setTooltip(TRANS("USB, otherwise network: the piano is reached over USB if the cable is plugged in, otherwise at its IP address over Wi-Fi. USB only: without the cable there is no connection. Network only: always over Wi-Fi, also if the cable is plugged in."));
	connectionComboBox->addListener(this);
	connectionLabel->attachToComponent(connectionComboBox.get(), true);

	// the port the program has found, as a text (not a control)
	setUpLabel(chosenPortValue, String(), Justification::centredLeft);
	setUpLabel(chosenPortLabel, TRANS("Chosen MIDI port:"), Justification::centredRight);
	chosenPortLabel.attachToComponent(&chosenPortValue, true);

	load();
	portTimer.onTimer = [this]
		{
			if (MidiDeviceConnector::GetPianoPorts() != availablePorts)
			{
				fillPorts(selectedPort());
			}
			updateChosenPort();
		};
	portTimer.startTimer(500);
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
    // (four rows, the last one is the chosen port: its place is kept when it is not shown;
    // 24 above the OK button, more than between the rows, and 12 below it)
    setSize (400, 160 + 24 + 26 + 12);
    if (GuiHelper::TouchUi())
    {
        // iPad: the rows are higher, for a finger (see resized); the text of the address
        // as large as in the lists, in the middle of its row
        pianoIpEdit->setJustification (Justification::centredLeft);
        pianoIpEdit->applyFontToAllText (FontOptions (16.0f));
        // (20 above the OK button: the rows are 10 apart)
        setSize (440, TouchTop + 4 * TouchRowStep + 10 + TouchRowHeight + TouchTop);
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
    // the Connection mode row is below the IP address, the piano's port moves down one row
    connectionComboBox->setBounds (proportionOfWidth (0.3997f), 56, proportionOfWidth (0.5428f), 24);
    midiPortComboBox->setBounds (proportionOfWidth (0.3997f), 96, proportionOfWidth (0.5428f), 24);
    chosenPortValue.setBounds (proportionOfWidth (0.3997f), 136, proportionOfWidth (0.5428f), 24);
    if (GuiHelper::TouchUi())
    {
        // iPad: four rows of the same height (the IP address too)
        const int x = proportionOfWidth (0.3997f);
        const int width = getWidth() - x - 16;
        int y = TouchTop;
        for (Component* row : {(Component*)pianoIpEdit.get(), (Component*)connectionComboBox.get(),
            (Component*)midiPortComboBox.get(), (Component*)&chosenPortValue})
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
	if (comboBoxThatHasChanged == connectionComboBox.get())
	{
		updateEnabledFields();
		return;
	}
	if (comboBoxThatHasChanged == midiPortComboBox.get())
	{
		updateChosenPort();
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

	settings.pianoIp = pianoIpEdit->getText().trim(); // a pasted address may have spaces
	if (connectionComboBox->getSelectedId() >= 1)
	{
		settings.connectionMode = (Settings::ConnectionMode)(connectionComboBox->getSelectedId() - 1);
	}
	// nothing selected (should not happen): the setting is kept, not cleared
	if (midiPortComboBox->getSelectedId() >= 1)
	{
		settings.midiPort = selectedPort();
	}

	if (oldPianoIp != settings.pianoIp ||
		oldMidiPort != settings.midiPort ||
		oldConnectionMode != settings.connectionMode)
	{
		settings.Save();
	}
}

void ConnectionComponent::load()
{
	pianoIpEdit->setText(settings.pianoIp);
	connectionComboBox->setSelectedId(settings.connectionMode + 1, NotificationType::dontSendNotification);
	fillPorts(settings.midiPort);
	updateEnabledFields();
}

String ConnectionComponent::selectedPort() const
{
	const int id = midiPortComboBox->getSelectedId();
	return id >= 2 ? portNames[id - 2] : String();
}

// "(automatic)": the program finds the piano's port by its name. Then the ports of a
// piano that are there now. The port that is set is listed and stays selected even if it
// is not there now (the piano is switched off or not plugged in), marked as not found:
// otherwise nothing would be selected, and closing the window would clear the setting.
void ConnectionComponent::fillPorts(const String& selected)
{
	availablePorts = MidiDeviceConnector::GetPianoPorts();
	portNames = availablePorts;
	if (selected.isNotEmpty())
	{
		portNames.addIfNotAlreadyThere(selected);
	}
	midiPortComboBox->clear(NotificationType::dontSendNotification);
	midiPortComboBox->addItem(TRANS("(automatic)"), 1);
	for (int i = 0; i < portNames.size(); i++)
	{
		midiPortComboBox->addItem(availablePorts.contains(portNames[i]) ? portNames[i] :
			portNames[i] + " " + TRANS("(not found)"), i + 2);
	}
	midiPortComboBox->setSelectedId(selected.isEmpty() ? 1 : portNames.indexOf(selected) + 2,
		NotificationType::dontSendNotification);
	updateChosenPort();
}

// The row is there with "(automatic)" only: a chosen port is seen in the list itself.
void ConnectionComponent::updateChosenPort()
{
	const bool automatic = midiPortComboBox->getSelectedId() == 1;
	chosenPortLabel.setVisible(automatic);
	chosenPortValue.setVisible(automatic);
	const String port = MidiDeviceConnector::FindPianoPort(String());
	chosenPortValue.setText(port.isNotEmpty() ? port : TRANS("(not found)"), NotificationType::dontSendNotification);
	chosenPortValue.setColour(Label::textColourId, port.isNotEmpty() ? Colours::white : Colours::orange);
}

// The IP address is not used with "USB only", the piano's port not with "Network only".
void ConnectionComponent::updateEnabledFields()
{
	const int mode = connectionComboBox->getSelectedId() - 1;
	const bool network = mode != Settings::cmUsbOnly;
	const bool usb = mode != Settings::cmNetworkOnly;
	pianoIpEdit->setEnabled(network);
	pianoIpLabel->setEnabled(network);
	midiPortComboBox->setEnabled(usb);
	midiPortLabel->setEnabled(usb);
	chosenPortLabel.setEnabled(usb);
	chosenPortValue.setEnabled(usb);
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

