/*
 *  This file is part of ConPianist. See <https://github.com/Viktor318/conpianist>.
 *  Fork of the original project <https://github.com/hugbug/conpianist>.
 *
 *  Copyright (C) 2020 Andrey Prygunkov <hugbug@users.sourceforge.net>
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

#pragma once

#include "../JuceLibraryCode/JuceHeader.h"

struct Voice;

// A long touch in the place of the right click (iPad, GuiHelper::TouchUi): a finger held
// on a component for about half a second, without moving it away. The component calls
// Begin, Moved and End from its mouseDown, mouseDrag and mouseUp; onLongPress is called
// when the time is up. On the computer nothing happens (there is a right button).
class LongPress : private Timer
{
public:
	std::function<void()> onLongPress;

	void Begin(const MouseEvent& event);
	void Moved(const MouseEvent& event);
	void End();

	static const int Milliseconds = 500;
	static const int MaxDistance = 10; // the finger may move this much (pixels)

private:
	void timerCallback() override;
};

// The base of the tool windows (Recording, Accompaniment, OTS, Balance, Accompaniment
// mixer, Piano Room, Song Selector, MIDI and Audio Settings): not modal, they stay open above
// the main window while the program is used.
// On the computer they are windows of their own, on top of the main window. On the iPad
// they are shown inside the main window (Embedded): windows of their own cannot be
// moved there, and the questions of the program were shown behind them. An embedded
// window has a title bar high enough for a finger, with a close button only, it is
// moved by its title bar and it cannot leave the main window.
class ToolWindow : public DocumentWindow
{
public:
	ToolWindow(const String& title, Colour background);

	static bool Embedded();
	// The component the embedded tool windows are shown in (the content of the main
	// window); it has to be set before the first tool window is created.
	static void SetHost(Component* host);
	// The host has changed its size (e.g. the iPad was turned): the embedded windows are
	// moved back into it.
	static void HostResized();
	// The height for the content of a tool window that would like to be "wanted" high: that,
	// if a window so high fits (on the iPad into the host, under its title bar; on the
	// computer on the screen), else what fits, but at least "minimum".
	static int FitContentHeight(int wanted, int minimum);

	void closeButtonPressed() override;
	void visibilityChanged() override;
	void parentHierarchyChanged() override;

	static const int EmbeddedTitleBarHeight = 44; // Apple: at least 44 points for a finger
	// The title bar of the tool windows is drawn by the program on the iPad (LookAndFeel);
	// the dialog windows (GuiHelper::ShowDialogAsync) have the same one there.
	static constexpr const char* TouchTitleBarProperty = "touchTitleBar";
	static bool HasTouchTitleBar(Component& window);

private:
	void keepInsideHost();

	static Component::SafePointer<Component> m_host;
};

class GuiHelper
{
public:
	// true on the iPad: the program is used with a finger. The rows of the lists and menus
	// and the scroll bars are larger there (the sizes below, in the pixels of the program;
	// with the default zoom of the iPad, 1.3, they are 44 to 47 points on the screen: Apple
	// recommends 44 points for a finger). 1.3 is the largest zoom at which every window of
	// the program fits on the screen of the iPad (the highest one is the OTS window).
	static bool TouchUi();
	static const int TouchListRowHeight = 36;
	static const int TouchMenuRowHeight = 34;
	static const int TouchScrollBarWidth = 14;
	static constexpr float TouchDefaultZoom = 1.3f;

	// The text of a tooltip or of a label that tells how something is done: on the iPad
	// the text written for a finger (no Ctrl, Shift, right button, mouse wheel or keys).
	static String TouchText(const String& desktopText, const String& touchText)
	{
		return TouchUi() ? touchText : desktopText;
	}
	// A tooltip that ends with its keyboard shortcut in brackets ("One measure of break
	// (G)"): on the iPad without the shortcut.
	static String WithoutShortcut(const String& tooltip);

	// The buttons of the top bar are squares of the same size, and their icons are drawn
	// in the same size, in the middle of them: the longer side of the drawn part of every
	// icon is the glyph size (the icons were of different sizes, 24 to 30 pixels high).
	// On the iPad they are as large as 12 buttons still fit beside the tabs at the default
	// zoom; 3 pixels are between them.
	static int TopBarButtonSize() { return TouchUi() ? 38 : 32; }
	static int TopBarGlyphSize() { return TouchUi() ? 32 : 26; }
	static const int TopBarButtonGap = 3;
	// The image of an image button of the top bar: the drawn (not transparent) part of
	// the image in the middle of a square, so that the button draws it in the glyph size.
	static Image TopBarIcon(const void* imageData, int dataSize);

	// iPad: an area that can be scrolled (Viewport) is scrolled by dragging it with a
	// finger, and it would scroll under a slider while the slider is dragged. The sliders
	// in the component (and in its children) are marked: a drag on them is theirs only.
	// The area is scrolled by dragging it anywhere else, or by its scroll bar.
	static void KeepSlidersFromScrolling(Component& component);

	static void ShowDialogAsync(Component* content, const String& title);
	// Closes (deletes) a dialog shown by ShowDialogAsync that is still open, e.g. when the
	// program exits: its content may save the settings when it is deleted.
	static void CloseDialogs();

	static void ShowFileOpenDialogAsync(const String& title,
		const String& initialLocation,
        const String& patterns,
        std::function<void(const URL&)> callback);

	static void ShowFileSaveDialogAsync(const String& title,
		const String& initialLocation,
        const String& patterns,
        std::function<void(const URL&)> callback);

	static void ShowMenuAsync(PopupMenu& menu, Component* comp,
		std::function<void(int)> callback);

	// Runs the function later on the message thread, but only if the component
	// still exists then (it may be deleted before the call is delivered).
	static void CallAsync(Component* component, std::function<void()> function);

	// A menu with all voices of the panel, grouped by category like the voice tree of the
	// Voice tab; the current voice (may be nullptr) is ticked. Item ids: idBase + index in
	// Presets::Voices().
	static PopupMenu BuildVoicesMenu(Voice* currentVoice, int idBase);

	// The icon of the One Touch Settings (OTS): four buttons in a square, the top left one
	// lit, drawn in the current colour into a square area. The lines are lineWidth thick.
	static void DrawOtsIcon(Graphics& g, Rectangle<float> area, float lineWidth);

	static void Final();
	
private:
	static std::unique_ptr<FileChooser> m_fileChooser;
	static Component::SafePointer<Component> m_dialog; // the dialog shown by ShowDialogAsync
};
