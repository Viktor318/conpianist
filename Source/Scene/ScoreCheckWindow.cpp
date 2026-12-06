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

#include "ScoreCheckWindow.h"

namespace ScoreCheckWindow
{
	namespace
	{
		const int ContentWidth = 480;
		const int MarkSize = 18;
		const int TextLeft = MarkSize + 10;
		const int RowGap = 10;
		const int DetailGap = 3;
		const float TextHeight = 15.0f;
		const float DetailHeight = 13.0f;
		const int ButtonHeight = 26;
		const int StatusHeight = 40; // two lines, kept free from the beginning

		const Colour OkColour(0xff5dcaa5);
		const Colour DifferenceColour(0xffef9f27);
		const Colour AdviceColour(0xff85b7eb);
		const Colour MarkTextColour(0xff1e2528);

		float TextBlockHeight(const String& text, float fontHeight, float width)
		{
			if (text.isEmpty())
			{
				return 0.0f;
			}
			AttributedString string;
			string.append(text, FontOptions(fontHeight));
			string.setWordWrap(AttributedString::byWord);
			TextLayout layout;
			layout.createLayout(string, width);
			return std::ceil(layout.getHeight());
		}

		// The lines of the findings, the button for saving the details and the status line.
		class Content : public Component
		{
		public:
			Content(const Array<Row>& rows, std::function<File()> saveDetails) :
				m_rows(rows), m_saveDetails(std::move(saveDetails))
			{
				m_saveButton.setButtonText(TRANS("Save Details"));
				m_saveButton.onClick = [this] { Save(); };
				addChildComponent(m_saveButton);
				m_saveButton.setVisible(m_saveDetails != nullptr); // nothing to save without a check
				m_folderButton.setButtonText(TRANS("Show in Folder"));
				m_folderButton.onClick = [this] { if (m_saved.existsAsFile()) m_saved.revealToUser(); };
				addChildComponent(m_folderButton);

				const float width = float(ContentWidth - TextLeft);
				int y = 0;
				for (const Row& row : m_rows)
				{
					const int textHeight = (int)TextBlockHeight(row.text, TextHeight, width);
					const int detailHeight = (int)TextBlockHeight(row.detail, DetailHeight, width);
					m_tops.add(y);
					y += jmax(MarkSize, textHeight + (detailHeight > 0 ? DetailGap + detailHeight : 0)) + RowGap;
				}
				m_buttonsTop = y + 4;
				setSize(ContentWidth, m_saveDetails != nullptr ? m_buttonsTop + ButtonHeight + 6 + StatusHeight : y);
			}

			void resized() override
			{
				m_saveButton.setBounds(0, m_buttonsTop, 170, ButtonHeight);
				m_folderButton.setBounds(m_saveButton.getRight() + 8, m_buttonsTop, 170, ButtonHeight);
			}

			void paint(Graphics& g) override
			{
				const Colour textColour = findColour(AlertWindow::textColourId);
				const float width = float(ContentWidth - TextLeft);
				for (int i = 0; i < m_rows.size(); i++)
				{
					const Row& row = m_rows.getReference(i);
					const int top = m_tops[i];
					DrawMark(g, row.kind, juce::Rectangle<float>(0.0f, float(top + 1), float(MarkSize), float(MarkSize)));

					const int textHeight = (int)TextBlockHeight(row.text, TextHeight, width);
					DrawText(g, row.text, TextHeight, textColour,
						juce::Rectangle<float>(float(TextLeft), float(top), width, float(textHeight)));
					if (row.detail.isNotEmpty())
					{
						const int detailHeight = (int)TextBlockHeight(row.detail, DetailHeight, width);
						DrawText(g, row.detail, DetailHeight, textColour.withMultipliedAlpha(0.7f),
							juce::Rectangle<float>(float(TextLeft), float(top + textHeight + DetailGap), width, float(detailHeight)));
					}
				}
				if (m_status.isNotEmpty())
				{
					DrawText(g, m_status, DetailHeight, textColour.withMultipliedAlpha(0.85f),
						juce::Rectangle<float>(0.0f, float(m_buttonsTop + ButtonHeight + 6), float(ContentWidth), float(StatusHeight)));
				}
			}

		private:
			static void DrawText(Graphics& g, const String& text, float fontHeight, Colour colour, juce::Rectangle<float> area)
			{
				AttributedString string;
				string.append(text, FontOptions(fontHeight), colour);
				string.setWordWrap(AttributedString::byWord);
				TextLayout layout;
				layout.createLayout(string, area.getWidth());
				layout.draw(g, area);
			}

			static void DrawMark(Graphics& g, Kind kind, juce::Rectangle<float> area)
			{
				g.setColour(kind == Kind::ok ? OkColour : kind == Kind::difference ? DifferenceColour : AdviceColour);
				g.fillEllipse(area);
				g.setColour(MarkTextColour);
				if (kind == Kind::ok)
				{
					Path check;
					check.startNewSubPath(area.getX() + area.getWidth() * 0.27f, area.getY() + area.getHeight() * 0.52f);
					check.lineTo(area.getX() + area.getWidth() * 0.44f, area.getY() + area.getHeight() * 0.69f);
					check.lineTo(area.getX() + area.getWidth() * 0.74f, area.getY() + area.getHeight() * 0.33f);
					g.strokePath(check, PathStrokeType(2.0f, PathStrokeType::curved, PathStrokeType::rounded));
				}
				else
				{
					g.setFont(FontOptions(13.0f, Font::bold));
					g.drawText(kind == Kind::difference ? "!" : "i", area, Justification::centred);
				}
			}

			void Save()
			{
				const File file = m_saveDetails ? m_saveDetails() : File();
				if (file.existsAsFile())
				{
					m_saved = file;
					m_saveButton.setButtonText(TRANS("Saved"));
					m_status = TRANS("The details were saved to this file:") + "\n" + file.getFullPathName();
#if !JUCE_IOS
					m_folderButton.setVisible(true);
#endif
				}
				else
				{
					m_status = TRANS("The details could not be saved.");
				}
				repaint();
			}

			Array<Row> m_rows;
			Array<int> m_tops;
			int m_buttonsTop = 0;
			std::function<File()> m_saveDetails;
			TextButton m_saveButton;
			TextButton m_folderButton;
			File m_saved;
			String m_status;
		};
	}

	void Show(const String& title, const String& subtitle, const Array<Row>& rows,
		std::function<File()> saveDetails)
	{
		AlertWindow* window = new AlertWindow(title, subtitle, MessageBoxIconType::NoIcon);
		Content* content = new Content(rows, std::move(saveDetails));
		window->addCustomComponent(content); // (not owned by the window: deleted below)
		window->addButton(TRANS("Close Window"), 0, KeyPress(KeyPress::returnKey), KeyPress(KeyPress::escapeKey));
		window->enterModalState(true, ModalCallbackFunction::create([content](int) { delete content; }), true);
#if JUCE_IOS
		// in front of the other windows of the program, as the message boxes (see LookAndFeel)
		MessageManager::callAsync([alert = Component::SafePointer<Component>(window)]()
			{
				if (alert != nullptr)
				{
					alert->setAlwaysOnTop(true);
					alert->toFront(true);
				}
			});
#endif
	}
}
