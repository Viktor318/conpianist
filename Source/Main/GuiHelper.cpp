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

#include "GuiHelper.h"
#include <map>
#include "Presets.h"

std::unique_ptr<FileChooser> GuiHelper::m_fileChooser;
Component::SafePointer<Component> GuiHelper::m_dialog;

class AsyncDialogWindow : public DialogWindow
{
public:
	AsyncDialogWindow(Component* content, const String& title)
		: DialogWindow(title, Colours::lightgrey, true, true)
	{
		bool usingNativeTitleBar = (SystemStats::getOperatingSystemType() & SystemStats::Windows) ||
			(SystemStats::getOperatingSystemType() & SystemStats::MacOSX);
		setUsingNativeTitleBar(usingNativeTitleBar);
		if (ToolWindow::Embedded())
		{
			// iPad: the title bar of the tool windows (higher, for a finger)
			getProperties().set(ToolWindow::TouchTitleBarProperty, true);
			setTitleBarHeight(ToolWindow::EmbeddedTitleBarHeight);
		}
		setContentOwned(content, true);
		centreAroundComponent(nullptr, getWidth(), getHeight());
		setResizable(false, false);
	}

	~AsyncDialogWindow()
	{
		FadeOut();
	}

	void closeButtonPressed() override
	{
		setVisible (false);
	}

	void Launch()
	{
		FadeIn();
#if JUCE_IOS
		setAlwaysOnTop(true); // above the tool windows (see LookAndFeel::createAlertWindowForOptions)
#endif
		enterModalState(true, nullptr, true);
	}

	void FadeIn()
	{
		m_topWindow = TopLevelWindow::getActiveTopLevelWindow();
		if (m_topWindow != nullptr && m_topWindow->getParentComponent() != nullptr)
		{
			// a tool window shown inside the main window (ToolWindow::Embedded): the main
			// window is faded, with the tool windows in it
			m_topWindow = m_topWindow->getTopLevelComponent();
		}
		if (m_topWindow != nullptr && m_topWindow->getNumChildComponents() > 0)
		{
			m_topWindow->getChildComponent(0)->setAlpha(0.3);
		}
	}

	void FadeOut()
	{
		if (m_topWindow != nullptr && m_topWindow->getNumChildComponents() > 0)
		{
			m_topWindow->getChildComponent(0)->setAlpha(1.0);
		}
	}

private:
	// the window faded while the dialog is open (it may be deleted before the dialog)
	Component::SafePointer<Component> m_topWindow;
};

//==============================================================================
Component::SafePointer<Component> ToolWindow::m_host;

// (CONPIANIST_TOUCH_UI: the iPad look on another system, for trying it out)
bool GuiHelper::TouchUi()
{
#if JUCE_IOS || CONPIANIST_TOUCH_UI
	return true;
#else
	return false;
#endif
}

// (The images are made once: the size of the buttons does not change while the program runs.)
Image GuiHelper::TopBarIcon(const void* imageData, int dataSize)
{
	static std::map<const void*, Image> icons;
	const auto found = icons.find(imageData);
	if (found != icons.end())
	{
		return found->second;
	}

	const Image source = ImageCache::getFromMemory(imageData, dataSize);
	Image icon = source;
	if (source.isValid() && source.hasAlphaChannel())
	{
		// the bounds of the drawn part
		int left = source.getWidth(), top = source.getHeight(), right = -1, bottom = -1;
		{
			const Image::BitmapData data(source, Image::BitmapData::readOnly);
			for (int y = 0; y < source.getHeight(); y++)
			{
				for (int x = 0; x < source.getWidth(); x++)
				{
					if (data.getPixelColour(x, y).getAlpha() > 16)
					{
						left = jmin(left, x);
						right = jmax(right, x);
						top = jmin(top, y);
						bottom = jmax(bottom, y);
					}
				}
			}
		}
		if (right >= left && bottom >= top)
		{
			const int width = right - left + 1;
			const int height = bottom - top + 1;
			// the square in which the drawn part takes glyph size / button size of the side
			const int side = roundToInt(std::ceil(jmax(width, height) * (double)TopBarButtonSize() / TopBarGlyphSize()));
			icon = Image(Image::ARGB, side, side, true);
			Graphics g(icon);
			g.drawImage(source, (side - width) / 2, (side - height) / 2, width, height, left, top, width, height);
		}
	}
	icons[imageData] = icon;
	return icon;
}

String GuiHelper::WithoutShortcut(const String& tooltip)
{
	if (TouchUi() && tooltip.endsWithChar(')'))
	{
		const int open = tooltip.lastIndexOf(" (");
		if (open > 0)
		{
			return tooltip.substring(0, open);
		}
	}
	return tooltip;
}

