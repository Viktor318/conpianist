/*
 *  This file is part of ConPianist. See <https://github.com/Viktor318/conpianist>.
 *  Fork of the original project <https://github.com/hugbug/conpianist>.
 *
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

#include "AboutWindow.h"

namespace AboutWindow
{
	namespace
	{
		const int WindowWidth = 640;
		const int WindowHeight = 480;
		const int ScreenMargin = 10; // free on each side if the screen is smaller
		const int Border = 16;
		const int TitleHeight = 26;
		const int SubtitleHeight = 20;
		const int Gap = 10;
		const int ButtonWidth = 100;
		const int ButtonHeight = 28;

		const float TitleTextHeight = 20.0f;
		const float SubtitleTextHeight = 14.0f;
		const float TextHeight = 15.0f;
		const int TextMargin = 12;
		const int BulletIndent = 14;
		const int ParagraphGap = 3;
		const int SectionGap = 12;

		const Colour HeadingColour(0xff7cc4e0);

		const char* const HungarianSubtitle =
			"Vez\xc3\xa9rl\xc5\x91program Yamaha Clavinova CSP digit\xc3\xa1lis zongor\xc3\xa1khoz";

		// One paragraph in a line; '#': a heading, '-': an item of a list.
		const char* const HungarianText =
			"Fejlesztve \xc3\xa9s tesztelve: CSP-170. A Yamaha Smart Pianist alkalmaz\xc3\xa1s alternat\xc3\xadv\xc3\xa1ja Windowsra \xc3\xa9s iPadre.\n"
			"#Mire j\xc3\xb3?\n"
			"A zongora hangsz\xc3\xadneinek, kever\xc5\x91j\xc3\xa9nek \xc3\xa9s Piano Room be\xc3\xa1ll\xc3\xadt\xc3\xa1sainak kezel\xc3\xa9se; MIDI-dalok lej\xc3\xa1tsz\xc3\xa1sa kott\xc3\xa1val, gyakorl\xc3\xa1shoz (sz\xc3\xb3lamok, temp\xc3\xb3, transzpon\xc3\xa1l\xc3\xa1s, ism\xc3\xa9tl\xc3\xa9s); k\xc3\xads\xc3\xa9ret \xc3\xa9s OTS; MIDI- \xc3\xa9s hangfelv\xc3\xa9tel.\n"
			"#Kapcsolat\n"
			"USB-n (ez az els\xc5\x91" "dleges) vagy h\xc3\xa1l\xc3\xb3zaton. A program zongora n\xc3\xa9lk\xc3\xbcl is haszn\xc3\xa1lhat\xc3\xb3.\n"
			"#Lej\xc3\xa1tsz\xc3\xa1s\n"
			"-A zongora lej\xc3\xa1tsz\xc3\xb3ja: a dal a zongor\xc3\xa1" "ban sz\xc3\xb3l (Stream Lights, Seg\xc3\xa9" "d).\n"
			"-Saj\xc3\xa1t lej\xc3\xa1tsz\xc3\xb3 a zongor\xc3\xa1n: a ConPianist j\xc3\xa1tssza a dalt a zongora hangjain.\n"
			"-Saj\xc3\xa1t lej\xc3\xa1tsz\xc3\xb3 MIDI-eszk\xc3\xb6z\xc3\xb6n: a dal a MIDI Outon sz\xc3\xb3l, zongora n\xc3\xa9lk\xc3\xbcl is.\n"
			"-Audio: a dal zongor\xc3\xa1r\xc3\xb3l felvett hangja sz\xc3\xb3l, zongora n\xc3\xa9lk\xc3\xbcl is (felv\xc3\xa9tel: Lej\xc3\xa1tsz\xc3\xa1si lista).\n"
			"Kotta: MusicXML, \xc3\xa9s PDF \xc3\xbctemk\xc3\xb6vet\xc3\xa9ssel.\n"
			"#Be\xc3\xa9p\xc3\xadtett szintetiz\xc3\xa1tor\n"
			"Az alap\xc3\xa9rtelmezett MIDI Out: SoundFont hangk\xc3\xa9szlettel sz\xc3\xb3laltatja meg a dalokat, a zongora XG-dalait is. Saj\xc3\xa1t hangk\xc3\xa9szlet is bet\xc3\xb6lthet\xc5\x91.\n"
			"#\xc3\x89l\xc5\x91 j\xc3\xa1t\xc3\xa9k\n"
			"A virtu\xc3\xa1lis billenty\xc5\xb1zet \xc3\xa9s a MIDI In a zongora saj\xc3\xa1t hangj\xc3\xa1n vagy a Kever\xc5\x91 csatorn\xc3\xa1in sz\xc3\xb3l.\n"
			"#K\xc3\xa9sz\xc3\xadt\xc5\x91k\n"
			"Eredeti program: Andrey Prygunkov (hugbug/conpianist)\n"
			"Fork \xc3\xa9s tov\xc3\xa1" "bbfejleszt\xc3\xa9s: Viktor Oszk\xc3\xb3 (Viktor318/conpianist)\n"
			"#Licenc\n"
			"GNU General Public License v3. Felhaszn\xc3\xa1lt k\xc3\xb6nyvt\xc3\xa1rak: JUCE, Lomse, Arduino AppleMIDI Library, PDFium, TinySoundFont2. Be\xc3\xa9p\xc3\xadtett hangk\xc3\xa9szlet: GeneralUser GS (S. Christian Collins).\n";

		const char* const EnglishSubtitle =
			"Control app for Yamaha Clavinova CSP digital pianos";

		const char* const EnglishText =
			"Developed and tested with the CSP-170. An alternative to Yamaha's Smart Pianist app for Windows and iPad.\n"
			"#What is it for?\n"
			"Managing the piano's voices, mixer and Piano Room settings; playing MIDI songs with scores for practice (parts, tempo, transpose, loop); accompaniment and OTS; MIDI and audio recording.\n"
			"#Connection\n"
			"Via USB (preferred) or the network. The program can be used without the piano, too.\n"
			"#Playback\n"
			"-The piano's player: the song is played inside the piano (Stream Lights, Guide).\n"
			"-Own player on the piano: ConPianist plays the song with the piano's voices.\n"
			"-Own player on a MIDI device: the song is played on the MIDI Out, even without the piano.\n"
			"-Audio: the song's sound recorded from the piano is played, even without the piano (recording: Playlist).\n"
			"Scores: MusicXML, and PDF with bar following.\n"
			"#Built-in synthesizer\n"
			"The default MIDI Out: it plays the songs with a SoundFont, the piano's XG songs included. Your own SoundFont can be loaded, too.\n"
			"#Live play\n"
			"The virtual keyboard and MIDI In sound with the piano's own voices or on the Mixer channels.\n"
			"#Authors\n"
			"Original program: Andrey Prygunkov (hugbug/conpianist)\n"
			"Fork and further development: Viktor Oszk\xc3\xb3 (Viktor318/conpianist)\n"
			"#License\n"
			"GNU General Public License v3. Libraries used: JUCE, Lomse, Arduino AppleMIDI Library, PDFium, TinySoundFont2. Bundled SoundFont: GeneralUser GS (S. Christian Collins).\n";

		// The text, as high as it needs to be in the width of the window.
		class Content : public Component
		{
		public:
			explicit Content(const String& text)
			{
				m_lines.addLines(text);
				m_lines.removeEmptyStrings();
			}

			void SetWidth(int width)
			{
				m_paragraphs.clear();
				const Colour textColour = findColour(AlertWindow::textColourId);
				int y = TextMargin;
				for (const String& line : m_lines)
				{
					Paragraph paragraph;
					paragraph.bullet = line.startsWithChar('-');
					const bool heading = line.startsWithChar('#');
					if (heading)
					{
						y += SectionGap - ParagraphGap;
					}
					paragraph.x = TextMargin + (paragraph.bullet ? BulletIndent : 0);
					paragraph.y = y;

					AttributedString string;
					string.setWordWrap(AttributedString::byWord);
					string.append(heading || paragraph.bullet ? line.substring(1) : line,
						heading ? FontOptions(TextHeight, Font::bold) : FontOptions(TextHeight),
						heading ? HeadingColour : textColour);
					paragraph.layout.createLayout(string, float(jmax(50, width - paragraph.x - TextMargin)));
					y += (int)std::ceil(paragraph.layout.getHeight()) + ParagraphGap;
					m_paragraphs.push_back(std::move(paragraph));
				}
				setSize(width, y - ParagraphGap + TextMargin);
				repaint();
			}

			void paint(Graphics& g) override
			{
				for (const Paragraph& paragraph : m_paragraphs)
				{
					const float height = paragraph.layout.getHeight();
					paragraph.layout.draw(g, juce::Rectangle<float>(float(paragraph.x), float(paragraph.y),
						float(getWidth() - paragraph.x - TextMargin), height));
					if (paragraph.bullet)
					{
						g.setColour(findColour(AlertWindow::textColourId));
						g.fillEllipse(float(TextMargin + 2), float(paragraph.y) + TextHeight * 0.5f - 1.5f, 4.0f, 4.0f);
					}
				}
			}

		private:
			struct Paragraph
			{
				TextLayout layout;
				int x = 0;
				int y = 0;
				bool bullet = false;
			};

			StringArray m_lines;
			std::vector<Paragraph> m_paragraphs;
		};

		class Window : public TopLevelWindow
		{
		public:
			Window(Component* parent, bool hungarian) :
				TopLevelWindow("ConPianist " + JUCEApplication::getInstance()->getApplicationVersion(), false),
				m_subtitle(CharPointer_UTF8(hungarian ? HungarianSubtitle : EnglishSubtitle)),
				m_content(String(CharPointer_UTF8(hungarian ? HungarianText : EnglishText)))
			{
				setOpaque(true);
				m_viewport.setViewedComponent(&m_content, false);
				m_viewport.setScrollBarsShown(true, false);
				addAndMakeVisible(m_viewport);
				m_okButton.setButtonText("OK");
				m_okButton.setWantsKeyboardFocus(false); // the arrow keys scroll the text
				m_okButton.onClick = [this] { exitModalState(0); };
				addAndMakeVisible(m_okButton);

				// not larger than the screen (on the iPad: than the program, which can share it)
				juce::Rectangle<int> area = parent->getTopLevelComponent()->getScreenBounds();
#if !JUCE_IOS
				if (const Displays::Display* display = Desktop::getInstance().getDisplays().getDisplayForRect(area))
				{
					area = display->userBounds.toNearestInt();
				}
#endif
				area.reduce(ScreenMargin, ScreenMargin);
				centreAroundComponent(parent, jmin(WindowWidth, area.getWidth()), jmin(WindowHeight, area.getHeight()));
				setBounds(getBounds().constrainedWithin(area));
				addToDesktop();
				// in front of the tool windows, as the message boxes (see LookAndFeel)
				setAlwaysOnTop(true);
			}

			int getDesktopWindowStyleFlags() const override
			{
				return getLookAndFeel().getAlertBoxWindowFlags();
			}

			void FocusText()
			{
				m_viewport.grabKeyboardFocus();
			}

			void resized() override
			{
				juce::Rectangle<int> area = getLocalBounds().reduced(Border, Border - 4);
				m_titleArea = area.removeFromTop(TitleHeight);
				m_subtitleArea = area.removeFromTop(SubtitleHeight);
				area.removeFromTop(Gap - 4);
				m_okButton.setBounds(area.removeFromBottom(ButtonHeight).withSizeKeepingCentre(ButtonWidth, ButtonHeight));
				area.removeFromBottom(Gap);
				m_textArea = area;
				m_viewport.setBounds(area.reduced(1));
				m_content.SetWidth(m_viewport.getWidth() - m_viewport.getScrollBarThickness());
			}

			void paint(Graphics& g) override
			{
				const Colour outline = findColour(AlertWindow::outlineColourId);
				const Colour textColour = findColour(AlertWindow::textColourId);
				g.fillAll(findColour(AlertWindow::backgroundColourId));
				g.setColour(outline);
				g.drawRect(getLocalBounds());
				g.setColour(textColour);
				g.setFont(FontOptions(TitleTextHeight, Font::bold));
				g.drawText(getName(), m_titleArea, Justification::centred);
				g.setColour(textColour.withMultipliedAlpha(0.75f));
				g.setFont(FontOptions(SubtitleTextHeight));
				g.drawFittedText(m_subtitle, m_subtitleArea, Justification::centred, 1);
				g.setColour(findColour(TextEditor::backgroundColourId));
				g.fillRect(m_textArea);
				g.setColour(outline.withMultipliedAlpha(0.5f));
				g.drawRect(m_textArea);
			}

			bool keyPressed(const KeyPress& key) override
			{
				if (key == KeyPress(KeyPress::returnKey) || key == KeyPress(KeyPress::escapeKey))
				{
					exitModalState(0);
					return true;
				}
				return false;
			}

			void userTriedToCloseWindow() override
			{
				exitModalState(0);
			}

			void mouseDown(const MouseEvent& event) override
			{
				m_dragger.startDraggingComponent(this, event);
			}

			void mouseDrag(const MouseEvent& event) override
			{
				m_dragger.dragComponent(this, event, nullptr);
			}

		private:
			String m_subtitle;
			Content m_content;
			Viewport m_viewport;
			TextButton m_okButton;
			ComponentDragger m_dragger;
			juce::Rectangle<int> m_titleArea;
			juce::Rectangle<int> m_subtitleArea;
			juce::Rectangle<int> m_textArea;
		};
	}

	void Show(Component* parent, bool hungarian)
	{
		Window* window = new Window(parent, hungarian);
		window->enterModalState(true, nullptr, true); // (deleted when it is closed)
		window->FocusText();
	}
}