void GuiHelper::KeepSlidersFromScrolling(Component& component)
{
	if (!TouchUi())
	{
		return;
	}
	if (dynamic_cast<Slider*>(&component) != nullptr)
	{
		component.setViewportIgnoreDragFlag(true);
	}
	for (Component* child : component.getChildren())
	{
		KeepSlidersFromScrolling(*child);
	}
}

//==============================================================================
void LongPress::Begin(const MouseEvent& event)
{
	if (GuiHelper::TouchUi() && !event.mods.isPopupMenu())
	{
		startTimer(Milliseconds);
	}
}

void LongPress::Moved(const MouseEvent& event)
{
	if (event.getDistanceFromDragStart() > MaxDistance)
	{
		stopTimer();
	}
}

void LongPress::End()
{
	stopTimer();
}

void LongPress::timerCallback()
{
	stopTimer();
	if (onLongPress)
	{
		onLongPress();
	}
}

bool ToolWindow::Embedded()
{
#if CONPIANIST_EMBEDDED_TOOL_WINDOWS
	return true;
#else
	return GuiHelper::TouchUi();
#endif
}

void ToolWindow::SetHost(Component* host)
{
	m_host = host;
}

ToolWindow::ToolWindow(const String& title, Colour background) :
	DocumentWindow(title, background,
		Embedded() ? (int)DocumentWindow::closeButton : DocumentWindow::minimiseButton | DocumentWindow::closeButton,
		!Embedded())
{
	const bool usingNativeTitleBar = !Embedded() &&
		((SystemStats::getOperatingSystemType() & SystemStats::Windows) ||
		 (SystemStats::getOperatingSystemType() & SystemStats::MacOSX));
	setUsingNativeTitleBar(usingNativeTitleBar);
	setResizable(false, false);
	setAlwaysOnTop(true); // on the iPad: above the other parts of the main window
	if (Embedded())
	{
		jassert(m_host != nullptr);
		setTitleBarHeight(EmbeddedTitleBarHeight);
		if (m_host != nullptr)
		{
			m_host->addChildComponent(this);
		}
	}
}

int ToolWindow::FitContentHeight(int wanted, int minimum)
{
	int available = wanted;
	if (Embedded())
	{
		if (m_host != nullptr && m_host->getHeight() > 0)
		{
			available = m_host->getHeight() - EmbeddedTitleBarHeight;
		}
	}
	else if (const Displays::Display* display = Desktop::getInstance().getDisplays().getPrimaryDisplay())
	{
		// the sizes of the windows are in the units of the zoom of the user interface
		const float scale = jmax(0.1f, Desktop::getInstance().getGlobalScaleFactor());
		available = roundToInt((float)display->userBounds.getHeight() / scale) - 48; // (the title bar and the frame)
	}
	return jlimit(minimum, jmax(minimum, wanted), available);
}

bool ToolWindow::HasTouchTitleBar(Component& window)
{
	return Embedded() && (dynamic_cast<ToolWindow*>(&window) != nullptr ||
		window.getProperties().contains(TouchTitleBarProperty));
}

void ToolWindow::closeButtonPressed()
{
	setVisible(false);
}

void ToolWindow::visibilityChanged()
{
	DocumentWindow::visibilityChanged();
	if (isVisible())
	{
		keepInsideHost();
	}
}

// The window can be dragged only inside its host: the constrainer of the window keeps
// the whole window in its parent. (It is set here: the window has no parent, and
// setResizable may replace the constrainer, while it is constructed.)
void ToolWindow::parentHierarchyChanged()
{
	DocumentWindow::parentHierarchyChanged();
	if (Embedded() && getParentComponent() != nullptr)
	{
		if (ComponentBoundsConstrainer* constrainer = getConstrainer())
		{
			constrainer->setMinimumOnscreenAmounts(0xffffff, 0xffffff, 0xffffff, 0xffffff);
		}
	}
}

// Moves the window back into its host if it is outside of it (a position saved for
// another size of the host, the host has become smaller). A window larger than the
// host is put to its top left corner: the title bar and the close button can be reached.
void ToolWindow::keepInsideHost()
{
	Component* host = getParentComponent();
	if (!Embedded() || host == nullptr || host->getWidth() <= 0 || host->getHeight() <= 0)
	{
		return;
	}
	const int x = jmax(0, jmin(getX(), host->getWidth() - getWidth()));
	const int y = jmax(0, jmin(getY(), host->getHeight() - getHeight()));
	if (x != getX() || y != getY())
	{
		setTopLeftPosition(x, y);
	}
}

void ToolWindow::HostResized()
{
	if (!Embedded() || m_host == nullptr)
	{
		return;
	}
	for (Component* child : m_host->getChildren())
	{
		if (ToolWindow* window = dynamic_cast<ToolWindow*>(child))
		{
			window->keepInsideHost();
		}
	}
}

void GuiHelper::Final()
{
	m_fileChooser.reset();
	m_dialog = nullptr;
}

void GuiHelper::CallAsync(Component* component, std::function<void()> function)
{
	Component::SafePointer<Component> safeComponent(component);
	MessageManager::callAsync([safeComponent, function]()
		{
			if (safeComponent != nullptr)
			{
				function();
			}
		});
}

void GuiHelper::ShowDialogAsync(Component* content, const String& title)
{
	AsyncDialogWindow* dialog = new AsyncDialogWindow(content, title);
	m_dialog = dialog;
	dialog->Launch();
}

void GuiHelper::CloseDialogs()
{
	// deleted directly: the modal state ends with it (it is not deleted again)
	if (Component* dialog = m_dialog.getComponent())
	{
		m_dialog = nullptr;
		delete dialog;
	}
}

void GuiHelper::ShowFileOpenDialogAsync(const String& title, const String& initialLocation,
	const String& patterns, std::function<void(const URL&)> callback)
{
	File location(initialLocation);
	m_fileChooser = std::make_unique<FileChooser>(title, location, patterns);

	m_fileChooser->launchAsync(FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
		[callback](const FileChooser& ch)
		{
			const URL url = ch.getURLResult();
			if (!url.isEmpty())
			{
				callback(url);
			}
		});
}

void GuiHelper::ShowFileSaveDialogAsync(const String& title, const String& initialLocation,
	const String& patterns, std::function<void(const URL&)> callback)
{
	File location(initialLocation);
	m_fileChooser = std::make_unique<FileChooser>(title, location, patterns);

	// warnAboutOverwriting: the dialog asks for confirmation before replacing an existing file
	m_fileChooser->launchAsync(FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles |
		FileBrowserComponent::warnAboutOverwriting,
		[callback](const FileChooser& ch)
		{
			const URL url = ch.getURLResult();
			if (!url.isEmpty())
			{
				callback(url);
			}
		});
}

void GuiHelper::ShowMenuAsync(PopupMenu& menu, Component* comp,
	std::function<void(int)> callback)
{
	menu.showMenuAsync(PopupMenu::Options()
		.withTargetComponent(comp)
		.withStandardItemHeight(35),
		callback);
}

PopupMenu GuiHelper::BuildVoicesMenu(Voice* currentVoice, int idBase)
{
	PopupMenu voicesMenu;
	PopupMenu category1Menu;
	PopupMenu category2Menu;
	String category1;
	String category2;

	auto flushCategory2 = [&]()
	{
		if (category2Menu.getNumItems() > 0)
		{
			category1Menu.addSubMenu(category2, category2Menu);
		}
		category2Menu.clear();
	};

	auto flushCategory1 = [&]()
	{
		flushCategory2();
		if (category1Menu.getNumItems() > 0)
		{
			voicesMenu.addSubMenu(category1, category1Menu);
		}
		category1Menu.clear();
	};

	VoiceList& voices = Presets::Voices();
	for (int i = 0; i < (int)voices.size(); i++)
	{
		Voice& vc = voices[i];
		if (vc.category1 != category1)
		{
			flushCategory1();
			category1 = vc.category1;
			category2 = vc.category2;
		}
		else if (vc.category2 != category2)
		{
			flushCategory2();
			category2 = vc.category2;
		}
		category2Menu.addItem(idBase + i, vc.title, true, &vc == currentVoice);
	}
	flushCategory1();

	return voicesMenu;
}

void GuiHelper::DrawOtsIcon(Graphics& g, Rectangle<float> area, float lineWidth)
{
	// drawn on a 22 x 22 grid, like the icons of the top bar
	const float scale = jmin(area.getWidth(), area.getHeight()) / 22.0f;
	const float x0 = area.getCentreX() - 11.0f * scale;
	const float y0 = area.getCentreY() - 11.0f * scale;
	const float size = 8.5f * scale;
	const float corner = 1.5f * scale;
	const float positions[4][2] = { { 1.5f, 1.5f }, { 12.0f, 1.5f }, { 1.5f, 12.0f }, { 12.0f, 12.0f } };
	for (int i = 0; i < 4; i++)
	{
		const Rectangle<float> r(x0 + positions[i][0] * scale, y0 + positions[i][1] * scale, size, size);
		if (i == 0)
		{
			g.fillRoundedRectangle(r, corner);
		}
		else
		{
			g.drawRoundedRectangle(r.reduced(lineWidth / 2), corner, lineWidth);
		}
	}
}
