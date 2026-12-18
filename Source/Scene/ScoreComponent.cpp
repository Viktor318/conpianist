/*
 *  This file is part of ConPianist. See <https://github.com/Viktor318/conpianist>.
 *  Fork of the original project <https://github.com/hugbug/conpianist>.
 *
 *  Copyright (C) 2018-2020 Andrey Prygunkov <hugbug@users.sourceforge.net>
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

#ifdef DISABLE_LOMSE

#include "ScoreComponent.h"
ScoreComponent* ScoreComponent::Create(Settings& settings, PianoController& pianoController)
{
	return new ScoreComponent();
}

int ScoreComponent::CheckScoreFile(const File& file, const File& resultFile, int staff)
{
	return 0;
}
#else

#include "Presets.h"

#include <filesystem>
#include <map>

#include <lomse_doorway.h>
#include <lomse_document.h>
#include <lomse_graphic_view.h>
#include <lomse_interactor.h>
#include <lomse_presenter.h>
#include <lomse_tasks.h>
#include <lomse_tempo_line.h>
#include <lomse_score_algorithms.h>
#include <lomse_fragment_mark.h>
#include <lomse_gm_basic.h>
#include <lomse_graphical_model.h>
#include <lomse_box_system.h>
#include <lomse_shape_staff.h>
#include <lomse_im_measures_table.h>
#include <lomse_im_note.h>
#include <lomse_midi_table.h>
#include <pugixml/pugixml.hpp>
#include <functional>
#include <string>
#include <string_view>
#include <cstdlib>
#include <algorithm>

#include "GuiHelper.h"
#include "ScoreComponent.h"
#include "PdfScoreComponent.h"
#include "ScoreZoom.h"
#include "ScoreStaffFilter.h"
#include "ScoreSync.h"
#include "ScoreCheckWindow.h"

using namespace lomse;

// A file path in the form Lomse and FreeType can open. On Windows they open files with
// the narrow-character functions, which expect the path in the code page of the system,
// not in UTF-8: with a UTF-8 path the fonts were not found when the program was in a
// folder with accented letters in its path. (A path with characters the code page of the
// system does not have cannot be converted; it is passed on unchanged then.)
static std::string NativePath(const String& path)
{
#if JUCE_WINDOWS
	try
	{
		return std::filesystem::path(std::wstring(path.toWideCharPointer())).string();
	}
	catch (const std::exception&)
	{
	}
#endif
	return path.toStdString();
}

class LomseScoreComponent : public ScoreComponent, public PianoController::Listener,
	public Button::Listener, public ChangeListener
{
public:
	LomseScoreComponent(Settings& settings, PianoController& pianoController);
	~LomseScoreComponent() override;

	void paint (Graphics& g) override;
	void resized() override;
	void mouseDown(const MouseEvent& event) override;
	void mouseUp(const MouseEvent& event) override;
	void mouseMove(const MouseEvent& event) override;
	void mouseDrag(const MouseEvent& event) override;
	void mouseDoubleClick(const MouseEvent& event) override;
	void mouseWheelMove(const MouseEvent& event, const MouseWheelDetails& details) override;
	bool keyPressed(const KeyPress& key) override;
	bool HandleKey(const KeyPress& key) override;
    void buttonClicked (Button* buttonThatWasClicked) override;

	void PianoStateChanged(PianoController::Aspect aspect, PianoController::Channel channel) override;
    void changeListenerCallback(ChangeBroadcaster* source) override { if (source == &m_settings) ApplySettings(); }

private:
	Settings& m_settings;
	PianoController& m_pianoController;
	// Lomse writes its logs into this stream: it has no buffer, so nothing is written
	// anywhere (by default Lomse creates log files in the home and the current folders).
	static std::ostream& NullLog() { static std::ostream stream(nullptr); return stream; }
	lomse::LomseDoorway m_lomse{&NullLog(), &NullLog()};
	std::unique_ptr<Presenter> m_presenter;
	std::unique_ptr<juce::Image> m_image;
	float m_scale = 1;
	float m_docScale = 1;
	int m_scoreId = 0;
	PianoController::Loop loop{{0,0},{0,0}};
	PianoController::Position loopStart{0,0};
	FragmentMark* loopStartMark = nullptr;
	FragmentMark* loopEndMark = nullptr;
    std::unique_ptr<PdfScoreComponent> pdfView; // a PDF score, if the song has no MusicXML score
	// The zoom of the score (percent, independent of the zoom of the user interface): the
	// score is laid out again for it. While zooming (mouse wheel, keys, pinch) the image drawn
	// is shown enlarged (or reduced) around the anchor, and the score is laid out again when
	// the zooming stops.
	static constexpr int MinZoom = 50;
	static constexpr int MaxZoom = 300;
	int m_zoom = 100;
	int m_pendingZoom = 0;
	float m_zoomPreview = 1.0f;
	juce::Point<float> m_zoomAnchor;
	float m_zoomWheel = 0;
	ScoreZoom::Pinch m_pinch;
	ScoreZoom::Indicator m_zoomIndicator;
	struct ZoomTimer : public Timer
	{
		std::function<void()> callback;
		void timerCallback() override { stopTimer(); if (callback) callback(); }
	} m_zoomTimer;
	void ZoomBy(int steps, juce::Point<float> anchor);
	// Scrolling by hand while the song plays (mouse wheel, keys, dragging, zoom): meanwhile
	// the view does not follow the playback; it returns to the row being played when the
	// dragging ends, or ReturnDelay after the last wheel step, key or zoom (see ShowPlayedRow).
	static constexpr int ReturnDelay = 1000; // ms
	// room above a row scrolled to the top of the view (and below the bottom row), in pixels
	// (an empirical value, see ShowPlayedRow)
	static constexpr int RowMargin = 19;
	ZoomTimer m_returnTimer; // (the same kind of timer)
	bool m_viewDragged = false;
	void ScrolledByHand();
	bool IsScrollingByHand() const { return m_viewDragged || m_returnTimer.isTimerRunning(); }
	void PlaybackChanged();
	void SetPendingZoom(int zoom, juce::Point<float> anchor);
	void ApplyPendingZoom();
	// The horizontal spacing of the notes (Settings::scoreSpacing, in tenths): the fixed
	// steps of the menu, and the window for a value of its own.
	static constexpr int MinSpacing = 10;
	static constexpr int MaxSpacing = 30;
	void ApplySpacing();
	void SetSpacing(int tenths, bool save);
	void ShowCustomSpacing();
	String SpacingText(int tenths) const;
	class CustomSpacing;
	void RelayoutKeepingPlace(float anchorY);
    std::unique_ptr<Button> loadButton;
    std::unique_ptr<ImageButton> menuButton;
    std::vector<std::string> m_instrNames;
    std::vector<std::string> m_instrAbbrevs;
    std::vector<ImoInstrument*> m_instruments;
    std::vector<ImoInstrGroup*> m_instrgroups;
    PianoController::Channel m_rightChannel = PianoController::chMidi0;
    PianoController::Channel m_leftChannel = PianoController::chMidi0;
	Settings::ScoreInstrumentNames m_scoreInstrumentNames = Settings::siMixed;
	Settings::ScorePart m_scorePart = Settings::spRightAndLeft;
	bool m_scoreShowMidiChannel = true;
	String m_error;
	String m_scoreSongName; // the song whose score was looked for last (see LoadSong)
	File m_chosenScore; // score chosen by the user, shown when its song has been loaded
	File m_shownScore; // the MusicXML score shown (see CheckScore)
	// Checking a score before it is shown (see ScoreCheck): the score being checked, the
	// number of the check (a result of an earlier check is dropped) and the last faulty score.
	class ScoreCheck;
	std::unique_ptr<ScoreCheck> m_check;
	File m_checkedScore;
	String m_checkedScoreText; // its text, shown when the check has finished
	int m_checkNumber = 0;
	String m_faultyScore;
	StringArray m_checkedScores; // see IsCheckedScore
	bool m_checkedScoresRead = false;
	// The playback order of the measures of a score with repeats (see ReadPlaybackOrder),
	// and the number of measures of the score
	std::vector<int> m_playOrder;
	std::vector<int> m_passStarts;
	// The played measures (0..) made of two incomplete measures of the score (see
	// ReadPlaybackOrder): the played measure -> its second measure in the score (0..) and
	// the time where that begins inside the played measure
	std::map<int, std::pair<int, TimeUnits>> m_splitMeasures;
	int m_scoreMeasures = 0;
	// The measures at the beginning of the song which are not in the score (see
	// ReadLeadMeasure): they stand at the beginning of the playback order, the position
	// line waits at the beginning of the score while they are played
	int m_leadMeasures = 0;
	// Moving the A-B marks with the mouse: the mark being dragged (0: none, 1: A, 2: B)
	// and the position it is shown at while dragged
	int m_dragMark = 0;
	PianoController::Position m_dragPos{0,0};
	// the A-B loop when the drag began: if it is changed meanwhile (on the piano, or by a
	// new song), the drag is cancelled
	PianoController::Loop m_dragLoop{{0,0},{0,0}};
	PianoController::Position m_dragLoopStart{0,0};

	void LoadDocument(String content);
	void PrepareImage();
	LUnits ScaledUnits(int pixels);
	unsigned GetMouseFlags(const MouseEvent& event);
	void UpdateTempoLine(bool scroll);
	bool PlayedPlace(int& measure, TimeUnits& location);
	void ShowPlayedRow();
	static TimeUnits BeatLocation(ImoScore* score, int measure, int beat);
	static TimeUnits BeatTimepos(ImoScore* score, int measure, int beat);
	int MeasureAtPoint(SpInteractor& interactor, ImoScore* score, int x, int y);
	ImoScore* GetScore();
	TimeUnits TimeposAtPoint(SpInteractor& interactor, ImoScore* score, int x, int y);
	struct BeatPoint
	{
		int scoreMeasure; // measure of the score (0..)
		int beat;         // beat boundary in the measure (0..beats; beats: its end)
		int beats;        // number of beats of the measure
		PianoController::Position played; // the position for the piano
	};
	bool BeatAtPoint(const MouseEvent& event, bool wholeMeasure, BeatPoint& point);
	bool IsMarkAt(const BeatPoint& point, PianoController::Position mark);
	int MarkAtPoint(const MouseEvent& event);
	void SetMarkAtPoint(const MouseEvent& event, bool end);
	bool FollowsPlaybackOrder();
	int ScoreMeasure(int playedMeasure);
	int PlayedMeasure(int scoreMeasure);
	void UpdateScoreEnd();
	void ReadLeadMeasure(const File& file);
	void CheckScore();
	void SetViewport(int y);
	void LimitViewport();
	int ScoreBottom();
	void UpdateABMarks(bool force);
	void BuildControls();
	void LoadScore(const File& file);
	void ShowScore(const File& file, const String& content);
	void ScoreChecked(int number, const File& file, bool ok, const String& reason, const String& details);
	void ReportFaultyScore(const File& file, const String& reason, const String& details);
	String CheckedScoreKey(const File& file, int staff = 0) const;
	bool IsCheckedScore(const File& file, int staff = 0);
	void AddCheckedScore(const File& file, int staff = 0);
	// One staff of a piano score in one part, or of the first part of a score for four hands
	// (see ScoreStaffFilter): the Parts item Right shows the upper staff, Left the lower one
	// (and Right and Left the first part of a score for four hands). The text of the score
	// shown, its kind, the staff shown (0: the whole score), the check of a staff (see
	// ShowStaff) and the staff it checks, the staves that could not be drawn (the whole
	// score is shown instead) and those that could not be checked (shown unchecked, as a
	// score is when its check cannot be done) in this run of the program.
	String m_scoreText;
	ScoreStaffFilter::Kind m_staffKind = ScoreStaffFilter::None;
	int m_shownStaff = 0;
	std::unique_ptr<ScoreCheck> m_staffCheck;
	int m_checkedStaff = 0;
	StringArray m_failedStaves;
	StringArray m_uncheckedStaves;
	int WantedStaff() const;
	bool IsStaffReady(const File& file, int staff);
	void ShowStaff();
	void StaffChecked(int number, const File& file, int staff, bool ok, const String& reason, const String& details);
	void LoadScore(const URL& url);
	void ChooseScoreFile();
	void ShowMenu();
	void ApplySettings();
	void PrepareInstruments();
	void ConfigureInstruments();
	void UpdateInstruments(bool force);
	int MidiChannelOfInstrument(ImoInstrument* instr);
	void Cleanup();

	// Piano controller callbacks
	void UpdateSongState();
	void LoadSong();
	File FindMusicXmlScore() const;
	File FindPdfScore() const;
	bool ShowPdfScore(const File& file);
	void HidePdfScore();

	// Lomse callbacks
	void UpdateWindow(SpEventInfo event);
	void LomseEvent(SpEventInfo event);
	static void UpdateWindowWrapper(void* obj, SpEventInfo event)
		{ static_cast<LomseScoreComponent*>(obj)->UpdateWindow(event); }
	static void LomseEventWrapper(void* obj, SpEventInfo event)
		{ static_cast<LomseScoreComponent*>(obj)->LomseEvent(event); }
	void LomseRequest(Request* request);
	static void LomseRequestWrapper(void* obj, Request* request)
		{ static_cast<LomseScoreComponent*>(obj)->LomseRequest(request); }
};


ScoreComponent* ScoreComponent::Create(Settings& settings, PianoController& pianoController)
{
	return new LomseScoreComponent(settings, pianoController);
}

LomseScoreComponent::LomseScoreComponent(Settings& settings, PianoController& pianoController) :
	m_settings(settings), m_pianoController(pianoController)
{
	m_scale = m_settings.zoomUi * Desktop::getInstance().getDisplays().getMainDisplay().scale;
	int resolution = int(96 * m_scale);

	lomse::glogger.set_logging_mode(lomse::Logger::k_trace_mode);

	// Lomse knows nothing about windows. It renders everything on a bitmap and the
	// user application uses this bitmap. For instance, to display it on a window.
	// Lomse supports a lot of bitmap formats and pixel formats. Therefore, before
	// using the Lomse library you MUST specify which bitmap formap to use.

	//the pixel format
	int pixel_format = k_pix_format_rgba32;

	//Lomse default y axis direction is 0 coordinate at top and increases
	//downwards. For JUCE the Lomse default behaviour is the right behaviour.
	bool reverse_y_axis = false;

	//initialize the Lomse library with these values
	m_lomse.init_library(pixel_format, resolution, reverse_y_axis);

	m_lomse.set_default_fonts_path(NativePath(m_settings.resourcesPath + "/fonts/"));

	//set required callbacks
	m_lomse.set_notify_callback(this, LomseEventWrapper);
	m_lomse.set_request_callback(this, LomseRequestWrapper);

	m_zoom = jlimit(MinZoom, MaxZoom, m_settings.scoreZoomMusicXml);
	m_zoomTimer.callback = [this]() { ApplyPendingZoom(); };
	m_returnTimer.callback = [this]()
		{
			if (m_pianoController.GetPlaying() && !m_viewDragged && !m_pinch.IsActive())
			{
				ShowPlayedRow();
			}
		};
	setWantsKeyboardFocus(true); // for the zoom keys

	BuildControls();

	pianoController.AddListener(this);
	settings.addChangeListener(this);
}

LomseScoreComponent::~LomseScoreComponent()
{
	m_pianoController.RemoveListener(this); // no more notifications while it is destroyed
	m_settings.removeChangeListener(this);
	m_check.reset();
	Cleanup();
}

void LomseScoreComponent::BuildControls()
{
	// below the buttons, so the menu stays usable over a PDF score
	pdfView.reset(new PdfScoreComponent(m_pianoController));
	pdfView->SetMaxPages(m_settings.pdfPages);
	pdfView->SetZoom(m_settings.scoreZoomPdf);
	pdfView->onZoomChanged = [this](int zoom)
		{
			m_settings.scoreZoomPdf = zoom;
			m_settings.Save();
		};
	addChildComponent(pdfView.get());

    loadButton.reset(new TextButton("Load Button"));
    addAndMakeVisible(loadButton.get());
    loadButton->setButtonText(TRANS("Load Score"));
    loadButton->addListener(this);

	menuButton.reset(new ImageButton("Menu Button"));
	addAndMakeVisible(menuButton.get());
	menuButton->setTooltip(TRANS("Context Menu"));
	menuButton->setButtonText("Menu");
	menuButton->addListener(this);
	menuButton->setImages(false, true, true,
		ImageCache::getFromMemory(BinaryData::buttoncontextmenuscore_png,
			BinaryData::buttoncontextmenuscore_pngSize), 1.000f, Colour (0x00000000),
		juce::Image(), 0.750f, Colour (0x00000000),
		juce::Image(), 1.000f, Colour (0x00000000));
    menuButton->setBounds(8, 8, 28, 28);

	addChildComponent(m_zoomIndicator);
}

// The text of the score in a compressed MusicXML file (.mxl): a zip archive in which
// META-INF/container.xml names the score file. An empty string if there is no score in it.
static String ReadCompressedMusicXml(const File& file)
{
	ZipFile zip(file);
	int index = -1;

	const int containerIndex = zip.getIndexOfFileName("META-INF/container.xml", true);
	if (containerIndex >= 0)
	{
		std::unique_ptr<juce::InputStream> stream(zip.createStreamForEntry(containerIndex));
		std::unique_ptr<XmlElement> container = stream != nullptr ? parseXML(stream->readEntireStreamAsString()) : nullptr;
		XmlElement* rootfiles = container != nullptr ? container->getChildByName("rootfiles") : nullptr;
		XmlElement* rootfile = rootfiles != nullptr ? rootfiles->getChildByName("rootfile") : nullptr;
		if (rootfile != nullptr)
		{
			index = zip.getIndexOfFileName(rootfile->getStringAttribute("full-path"), true);
		}
	}

	// no usable container: the first score file outside the META-INF folder
	for (int i = 0; i < zip.getNumEntries() && index < 0; i++)
	{
		const String name = zip.getEntry(i)->filename;
		if (!name.startsWithIgnoreCase("META-INF") &&
			(name.endsWithIgnoreCase(".xml") || name.endsWithIgnoreCase(".musicxml")))
		{
			index = i;
		}
	}
	if (index < 0)
	{
		return {};
	}

	std::unique_ptr<juce::InputStream> stream(zip.createStreamForEntry(index));
	if (stream == nullptr)
	{
		return {};
	}
	MemoryBlock data;
	stream->readIntoMemoryBlock(data);
	return String::createStringFromData(data.getData(), (int)data.getSize()); // UTF-8 or UTF-16
}

// The name of a chord symbol of MusicXML (<harmony>), as it is written above the staff:
// root, kind (the text given by the notation program, e.g. "maj7", or the usual
// abbreviation of the kind), added or altered degrees and the bass ("C/G").
static String ChordSymbolName(const XmlElement& harmony)
{
	auto accidental = [](const XmlElement* alter)
		{
			const int value = alter != nullptr ? alter->getAllSubText().trim().getIntValue() : 0;
			return value > 0 ? String::repeatedString("#", value) : value < 0 ? String::repeatedString("b", -value) : String();
		};
	auto step = [&accidental](const XmlElement* parent, const char* stepName, const char* alterName)
		{
			if (parent == nullptr)
			{
				return String();
			}
			const XmlElement* stepElement = parent->getChildByName(stepName);
			if (stepElement == nullptr)
			{
				return String();
			}
			// a text given for the step (e.g. "Do" or "H") is used as it is
			const String text = stepElement->getStringAttribute("text");
			return (text.isNotEmpty() ? text : stepElement->getAllSubText().trim()) +
				accidental(parent->getChildByName(alterName));
		};

	String name = step(harmony.getChildByName("root"), "root-step", "root-alter");
	if (name.isEmpty())
	{
		// a harmony without a root (e.g. a function or a Roman numeral): its text
		if (const XmlElement* function = harmony.getChildByName("function"))
		{
			name = function->getAllSubText().trim();
		}
		else if (const XmlElement* numeral = harmony.getChildByName("numeral"))
		{
			if (const XmlElement* root = numeral->getChildByName("numeral-root"))
			{
				name = root->getStringAttribute("text", root->getAllSubText().trim());
			}
		}
	}

	if (const XmlElement* kind = harmony.getChildByName("kind"))
	{
		const bool hasText = kind->hasAttribute("text");
		if (kind->getAllSubText().trim() == "none")
		{
			// "No chord": the root is there only for the position, the symbol is the text of
			// the kind ("N.C."). Without a text MuseScore means the plain chord of the root
			// (it writes e.g. "D" like this), so the root is shown alone.
			if (hasText)
			{
				return kind->getStringAttribute("text");
			}
		}
		else if (hasText)
		{
			// a suspended chord is always shown short ("A4", "A2"), whatever its text is,
			// so that it does not run into the next chord symbol
			const String kindName = kind->getAllSubText().trim();
			name += kindName == "suspended-fourth" ? String("4") :
				kindName == "suspended-second" ? String("2") : kind->getStringAttribute("text");
		}
		else
		{
			static const std::map<String, String> kinds = {
				{"major", ""}, {"minor", "m"}, {"augmented", "+"}, {"diminished", "dim"},
				{"dominant", "7"}, {"major-seventh", "maj7"}, {"minor-seventh", "m7"},
				{"diminished-seventh", "dim7"}, {"augmented-seventh", "+7"},
				{"half-diminished", "m7b5"}, {"major-minor", "m(maj7)"}, {"major-sixth", "6"},
				{"minor-sixth", "m6"}, {"dominant-ninth", "9"}, {"major-ninth", "maj9"},
				{"minor-ninth", "m9"}, {"dominant-11th", "11"}, {"major-11th", "maj11"},
				{"minor-11th", "m11"}, {"dominant-13th", "13"}, {"major-13th", "maj13"},
				{"minor-13th", "m13"}, {"suspended-second", "2"}, {"suspended-fourth", "4"},
				{"power", "5"}, {"pedal", "ped"}, {"Neapolitan", "N6"}, {"Italian", "It+6"},
				{"French", "Fr+6"}, {"German", "Ger+6"}, {"Tristan", "Tristan"}};
			auto it = kinds.find(kind->getAllSubText().trim());
			if (it != kinds.end())
			{
				name += it->second;
			}
		}

		// the added, altered or left out degrees (not if the text of the kind is given:
		// it shows them already)
		for (auto* degree : harmony.getChildWithTagNameIterator("degree"))
		{
			if (hasText || degree->getStringAttribute("print-object") == "no")
			{
				continue;
			}
			const XmlElement* type = degree->getChildByName("degree-type");
			const XmlElement* value = degree->getChildByName("degree-value");
			const String typeName = type != nullptr ? type->getAllSubText().trim() : String("add");
			const String number = value != nullptr ? value->getAllSubText().trim() : String();
			const String alter = accidental(degree->getChildByName("degree-alter"));
			name += typeName == "subtract" ? "no" + number :
				typeName == "alter" ? alter + number : "add" + alter + number;
		}
	}

	const String bass = step(harmony.getChildByName("bass"), "bass-step", "bass-alter");
	if (bass.isNotEmpty())
	{
		name += "/" + bass;
	}
	return name;
}

// The parts of a MusicXML text that are not elements: comments (<!-- -->) and CDATA
// sections (<![CDATA[ ]]>), as (begin, end) positions in order. A tag written in them
// (e.g. a commented out <harmony>) must not be taken for an element.
using TextRanges = std::vector<std::pair<size_t, size_t>>;
static TextRanges IgnoredRanges(const std::string& text)
{
	TextRanges ranges;
	for (size_t start = text.find("<!"); start != std::string::npos; start = text.find("<!", start + 1))
	{
		const char* closing = text.compare(start, 4, "<!--") == 0 ? "-->" :
			text.compare(start, 9, "<![CDATA[") == 0 ? "]]>" : nullptr;
		if (closing == nullptr)
		{
			continue; // e.g. <!DOCTYPE>
		}
		const size_t close = text.find(closing, start + 4);
		const size_t end = close == std::string::npos ? text.size() : close + strlen(closing);
		ranges.push_back({start, end});
		start = end - 1;
	}
	return ranges;
}

// The first position of the tag from the given position on that is not in an ignored
// range (std::string::npos if there is none).
static size_t FindTag(const std::string& text, const std::string& tag, size_t from, const TextRanges& ignored)
{
	for (size_t start = text.find(tag, from); start != std::string::npos; start = text.find(tag, from))
	{
		auto it = std::upper_bound(ignored.begin(), ignored.end(), start,
			[](size_t pos, const std::pair<size_t, size_t>& range) { return pos < range.first; });
		if (it == ignored.begin() || start >= (it - 1)->second)
		{
			return start;
		}
		from = (it - 1)->second; // in a comment or CDATA: searched on after it
	}
	return std::string::npos;
}

// The highest voice number used by the notes of a MusicXML text (0 if none).
static int HighestVoice(const std::string& text)
{
	static const std::string voiceTag = "<voice>";
	int highest = 0;
	for (size_t start = text.find(voiceTag); start != std::string::npos; start = text.find(voiceTag, start + 1))
	{
		highest = jmax(highest, std::atoi(text.c_str() + start + voiceTag.size()));
	}
	return highest;
}

// The duration (in divisions) of the first note after the given position of a MusicXML
// text, or 0 if it is a grace note or it has no whole number as duration. Only a note of
// the same measure and voice counts: 0 if the measure ends or the time goes back or
// forward (<backup>, <forward>: another voice follows) before it.
static int NextNoteDuration(const std::string& text, size_t position, const TextRanges& ignored)
{
	static const std::string openTag = "<note";
	static const std::string closeTag = "</note>";
	size_t limit = std::string::npos;
	for (const char* stop : {"</measure>", "<backup", "<forward"})
	{
		limit = std::min(limit, FindTag(text, stop, position, ignored));
	}
	for (size_t start = FindTag(text, openTag, position, ignored); start != std::string::npos && start < limit;
		start = FindTag(text, openTag, start + 1, ignored))
	{
		const char next = start + openTag.size() < text.size() ? text[start + openTag.size()] : '\0';
		if (next != '>' && !CharacterFunctions::isWhitespace(next))
		{
			continue; // another element (e.g. <notehead>, <notations>)
		}
		const size_t close = text.find(closeTag, start);
		if (close == std::string::npos)
		{
			return 0;
		}
		const std::string_view note(text.data() + start, close - start);
		const size_t duration = note.find("<duration>");
		if (note.find("<grace") != std::string_view::npos || duration == std::string_view::npos)
		{
			return 0;
		}
		return std::atoi(std::string(note.substr(duration + 10, 12)).c_str());
	}
	return 0;
}

// Lomse does not show the chord symbols of MusicXML (<harmony>): they are written into the
// text as words above the staff (<direction>), at the same place, so they are shown like
// the other texts of the score. The file itself is not changed.
// A chord symbol may be later than the note it is written before (<offset>, e.g. more chord
// symbols over one long note). Lomse does not use the offset of a direction, so these would
// be drawn over each other. The chord symbols written before the same note are taken
// together, and those with an offset are moved forward in a voice of their own (one that
// no note uses; Lomse fills it with invisible rests) up to the end of that note, so that
// there is room for them; then the time goes back to the note.
static String ChordSymbolsAsWords(const String& content)
{
	// (searched in the bytes of the text: the positions of a juce::String are counted from
	// its beginning each time, which made a large score take very long)
	static const std::string openTag = "<harmony";
	static const std::string closeTag = "</harmony>";
	const std::string text = content.toStdString();
	const TextRanges ignored = IgnoredRanges(text);
	// the voice for the moved chord symbols (Lomse allows 64 voices in a part)
	const int highestVoice = HighestVoice(text);
	const String offsetVoice = highestVoice < 63 ? String(highestVoice + 1) : String();
	auto words = [](const String& name, const String& staffNumber)
		{
			// above the staff, higher than the notes on the top line usually reach
			String direction;
			direction << "<direction placement=\"above\"><direction-type><words relative-y=\"40\" font-weight=\"bold\">"
				<< name << "</words></direction-type><staff>" << staffNumber << "</staff></direction>";
			return direction;
		};
	// the chord symbols with an offset of the current group (offset, words), and their staff
	std::vector<std::pair<int, String>> moved;
	String movedStaff;
	std::string result;
	result.reserve(text.size() + 4096);
	size_t position = 0; // the text before this position is in the result
	// writes the moved chord symbols of the group that ends at the position
	auto writeMoved = [&]()
		{
			if (moved.empty())
			{
				return;
			}
			std::stable_sort(moved.begin(), moved.end(),
				[](const auto& a, const auto& b) { return a.first < b.first; });
			String forward = "</duration><voice>" + offsetVoice + "</voice><staff>" + movedStaff + "</staff></forward>";
			String chain;
			int time = 0;
			for (const auto& [offset, direction] : moved)
			{
				if (offset > time)
				{
					chain << "<forward><duration>" << (offset - time) << forward;
					time = offset;
				}
				chain << direction;
			}
			// up to the end of the note, with an invisible word at its end (a non-breaking
			// space): Lomse fills the voice with a rest only up to a following object
			const int rest = NextNoteDuration(text, position, ignored) - time;
			if (rest > 0)
			{
				chain << "<forward><duration>" << rest << forward << words(CharPointer_UTF8("\xc2\xa0"), movedStaff);
				time += rest;
			}
			chain << "<backup><duration>" << time << "</duration></backup>";
			result += chain.toStdString();
			moved.clear();
		};
	for (size_t start = FindTag(text, openTag, 0, ignored); start != std::string::npos;
		start = FindTag(text, openTag, start + 1, ignored))
	{
		const char next = start + openTag.size() < text.size() ? text[start + openTag.size()] : '\0';
		if (next != '>' && next != '/' && !CharacterFunctions::isWhitespace(next))
		{
			continue; // another element whose name begins the same way
		}
		const size_t tagEnd = text.find('>', start);
		if (tagEnd == std::string::npos)
		{
			break;
		}
		size_t end = tagEnd + 1;
		if (text[tagEnd - 1] != '/')
		{
			const size_t close = text.find(closeTag, tagEnd);
			if (close == std::string::npos)
			{
				break;
			}
			end = close + closeTag.size();
		}
		// a group ends where something else than white space comes after a chord symbol
		if (text.find_first_not_of(" \t\r\n", position) < start)
		{
			writeMoved();
		}
		std::unique_ptr<XmlElement> harmony = parseXML(String::fromUTF8(text.data() + start, (int)(end - start)));
		result.append(text, position, start - position);
		position = end;
		if (harmony == nullptr || harmony->getStringAttribute("print-object") == "no")
		{
			continue; // not shown
		}
		const String name = ChordSymbolName(*harmony);
		if (name.isEmpty())
		{
			continue;
		}
		const XmlElement* staff = harmony->getChildByName("staff");
		const String staffNumber = staff != nullptr ? staff->getAllSubText().trim() : String("1");
		const String direction = words(name.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;"), staffNumber);
		// the offset in divisions, if it is a whole positive number (only such a <forward>
		// can be written)
		int offset = 0;
		if (const XmlElement* offsetElement = harmony->getChildByName("offset"))
		{
			const String value = offsetElement->getAllSubText().trim();
			if (value.containsOnly("0123456789") && value.length() <= 6)
			{
				offset = value.getIntValue();
			}
		}
		if (offset > 0 && offsetVoice.isNotEmpty())
		{
			if (moved.empty())
			{
				movedStaff = staffNumber;
			}
			moved.emplace_back(offset, direction);
		}
		else
		{
			result += direction.toStdString();
		}
	}
	writeMoved();
	result.append(text, position, std::string::npos);
	return String::fromUTF8(result.data(), (int)result.size());
}

// A note of a chord (<chord/>) may leave out its voice (Sibelius writes it so): the voice is
// that of the first note of the chord. Lomse crashes when laying out such a score, so the
// voice of the note before is written into these notes. Returns false (and leaves the text
// as it is) if there is no such note.
static bool AddVoiceToChordNotes(String& content)
{
	// (searched in the bytes of the text, see ChordSymbolsAsWords)
	static const std::string openTag = "<note";
	static const std::string closeTag = "</note>";
	// the elements after <voice> in a note, in their order (the voice is put before the first)
	static const char* const after[] = { "<type", "<dot", "<accidental", "<time-modification",
		"<stem", "<notehead", "<staff", "<beam", "<notations", "<lyric", "<play", "<listen" };
	const std::string text = content.toStdString();
	std::string result;
	bool changed = false;
	std::string voice = "1";
	size_t position = 0; // the text before this position is in the result
	for (size_t start = text.find(openTag); start != std::string::npos; start = text.find(openTag, start + 1))
	{
		const char next = start + openTag.size() < text.size() ? text[start + openTag.size()] : '\0';
		if (next != '>' && !CharacterFunctions::isWhitespace(next))
		{
			continue; // another element (e.g. <notehead>, <notations>)
		}
		const size_t close = text.find(closeTag, start);
		if (close == std::string::npos)
		{
			break;
		}
		const std::string_view note(text.data() + start, close - start);
		const size_t voiceStart = note.find("<voice>");
		if (voiceStart != std::string_view::npos)
		{
			const size_t voiceEnd = note.find("</voice>", voiceStart);
			if (voiceEnd != std::string_view::npos)
			{
				voice = String(std::string(note.substr(voiceStart + 7, voiceEnd - voiceStart - 7))).trim().toStdString();
			}
			continue;
		}
		if (note.find("<chord") == std::string_view::npos)
		{
			continue;
		}
		size_t insert = note.size();
		for (const char* tag : after)
		{
			const size_t found = note.find(tag);
			if (found != std::string_view::npos && found < insert)
			{
				insert = found;
			}
		}
		if (!changed)
		{
			result.reserve(text.size() + 4096);
		}
		result.append(text, position, start + insert - position);
		result += "<voice>" + voice + "</voice>";
		position = start + insert;
		changed = true;
	}
	if (changed)
	{
		result.append(text, position, std::string::npos);
		content = String::fromUTF8(result.data(), (int)result.size());
	}
	return changed;
}

// The side of each fingering of a MuseScore score (above or below its note) as MuseScore
// shows it, in the order of the <fingering> elements of the text: 1 above, -1 below, 0 not
// known (left as it is).
// MuseScore writes the position of a fingering relative to its note: default-y is where
// MuseScore placed it (it is left out if the side was set by hand, then the placement
// attribute gives the side), relative-y is how far it was moved by hand. The automatic
// place is beyond all the notes sounding at the same time in the staff (a chord, or the
// notes of the other voices), and beyond the fingerings of those notes on the same side;
// default-y does not show this. A fingering moved by hand is on the other side only if it
// was moved past all these notes: e.g. a fingering of the lower note moved down from
// above the fingering of the upper note stays above the notes.
static std::vector<int> FingeringSides(const std::string& text)
{
	std::vector<int> sides;
	pugi::xml_document doc;
	if (!doc.load_buffer(text.data(), text.size()))
	{
		return sides;
	}

	// the notes: their measure, staff, time in the measure and vertical place
	struct NoteInfo
	{
		int measure;
		std::string staff;
		int time;
		double y;
		bool rest;
		pugi::xml_node node;
	};
	std::vector<NoteInfo> notes;
	std::map<const void*, size_t> noteIndex; // note element -> index in notes
	int measureNumber = 0;
	for (pugi::xml_node part : doc.child("score-partwise").children("part"))
	{
		for (pugi::xml_node measure : part.children("measure"))
		{
			measureNumber++;
			int position = 0;
			int chordTime = 0;
			for (pugi::xml_node element : measure.children())
			{
				const std::string name = element.name();
				if (name == "backup")
				{
					position -= element.child("duration").text().as_int();
				}
				else if (name == "forward")
				{
					position += element.child("duration").text().as_int();
				}
				else if (name == "note")
				{
					const bool inChord = element.child("chord");
					const int time = inChord ? chordTime : position;
					pugi::xml_node staff = element.child("staff");
					noteIndex[element.internal_object()] = notes.size();
					notes.push_back({measureNumber, staff ? staff.text().as_string() : "1", time,
						element.attribute("default-y").as_double(), !element.child("pitch"), element});
					if (!inChord && !element.child("grace"))
					{
						chordTime = position;
						position += element.child("duration").text().as_int();
					}
				}
			}
		}
	}

	// the side a fingering was given (by MuseScore or by hand), before it was moved
	const auto givenSide = [](pugi::xml_node fingering, const std::string& staff) -> int
	{
		const pugi::xml_attribute defaultY = fingering.attribute("default-y");
		if (defaultY)
		{
			return defaultY.as_double() > 0.0 ? 1 : -1;
		}
		const std::string placement = fingering.attribute("placement").as_string();
		return placement == "above" ? 1 : placement == "below" ? -1 : (staff == "1" ? 1 : -1);
	};

	for (const pugi::xpath_node& found : doc.select_nodes("//fingering"))
	{
		const pugi::xml_node fingering = found.node();
		int side = 0;
		pugi::xml_node note = fingering.parent();
		while (note && std::string(note.name()) != "note")
		{
			note = note.parent();
		}
		const auto entry = note ? noteIndex.find(note.internal_object()) : noteIndex.end();
		if (entry != noteIndex.end() &&
			(fingering.attribute("default-y") || fingering.attribute("relative-y")))
		{
			const NoteInfo& info = notes[entry->second];
			side = givenSide(fingering, info.staff);
			const double moved = fingering.attribute("relative-y").as_double();
			if (moved != 0.0)
			{
				// the notes at the same time in the staff, relative to this note, and the
				// fingerings of the other notes on the same side
				double top = 0.0, bottom = 0.0;
				int stacked = 0;
				for (const NoteInfo& other : notes)
				{
					if (other.measure != info.measure || other.staff != info.staff ||
						other.time != info.time || other.rest)
					{
						continue;
					}
					top = std::max(top, other.y - info.y);
					bottom = std::min(bottom, other.y - info.y);
					if (other.node != info.node)
					{
						for (const pugi::xpath_node& f : other.node.select_nodes(".//fingering"))
						{
							stacked += givenSide(f.node(), other.staff) == side ? 1 : 0;
						}
					}
				}
				// MuseScore puts a fingering about 1.5 spaces from the notes, one space apart
				if (side > 0 && top + 15.0 + 10.0 * stacked + moved < bottom)
				{
					side = -1;
				}
				else if (side < 0 && bottom - 15.0 - 10.0 * stacked + moved > top)
				{
					side = 1;
				}
			}
		}
		sides.push_back(side);
	}
	return sides;
}

// The side of the fingerings (above or below the note) as MuseScore shows them (see
// FingeringSides) is written as placement into them. Lomse does not read the positions,
// and the placement attribute is not the side shown when a fingering was moved to the
// other side, so e.g. the fingerings of the lower voice in the upper staff were above,
// among those of the upper voice.
// Returns false (and leaves the text as it is) if there is no fingering to change.
static bool SetFingeringPlacement(String& content)
{
	if (!content.contains("<fingering") || !content.contains("<software>MuseScore"))
	{
		return false;
	}
	// (searched in the bytes of the text, see ChordSymbolsAsWords)
	static const std::string openTag = "<fingering";
	const std::string text = content.toStdString();
	const std::vector<int> sides = FingeringSides(text);
	std::string result;
	bool changed = false;
	size_t position = 0; // the text before this position is in the result
	size_t index = 0;    // of the <fingering> element (the order of sides)
	for (size_t start = text.find(openTag); start != std::string::npos; start = text.find(openTag, start + 1))
	{
		const size_t attributes = start + openTag.size();
		const char next = attributes < text.size() ? text[attributes] : '\0';
		if (next != '>' && next != '/' && !CharacterFunctions::isWhitespace(next))
		{
			continue; // another element
		}
		const int side = index < sides.size() ? sides[index] : 0;
		index++;
		const size_t tagEnd = text.find('>', attributes);
		if (tagEnd == std::string::npos)
		{
			break;
		}
		if (side == 0)
		{
			continue;
		}
		std::string_view tag(text.data() + attributes, tagEnd - attributes);
		if (!tag.empty() && tag.back() == '/')
		{
			tag.remove_suffix(1); // an empty element
		}
		if (!changed)
		{
			result.reserve(text.size() + 4096);
		}
		// the tag without its placement attribute, and the new one
		result.append(text, position, attributes - position);
		std::string newTag(tag);
		const size_t oldPlacement = newTag.find(" placement=\"");
		if (oldPlacement != std::string::npos)
		{
			const size_t valueEnd = newTag.find('"', oldPlacement + 12);
			newTag.erase(oldPlacement, valueEnd == std::string::npos ? std::string::npos : valueEnd + 1 - oldPlacement);
		}
		result += side > 0 ? " placement=\"above\"" : " placement=\"below\"";
		result += newTag;
		position = attributes + tag.size();
		changed = true;
	}
	if (changed && index == sides.size()) // (else the elements were not found as in the text)
	{
		result.append(text, position, std::string::npos);
		content = String::fromUTF8(result.data(), (int)result.size());
		return true;
	}
	return false;
}

// Removes the part groups (the brackets joining instruments) from the text of a score.
static void RemovePartGroups(String& content)
{
	if (!content.contains("<part-group"))
	{
		return;
	}
	// (searched in the bytes of the text, see ChordSymbolsAsWords)
	const std::string text = content.toStdString();
	const TextRanges ignored = IgnoredRanges(text);
	std::string result;
	result.reserve(text.size());
	size_t position = 0; // the text before this position is in the result
	for (size_t start = FindTag(text, "<part-group", 0, ignored); start != std::string::npos;
		start = FindTag(text, "<part-group", position, ignored))
	{
		const size_t tagEnd = text.find('>', start);
		if (tagEnd == std::string::npos)
		{
			break;
		}
		size_t end = tagEnd + 1;
		if (text[tagEnd - 1] != '/')
		{
			const size_t close = text.find("</part-group>", tagEnd);
			if (close == std::string::npos)
			{
				break;
			}
			end = close + strlen("</part-group>");
		}
		result.append(text, position, start - position);
		position = end;
	}
	result.append(text, position, std::string::npos);
	content = String::fromUTF8(result.data(), (int)result.size());
}

// Removes the tuplet marks (<tuplet> in the notations of a note) which have no pair in the
// same measure: a start without a stop, a stop without a start (in the same part, staff,
// voice and tuplet number), or a start and a stop in different measures. Such marks are
// left in a score converted from a PDF where a tuplet was not recognized whole, and they
// pair up wrongly; Lomse crashes when a tuplet bracket runs on to a following system
// (Classic28 Impromptu: a tuplet begun in measure 114 is not stopped until measure 168).
// Only the bracket and the number go: the notes keep their durations (<time-modification>).
// Returns the number of the marks removed.
static int RemoveUnpairedTuplets(String& content)
{
	if (!content.contains("<tuplet"))
	{
		return 0;
	}
	const std::string text = content.toStdString();
	pugi::xml_document doc;
	if (!doc.load_buffer(text.data(), text.size()))
	{
		return 0;
	}

	// the tuplet marks in the order of the text (the order of the document), and which of
	// them have no pair
	std::vector<bool> unpaired;
	for (pugi::xml_node part : doc.child("score-partwise").children("part"))
	{
		// staff/voice/number -> the start not stopped yet, and its measure
		std::map<std::string, std::pair<size_t, int>> open;
		int measureIndex = 0;
		for (pugi::xml_node measure : part.children("measure"))
		{
			measureIndex++;
			for (pugi::xml_node note : measure.children("note"))
			{
				const std::string key = std::string(note.child_value("staff")) + "/" + note.child_value("voice");
				for (pugi::xml_node notations : note.children("notations"))
				{
					for (pugi::xml_node tuplet : notations.children("tuplet"))
					{
						const std::string type = tuplet.attribute("type").value();
						const std::string number = tuplet.attribute("number").as_string("1");
						const std::string id = key + "/" + number;
						const size_t index = unpaired.size();
						unpaired.push_back(false);
						if (type == "start")
						{
							auto it = open.find(id);
							if (it != open.end())
							{
								unpaired[it->second.first] = true; // started again
							}
							open[id] = { index, measureIndex };
						}
						else if (type == "stop")
						{
							auto it = open.find(id);
							if (it == open.end())
							{
								unpaired[index] = true;
							}
							else
							{
								if (it->second.second != measureIndex)
								{
									unpaired[it->second.first] = true; // over a bar line
									unpaired[index] = true;
								}
								open.erase(it);
							}
						}
					}
				}
			}
		}
		for (const auto& left : open)
		{
			unpaired[left.second.first] = true; // not stopped until the end of the part
		}
	}
	if (std::find(unpaired.begin(), unpaired.end(), true) == unpaired.end())
	{
		return 0;
	}

	// the same marks in the text (searched in its bytes, see ChordSymbolsAsWords)
	const TextRanges ignored = IgnoredRanges(text);
	std::string result;
	result.reserve(text.size());
	size_t position = 0; // the text before this position is in the result
	size_t index = 0;
	int removed = 0;
	for (size_t start = FindTag(text, "<tuplet", 0, ignored); start != std::string::npos;
		start = FindTag(text, "<tuplet", start + 1, ignored))
	{
		const char next = start + 7 < text.size() ? text[start + 7] : '>';
		if (next != ' ' && next != '/' && next != '>' && next != '\t' && next != '\r' && next != '\n')
		{
			continue; // <tuplet-actual> etc.
		}
		if (index >= unpaired.size())
		{
			break;
		}
		if (!unpaired[index++] || start < position)
		{
			continue;
		}
		const size_t tagEnd = text.find('>', start);
		if (tagEnd == std::string::npos)
		{
			break;
		}
		size_t end = tagEnd + 1;
		if (text[tagEnd - 1] != '/')
		{
			const size_t close = text.find("</tuplet>", tagEnd);
			if (close == std::string::npos)
			{
				break;
			}
			end = close + strlen("</tuplet>");
		}
		result.append(text, position, start - position);
		position = end;
		removed++;
	}
	if (removed == 0)
	{
		return 0;
	}
	result.append(text, position, std::string::npos);
	content = String::fromUTF8(result.data(), (int)result.size());
	return removed;
}

// The text of a score file; a compressed MusicXML (.mxl) is unpacked (empty if it has no
// score in it). The file is read only once: the text is checked, prepared (see
// PrepareScoreText) and passed to Lomse as text, so Lomse does not open the file itself
// (it could not open a path with non-ASCII characters on Windows either).
static String ReadScoreText(const File& file)
{
	return file.hasFileExtension(".mxl") ? ReadCompressedMusicXml(file) : file.loadFileAsString();
}

// Prepares the text of a score for Lomse:
// - the score has part groups (brackets joining the instruments, written e.g. by
//   Dorico): Lomse cannot draw them if an instrument of the group is not shown,
//   so the groups are left out;
// - the score has chord symbols: Lomse does not show them, they are written into
//   the text as words above the staff (see ChordSymbolsAsWords);
// - a note of a chord has no voice (Sibelius): it is added (see AddVoiceToChordNotes).
// - the side of the fingerings is given by their position (MuseScore): it is written into
//   them (see SetFingeringPlacement);
// - a tuplet mark has no pair (a score converted from a PDF): it is removed (see
//   RemoveUnpairedTuplets).
static void PrepareScoreText(String& content)
{
	if (content.contains("<harmony"))
	{
		content = ChordSymbolsAsWords(content);
	}
	AddVoiceToChordNotes(content);
	SetFingeringPlacement(content);
	RemoveUnpairedTuplets(content);
	if (content.contains("<part-group"))
	{
		RemovePartGroups(content);
	}
}

// The missing time of a pickup (an incomplete first measure) of the score, 0 if its first
// measure is whole. For a score beginning with grace notes Lomse reports a pickup too (the
// time of the grace notes sounding before the first beat, the rest of a measure is
// "missing"), but the first measure of such a score is a whole measure.
static TimeUnits PickupMissingTime(ImoScore* score)
{
	ColStaffObjs* staffObjs = score != nullptr ? score->get_staffobjs_table() : nullptr;
	if (staffObjs == nullptr || !staffObjs->is_anacrusis_start())
	{
		return 0.0;
	}
	const TimeUnits missing = staffObjs->anacrusis_missing_time();
	const TimeUnits graces = staffObjs->anacrusis_extra_time();
	ImMeasuresTable* table = graces > 0.0 && score->get_num_instruments() > 0 ?
		score->get_instrument(0)->get_measures_table() : nullptr;
	ImMeasuresTableEntry* first = table != nullptr ? table->get_measure(0) : nullptr;
	ImMeasuresTableEntry* second = table != nullptr ? table->get_measure(1) : nullptr;
	ImMeasuresTableEntry* third = table != nullptr ? table->get_measure(2) : nullptr;
	if (first != nullptr && second != nullptr)
	{
		// with grace notes only, the missing time and the grace notes make a whole measure:
		// the first measure is as long (and the second one is not longer: a pickup of
		// half a measure with grace notes gives the same sum)
		const TimeUnits length = second->get_timepos() - first->get_timepos();
		const bool longerSecond = third != nullptr && third->get_timepos() - second->get_timepos() > length + 1.0;
		if (std::abs(length - (missing + graces)) < 1.0 && !longerSecond)
		{
			return 0.0;
		}
	}
	return missing;
}

// The playback order of the measures of a score with repeats (repeat signs, voltas, D.C.,
// D.S., Fine, Coda), as Lomse works it out: for each played measure (0..) the measure of
// the score (0..). The passes (the parts played straight through, between two jumps) are
// given by their first played measure. Both are empty if the score is played straight
// through. The measures are counted as in the song positions: the first measure of the
// score (a pickup measure too) is the first. numMeasures: the number of measures of the
// score.
// A measure of the song may be written as two incomplete measures in the score: a repeat
// sign inside the measure, or a repeat back to the pickup (in Fur Elise the first ending
// has two eighths, the pickup is the third; in a minuet the first part ends with two
// quarters and the second part begins with a pickup of one). The two are one measure for
// the piano, so the second one is left out of the playback order, otherwise every measure
// after it was shown one measure late. splitMeasures (if given): the played measure (0..)
// -> its second measure in the score (0..) and the time where that begins.
static void ReadPlaybackOrder(ImoScore* score, std::vector<int>& order, std::vector<int>& passStarts,
	int& numMeasures, std::map<int, std::pair<int, TimeUnits>>* splitMeasures = nullptr)
{
	order.clear();
	passStarts.clear();
	if (splitMeasures != nullptr)
	{
		splitMeasures->clear();
	}
	numMeasures = 0;
	if (score == nullptr)
	{
		return;
	}
	SoundEventsTable* table = score->get_midi_table();
	numMeasures = table->get_num_measures();
	std::vector<int> rawOrder;
	std::vector<bool> startsPass;
	for (MeasuresJumpsEntry* pass : table->get_measures_jumps())
	{
		const int from = pass->get_from_measure();
		const int to = pass->get_to_measure() == 0 ? numMeasures : pass->get_to_measure(); // 0: to the end
		if (from < 1 || to < from || to > numMeasures)
		{
			continue; // e.g. the jump of a D.S. without a segno
		}
		for (int measure = from; measure <= to; measure++)
		{
			rawOrder.push_back(measure - 1);
			startsPass.push_back(measure == from);
		}
		if (rawOrder.size() > 100000)
		{
			break; // (jumps that would never end)
		}
	}
	bool straight = (int)rawOrder.size() == numMeasures;
	for (int i = 0; straight && i < (int)rawOrder.size(); i++)
	{
		straight = rawOrder[i] == i;
	}
	if (straight)
	{
		return;
	}

	// the length of the measures, and the length of a whole measure: the most frequent one
	ImMeasuresTable* measures = score->get_num_instruments() > 0 ?
		score->get_instrument(0)->get_measures_table() : nullptr;
	std::vector<TimeUnits> lengths(numMeasures, 0.0);
	std::map<int, int> counts;
	TimeUnits whole = 0.0;
	for (int i = 0; measures != nullptr && i + 1 < numMeasures; i++)
	{
		ImMeasuresTableEntry* entry = measures->get_measure(i);
		ImMeasuresTableEntry* next = measures->get_measure(i + 1);
		if (entry != nullptr && next != nullptr)
		{
			lengths[i] = next->get_timepos() - entry->get_timepos();
			const int count = ++counts[roundToInt(lengths[i])];
			if (count > counts[roundToInt(whole)] || whole == 0.0)
			{
				whole = lengths[i];
			}
		}
	}

	// the last measure: up to the end of the score (it has no next measure). A piece often
	// ends with an incomplete measure before the repeat or the D.C. (a minuet).
	ColStaffObjs* staffObjs = score->get_staffobjs_table();
	ColStaffObjsEntry* lastObj = staffObjs != nullptr ? staffObjs->back() : nullptr;
	ImMeasuresTableEntry* lastEntry = measures != nullptr && numMeasures > 0 ? measures->get_measure(numMeasures - 1) : nullptr;
	if (lastObj != nullptr && lastEntry != nullptr)
	{
		lengths[numMeasures - 1] = lastObj->time() + lastObj->imo_object()->get_duration() - lastEntry->get_timepos();
	}

	bool pendingStart = false;
	for (size_t i = 0; i < rawOrder.size(); i++)
	{
		const int measure = rawOrder[i];
		pendingStart = pendingStart || startsPass[i];
		// the second half of a measure of the song: both halves incomplete, together whole
		const int before = order.empty() ? -1 : order.back();
		const bool second = before >= 0 && i > 0 && rawOrder[i - 1] == before && whole > 0.0 &&
			lengths[before] > 0.0 && lengths[measure] > 0.0 &&
			lengths[before] < whole - 1.0 && lengths[measure] < whole - 1.0 &&
			std::abs(lengths[before] + lengths[measure] - whole) < 1.0;
		if (second)
		{
			if (splitMeasures != nullptr)
			{
				(*splitMeasures)[(int)order.size() - 1] = {measure, lengths[before]};
			}
			continue; // (a pass starting here starts with the next measure)
		}
		if (pendingStart)
		{
			passStarts.push_back((int)order.size());
			pendingStart = false;
		}
		order.push_back(measure);
	}
}

void LomseScoreComponent::LoadDocument(String content)
{
	//first, we will create a 'presenter'. It takes care of creating and maintaining
	//all objects and relationships between the document, its views and the interactors
	//to interact with the view
	if (content.isNotEmpty())
	{
		// the text of the score file (see ReadScoreText)
		PrepareScoreText(content);
		m_presenter.reset(m_lomse.new_document(lomse::k_view_vertical_book,
			content.toStdString(), lomse::Document::k_format_mxl));
	}
	else
	{
		// empty document
		m_presenter.reset(m_lomse.new_document(lomse::k_view_vertical_book));
	}

	ApplySpacing(); // (laid out in PrepareImage)

	//get the pointer to the interactor and register for receiving desired events
	//(the rendering buffer is set in PrepareImage, when the image is created)
	SpInteractor interactor = m_presenter->get_interactor(0).lock();
	//ask to receive desired events
	interactor->add_event_handler(k_update_window_event, this, UpdateWindowWrapper);

	// visuals
	interactor->set_view_background(Color(68,62,50)); // dark grey
	interactor->set_visual_tracking_mode(k_tracking_tempo_line);

	TempoLine* tempoLine = static_cast<TempoLine*>(interactor->get_tracking_effect(k_tracking_tempo_line));
	tempoLine->set_color(Color(15, 90, 235, 128));   // light orange

	interactor->switch_task(TaskFactory::k_task_drag_view);

	// the playback order of the measures, while all instruments are in the score
	m_leadMeasures = 0;
	ReadPlaybackOrder(dynamic_cast<ImoScore*>(m_presenter->get_document_raw_ptr()->get_im_root()->get_content_item(0)),
		m_playOrder, m_passStarts, m_scoreMeasures, &m_splitMeasures);
	if (!m_playOrder.empty())
	{
		String passes;
		for (size_t i = 0; i < m_passStarts.size(); i++)
		{
			const int first = m_passStarts[i];
			const int last = (i + 1 < m_passStarts.size() ? m_passStarts[i + 1] : (int)m_playOrder.size()) - 1;
			passes << (i > 0 ? ", " : "") << (m_playOrder[first] + 1) << "-" << (m_playOrder[last] + 1);
		}
		juce::Logger::writeToLog("[SCORE] Playback order " + passes + " (" + String((int)m_playOrder.size()) +
			" measures, the score has " + String(m_scoreMeasures) + ")");
	}

	PrepareInstruments();
	ConfigureInstruments();

	loop = {{0,0},{0,0}};
	// the marks of the previous score were deleted with its view (by Lomse), and a mark
	// being dragged belongs to that score
	loopStartMark = nullptr;
	loopEndMark = nullptr;
	m_dragMark = 0;
}

void LomseScoreComponent::PrepareImage()
{
	try
	{
		const uint32 start = Time::getMillisecondCounter();
		m_image.reset();

		int width = int(getWidth() * m_scale);
		int height = int(getHeight() * m_scale);

		//adjust the number of measures to fit the area size
		//adjust page size
		SpInteractor interactor = m_presenter->get_interactor(0).lock();
		Document* doc = m_presenter->get_document_raw_ptr();
		ImoDocument* imoDoc = doc->get_im_root();
		ImoPageInfo* pageInfo = imoDoc->get_page_info();

		imoDoc->set_page_content_scale(1.0); // reset scale
		// the zoom of the score: a narrower page (fewer measures in a system) drawn larger,
		// so that it is as wide as the view again
		const float zoom = float(m_zoom) / 100.0f;
		pageInfo->set_page_width(ScaledUnits(width) / zoom);
		pageInfo->set_page_height(ScaledUnits(height) / zoom);
		// the same margins on the odd and the even pages, no binding margin
		pageInfo->set_top_margin_odd(500);
		pageInfo->set_left_margin_odd(300);
		pageInfo->set_right_margin_odd(300);
		pageInfo->set_bottom_margin_odd(500);
		pageInfo->set_top_margin_even(500);
		pageInfo->set_left_margin_even(300);
		pageInfo->set_right_margin_even(300);
		pageInfo->set_bottom_margin_even(500);

		interactor->on_document_updated();  //This rebuilds GraphicModel

		m_docScale = imoDoc->get_page_content_scale(); // Scale is calculated when rebuliding GraphicModel
		interactor->set_scale(zoom, 0, 0, false);

		// create image to fit the whole page
		m_image.reset(new juce::Image(juce::Image::PixelFormat::ARGB,
			int(width / m_docScale), int(height / m_docScale), false, SoftwareImageType()));
		//connect the view with the pixels of the image. Lomse takes the address and the
		//size of the buffer when this is called, so it is done for every new image
		juce::Image::BitmapData bitmap(*m_image, juce::Image::BitmapData::readWrite);
		jassert(bitmap.lineStride == m_image->getWidth() * 4);
		interactor->set_rendering_buffer(bitmap.data, (unsigned)m_image->getWidth(), (unsigned)m_image->getHeight());

		interactor->redraw_bitmap();

		// after resizing, the old scroll position may lie outside the score
		LimitViewport();

		UpdateABMarks(true);
		UpdateTempoLine(false);

		// (drawing a large score can take long, mainly in the Debug build)
		juce::Logger::writeToLog("[SCORE] Drawn in " + String(Time::getMillisecondCounter() - start) +
			" ms (" + String(width) + " x " + String(height) + " pixels)");
	}
	catch (const std::exception& e)
	{
		m_image.reset();
		m_error = e.what();
		juce::Logger::writeToLog("[SCORE] Drawing failed: " + m_error);
	}
	catch (...)
	{
		m_image.reset();
		m_error = "unknown error";
		juce::Logger::writeToLog("[SCORE] Drawing failed: " + m_error);
	}
}

LUnits LomseScoreComponent::ScaledUnits(int pixels)
{
	return LUnits(pixels) * 26.5f / m_scale;
}

void LomseScoreComponent::UpdateWindow(SpEventInfo event)
{
	repaint();
}

void LomseScoreComponent::LomseEvent(SpEventInfo event)
{
	if (event->get_event_type() == k_update_viewport_event)
	{
		SpEventUpdateViewport viewportEvent(static_pointer_cast<EventUpdateViewport>(event));
		SpInteractor interactor = m_presenter->get_interactor(0).lock();
		SetViewport(viewportEvent->get_new_viewport_y() - RowMargin);
	}
}

// Scrolls the score vertically, but only as far as the score reaches: the top of the
// score cannot move below the top of the window, and the bottom of the score cannot
// move above the bottom of the window. There is no horizontal scrolling (the page is
// as wide as the window).
// Lomse asks for the file of a text font it does not know (e.g. the "FreeSerif" named
// in the scores exported by MuseScore). Without an answer the texts of the score (the
// instrument names, the measure numbers, the tempo) are not drawn at all, so one of the
// fonts shipped with the program is given.
static void AnswerFontRequest(Request* request, const String& resourcesPath)
{
	if (request == nullptr || !request->is_get_font_filename())
	{
		return;
	}
	RequestFont* fontRequest = static_cast<RequestFont*>(request);
	const String name(fontRequest->get_fontname());
	const String family = name.containsIgnoreCase("sans") || name.containsIgnoreCase("arial") ||
		name.containsIgnoreCase("helvetica") ? "LiberationSans" : "LiberationSerif";
	const String style = fontRequest->get_bold() ? (fontRequest->get_italic() ? "BoldItalic" : "Bold") :
		(fontRequest->get_italic() ? "Italic" : "Regular");
	fontRequest->set_font_fullname(NativePath(resourcesPath + "/fonts/" + family + "-" + style + ".ttf"));
}

void LomseScoreComponent::LomseRequest(Request* request)
{
	AnswerFontRequest(request, m_settings.resourcesPath);
}

void LomseScoreComponent::SetViewport(int y)
{
	if (!m_presenter || !m_image) return;

	SpInteractor interactor = m_presenter->get_interactor(0).lock();
	int bottom = ScoreBottom();
	if (bottom < 0)
	{
		Pixels viewWidth = 0, viewHeight = 0;
		interactor->get_view_size(&viewWidth, &viewHeight);
		bottom = int(viewHeight);
	}
	const int maxY = std::max(0, bottom - m_image->getHeight());
	y = jlimit(0, maxY, y);

	Pixels curX = 0, curY = 0;
	interactor->get_viewport(&curX, &curY);
	if (curX != 0 || curY != y)
	{
		interactor->new_viewport(0, y);
	}
}

// Returns the position (in view pixels) of the bottom of the last system of the score,
// plus a small margin, or -1 if unknown. The last page is as high as the window, so its
// empty part below the last system (and the gap after the pages) is not scrolled to.
int LomseScoreComponent::ScoreBottom()
{
	SpInteractor interactor = m_presenter->get_interactor(0).lock();
	GraphicModel* model = interactor->get_graphic_model();
	if (!model || model->get_num_pages() == 0) return -1;

	const int lastPage = model->get_num_pages() - 1;
	LUnits bottom = 0.0f;
	std::function<void(GmoBox*)> findLastSystem = [&](GmoBox* box)
		{
			for (GmoBox* child : box->get_child_boxes())
			{
				if (child->is_box_system())
					bottom = std::max(bottom, child->get_bottom());
				else
					findLastSystem(child);
			}
		};
	findLastSystem(model->get_page(lastPage));
	if (bottom <= 0.0f) return -1;

	const LUnits BottomMargin = 500.0f; // the same as the bottom margin of the page
	double x = 0.0;
	double y = double(bottom + BottomMargin);
	interactor->model_point_to_device(&x, &y, lastPage); // relative to the current viewport

	Pixels viewportX = 0, viewportY = 0;
	interactor->get_viewport(&viewportX, &viewportY);
	return int(y) + int(viewportY);
}

// Moves the current scroll position back into the allowed range (after dragging).
void LomseScoreComponent::LimitViewport()
{
	if (!m_presenter || !m_image) return;

	SpInteractor interactor = m_presenter->get_interactor(0).lock();
	Pixels x = 0, y = 0;
	interactor->get_viewport(&x, &y);
	SetViewport(int(y));
}

void LomseScoreComponent::resized()
{
	if (m_presenter)
	{
		PrepareImage();
	}

	loadButton->setBounds(getWidth() / 2 - 50, 30, 100, 30);
	pdfView->setBounds(getLocalBounds());
}

void LomseScoreComponent::paint(Graphics& g)
{
	if (m_presenter && m_image)
	{
		Graphics::ScopedSaveState state(g);
		if (m_zoomPreview != 1.0f)
		{
			// zooming: the image drawn, enlarged or reduced around the anchor (laid out again
			// when the zooming stops)
			g.fillAll(Colours::white);
			g.addTransform(AffineTransform::scale(m_zoomPreview, m_zoomPreview, m_zoomAnchor.x, m_zoomAnchor.y));
		}
		g.drawImage(*m_image, 0, 0, getWidth(), getHeight(), 0, 0, m_image->getWidth(), m_image->getHeight());
	}
	else if (m_presenter && !m_image)
	{
		String text = TRANS("An error occured when drawing the score:") + "\n" + m_error;
		g.setColour(Colours::white);
		g.fillRect(0, 0, getWidth(), getHeight());
		g.setColour(Colours::red);
		g.setFont(16);
		juce::Rectangle<int> rec(20, 80, getWidth() - 40, getHeight() - 100);
		g.drawFittedText(text, rec, Justification::centredTop, 100, 1);
	}
	else if (m_checkedScore != File())
	{
		g.setColour(Colour(167,172,176));
		g.setFont(16);
		juce::Rectangle<int> rec(20, 80, getWidth() - 40, getHeight() - 100);
		g.drawFittedText(TRANS("Checking the score..."), rec, Justification::centredTop, 100, 1);
	}
	else if (m_faultyScore.isNotEmpty())
	{
		g.setColour(Colour(230,120,90));
		g.setFont(16);
		juce::Rectangle<int> rec(20, 80, getWidth() - 40, getHeight() - 100);
		g.drawFittedText(TRANS("Faulty score file: NAME").replace("NAME", m_faultyScore),
			rec, Justification::centredTop, 100, 1);
	}
	else
	{
		String text = TRANS(
			"To automatically load score for a song put the score-file in MusicXML format near MIDI-file. "
			"The score-file should have the same name as MIDI-file and extension .musicxml, .xml or .mxl.");
		g.setColour(Colour(167,172,176));
		g.setFont(16);
		juce::Rectangle<int> rec(20, 80, getWidth() - 40, getHeight() - 100);
		g.drawFittedText(text, rec, Justification::centredTop, 100, 1);
	}
}

void LomseScoreComponent::buttonClicked(Button* buttonThatWasClicked)
{
	if (buttonThatWasClicked == loadButton.get())
	{
		ChooseScoreFile();
	}
	else if (buttonThatWasClicked == menuButton.get())
	{
		ShowMenu();
	}
}

void LomseScoreComponent::ChooseScoreFile()
{
	const String songPath = m_pianoController.GetSongName().replaceCharacter('\\', '/');
	const Song* presetSong = songPath.startsWith("/SONG/") ? Presets::FindSong("PRESET:" + songPath) : nullptr;
	String songName = presetSong != nullptr ? presetSong->title :
		File::createFileWithoutCheckingPath(m_pianoController.GetSongName()).getFileNameWithoutExtension();
	String title = songName == "" ? TRANS("Please select the score") :
		TRANS("Please select the score for SONGNAME").replace("SONGNAME", songName);

	GuiHelper::ShowFileOpenDialogAsync(title, m_settings.workingDirectory, "*.xml;*.musicxml;*.mxl",
		[this, self = Component::SafePointer<Component>(this)](const URL& url)
		{
			if (self == nullptr) return; // deleted meanwhile
			m_settings.workingDirectory = url.getLocalFile().getParentDirectory().getFullPathName();
			m_settings.Save();
			GuiHelper::CallAsync(this, [=](){LoadScore(url);});
    	});
}

void LomseScoreComponent::LoadScore(const URL& url)
{
	// generate access token on sandboxed platforms (iOS)
	std::unique_ptr<juce::InputStream> inp(url.createInputStream(false));

	// A score chosen by the user brings its song with it: if a MIDI file with the same
	// name is next to the score and it is not the loaded song, it is loaded too. The
	// score is shown when the song has been loaded (see LoadSong).
	const File score = url.getLocalFile();
	File song = score.withFileExtension(".mid");
	if (!song.existsAsFile())
	{
		song = score.withFileExtension(".midi");
	}
	if (song.existsAsFile() && File::createFileWithoutCheckingPath(m_pianoController.GetSongName()) != song)
	{
		m_chosenScore = score;
		if (m_pianoController.LoadSong(song))
		{
			// remembered for the next start, as when the song is opened in the left panel
			m_settings.lastSong = song.getFullPathName();
			m_settings.Save();
			return;
		}
		m_chosenScore = File();
	}

	LoadScore(score);
}

void LomseScoreComponent::mouseDown(const MouseEvent& event)
{
	grabKeyboardFocus(); // for the zoom keys
	m_viewDragged = false;
	m_pinch.Down(event);
	if (m_pinch.IsActive())
	{
		return; // the second finger: a pinch (zoom)
	}
	if (!m_presenter || !m_image) return;

	// Ctrl+click: the A mark there, Ctrl+Shift+click: the B mark there
	if (event.mods.isLeftButtonDown() && event.mods.isCtrlDown())
	{
		SetMarkAtPoint(event, event.mods.isShiftDown());
		return;
	}

	// pressed on an A-B mark: it is dragged (otherwise the view)
	m_dragMark = event.mods.isLeftButtonDown() ? MarkAtPoint(event) : 0;
	if (m_dragMark > 0)
	{
		m_dragPos = m_dragMark == 1 ?
			(loop.begin.measure > 0 ? loop.begin : loopStart) : loop.end;
		m_dragLoop = loop;
		m_dragLoopStart = loopStart;
		return;
	}

	SpInteractor interactor = m_presenter->get_interactor(0).lock();
	interactor->on_mouse_button_down(int(event.getMouseDownScreenX() * m_scale),
		int(event.getScreenY() * m_scale), GetMouseFlags(event));
}

void LomseScoreComponent::mouseUp(const MouseEvent& event)
{
	if (m_pinch.Up(event))
	{
		// the pinch has ended: the score is laid out for the zoom it shows
		m_zoomTimer.stopTimer();
		ApplyPendingZoom();
		return;
	}
	if (!m_presenter || !m_image) return;

	if (m_dragMark > 0)
	{
		// the mark dropped: the new A-B loop (nothing if the mark was not moved)
		const int mark = m_dragMark;
		const PianoController::Position pos = m_dragPos;
		m_dragMark = 0;
		const bool loopChanged = !(loop.begin == m_dragLoop.begin) || !(loop.end == m_dragLoop.end) ||
			!(loopStart == m_dragLoopStart);
		if (loopChanged)
		{
			// changed meanwhile: the loop as it is now stays
		}
		else if (mark == 1 && loop.begin.measure > 0 && !(pos == loop.begin))
		{
			m_pianoController.SetLoop({pos, loop.end});
		}
		else if (mark == 1 && loop.begin.measure <= 0 && !(pos == loopStart))
		{
			m_pianoController.SetLoopStart(pos);
		}
		else if (mark == 2 && !(pos == loop.end))
		{
			m_pianoController.SetLoop({loop.begin, pos});
		}
		UpdateABMarks(true);
		UpdateTempoLine(false);
		return;
	}
	if (event.mods.isCtrlDown())
	{
		return; // (see mouseDown)
	}

	SpInteractor interactor = m_presenter->get_interactor(0).lock();
	interactor->on_mouse_button_up(int(event.getMouseDownScreenX() * m_scale),
		int(event.getScreenY() * m_scale), GetMouseFlags(event));
	if (m_viewDragged)
	{
		// the dragging has ended: while the song plays, back to the row being played
		m_viewDragged = false;
		if (m_pianoController.GetPlaying())
		{
			m_returnTimer.stopTimer();
			ShowPlayedRow();
		}
	}
}

void LomseScoreComponent::mouseMove(const MouseEvent& event)
{
	if (!m_presenter || !m_image) return;

	// over an A-B mark: it can be dragged
	if (!event.mods.isAnyMouseButtonDown())
	{
		setMouseCursor(MarkAtPoint(event) > 0 ? MouseCursor::LeftRightResizeCursor :
			MouseCursor::NormalCursor);
	}

	SpInteractor interactor = m_presenter->get_interactor(0).lock();
	interactor->on_mouse_move(int(event.getMouseDownScreenX() * m_scale),
		int(event.getScreenY() * m_scale), GetMouseFlags(event));
}

// The measure (0..n) at a point of the score image, -1 if the point is not on a staff.
// In the first measure of a system Lomse gives measure 0 with the time position counted
// from the beginning of the score (and nothing at all on the clef and the key signature),
// so this case is worked out here: the first point to the right with a time position is
// taken and its measure is looked up by that position.
int LomseScoreComponent::MeasureAtPoint(SpInteractor& interactor, ImoScore* score, int x, int y)
{
	for (int probe = x; probe < m_image->getWidth(); probe += 6)
	{
		const MeasureLocator locator = interactor->find_click_info_at(probe, y).ml;
		if (locator.iMeasure != 0 || score == nullptr)
		{
			return locator.iMeasure;
		}
		if (locator.location > 0.0)
		{
			const TimeUnits secondMeasure = ScoreAlgorithms::get_timepos_for(score, 1, 0);
			return secondMeasure <= 0.0 || locator.location <= secondMeasure ? 0 :
				ScoreAlgorithms::get_locator_for(score, locator.location).iMeasure;
		}
	}
	return 0;
}

// Double click on the score: the playback jumps to the beginning of the clicked measure
// (with repeats in the score: to its occurrence chosen by PlayedMeasure).
void LomseScoreComponent::mouseDoubleClick(const MouseEvent& event)
{
	if (!m_presenter || !m_image || getWidth() <= 0 || getHeight() <= 0) return;

	SpInteractor interactor = m_presenter->get_interactor(0).lock();

	// position in the pixels of the score image
	const int x = event.x * m_image->getWidth() / getWidth();
	const int y = event.y * m_image->getHeight() / getHeight();

	// Lomse finds the measure only on the staves themselves; for a click between or near
	// the staves the nearest staff above or below is taken
	Document* doc = m_presenter->get_document_raw_ptr();
	ImoScore* score = dynamic_cast<ImoScore*>(doc->get_im_root()->get_content_item(0));
	const int range = jmax(20, m_image->getHeight() / 12);
	int measure = -1;
	for (int distance = 0; distance <= range && measure < 0; distance += 3)
	{
		measure = MeasureAtPoint(interactor, score, x, y - distance);
		if (measure < 0 && distance > 0)
		{
			measure = MeasureAtPoint(interactor, score, x, y + distance);
		}
	}
	if (measure < 0) return;

	const int played = PlayedMeasure(measure);
	if (played < 0) return; // the measure is not played (e.g. after Fine)

	m_pianoController.SetPosition({played + 1, 1});
}

// The song is played in the playback order of the score (with its repeats) if its length
// is nearer to the length of the playback order than to the number of measures of the
// score. A MIDI file may also have been made without the repeats: then its measures are
// those of the score.
bool LomseScoreComponent::FollowsPlaybackOrder()
{
	if (m_playOrder.empty())
	{
		return false;
	}
	const int length = m_pianoController.IsSongLoaded() ? m_pianoController.GetLength().measure : 0;
	if (length <= 0)
	{
		return true; // not known
	}
	return std::abs(length - (int)m_playOrder.size()) < std::abs(length - m_scoreMeasures);
}

// The notes of a score for the check of the song file (see ScoreSync), measure by measure:
// pitch and beginning (in quarter notes from the beginning of the measure). Rests, grace
// notes and the tied continuations of notes are left out.
static void ReadScoreNotes(ImoScore* score, std::vector<ScoreSync::Measure>& measures)
{
	measures.clear();
	ColStaffObjs* staffObjs = score != nullptr ? score->get_staffobjs_table() : nullptr;
	ImMeasuresTable* table = score != nullptr && score->get_num_instruments() > 0 ?
		score->get_instrument(0)->get_measures_table() : nullptr;
	if (staffObjs == nullptr || table == nullptr || table->num_entries() <= 0)
	{
		return;
	}
	const int count = table->num_entries();
	const double quarter = double(k_duration_quarter);
	std::vector<TimeUnits> starts((size_t)count, 0.0);
	for (int i = 0; i < count; i++)
	{
		starts[(size_t)i] = table->get_measure(i)->get_timepos();
	}
	measures.resize((size_t)count);
	TimeUnits end = starts.back();
	for (ColStaffObjsEntry* entry = staffObjs->front(); entry != nullptr; entry = entry->get_next())
	{
		end = std::max(end, entry->time() + entry->imo_object()->get_duration());
		if (!entry->imo_object()->is_regular_note())
		{
			continue;
		}
		ImoNote* note = static_cast<ImoNote*>(entry->imo_object());
		const int measure = entry->measure();
		if (note->is_tied_prev() || measure < 0 || measure >= count)
		{
			continue;
		}
		measures[(size_t)measure].notes.push_back({ (entry->time() - starts[(size_t)measure]) / quarter,
			int(note->get_midi_pitch()) });
	}
	for (int i = 0; i < count; i++)
	{
		const TimeUnits next = i + 1 < count ? starts[(size_t)i + 1] : end;
		measures[(size_t)i].length = std::max(0.0, (next - starts[(size_t)i]) / quarter);
	}
}

// The numbers of the measures of a score as they are written in it (in the MusicXML file),
// e.g. "0" for a pickup, for each measure of the score (0..; empty if it has no number):
// the check of the score names the measures so, as they are found in a score editor (see
// CheckScore). A measure divided by a barline inside it is two measures with the same
// number.
static StringArray ReadMeasureLabels(ImoScore* score)
{
	StringArray labels;
	ColStaffObjs* staffObjs = score != nullptr ? score->get_staffobjs_table() : nullptr;
	if (staffObjs == nullptr || score->get_num_instruments() == 0)
	{
		return labels;
	}
	auto set = [&labels](int measure, TypeMeasureInfo* info)
		{
			if (measure < 0 || info == nullptr)
			{
				return;
			}
			while (labels.size() <= measure)
			{
				labels.add(String());
			}
			labels.set(measure, String(CharPointer_UTF8(info->number.c_str())));
		};
	for (ColStaffObjsEntry* entry = staffObjs->front(); entry != nullptr; entry = entry->get_next())
	{
		if (entry->num_instrument() == 0 && entry->imo_object()->is_barline())
		{
			set(entry->measure(), static_cast<ImoBarline*>(entry->imo_object())->get_measure_info());
		}
	}
	// the last measure, if no barline closes it
	ImoInstrument* instrument = score->get_instrument(0);
	if (instrument != nullptr && instrument->get_last_measure_info() != nullptr && staffObjs->back() != nullptr)
	{
		const int last = staffObjs->back()->measure();
		if (last >= labels.size() || labels[last].isEmpty())
		{
			set(last, instrument->get_last_measure_info());
		}
	}
	return labels;
}

// The findings of the check of a score (see CheckScore) in words, for the window.
static Array<ScoreCheckWindow::Row> CheckScoreRows(const ScoreSync::Song& midi, const ScoreSync::YamahaResult& yamaha,
	const ScoreSync::ScoreResult& place, bool pdf, bool hasJson, bool hasPdf, int currentLeadMeasures,
	const StringArray& measureLabels)
{
	// the measures of the score whose notes differ, as many as fit in the window (all of
	// them in the details)
	const int MaxListedMeasures = 10;
	const String list = ScoreSync::MeasureList(ScoreSync::DifferingScoreMeasures(place), measureLabels, MaxListedMeasures);
	const String differing = list.isEmpty() ? String() : TRANS("Differing measures of the score:") + " " + list;
	using Kind = ScoreCheckWindow::Kind;
	Array<ScoreCheckWindow::Row> rows;

	// the beginning of the song
	if (yamaha.checked)
	{
		if (yamaha.start == midi.dataStart)
		{
			rows.add({ Kind::ok, TRANS("The beginning of the song agrees with the Yamaha score data."), {} });
		}
		else if (yamaha.start >= 0)
		{
			rows.add({ Kind::difference, TRANS("By the Yamaha score data the song begins in measure FITS of the MIDI file, the program begins it in measure USED.")
				.replace("FITS", String(yamaha.start + 1)).replace("USED", String(midi.dataStart + 1)),
				TRANS("The score may be followed inaccurately.") });
		}
		else
		{
			rows.add({ Kind::difference, TRANS("The MIDI file and the Yamaha score data do not fit together."),
				TRANS("The score may be followed inaccurately.") });
		}
	}
	if (pdf && !hasJson)
	{
		rows.add({ Kind::advice, TRANS("There are no measure data (JSON) for the PDF score: it cannot be followed."), {} });
	}

	// the place of a MusicXML score in the song, and its notes
	if (place.checked && place.agreement < 0.2)
	{
		// hardly a note agrees anywhere: the score itself is wrong (e.g. converted wrongly
		// from the PDF: Czerny100 99, whose triplets were read as eighths)
		rows.add({ Kind::difference, TRANS("The notes of the score hardly agree with the MIDI file anywhere."),
			TRANS("Probably the score is faulty.") });
		if (hasPdf)
		{
			rows.add({ Kind::advice, TRANS("The MusicXML score is faulty. Use the PDF score: it is the original score of Yamaha, it is followed accurately."), {} });
		}
	}
	else if (place.checked && !place.certain)
	{
		rows.add({ Kind::advice, TRANS("The check could not decide clearly where the score begins in the song."), {} });
	}
	else if (place.checked)
	{
		if (place.leadMeasures == currentLeadMeasures)
		{
			rows.add({ Kind::ok, TRANS("The score follows the MIDI file from measure NUMBER of the song.")
				.replace("NUMBER", String(place.leadMeasures + 1)), {} });
		}
		else
		{
			rows.add({ Kind::difference, TRANS("The notes of the score agree with the MIDI file from measure FOUND of the song; the program follows the score from measure USED.")
				.replace("FOUND", String(place.leadMeasures + 1)).replace("USED", String(currentLeadMeasures + 1)), {} });
		}

		const int byScore = place.playedMeasures + place.leadMeasures;
		const bool countDiffers = byScore != place.songMeasures;
		const bool lasting = place.longestRun >= 4 || (countDiffers && place.differingMeasures >= 2);
		if (lasting)
		{
			const int from = place.longestRun >= 2 ? place.longestRunStart : place.firstMismatch;
			const int length = place.longestRun >= 2 ? place.longestRun : place.differingMeasures;
			rows.add({ Kind::difference, TRANS("From measure NUMBER the notes of the score and of the MIDI file differ (for COUNT measures).")
				.replace("NUMBER", String(from)).replace("COUNT", String(length)),
				countDiffers ? TRANS("By the score SCORE measures are played, the MIDI file has SONG. Probable cause: different repeats in the score.")
					.replace("SCORE", String(byScore)).replace("SONG", String(place.songMeasures)) :
					TRANS("The notes differ in COUNT of TOTAL measures.")
					.replace("COUNT", String(place.differingMeasures)).replace("TOTAL", String(place.comparedMeasures))
				+ (differing.isEmpty() ? String() : "\n" + differing) });
			if (hasPdf)
			{
				rows.add({ Kind::advice, TRANS("The MusicXML score is faulty. Use the PDF score: it is the original score of Yamaha, it is followed accurately."), {} });
			}
		}
		else if (place.differingMeasures > 0)
		{
			rows.add({ Kind::advice, TRANS("In a few measures (COUNT) the notes differ; this does not disturb the following of the score.")
				.replace("COUNT", String(place.differingMeasures)), differing });
		}
		else
		{
			rows.add({ Kind::ok, TRANS("The notes of the score agree with the MIDI file all through."), {} });
		}
	}
	if (rows.isEmpty())
	{
		rows.add({ Kind::advice, TRANS("There is nothing to compare the MIDI file with for this score."), {} });
	}

	return rows;
}

// The check of the score shown against the song file (the menu item "Check Score", see
// ScoreSync). It runs only when the user asks for it, and nothing is changed in the
// playback: the findings are shown in a window (see ScoreCheckWindow), in words; the
// details can be saved into a text file (in the data folder: Score checks/<song> (xml).txt,
// or (pdf).txt for the PDF score).
// - The song file: the song loaded if it is a MIDI file on this computer, otherwise the
//   MIDI file beside the score.
// - A PDF score: the beginning of the song against the Yamaha score data (the score is
//   followed by these data).
// - A MusicXML score: also the place of the score in the song (and whether the program
//   follows it from there), and the measures whose notes differ. A long run of them (4 or
//   more), or a different number of measures, is a difference; a few measures only a
//   remark; if hardly a note agrees anywhere (below 20%), the score itself is faulty. If the
//   MusicXML score differs and the song has a PDF score too, the PDF score is advised (it
//   is the original score of Yamaha).
void LomseScoreComponent::CheckScore()
{
	using Kind = ScoreCheckWindow::Kind;
	const bool pdf = pdfView->isVisible();
	const File score = pdf ? pdfView->GetFile() : m_shownScore;
	const File pdfFile = pdf ? pdfView->GetFile() : FindPdfScore();
	const String songName = m_pianoController.GetSongName();
	File song;
	if (File::isAbsolutePath(songName) && File(songName).existsAsFile() && File(songName).hasFileExtension(".mid;.midi"))
	{
		song = File(songName);
	}
	else if (score != File())
	{
		song = score.withFileExtension(".mid");
		if (!song.existsAsFile())
		{
			song = score.withFileExtension(".midi");
		}
	}
	const String songTitle = song.existsAsFile() ? song.getFileNameWithoutExtension() :
		score != File() ? score.getFileNameWithoutExtension() : File::createFileWithoutCheckingPath(songName).getFileNameWithoutExtension();
	const String subtitle = songTitle + String(CharPointer_UTF8(" \xc2\xb7 ")) + (pdf ? TRANS("PDF score") : TRANS("MusicXML score"));
	Array<ScoreCheckWindow::Row> rows;

	ScoreSync::Song midi;
	if (!song.existsAsFile() || !ScoreSync::ReadSong(song, midi))
	{
		rows.add({ Kind::advice, song.existsAsFile() ? TRANS("The MIDI file could not be read.") :
			TRANS("No MIDI file was found for the song: there is nothing to compare the score with."),
			song.existsAsFile() ? song.getFullPathName() : String() });
		ScoreCheckWindow::Show(TRANS("Check Score"), subtitle, rows, nullptr);
		return;
	}

	const File json = pdfFile != File() ? pdfFile.withFileExtension(".json") : File();
	const ScoreSync::YamahaResult yamaha = json.existsAsFile() ? ScoreSync::CheckYamahaData(midi, json) : ScoreSync::YamahaResult();
	ScoreSync::ScoreResult place;
	ImoScore* imoScore = !pdf && m_presenter != nullptr ? GetScore() : nullptr;
	if (imoScore != nullptr)
	{
		std::vector<ScoreSync::Measure> notes;
		ReadScoreNotes(imoScore, notes);
		// the playback order without the lead measures (see ReadLeadMeasure), if the score is
		// followed by it (otherwise straight through)
		std::vector<int> order;
		if (FollowsPlaybackOrder())
		{
			order.assign(m_playOrder.begin() + std::min((size_t)m_leadMeasures, m_playOrder.size()), m_playOrder.end());
		}
		place = ScoreSync::FindScorePlace(midi, notes, order, 4);
	}
	const StringArray labels = ReadMeasureLabels(imoScore);
	rows = CheckScoreRows(midi, yamaha, place, pdf, json.existsAsFile(), pdfFile.existsAsFile() && PdfDocument::IsAvailable(),
		m_leadMeasures, labels);

	const String summary = ScoreSync::Summary(midi, yamaha, place, m_leadMeasures);
	juce::Logger::writeToLog(summary + " (" + song.getFileName() + ")");
	String details = TRANS("ConPianist score check") + " - " + Time::getCurrentTime().toString(true, true, false, true) + "\n\n";
	details << TRANS("MIDI file:") << " " << song.getFullPathName() << "\n";
	if (score != File())
	{
		details << TRANS("Score:") << " " << score.getFullPathName() << "\n";
	}
	if (json.existsAsFile())
	{
		details << TRANS("Yamaha score data:") << " " << json.getFullPathName() << "\n";
	}
	details << "\n";
	// the findings of the window first, then the details
	for (const ScoreCheckWindow::Row& row : rows)
	{
		details << "- " << row.text << "\n";
		if (row.detail.isNotEmpty())
		{
			details << "  " << row.detail.replace("\n", "\n  ") << "\n";
		}
	}
	details << "\n" << ScoreSync::Details(midi, yamaha, place, m_leadMeasures, labels);
	const File folder = m_settings.GetDataDirectory().getChildFile(TRANS("Score checks"));
	// the checks of the MusicXML and of the PDF score of a song in two files
	const String fileName = File::createLegalFileName(songTitle + (pdf ? " (pdf)" : " (xml)")) + ".txt";
	ScoreCheckWindow::Show(TRANS("Check Score"), subtitle, rows,
		[details, folder, fileName]()
		{
			const File file = folder.getChildFile(fileName);
			const bool written = folder.createDirectory().wasOk() && file.replaceWithText(details, false, false, "\r\n");
			return written ? file : File();
		});
}

// The measure at the beginning of a song which is not in its score (lead measure): a
// measure of grace notes. In the song file of Yamaha (and in the piano's own copy) a song
// beginning with grace notes has them at the very end of a measure of their own, before
// the first beat; the piano and the player of the program both play it (it is the measure
// of the first note, see LocalSongPlayer::GetLeadIn), so the first measure of the score is
// the second measure of the song. It is put at the beginning of the playback order (shown
// at the first measure of the score, where the position line waits, see UpdateTempoLine):
// every measure after it is shown in its place. It is recognized from the song file beside
// the score (the same name, .mid): the first note sounds in the last half quarter of its
// measure, while the first measure of the score is a whole measure (not a pickup)
// beginning with a note. A real pickup (it is in the score) and a song beginning with a
// rest are not such measures. Empty measures before the first note (e.g. in some songs of
// the 50 Classics) are not lead measures: the piano leaves them out (see GetLeadIn).
void LomseScoreComponent::ReadLeadMeasure(const File& file)
{
	m_leadMeasures = 0;
	ImoScore* score = GetScore();
	ColStaffObjs* staffObjs = score != nullptr ? score->get_staffobjs_table() : nullptr;
	if (staffObjs == nullptr || m_scoreMeasures <= 0)
	{
		return;
	}
	File song = file.withFileExtension(".mid");
	if (!song.existsAsFile())
	{
		song = file.withFileExtension(".midi");
	}
	double fromStart = 0.0;
	double toEnd = 0.0;
	int noteMeasure = 0;
	if (!song.existsAsFile() || !LocalSongPlayer::FirstNotePlace(song, fromStart, toEnd, noteMeasure))
	{
		return;
	}
	// the first note of the score and its measure (a grace note stands at the time of its
	// main note)
	TimeUnits firstNote = -1.0;
	int firstNoteMeasure = 0;
	for (ColStaffObjsEntry* entry = staffObjs->front(); entry != nullptr; entry = entry->get_next())
	{
		if (entry->imo_object()->is_note())
		{
			firstNote = entry->time();
			firstNoteMeasure = entry->measure();
			break;
		}
	}
	if (firstNote < 0.0)
	{
		return; // no note in the score
	}

	const bool graces = noteMeasure == 0 && firstNoteMeasure == 0 && firstNote <= 1.0 &&
		PickupMissingTime(score) <= 0.0 && toEnd < 0.5 && fromStart >= 0.5;
	if (!graces)
	{
		return;
	}
	const int lead = 1;

	if (m_playOrder.empty())
	{
		// the score is played straight through
		for (int i = 0; i < m_scoreMeasures; i++)
		{
			m_playOrder.push_back(i);
		}
		m_passStarts.assign(1, 0);
	}
	m_playOrder.insert(m_playOrder.begin(), (size_t)lead, 0);
	for (int& start : m_passStarts)
	{
		if (start > 0)
		{
			start += lead;
		}
	}
	std::map<int, std::pair<int, TimeUnits>> splitMeasures;
	for (const auto& split : m_splitMeasures)
	{
		splitMeasures[split.first + lead] = split.second;
	}
	m_splitMeasures = splitMeasures;
	m_leadMeasures = lead;
	juce::Logger::writeToLog("[SCORE] The song begins with a measure of grace notes, not in the score");
}

// The end of the score in the song (see PianoController::SetScoreEnd): the last beat of
// the last played measure (with repeats: of the playback order, e.g. the Fine). The song
// is played up to there, also if the file goes on after it.
void LomseScoreComponent::UpdateScoreEnd()
{
	ImoScore* score = GetScore();
	ImMeasuresTable* table = score != nullptr && score->get_num_instruments() > 0 ?
		score->get_instrument(0)->get_measures_table() : nullptr;
	const int played = FollowsPlaybackOrder() ? (int)m_playOrder.size() : m_scoreMeasures;
	const int measure = played > 0 ? ScoreMeasure(played - 1) : -1;
	ImMeasuresTableEntry* entry = table != nullptr && measure >= 0 ? table->get_measure(measure) : nullptr;
	if (entry == nullptr || entry->get_bottom_ts_beat_duration() <= 0.0)
	{
		m_pianoController.SetScoreEnd({0,0});
		return;
	}

	// the length of the measure: up to the next one, or to the end of the score; the last
	// measure may be incomplete (after a pickup)
	ImMeasuresTableEntry* next = table->get_measure(measure + 1);
	ColStaffObjs* staffObjs = score->get_staffobjs_table();
	ColStaffObjsEntry* last = staffObjs != nullptr ? staffObjs->back() : nullptr;
	const TimeUnits end = next != nullptr ? next->get_timepos() :
		last != nullptr ? last->time() + last->imo_object()->get_duration() : entry->get_timepos();
	TimeUnits length = end - entry->get_timepos();
	if (measure == 0)
	{
		length += PickupMissingTime(score); // (see BeatLocation)
	}
	// (a beat begun is played to its end)
	const int beats = std::max(1, (int)std::ceil(length / entry->get_bottom_ts_beat_duration() - 0.01));
	m_pianoController.SetScoreEnd({played, beats});
}

// The measure of the score (0..) shown for a measure of the song (0..).
int LomseScoreComponent::ScoreMeasure(int playedMeasure)
{
	if (playedMeasure < 0 || !FollowsPlaybackOrder())
	{
		// the song may go on after the score (e.g. an empty measure at its end): the
		// position line stays in the last measure of the score
		return m_scoreMeasures > 0 ? std::min(playedMeasure, m_scoreMeasures - 1) : playedMeasure;
	}
	return m_playOrder[std::min(playedMeasure, (int)m_playOrder.size() - 1)];
}

// The measure of the song (0..) to jump to for a measure of the score (0..), or -1 if the
// measure is not played. A measure played more than once (with repeats): its occurrence in
// the current pass (the part played straight through, in which the playback position is),
// otherwise the occurrence nearest to the playback position (the later one of two equally
// near).
int LomseScoreComponent::PlayedMeasure(int scoreMeasure)
{
	if (!FollowsPlaybackOrder())
	{
		return scoreMeasure;
	}
	const int count = (int)m_playOrder.size();
	const int current = jlimit(0, count - 1, m_pianoController.GetPosition().measure - 1);

	const auto nextPass = std::upper_bound(m_passStarts.begin(), m_passStarts.end(), current);
	// (a measure of the score is never shown by a lead measure, see ReadLeadMeasure)
	const int passStart = std::max(m_leadMeasures, nextPass == m_passStarts.begin() ? 0 : *(nextPass - 1));
	const int passEnd = nextPass == m_passStarts.end() ? count : *nextPass;
	for (int i = passStart; i < passEnd; i++)
	{
		if (m_playOrder[i] == scoreMeasure)
		{
			return i;
		}
	}

	int nearest = -1;
	for (int i = m_leadMeasures; i < count; i++)
	{
		if (m_playOrder[i] == scoreMeasure && (nearest < 0 || std::abs(i - current) <= std::abs(nearest - current)))
		{
			nearest = i;
		}
	}
	if (nearest < 0)
	{
		// the second half of a played measure (see ReadPlaybackOrder): the measure it belongs to
		for (const auto& split : m_splitMeasures)
		{
			if (split.second.first == scoreMeasure &&
				(nearest < 0 || std::abs(split.first - current) <= std::abs(nearest - current)))
			{
				nearest = split.first;
			}
		}
	}
	return nearest;
}

void LomseScoreComponent::mouseDrag(const MouseEvent& event)
{
	float pinchScale = 1.0f;
	juce::Point<float> pinchCentre;
	if (m_pinch.Update(event, pinchScale, pinchCentre))
	{
		// pinching: the image is shown enlarged; laid out when the pinch ends
		const int zoom = jlimit(MinZoom, MaxZoom, roundToInt(float(m_zoom) * pinchScale));
		m_pendingZoom = zoom;
		m_zoomAnchor = pinchCentre;
		m_zoomPreview = float(zoom) / float(m_zoom);
		m_zoomIndicator.Show(zoom);
		repaint();
		return;
	}
	if (m_pinch.IsActive())
	{
		return;
	}
	if (m_dragMark > 0)
	{
		// the dragged mark follows the mouse, beat by beat (with Shift: to the beginning
		// of the measures); A stays before B
		BeatPoint point;
		if (!BeatAtPoint(event, event.mods.isShiftDown(), point))
		{
			return;
		}
		const PianoController::Position pos = point.played;
		auto before = [](PianoController::Position a, PianoController::Position b)
			{ return a.measure < b.measure || (a.measure == b.measure && a.beat < b.beat); };
		if ((m_dragMark == 1 && loop.end.measure > 0 && !before(pos, loop.end)) ||
			(m_dragMark == 2 && !before(loop.begin, pos)) || pos == m_dragPos)
		{
			return;
		}
		m_dragPos = pos;
		UpdateABMarks(true);
		UpdateTempoLine(false); // (draws the marks again)
		return;
	}
	if (event.mods.isCtrlDown())
	{
		return; // (see mouseDown)
	}
	m_viewDragged = true;
	mouseMove(event);
	LimitViewport();
}

ImoScore* LomseScoreComponent::GetScore()
{
	Document* doc = m_presenter ? m_presenter->get_document_raw_ptr() : nullptr;
	return doc != nullptr ? dynamic_cast<ImoScore*>(doc->get_im_root()->get_content_item(0)) : nullptr;
}

// The time position in the score at a point of the score image, -1 if the point is not on
// a staff. (On the first measure of a system Lomse gives measure 0 with the time position
// counted from the beginning of the score, and nothing on the clef and the key
// signature: the first point to the right with a time position is taken then, see
// MeasureAtPoint.)
TimeUnits LomseScoreComponent::TimeposAtPoint(SpInteractor& interactor, ImoScore* score, int x, int y)
{
	for (int probe = x; probe < m_image->getWidth(); probe += 6)
	{
		const MeasureLocator locator = interactor->find_click_info_at(probe, y).ml;
		if (locator.iMeasure < 0)
		{
			return -1.0;
		}
		if (locator.iMeasure > 0)
		{
			return ScoreAlgorithms::get_timepos_for(score, locator.iMeasure, 0) + locator.location;
		}
		if (locator.location > 0.0 || probe - x > 120)
		{
			return locator.location;
		}
	}
	return -1.0;
}

// The beat boundary nearest to the mouse (with wholeMeasure: the beginning or the end of
// the measure), in the measure of the score under the mouse or the nearest staff above or
// below it; false if there is none.
bool LomseScoreComponent::BeatAtPoint(const MouseEvent& event, bool wholeMeasure, BeatPoint& point)
{
	ImoScore* score = GetScore();
	if (score == nullptr || !m_image || score->get_num_instruments() == 0 || getWidth() <= 0 || getHeight() <= 0)
	{
		return false; // (no image yet: nothing has been drawn where the mouse is)
	}
	SpInteractor interactor = m_presenter->get_interactor(0).lock();
	const int x = event.x * m_image->getWidth() / getWidth();
	const int y = event.y * m_image->getHeight() / getHeight();
	const int range = jmax(20, m_image->getHeight() / 12);
	TimeUnits timepos = -1.0;
	for (int distance = 0; distance <= range && timepos < 0.0; distance += 3)
	{
		timepos = TimeposAtPoint(interactor, score, x, y - distance);
		if (timepos < 0.0 && distance > 0)
		{
			timepos = TimeposAtPoint(interactor, score, x, y + distance);
		}
	}
	if (timepos < 0.0)
	{
		return false;
	}

	ImMeasuresTable* table = score->get_instrument(0)->get_measures_table();
	const MeasureLocator locator = ScoreAlgorithms::get_locator_for(score, timepos);
	ImMeasuresTableEntry* entry = table != nullptr ? table->get_measure(locator.iMeasure) : nullptr;
	if (entry == nullptr || entry->get_bottom_ts_beat_duration() <= 0.0)
	{
		return false;
	}
	const TimeUnits beat = entry->get_bottom_ts_beat_duration();
	ImMeasuresTableEntry* next = table->get_measure(locator.iMeasure + 1);
	TimeUnits length = next != nullptr ? next->get_timepos() - entry->get_timepos() :
		std::max(locator.location, beat);
	// the beats of the piano in a pickup are counted from the start of the whole measure
	// (see BeatLocation)
	TimeUnits missing = 0.0;
	if (locator.iMeasure == 0)
	{
		missing = PickupMissingTime(score);
	}
	point.scoreMeasure = locator.iMeasure;
	point.beats = std::max(1, roundToInt((length + missing) / beat));
	const int first = roundToInt(missing / beat);
	if (wholeMeasure)
	{
		point.beat = locator.location * 2 < length ? first : point.beats;
	}
	else
	{
		point.beat = jlimit(first, point.beats, roundToInt((locator.location + missing) / beat));
	}

	// the position for the piano: in the measure played in the current pass (see
	// PlayedMeasure), its end is the beginning of the next played measure
	int played = PlayedMeasure(point.scoreMeasure);
	if (played < 0)
	{
		return false; // not played (e.g. after Fine)
	}
	point.played = point.beat < point.beats ? PianoController::Position{played + 1, point.beat + 1} :
		PianoController::Position{played + 2, 1};
	return true;
}

// Whether a beat boundary of the score is where an A-B mark (a position of the piano)
// is shown. The end of a measure is also the beginning of the next one.
bool LomseScoreComponent::IsMarkAt(const BeatPoint& point, PianoController::Position mark)
{
	if (mark.measure <= 0)
	{
		return false;
	}
	if (point.scoreMeasure == ScoreMeasure(mark.measure - 1) && point.beat == mark.beat - 1)
	{
		return true;
	}
	return point.beat == point.beats && mark.beat == 1 && mark.measure > 1 &&
		point.scoreMeasure == ScoreMeasure(mark.measure - 2);
}

// The A-B mark at the mouse (1: A, 2: B), 0 if none.
int LomseScoreComponent::MarkAtPoint(const MouseEvent& event)
{
	if (loop.begin.measure <= 0 && loopStart.measure <= 0)
	{
		return 0;
	}
	BeatPoint point;
	if (!BeatAtPoint(event, false, point))
	{
		return 0;
	}
	if (IsMarkAt(point, loop.begin.measure > 0 ? loop.begin : loopStart))
	{
		return 1;
	}
	return loop.end.measure > 0 && IsMarkAt(point, loop.end) ? 2 : 0;
}

// Ctrl+click: the A mark (end: the B mark) at the beat at the mouse. A without a B, or
// after it: only A is set (as with the A-B button); B before A is not set; B without an A:
// the loop starts at the beginning of the song.
void LomseScoreComponent::SetMarkAtPoint(const MouseEvent& event, bool end)
{
	BeatPoint point;
	if (!BeatAtPoint(event, false, point))
	{
		return;
	}
	const PianoController::Position pos = point.played;
	auto before = [](PianoController::Position a, PianoController::Position b)
		{ return a.measure < b.measure || (a.measure == b.measure && a.beat < b.beat); };
	const PianoController::Position begin = loop.begin.measure > 0 ? loop.begin : loopStart;
	if (!end)
	{
		if (loop.end.measure > 0 && before(pos, loop.end))
		{
			m_pianoController.SetLoop({pos, loop.end});
		}
		else
		{
			if (loop.begin.measure > 0)
			{
				m_pianoController.ResetLoop();
			}
			m_pianoController.SetLoopStart(pos);
		}
	}
	else if (begin.measure <= 0)
	{
		if (before(PianoController::Position{1, 1}, pos))
		{
			m_pianoController.SetLoop({{1, 1}, pos});
		}
	}
	else if (before(begin, pos))
	{
		m_pianoController.SetLoop({begin, pos});
	}
}

void LomseScoreComponent::mouseWheelMove(const MouseEvent& event, const MouseWheelDetails& details)
{
	if (ScoreZoom::IsZoomWheel(event))
	{
		ZoomBy(ScoreZoom::WheelSteps(details, m_zoomWheel), event.position);
		return;
	}
	if (!m_presenter || !m_image) return;

	// the same distance as before, when the wheel was simulated as dragging the view,
	// but limited to the extent of the score
	float scrollY = details.deltaY * 256;

	SpInteractor interactor = m_presenter->get_interactor(0).lock();
	Pixels x = 0, y = 0;
	interactor->get_viewport(&x, &y);
	SetViewport(int(y) - int(scrollY * m_scale));
	ScrolledByHand();
}

unsigned LomseScoreComponent::GetMouseFlags(const MouseEvent& event)
{
	unsigned mouseFlags = 0;
	if (event.mods.isLeftButtonDown()) mouseFlags |= k_mouse_left;
	if (event.mods.isRightButtonDown()) mouseFlags |= k_mouse_right;
	if (event.mods.isMiddleButtonDown()) mouseFlags |= k_mouse_middle;
	if (event.mods.isShiftDown()) mouseFlags |= k_kbd_shift;
	if (event.mods.isAltDown()) mouseFlags |= k_kbd_alt;
	if (event.mods.isCtrlDown()) mouseFlags |= k_kbd_ctrl;
	return mouseFlags;
}

void LomseScoreComponent::PianoStateChanged(PianoController::Aspect aspect, PianoController::Channel channel)
{
	if (aspect == PianoController::apPosition || aspect == PianoController::apLoop)
	{
		GuiHelper::CallAsync(this, [=](){UpdateSongState();});
	}
	else if (aspect == PianoController::apPlayback)
	{
		GuiHelper::CallAsync(this, [=](){PlaybackChanged();});
	}
	else if (aspect == PianoController::apLength)
	{
		// the length of the song decides whether it follows the repeats of the score
		GuiHelper::CallAsync(this, [=](){UpdateScoreEnd();});
	}
	else if (aspect == PianoController::apSongLoaded)
	{
		GuiHelper::CallAsync(this, [=](){LoadSong();});
	}
	else if (aspect == PianoController::apSongName)
	{
		// The piano reports a song that the program did not load (no apSongLoaded comes):
		// the song of the piano at the start, or when its player is used again (e.g. after
		// switching to the network playback, the song still loaded in the piano), or a song
		// chosen on the piano. The score is looked for if it is another song. Looked at a
		// little later: a song loaded by the program reports its name just before
		// apSongLoaded, which looks for the score itself.
		GuiHelper::CallAsync(this, [this, self = Component::SafePointer<Component>(this)]()
			{
				Timer::callAfterDelay(300, [this, self]()
					{
						if (self == nullptr)
						{
							return;
						}
						const String name = m_pianoController.GetSongName();
						if (name.isEmpty())
						{
							// the song is gone (e.g. switching between USB and network
							// playback): when the same song comes back, its score must be
							// loaded again, which also sets the end of the score again
							m_scoreSongName = String();
						}
						else if (name != m_scoreSongName)
						{
							LoadSong();
						}
					});
			});
	}
	else if (aspect == PianoController::apPartChannel &&
		m_settings.scorePart != Settings::spAll &&
		(channel == m_pianoController.GetPartChannel(PianoController::paRight) ||
		channel == m_pianoController.GetPartChannel(PianoController::paLeft)))
	{
		GuiHelper::CallAsync(this, [=](){UpdateInstruments(false);});
	}
}

void LomseScoreComponent::UpdateSongState()
{
	if (pdfView->isVisible())
	{
		pdfView->UpdateSongState();
		return;
	}
	if (!m_presenter || !m_image) return;

	UpdateABMarks(false);
	UpdateTempoLine(true);
}

void LomseScoreComponent::UpdateTempoLine(bool scroll)
{
	// highlight playback position
	int measure = 0;
	TimeUnits location = 0.0;
	if (!PlayedPlace(measure, location))
	{
		return;
	}
	SpInteractor interactor = m_presenter->get_interactor(0).lock();
	interactor->move_tempo_line(m_scoreId, measure, location);
	if (scroll && !IsScrollingByHand())
	{
		ShowPlayedRow();
	}
}

// The place of the playback position in the score: the measure of the score (0..) and the
// time in it.
bool LomseScoreComponent::PlayedPlace(int& measure, TimeUnits& location)
{
	if (!m_presenter)
	{
		return false;
	}
	PianoController::Position songPosition = m_pianoController.GetPosition();
	Document* doc = m_presenter->get_document_raw_ptr();
	ImoScore* score = dynamic_cast<ImoScore*>(doc->get_im_root()->get_content_item(0));
	measure = ScoreMeasure(songPosition.measure - 1);
	// (during a lead measure the line waits at the beginning of the score, see ReadLeadMeasure)
	const bool lead = songPosition.measure - 1 < m_leadMeasures && FollowsPlaybackOrder();
	location = BeatLocation(score, measure, lead ? 0 : songPosition.beat - 1);
	// a played measure made of two incomplete measures of the score (see ReadPlaybackOrder):
	// its last beats are shown in the second one
	const auto split = m_splitMeasures.find(songPosition.measure - 1);
	if (score != nullptr && score->get_num_instruments() > 0 && split != m_splitMeasures.end() &&
		FollowsPlaybackOrder())
	{
		ImMeasuresTable* table = score->get_instrument(0)->get_measures_table();
		ImMeasuresTableEntry* entry = table != nullptr ? table->get_measure(measure) : nullptr;
		const TimeUnits time = entry != nullptr ? entry->get_bottom_ts_beat_duration() * (songPosition.beat - 1) : 0.0;
		if (time >= split->second.second - 1.0)
		{
			measure = split->second.first;
			location = std::max(0.0, time - split->second.second);
		}
	}
	return score != nullptr;
}

// Brings the row (system) being played into view. The rules of Lomse are kept (they were
// used until now through move_tempo_line_and_scroll_if_necessary): the row is scrolled to
// if its top is out of the view, or its bottom is out of the view and the row fits in it;
// then the top of the row goes to the top of the view (the row includes the room above
// its staves, up to the row above), RowMargin below it. Added: if the row is the bottom
// one and any part of its staves is shown (it can be clicked), it is moved up only so far
// that its bottom (with the room below the staves) is RowMargin above the bottom of the
// view; it goes to the top only if none of its staves is shown.
// (Lomse remembers the place it scrolled to last and asks for it only if it is another
// one, so after scrolling by hand it did not return to the same row.)
void LomseScoreComponent::ShowPlayedRow()
{
	if (pdfView->isVisible() || !m_presenter || !m_image)
	{
		return;
	}
	int measure = 0;
	TimeUnits location = 0.0;
	ImoScore* score = GetScore();
	if (score == nullptr || !PlayedPlace(measure, location))
	{
		return;
	}
	SpInteractor interactor = m_presenter->get_interactor(0).lock();
	GraphicModel* model = interactor->get_graphic_model();
	const TimeUnits timepos = ScoreAlgorithms::get_timepos_for(score, MeasureLocator(0, measure, location));
	GmoBoxSystem* system = model != nullptr ? model->get_system_for(m_scoreId, timepos) : nullptr;
	if (system == nullptr)
	{
		return;
	}
	// in pixels from the top of the view
	const int page = system->get_page_number();
	auto toView = [&](LUnits y)
		{
			double px = 0.0;
			double py = double(y);
			interactor->model_point_to_device(&px, &py, page);
			return int(py);
		};
	const int top = toView(system->get_top());
	const int bottom = toView(system->get_bottom());
	std::vector<GmoShapeStaff*>& staves = system->get_staff_shapes();
	const int stavesTop = staves.empty() ? top : toView(staves.front()->get_top());
	const int height = m_image->getHeight();

	const bool fits = bottom - top < height;
	if (top >= 0 && top <= height && (bottom <= height || !fits))
	{
		return; // shown (or its top shown, if it is higher than the view)
	}
	Pixels viewX = 0, viewY = 0;
	interactor->get_viewport(&viewX, &viewY);
	if (top >= 0 && stavesTop < height && bottom > height && bottom - top + 2 * RowMargin <= height)
	{
		SetViewport(int(viewY) + bottom + RowMargin - height);
	}
	else
	{
		SetViewport(int(viewY) + top - RowMargin);
	}
}

// Scrolled (or zoomed) by hand: while the song plays, the view returns to the row being
// played a little later (see ShowPlayedRow).
void LomseScoreComponent::ScrolledByHand()
{
	if (m_pianoController.GetPlaying())
	{
		m_returnTimer.startTimer(ReturnDelay);
	}
}

// The playback has started (or stopped): when it starts, the row being played is shown,
// even if it was scrolled away only a little.
void LomseScoreComponent::PlaybackChanged()
{
	if (!m_pianoController.GetPlaying())
	{
		return;
	}
	m_returnTimer.stopTimer();
	if (pdfView->isVisible())
	{
		pdfView->PlaybackStarted();
	}
	else if (!m_viewDragged)
	{
		ShowPlayedRow();
	}
}

// The piano counts the beats by the bottom number of the time signature (six beats in
// 6/8), Lomse by the implied beat (two beats in 6/8). Returns the place of a beat of the
// piano inside its measure, in Lomse time units.
TimeUnits LomseScoreComponent::BeatLocation(ImoScore* score, int measure, int beat)
{
	if (score == nullptr || score->get_num_instruments() == 0 || measure < 0 || beat <= 0)
	{
		return 0.0;
	}
	ImMeasuresTable* table = score->get_instrument(0)->get_measures_table();
	ImMeasuresTableEntry* entry = table != nullptr ? table->get_measure(measure) : nullptr;
	if (entry == nullptr)
	{
		return 0.0;
	}
	TimeUnits location = entry->get_bottom_ts_beat_duration() * beat;

	// A pickup (an incomplete first measure) is the end of a whole measure for the piano:
	// a MIDI file starts its first measure with the missing beats (Yamaha files are like
	// that), so the beats of the piano are counted from the start of the whole measure.
	// Without this the position line ran past the pickup into the second measure and
	// jumped back when the piano reached it.
	if (measure == 0)
	{
		location = std::max(0.0, location - PickupMissingTime(score));
	}
	return location;
}

// Time position of a beat of the piano in the score.
TimeUnits LomseScoreComponent::BeatTimepos(ImoScore* score, int measure, int beat)
{
	if (score == nullptr)
	{
		return 0.0;
	}
	return ScoreAlgorithms::get_timepos_for(score, measure, 0) + BeatLocation(score, measure, beat);
}

void LomseScoreComponent::UpdateABMarks(bool force)
{
	SpInteractor interactor = m_presenter->get_interactor(0).lock();
	Document* doc = m_presenter->get_document_raw_ptr();
	ImoScore* score = dynamic_cast<ImoScore*>(doc->get_im_root()->get_content_item(0));

	// highlight AB-Loop
	PianoController::Loop curLoop = m_pianoController.GetLoop();
	PianoController::Position curLoopStart = m_pianoController.GetLoopStart();
	if (!(loop.begin == curLoop.begin && loop.end == curLoop.end && loopStart == curLoopStart) || force)
	{
		loop = curLoop;
		loopStart = curLoopStart;

		interactor->remove_mark(loopStartMark);
		interactor->remove_mark(loopEndMark);
		loopStartMark = nullptr;
		loopEndMark = nullptr;

		// a mark being dragged is shown where it is dragged
		PianoController::Position begin = loop.begin.measure > 0 ? loop.begin : loopStart;
		PianoController::Position end = loop.end;
		if (m_dragMark == 1)
		{
			begin = m_dragPos;
		}
		else if (m_dragMark == 2)
		{
			end = m_dragPos;
		}

		if (begin.measure > 0)
		{
			TimeUnits timepos = BeatTimepos(score, ScoreMeasure(begin.measure - 1), begin.beat - 1);
			loopStartMark = interactor->add_fragment_mark_at_note_rest(m_scoreId, timepos);
			if (loopStartMark != nullptr)
			{
				loopStartMark->color(Color(15, 90, 235, 128)); // light orange
				loopStartMark->type(k_mark_open_rounded);
				loopStartMark->x_shift(-5);
			}
		}

		if (end.measure > 0)
		{
			// just before the position of B; at the beginning of a measure: at the end of the
			// measure played before it (with repeats not always the one before it in the
			// score; after the last measure: at the end of the score)
			TimeUnits timepos = 0.0;
			ImMeasuresTable* table = score != nullptr && score->get_num_instruments() > 0 ?
				score->get_instrument(0)->get_measures_table() : nullptr;
			if (end.beat <= 1 && end.measure > 1 && table != nullptr)
			{
				ImMeasuresTableEntry* next = table->get_measure(ScoreMeasure(end.measure - 2) + 1);
				ColStaffObjs* staffObjs = score->get_staffobjs_table();
				ColStaffObjsEntry* last = staffObjs != nullptr ? staffObjs->back() : nullptr;
				timepos = next != nullptr ? next->get_timepos() :
					last != nullptr ? last->time() + last->imo_object()->get_duration() : 0.0;
			}
			else
			{
				timepos = BeatTimepos(score, ScoreMeasure(end.measure - 1), end.beat - 1);
			}
			timepos -= 1;
			loopEndMark = interactor->add_fragment_mark_at_note_rest(m_scoreId, timepos);
			if (loopEndMark != nullptr)
			{
				loopEndMark->color(Color(15, 90, 235, 128)); // light orange
				loopEndMark->type(k_mark_close_rounded);
			}
		}
	}
}

void LomseScoreComponent::LoadSong()
{
	m_scoreSongName = m_pianoController.GetSongName();
	m_shownScore = File();
	HidePdfScore();
	Cleanup();
	m_pianoController.SetScoreEnd({0,0}); // until the score of the song is shown
	m_check.reset(); // the check of the score of the previous song
	m_staffCheck.reset();
	m_checkedStaff = 0;
	m_checkNumber++;
	m_checkedScore = File();
	m_checkedScoreText = String();
	m_faultyScore = String();

	// a song of the playlist is played without its score (see Playlist): nothing is looked
	// for, as for a song that has no score (a score can still be loaded by hand)
	if (m_settings.songWithoutScore.isNotEmpty())
	{
		const String songName = m_pianoController.GetSongName();
		const String without = m_settings.songWithoutScore;
		if (songName.replaceCharacter('\\', '/') == without.replaceCharacter('\\', '/') ||
			(File::isAbsolutePath(songName) && File::isAbsolutePath(without) && File(songName) == File(without)))
		{
			m_chosenScore = File();
			loadButton->setVisible(m_presenter == nullptr);
			repaint();
			return;
		}
	}

	// the score chosen by the user for this song comes before the scores found by name
	const File chosenScore = m_chosenScore;
	m_chosenScore = File();
	if (chosenScore.existsAsFile() && chosenScore.getFileNameWithoutExtension() ==
		File::createFileWithoutCheckingPath(m_pianoController.GetSongName()).getFileNameWithoutExtension())
	{
		LoadScore(chosenScore);
		return;
	}

	// the MusicXML score of the song, or its PDF score; with both, the one chosen in the
	// Format menu (MusicXML by default)
	const File score = FindMusicXmlScore();
	const File pdf = FindPdfScore();
	if (score != File())
	{
		if (m_settings.scoreFormat == Settings::sfPdf && ShowPdfScore(pdf))
		{
			return;
		}
		LoadScore(score);
		return;
	}
	if (!ShowPdfScore(pdf))
	{
		loadButton->setVisible(m_presenter == nullptr);
		repaint();
	}
}

// The MusicXML score of the loaded song: for a song of the piano (loaded by its path) its
// score in the songs folder; for the MIDI file of a song of the piano (e.g. "Pop01 Let It
// Go.mid" in its folder, played by the own player) the score of that song, found by the
// song's names; otherwise a file with the same name as the MIDI file and the extension
// .musicxml, .xml or .mxl. A non-existing file if there is none.
File LomseScoreComponent::FindMusicXmlScore() const
{
	const String songName = m_pianoController.GetSongName();
	const String songPath = songName.replaceCharacter('\\', '/');
	if (songPath.startsWith("/SONG/"))
	{
		const Song* song = Presets::FindSong("PRESET:" + songPath);
		const File score = song != nullptr ? m_settings.GetSongScore(*song) : File();
		return score.existsAsFile() ? score : File();
	}

	if (m_pianoController.findPianoSong && File::isAbsolutePath(songName))
	{
		const String pianoSong = m_pianoController.findPianoSong(File(songName));
		const Song* song = pianoSong.isNotEmpty() ? Presets::FindSong(pianoSong) : nullptr;
		const File score = song != nullptr ? m_settings.GetSongScore(*song) : File();
		if (score.existsAsFile() && score.getSize() > 0)
		{
			return score;
		}
	}

	for (const char* extension : {".musicxml", ".xml", ".mxl"})
	{
		const File file = File(songName).withFileExtension(extension);
		if (file.existsAsFile() && file.getSize() > 0)
		{
			return file;
		}
	}
	return File();
}

// The PDF score of the loaded song, used when it has no MusicXML score: for a song of the
// piano (or its MIDI file) the PDF of that song in the songs folder, otherwise a file with
// the same name as the MIDI file and the extension .pdf.
File LomseScoreComponent::FindPdfScore() const
{
	const String songName = m_pianoController.GetSongName();
	const String songPath = songName.replaceCharacter('\\', '/');
	if (songPath.startsWith("/SONG/"))
	{
		const Song* song = Presets::FindSong("PRESET:" + songPath);
		return song != nullptr ? m_settings.GetSongPdf(*song) : File();
	}
	if (!File::isAbsolutePath(songName))
	{
		return File();
	}
	if (m_pianoController.findPianoSong)
	{
		const String pianoSong = m_pianoController.findPianoSong(File(songName));
		const Song* song = pianoSong.isNotEmpty() ? Presets::FindSong(pianoSong) : nullptr;
		const File pdf = song != nullptr ? m_settings.GetSongPdf(*song) : File();
		if (pdf.existsAsFile())
		{
			return pdf;
		}
	}
	return File(songName).withFileExtension(".pdf");
}

// Shows the PDF score instead of the "Load Score" button (only where PDFium is built in).
// If the file cannot be opened, the PDF view shows the reason. False if there is no PDF.
bool LomseScoreComponent::ShowPdfScore(const File& file)
{
	if (!PdfDocument::IsAvailable() || !file.existsAsFile() || file.getSize() == 0)
	{
		return false;
	}
	loadButton->setVisible(false);
	pdfView->Open(file);
	pdfView->setVisible(true);
	return true;
}

void LomseScoreComponent::HidePdfScore()
{
	pdfView->setVisible(false);
	pdfView->Close();
}

// The check of a score before it is shown: the score is drawn by a separate process (the
// program started with --check-score, see ScoreComponent::CheckScoreFile). If Lomse freezes
// or crashes on the score, only that process stops, and the score is not loaded. The
// callback is called on the thread of the check, not on the message thread.
class LomseScoreComponent::ScoreCheck : public Thread
{
public:
	using Callback = std::function<void(const File& file, bool ok, const String& reason, const String& details)>;

	ScoreCheck(const File& file, Callback callback, int staff = 0) :
		Thread("Score check"), m_file(file), m_staff(staff), m_callback(std::move(callback))
	{
		startThread();
	}

	~ScoreCheck() override
	{
		stopThread(3000); // the check process is stopped (see run)
	}

	void run() override
	{
		// the reason of an error is written into this file by the check process (its standard
		// output is not read: Lomse writes many notes there, a full pipe would stop the process)
		TemporaryFile resultFile(".txt");
		ChildProcess process;
		StringArray arguments{ File::getSpecialLocation(File::currentExecutableFile).getFullPathName(),
			ScoreComponent::CheckScoreArgument, m_file.getFullPathName(), resultFile.getFile().getFullPathName() };
		if (m_staff > 0)
		{
			arguments.add(String(m_staff)); // only this staff (see ScoreStaffFilter)
		}
		if (!process.start(arguments, 0))
		{
			m_callback(m_file, true, String(), "the check process could not be started");
			return;
		}

		const uint32 start = Time::getMillisecondCounter();
		while (!process.waitForProcessToFinish(50))
		{
			if (threadShouldExit())
			{
				process.kill(); // another score is loaded, or the program is closed
				return;
			}
			if (Time::getMillisecondCounter() - start > (uint32)TimeoutMs)
			{
				process.kill();
				m_callback(m_file, false,
					TRANS("Drawing the score did not finish in SECONDS seconds (it froze).")
						.replace("SECONDS", String(TimeoutMs / 1000)),
					"drawing did not finish in " + String(TimeoutMs) + " ms (frozen), the check process was stopped");
				return;
			}
		}

		const uint32 exitCode = process.getExitCode();
		const String output = resultFile.getFile().loadFileAsString().trim();
		juce::Logger::writeToLog("[SCORE] Checked " + m_file.getFileName() + (m_staff > 0 ? " (staff " + String(m_staff) + ")" : String()) + " in " +
			String(Time::getMillisecondCounter() - start) + " ms, exit code " + String((int)exitCode));
		if (exitCode == 0)
		{
			m_callback(m_file, true, String(), String());
		}
		else if (exitCode == ScoreComponent::CheckScoreError && output.isNotEmpty())
		{
			m_callback(m_file, false, TRANS("Drawing the score failed: ERROR").replace("ERROR", output),
				"Lomse error: " + output);
		}
		else
		{
			m_callback(m_file, false, TRANS("The score viewer crashed while drawing the score."),
				"the check process crashed, exit code 0x" + String::toHexString((int)exitCode) +
				(output.isNotEmpty() ? ", output: " + output : String()));
		}
	}

private:
	// the time a score may take to be drawn (only a limit: a score drawn sooner is shown at
	// once; a large score may take several seconds on a slower computer); the Debug build is
	// much slower
#if JUCE_DEBUG
	static constexpr int TimeoutMs = 45000;
#else
	static constexpr int TimeoutMs = 15000;
#endif

	File m_file;
	int m_staff;
	Callback m_callback;
};

// The check process (the program started with --check-score): draws the score as the score
// window does and returns 0 if it went well; the reason of an error is written into
// resultFile. It writes nothing anywhere else.
int ScoreComponent::CheckScoreFile(const File& file, const File& resultFile, int staff)
{
	if (!file.existsAsFile())
	{
		resultFile.replaceWithText("the score file was not found");
		return CheckScoreError;
	}
	const String resourcesPath = Settings().resourcesPath;
	try
	{
		static std::ostream nullLog(nullptr);
		LomseDoorway lomse(&nullLog, &nullLog);
		lomse.init_library(k_pix_format_rgba32, 96, false);
		lomse.set_default_fonts_path(NativePath(resourcesPath + "/fonts/"));
		static String fontsPath;
		fontsPath = resourcesPath;
		lomse.set_request_callback(nullptr, [](void*, Request* request) { AnswerFontRequest(request, fontsPath); });

		String content = ReadScoreText(file);
		if (content.isEmpty())
		{
			resultFile.replaceWithText("the compressed file has no score in it");
			return CheckScoreError;
		}
		if (staff > 0)
		{
			// one staff of a piano score, as the score window shows it (see ShowStaff)
			content = ScoreStaffFilter::Filter(content, staff);
			if (content.isEmpty())
			{
				resultFile.replaceWithText("the staff " + String(staff) + " could not be taken out of the score");
				return CheckScoreError;
			}
		}
		PrepareScoreText(content);
		std::unique_ptr<Presenter> presenter(
			lomse.new_document(k_view_vertical_book, content.toStdString(), Document::k_format_mxl));
		SpInteractor interactor = presenter->get_interactor(0).lock();

		// the playback order of the measures is worked out, and the instruments are taken
		// out of the score and put back, as the score window does
		ImoDocument* imoDoc = presenter->get_document_raw_ptr()->get_im_root();
		if (ImoScore* score = dynamic_cast<ImoScore*>(imoDoc->get_content_item(0)))
		{
			std::vector<int> order, passStarts;
			int numMeasures = 0;
			ReadPlaybackOrder(score, order, passStarts, numMeasures);

			std::vector<ImoInstrument*> instruments;
			while (score->get_num_instruments() > 0)
			{
				ImoInstrument* instr = score->get_instrument(0);
				instr->set_measures_numbering(ImoInstrument::k_system);
				instruments.push_back(instr);
				score->get_instruments()->remove_child(instr);
			}
			score->end_of_changes();
			for (ImoInstrument* instr : instruments)
			{
				score->add_instrument(instr);
			}
			score->end_of_changes();
		}

		// a page of a usual window size (1200 x 800 pixels), as in PrepareImage
		const int width = 1200;
		const int height = 800;
		ImoPageInfo* pageInfo = imoDoc->get_page_info();
		imoDoc->set_page_content_scale(1.0);
		pageInfo->set_page_width(LUnits(width) * 26.5f);
		pageInfo->set_page_height(LUnits(height) * 26.5f);
		pageInfo->set_top_margin_odd(500);
		pageInfo->set_left_margin_odd(300);
		pageInfo->set_right_margin_odd(300);
		pageInfo->set_bottom_margin_odd(500);
		pageInfo->set_top_margin_even(500);
		pageInfo->set_left_margin_even(300);
		pageInfo->set_right_margin_even(300);
		pageInfo->set_bottom_margin_even(500);
		interactor->on_document_updated();

		const float scale = std::max(0.01f, imoDoc->get_page_content_scale());
		const unsigned bitmapWidth = (unsigned)std::max(1, int(width / scale));
		const unsigned bitmapHeight = (unsigned)std::max(1, int(height / scale));
		std::vector<unsigned char> bitmap((size_t)bitmapWidth * bitmapHeight * 4);
		interactor->set_rendering_buffer(bitmap.data(), bitmapWidth, bitmapHeight);
		interactor->redraw_bitmap();
	}
	catch (const std::exception& e)
	{
		resultFile.replaceWithText(String(e.what()).substring(0, 500));
		return CheckScoreError;
	}
	catch (...)
	{
		resultFile.replaceWithText("unknown exception");
		return CheckScoreError;
	}
	return 0;
}

// A score is checked before it is shown (see ScoreCheck): a faulty score file is not
// loaded, a window tells about it and the reason is written into the log.
void LomseScoreComponent::LoadScore(const File& file)
{
	HidePdfScore(); // a MusicXML score chosen by the user comes in place of the PDF
	Cleanup();
	// the end of the score shown before must not stop the song any more, even if this
	// score turns out to be faulty (LoadSong does this too)
	m_pianoController.SetScoreEnd({0,0});
	m_check.reset(); // an earlier check is not needed any more
	m_staffCheck.reset();
	m_checkedStaff = 0;
	m_checkNumber++;
	m_checkedScore = File();
	m_checkedScoreText = String();
	m_faultyScore = String();

	// a file that is not well-formed XML is found without drawing it
	const bool compressed = file.hasFileExtension(".mxl");
	const String content = ReadScoreText(file);
	if (compressed && content.isEmpty())
	{
		ReportFaultyScore(file, TRANS("The compressed score file (.mxl) has no score in it."),
			"no score in the zip archive");
		return;
	}
	pugi::xml_document xml;
	const std::string text = content.toStdString();
	const pugi::xml_parse_result parsed = xml.load_buffer(text.data(), text.size());
	if (!parsed)
	{
		const int line = 1 + (int)std::count(text.begin(), text.begin() +
			std::min((std::ptrdiff_t)text.size(), (std::ptrdiff_t)parsed.offset), '\n');
		ReportFaultyScore(file, TRANS("The file is not a readable MusicXML file (error in line LINE).")
			.replace("LINE", String(line)), "XML error in line " + String(line) + ": " + parsed.description());
		return;
	}

	if (IsCheckedScore(file))
	{
		ShowScore(file, content);
		return;
	}

	// drawn first by a check process (see ScoreCheck); the score is shown when it has finished
	// (from the text read here)
	m_checkedScore = file;
	m_checkedScoreText = content;
	loadButton->setVisible(false);
	repaint();
	const int number = m_checkNumber;
	m_check.reset(new ScoreCheck(file,
		[this, number, self = Component::SafePointer<Component>(this)](const File& checked, bool ok,
			const String& reason, const String& details)
		{
			MessageManager::callAsync([=]()
				{
					if (self != nullptr)
					{
						ScoreChecked(number, checked, ok, reason, details);
					}
				});
		}));
}

void LomseScoreComponent::ShowScore(const File& file, const String& content)
{
	Cleanup();

	// One staff (or the first part) of the score, if the Parts item asks for it and it has
	// been drawn by the check process; otherwise the whole score (and the staff is checked,
	// see ShowStaff).
	if (content != m_scoreText)
	{
		m_scoreText = content;
		m_staffKind = ScoreStaffFilter::KindOf(content);
	}
	const int staff = WantedStaff();
	String text = content;
	m_shownStaff = 0;
	if (staff > 0 && IsStaffReady(file, staff))
	{
		text = ScoreStaffFilter::Filter(content, staff);
		m_shownStaff = staff;
		if (text.isEmpty())
		{
			// (cannot happen after the check, which filtered the same text)
			m_failedStaves.addIfNotAlreadyThere(CheckedScoreKey(file, staff));
			text = content;
			m_shownStaff = 0;
		}
	}

	const uint32 start = Time::getMillisecondCounter();
	// an exception from Lomse must not reach the message loop (the program would stop)
	String error;
	try
	{
		LoadDocument(text);
	}
	catch (const std::exception& e)
	{
		error = e.what();
	}
	catch (...)
	{
		error = "unknown error";
	}
	if (error.isNotEmpty() && m_shownStaff > 0)
	{
		// one staff could not be loaded (though it was drawn by the check): the whole score
		juce::Logger::writeToLog("[SCORE] Loading the staff " + String(m_shownStaff) + " failed: " + error);
		m_failedStaves.addIfNotAlreadyThere(CheckedScoreKey(file, m_shownStaff));
		try
		{
			Cleanup();
		}
		catch (...)
		{
			m_presenter.release(); // (as below)
		}
		ShowScore(file, content);
		return;
	}
	if (error.isNotEmpty())
	{
		juce::Logger::writeToLog("[SCORE] Loading failed: " + error);
		try
		{
			ReportFaultyScore(file, TRANS("Drawing the score failed: ERROR").replace("ERROR", error),
				"loading failed: " + error);
		}
		catch (...)
		{
			// the half-built document cannot even be deleted: it is left (a small leak
			// instead of a crash)
			m_presenter.release();
			loadButton->setVisible(true);
			repaint();
		}
		return;
	}
	juce::Logger::writeToLog("[SCORE] Loaded " + file.getFileName() + (m_shownStaff > 0 ? " (staff " + String(m_shownStaff) + ")" : String()) +
		" in " + String(Time::getMillisecondCounter() - start) + " ms");

	if (m_presenter)
	{
		PrepareImage();
	}
	ReadLeadMeasure(file);
	UpdateScoreEnd();
	m_shownScore = m_presenter != nullptr ? file : File();

	loadButton->setVisible(m_presenter == nullptr);
	repaint();

	if (m_presenter != nullptr && staff != m_shownStaff)
	{
		ShowStaff(); // (the staff is checked first)
	}
}

// The staff the Parts item asks for: 1 (Right) or 2 (Left) in a piano score in one part
// with two staves, or of the first part of a score for four hands; there Right and Left
// asks for the first part (ScoreStaffFilter::BothStaves). 0: the whole score.
int LomseScoreComponent::WantedStaff() const
{
	if (m_staffKind == ScoreStaffFilter::None)
	{
		return 0;
	}
	switch (m_settings.scorePart)
	{
		case Settings::spRight: return 1;
		case Settings::spLeft: return 2;
		case Settings::spRightAndLeft: return m_staffKind == ScoreStaffFilter::FirstPart ? ScoreStaffFilter::BothStaves : 0;
		default: return 0;
	}
}

// Whether a staff of the score may be shown: it has been drawn by the check process (or
// could not be checked), and it has not failed.
bool LomseScoreComponent::IsStaffReady(const File& file, int staff)
{
	const String key = CheckedScoreKey(file, staff);
	return !m_failedStaves.contains(key) && (m_uncheckedStaves.contains(key) || IsCheckedScore(file, staff));
}

// The Parts item has changed (or a score has been shown): the staff it asks for is shown,
// in place of the score shown. A staff not yet drawn by the check process is checked first
// while the score shown stays (StaffChecked shows it); after a staff that could not be
// drawn, the whole score stays.
void LomseScoreComponent::ShowStaff()
{
	const File file = m_shownScore;
	const int staff = WantedStaff();
	if (file == File() || m_presenter == nullptr || staff == m_shownStaff)
	{
		return;
	}
	const bool failed = staff > 0 && m_failedStaves.contains(CheckedScoreKey(file, staff));
	if (staff == 0 || IsStaffReady(file, staff) || failed)
	{
		if (failed && m_shownStaff == 0)
		{
			return; // (the whole score is shown already)
		}
		ShowScore(file, m_scoreText); // (the staff, or the whole score)
		UpdateTempoLine(true); // (the place played or stopped at stays in view)
		return;
	}
	if (m_staffCheck != nullptr && m_checkedStaff == staff)
	{
		return; // (being checked)
	}
	const int number = m_checkNumber;
	m_checkedStaff = staff;
	m_staffCheck.reset(new ScoreCheck(file,
		[this, number, staff, self = Component::SafePointer<Component>(this)](const File& checked, bool ok,
			const String& reason, const String& details)
		{
			MessageManager::callAsync([=]()
				{
					if (self != nullptr)
					{
						StaffChecked(number, checked, staff, ok, reason, details);
					}
				});
		}, staff));
}

void LomseScoreComponent::StaffChecked(int number, const File& file, int staff, bool ok, const String& reason,
	const String& details)
{
	if (number != m_checkNumber || file != m_shownScore)
	{
		return; // another score has been loaded meanwhile
	}
	if (staff == m_checkedStaff)
	{
		m_staffCheck.reset();
		m_checkedStaff = 0;
	}
	const String key = CheckedScoreKey(file, staff);
	if (!ok)
	{
		// the whole score stays (told once for each staff of a score)
		m_failedStaves.addIfNotAlreadyThere(key);
		juce::Logger::writeToLog("[SCORE] The staff " + String(staff) + " could not be drawn, the whole score is shown: " +
			file.getFullPathName() + ": " + details);
		AlertWindow::showMessageBoxAsync(MessageBoxIconType::WarningIcon, TRANS("Faulty score file"),
			(staff == ScoreStaffFilter::BothStaves ?
				TRANS("Your part of the score could not be shown alone, so the whole score is shown.") :
				TRANS("This staff of the score could not be shown alone, so the whole score is shown.")) + "\n\n" +
			file.getFileName() + "\n" + reason);
	}
	else if (details.isNotEmpty())
	{
		// the check could not be done: the staff is shown unchecked (as ScoreChecked does)
		juce::Logger::writeToLog("[SCORE] The staff " + String(staff) + " could not be checked: " +
			file.getFullPathName() + ": " + details);
		m_uncheckedStaves.addIfNotAlreadyThere(key);
	}
	else
	{
		AddCheckedScore(file, staff);
	}
	ShowStaff(); // (if the Parts item still asks for that staff)
}

void LomseScoreComponent::ScoreChecked(int number, const File& file, bool ok, const String& reason,
	const String& details)
{
	if (number != m_checkNumber)
	{
		return; // another score has been loaded meanwhile
	}
	m_check.reset();
	m_checkedScore = File();
	const String content = m_checkedScoreText;
	m_checkedScoreText = String();
	if (ok)
	{
		if (details.isNotEmpty())
		{
			// the check could not be done (e.g. the check process could not be started):
			// the score is shown as before the check existed
			juce::Logger::writeToLog("[SCORE] The score could not be checked: " + file.getFullPathName() + ": " + details);
		}
		else
		{
			AddCheckedScore(file);
		}
		ShowScore(file, content);
	}
	else
	{
		ReportFaultyScore(file, reason, details);
	}
}

void LomseScoreComponent::ReportFaultyScore(const File& file, const String& reason, const String& details)
{
	Cleanup();
	m_faultyScore = file.getFileName();
	loadButton->setVisible(true);
	repaint();

	juce::Logger::writeToLog("[SCORE] Faulty score file, not loaded: " + file.getFullPathName() + ": " + details);
	AlertWindow::showMessageBoxAsync(MessageBoxIconType::WarningIcon, TRANS("Faulty score file"),
		TRANS("The score could not be shown, so it was not loaded.") + "\n\n" +
		file.getFileName() + "\n" + reason);
}

// The scores that have been checked without a fault are remembered (with their size, date
// and the version of the program) in a file next to the settings, so a score is checked
// only when it is new or has changed.
static File CheckedScoresFile(const Settings& settings)
{
	return settings.GetLastStateFile().getSiblingFile("CheckedScores.txt");
}

String LomseScoreComponent::CheckedScoreKey(const File& file, int staff) const
{
	// the revision of the check: increased when the check does more (2: the playback order)
	// or the score is prepared differently (3: chord symbols moved by their offset), so the
	// scores already checked are checked again
	const int checkRevision = 3;
	// (one staff of a piano score has an entry of its own, see ShowStaff)
	return JUCEApplication::getInstance()->getApplicationVersion() + "/" + String(checkRevision) + "\t" + file.getFullPathName() +
		(staff > 0 ? "#staff" + String(staff) : String()) + "\t" +
		String(file.getSize()) + "\t" + String(file.getLastModificationTime().toMilliseconds());
}

bool LomseScoreComponent::IsCheckedScore(const File& file, int staff)
{
	if (!m_checkedScoresRead)
	{
		m_checkedScoresRead = true;
		CheckedScoresFile(m_settings).readLines(m_checkedScores);
		m_checkedScores.removeEmptyStrings();
	}
	return m_checkedScores.contains(CheckedScoreKey(file, staff));
}

void LomseScoreComponent::AddCheckedScore(const File& file, int staff)
{
	IsCheckedScore(file); // reads the file if not yet read
	const String key = CheckedScoreKey(file, staff);
	const String prefix = key.upToLastOccurrenceOf("\t", false, false).upToLastOccurrenceOf("\t", false, false) + "\t";
	for (int i = m_checkedScores.size() - 1; i >= 0; i--)
	{
		// an earlier state of the same file
		if (m_checkedScores[i].startsWith(prefix))
		{
			m_checkedScores.remove(i);
		}
	}
	m_checkedScores.add(key);
	const int MaxCheckedScores = 1000;
	if (m_checkedScores.size() > MaxCheckedScores)
	{
		m_checkedScores.removeRange(0, m_checkedScores.size() - MaxCheckedScores);
	}
	CheckedScoresFile(m_settings).replaceWithText(m_checkedScores.joinIntoString("\n") + "\n");
}

bool LomseScoreComponent::keyPressed(const KeyPress& key)
{
	const juce::Point<float> centre = getLocalBounds().getCentre().toFloat();
	switch (ScoreZoom::KeyOf(key))
	{
		case ScoreZoom::Key::zoomIn:
			ZoomBy(1, centre);
			return true;
		case ScoreZoom::Key::zoomOut:
			ZoomBy(-1, centre);
			return true;
		case ScoreZoom::Key::reset:
			SetPendingZoom(100, centre);
			return true;
		case ScoreZoom::Key::none:
			break;
	}
	// the navigation keys, as in the PDF view (a key not used there comes here, to its parent)
	if (pdfView->isVisible() || !m_presenter || !m_image)
	{
		return false;
	}
	SpInteractor interactor = m_presenter->get_interactor(0).lock();
	Pixels x = 0, y = 0;
	interactor->get_viewport(&x, &y);
	const int page = roundToInt(float(m_image->getHeight()) * 0.9f);
	const int line = roundToInt(60.0f * m_scale); // a notch of the mouse wheel
	if (key == KeyPress::pageDownKey || key == KeyPress::rightKey)
	{
		SetViewport(int(y) + page);
		ScrolledByHand();
		return true;
	}
	if (key == KeyPress::pageUpKey || key == KeyPress::leftKey)
	{
		SetViewport(int(y) - page);
		ScrolledByHand();
		return true;
	}
	if (key == KeyPress::downKey || key == KeyPress::upKey)
	{
		SetViewport(int(y) + (key == KeyPress::downKey ? line : -line));
		ScrolledByHand();
		return true;
	}
	if (key == KeyPress::homeKey)
	{
		SetViewport(0);
		ScrolledByHand();
		return true;
	}
	if (key == KeyPress::endKey)
	{
		SetViewport(std::numeric_limits<int>::max() / 2); // limited to the end of the score
		ScrolledByHand();
		return true;
	}
	return false;
}

bool LomseScoreComponent::HandleKey(const KeyPress& key)
{
	if (!isVisible())
	{
		return false;
	}
	return pdfView->isVisible() ? pdfView->keyPressed(key) : keyPressed(key);
}

// Zooms in (+) or out (-) by steps of ScoreZoom::Step, from the zoom shown (it can be between
// the steps after a pinch).
void LomseScoreComponent::ZoomBy(int steps, juce::Point<float> anchor)
{
	if (steps == 0)
	{
		return;
	}
	const int current = m_pendingZoom > 0 ? m_pendingZoom : m_zoom;
	const int zoom = steps > 0 ? (current / ScoreZoom::Step + steps) * ScoreZoom::Step :
		((current + ScoreZoom::Step - 1) / ScoreZoom::Step + steps) * ScoreZoom::Step;
	SetPendingZoom(zoom, anchor);
}

void LomseScoreComponent::SetPendingZoom(int zoom, juce::Point<float> anchor)
{
	zoom = jlimit(MinZoom, MaxZoom, zoom);
	m_zoomIndicator.Show(zoom);
	if (zoom == (m_pendingZoom > 0 ? m_pendingZoom : m_zoom))
	{
		return;
	}
	m_pendingZoom = zoom;
	m_zoomAnchor = anchor;
	m_zoomPreview = float(zoom) / float(m_zoom);
	repaint();
	m_zoomTimer.startTimer(200);
}

// Lays out the score for the new zoom. The place of the score under the anchor stays about
// where it was: the scroll position keeps its proportion in the height of the score.
void LomseScoreComponent::ApplyPendingZoom()
{
	const int zoom = m_pendingZoom;
	m_pendingZoom = 0;
	m_zoomPreview = 1.0f;
	if (zoom <= 0 || zoom == m_zoom)
	{
		repaint();
		return;
	}
	m_settings.scoreZoomMusicXml = zoom;
	m_settings.Save();
	if (!m_presenter || !m_image || getHeight() <= 0)
	{
		m_zoom = zoom;
		repaint();
		return;
	}
	m_zoom = zoom;
	RelayoutKeepingPlace(m_zoomAnchor.y * float(m_image->getHeight()) / float(getHeight()));
	ScrolledByHand();
	repaint();
}

// Lays out the score again (for a new zoom or spacing). The place of the score at anchorY
// (in image pixels from the top of the view) stays about where it was: the scroll position
// keeps its proportion in the height of the score.
void LomseScoreComponent::RelayoutKeepingPlace(float anchorY)
{
	SpInteractor interactor = m_presenter->get_interactor(0).lock();
	Pixels x = 0, y = 0;
	interactor->get_viewport(&x, &y);
	const int oldBottom = ScoreBottom();

	PrepareImage();

	const int newBottom = ScoreBottom();
	if (m_presenter && m_image && oldBottom > 0 && newBottom > 0)
	{
		SetViewport(int((float(y) + anchorY) * float(newBottom) / float(oldBottom) - anchorY));
		interactor->redraw_bitmap();
	}
}

// The horizontal spacing of the notes, for Lomse: the optimum force of the proportional
// spacing (Render.SpacingFopt, 1.4 by default). The larger it is, the more room the notes
// get, and the fewer measures fit in a system; the size of the notes does not change (as
// it does with the zoom).
void LomseScoreComponent::ApplySpacing()
{
	ImoScore* score = GetScore();
	ImoOptionInfo* option = score != nullptr ? score->get_option("Render.SpacingFopt") : nullptr;
	if (option != nullptr)
	{
		option->set_float_value(float(jlimit(MinSpacing, MaxSpacing, m_settings.scoreSpacing)) / 10.0f);
	}
}

// Sets the spacing and lays out the score again (save: it is remembered).
void LomseScoreComponent::SetSpacing(int tenths, bool save)
{
	tenths = jlimit(MinSpacing, MaxSpacing, tenths);
	const bool changed = tenths != m_settings.scoreSpacing;
	m_settings.scoreSpacing = tenths;
	if (save)
	{
		m_settings.Save();
	}
	if (!changed || !m_presenter || !m_image || getHeight() <= 0)
	{
		return;
	}
	ApplySpacing();
	RelayoutKeepingPlace(float(m_image->getHeight()) * 0.5f);
	repaint();
}

// A spacing in words, e.g. "1.7" ("1,7" in Hungarian).
String LomseScoreComponent::SpacingText(int tenths) const
{
	const String separator = m_settings.GetEffectiveLanguage() == "hu" ? "," : ".";
	return String(tenths / 10) + separator + String(tenths % 10);
}

// The window for a spacing of one's own: the value can be typed (with a comma or a point)
// or stepped by tenths with the -/+ buttons; the score is laid out again at once. OK keeps
// it, Cancel brings back the spacing it had before.
class LomseScoreComponent::CustomSpacing : public Component
{
public:
	CustomSpacing(LomseScoreComponent& owner) : m_owner(owner), m_value(owner.m_settings.scoreSpacing)
	{
		m_label.setText(TRANS("Spacing"), dontSendNotification);
		addAndMakeVisible(m_label);
		m_minus.setButtonText(String(CharPointer_UTF8("\xe2\x88\x92")));
		m_minus.onClick = [this] { Step(-1); };
		addAndMakeVisible(m_minus);
		m_plus.setButtonText("+");
		m_plus.onClick = [this] { Step(1); };
		addAndMakeVisible(m_plus);
		m_editor.setJustification(Justification::centred);
		m_editor.setInputRestrictions(3, "0123456789.,");
		m_editor.setText(m_owner.SpacingText(m_value), false);
		m_editor.onTextChange = [this] { Typed(); };
		m_editor.onReturnKey = [this]
			{
				if (AlertWindow* window = findParentComponentOfClass<AlertWindow>())
				{
					window->exitModalState(1);
				}
			};
		addAndMakeVisible(m_editor);
		m_hint.setText(TRANS("between MIN and MAX, in tenths").replace("MIN", m_owner.SpacingText(MinSpacing))
			.replace("MAX", m_owner.SpacingText(MaxSpacing)), dontSendNotification);
		m_hint.setColour(Label::textColourId, m_hint.findColour(Label::textColourId).withMultipliedAlpha(0.7f));
		addAndMakeVisible(m_hint);
		setSize(260, 62);
	}

	int GetValue() const { return m_value; }

	void resized() override
	{
		const int rowHeight = 28;
		m_label.setBounds(0, 0, 70, rowHeight);
		m_minus.setBounds(m_label.getRight() + 4, 0, rowHeight, rowHeight);
		m_editor.setBounds(m_minus.getRight() + 4, 0, 56, rowHeight);
		m_plus.setBounds(m_editor.getRight() + 4, 0, rowHeight, rowHeight);
		m_hint.setBounds(m_label.getRight(), rowHeight + 6, getWidth() - m_label.getRight(), 24);
	}

private:
	LomseScoreComponent& m_owner;
	int m_value;
	Label m_label;
	TextButton m_minus;
	TextButton m_plus;
	TextEditor m_editor;
	Label m_hint;

	void Step(int direction)
	{
		Set(jlimit(MinSpacing, MaxSpacing, m_value + direction));
		m_editor.setText(m_owner.SpacingText(m_value), false);
	}

	// a value typed: used when it is a number within the limits (rounded to tenths)
	void Typed()
	{
		const String text = m_editor.getText().replaceCharacter(',', '.').trim();
		if (!text.containsAnyOf("0123456789"))
		{
			return;
		}
		const int tenths = roundToInt(text.getDoubleValue() * 10.0);
		if (tenths >= MinSpacing && tenths <= MaxSpacing)
		{
			Set(tenths);
		}
	}

	void Set(int tenths)
	{
		m_value = tenths;
		m_owner.SetSpacing(tenths, false);
	}
};

void LomseScoreComponent::ShowCustomSpacing()
{
	const int before = m_settings.scoreSpacing;
	auto* content = new CustomSpacing(*this);
	auto* window = new AlertWindow(TRANS("Custom Spacing"), String(), MessageBoxIconType::NoIcon);
	window->addCustomComponent(content);
	window->addButton(TRANS("OK"), 1, KeyPress(KeyPress::returnKey));
	window->addButton(TRANS("Cancel"), 0, KeyPress(KeyPress::escapeKey));
	window->enterModalState(true, ModalCallbackFunction::create(
		[this, self = Component::SafePointer<Component>(this), content, before](int result)
		{
			const int value = content->GetValue();
			delete content; // (not owned by the window)
			if (self == nullptr)
			{
				return;
			}
			SetSpacing(result == 1 ? value : before, true);
		}), true);
}


void LomseScoreComponent::ShowMenu()
{
	// the format of the score (if the song has both) and the settings of the score shown:
	// for a MusicXML score its parts, instrument names and MIDI channels, for a PDF score
	// the number of pages side by side
	const bool showingPdf = pdfView->isVisible();
	const bool hasMusicXml = m_presenter != nullptr || FindMusicXmlScore() != File();
	const bool hasPdf = PdfDocument::IsAvailable() && FindPdfScore().existsAsFile();
	const bool pdfChosen = showingPdf || (m_presenter == nullptr && m_settings.scoreFormat == Settings::sfPdf);

	PopupMenu menu;
	menu.addSectionHeader(TRANS("SCORE"));
	menu.addItem(1, TRANS("Load Score"));
	menu.addSeparator();

	PopupMenu formatMenu;
	formatMenu.addItem(401, TRANS("MusicXML score"), hasMusicXml, !pdfChosen);
	formatMenu.addItem(402, TRANS("PDF score"), hasPdf, pdfChosen);
	menu.addSubMenu(TRANS("Format"), formatMenu);
	if (showingPdf)
	{
		menu.addSubMenu(TRANS("Zoom"), ScoreZoom::Menu(pdfView->GetZoom(), 601, pdfView->CanZoomIn(), pdfView->CanZoomOut()));
	}
	else
	{
		const int zoom = m_pendingZoom > 0 ? m_pendingZoom : m_zoom;
		menu.addSubMenu(TRANS("Zoom"), ScoreZoom::Menu(zoom, 601, zoom < MaxZoom, zoom > MinZoom));

		// the horizontal spacing of the notes: four steps, or a value of one's own
		const int spacing = m_settings.scoreSpacing;
		const int steps[] = { 14, 18, 22, 26 };
		const char* names[] = { "Tight", "Normal", "Wide", "Very Wide" };
		PopupMenu spacingMenu;
		bool custom = true;
		for (int i = 0; i < 4; i++)
		{
			spacingMenu.addItem(801 + i, TRANS(names[i]) + " (" + SpacingText(steps[i]) + ")", true, spacing == steps[i]);
			custom = custom && spacing != steps[i];
		}
		spacingMenu.addSeparator();
		spacingMenu.addItem(805, custom ? TRANS("Custom") + " (" + SpacingText(spacing) + ")" : TRANS("Custom"), true, custom);
		menu.addSubMenu(TRANS("Spacing"), spacingMenu);
	}

	if (showingPdf)
	{
		PopupMenu pagesMenu;
		pagesMenu.addItem(501, TRANS("One page"), true, m_settings.pdfPages == 1);
		pagesMenu.addItem(502, TRANS("Two pages side by side"), true, m_settings.pdfPages == 2);
		menu.addSubMenu(TRANS("Pages"), pagesMenu);

		menu.addSeparator();
		menu.addItem(701, TRANS("Check Score"));
	}
	else
	{
		PopupMenu partsMenu;
		partsMenu.addItem(300 + Settings::spRight, TRANS("Right"), true, m_settings.scorePart == Settings::spRight);
		partsMenu.addItem(300 + Settings::spLeft, TRANS("Left"), true, m_settings.scorePart == Settings::spLeft);
		partsMenu.addItem(300 + Settings::spRightAndLeft, TRANS("Right and Left"), true, m_settings.scorePart == Settings::spRightAndLeft);
		partsMenu.addItem(300 + Settings::spAll, TRANS("All"), true, m_settings.scorePart == Settings::spAll);
		menu.addSubMenu(TRANS("Score Parts"), partsMenu);

		PopupMenu namesMenu;
		namesMenu.addItem(100 + Settings::siHidden, TRANS("Hidden"), true, m_settings.scoreInstrumentNames == Settings::siHidden);
		namesMenu.addItem(100 + Settings::siShort, TRANS("Short"), true, m_settings.scoreInstrumentNames == Settings::siShort);
		namesMenu.addItem(100 + Settings::siMixed, TRANS("Mixed"), true, m_settings.scoreInstrumentNames == Settings::siMixed);
		namesMenu.addItem(100 + Settings::siFull, TRANS("Full"), true, m_settings.scoreInstrumentNames == Settings::siFull);
		menu.addSubMenu(TRANS("Instrument Names"), namesMenu);

		menu.addSeparator();
		menu.addItem(201, TRANS("Show MIDI Channels"), true, m_settings.scoreShowMidiChannel);
		menu.addItem(701, TRANS("Check Score"), m_presenter != nullptr);
	}

	GuiHelper::ShowMenuAsync(menu, menuButton.get(),
		[this, self = Component::SafePointer<Component>(this)](int result)
		{
			if (self == nullptr) return; // deleted meanwhile
			const int group = result / 100;

			if (result == 1)
			{
				ChooseScoreFile();
			}
			else if (result == 701)
			{
				CheckScore();
			}
			else if (result >= 801 && result <= 804)
			{
				const int steps[] = { 14, 18, 22, 26 };
				SetSpacing(steps[result - 801], true);
			}
			else if (result == 805)
			{
				ShowCustomSpacing();
			}
			else if (group == 1)
			{
				m_settings.scoreInstrumentNames = Settings::ScoreInstrumentNames(result - 100);
			}
			else if (group == 2)
			{
				m_settings.scoreShowMidiChannel = !m_settings.scoreShowMidiChannel;
			}
			else if (group == 3)
			{
				m_settings.scorePart = Settings::ScorePart(result - 300);
			}
			else if (group == 4)
			{
				// the other format: the score of the song is shown again in it
				m_settings.scoreFormat = result == 402 ? Settings::sfPdf : Settings::sfMusicXml;
				m_settings.Save();
				LoadSong();
				return;
			}
			else if (group == 5)
			{
				m_settings.pdfPages = result == 501 ? 1 : 2;
			}
			else if (group == 6)
			{
				const juce::Point<float> centre = getLocalBounds().getCentre().toFloat();
				if (pdfView->isVisible())
				{
					if (result == 603) pdfView->ResetZoom();
					else pdfView->ZoomBy(result == 601 ? 1 : -1, centre);
				}
				else
				{
					if (result == 603) SetPendingZoom(100, centre);
					else ZoomBy(result == 601 ? 1 : -1, centre);
				}
				return;
			}

			if (group == 1 || group == 2 || group == 3 || group == 5)
			{
				m_settings.Save();
			}
		});
}

void LomseScoreComponent::UpdateInstruments(bool force)
{
	if (m_presenter && (force ||
		m_rightChannel != m_pianoController.GetPartChannel(PianoController::paRight) ||
		m_leftChannel != m_pianoController.GetPartChannel(PianoController::paLeft)))
	{
		m_rightChannel = m_pianoController.GetPartChannel(PianoController::paRight);
		m_leftChannel = m_pianoController.GetPartChannel(PianoController::paLeft);

		try
		{
			ConfigureInstruments();
			PrepareImage();
		}
		catch (const std::exception& e)
		{
			// shown in the window instead of the score (see paint)
			m_image.reset();
			m_error = e.what();
			juce::Logger::writeToLog("[SCORE] Configuring the parts failed: " + m_error);
		}
		catch (...)
		{
			m_image.reset();
			m_error = "unknown error";
			juce::Logger::writeToLog("[SCORE] Configuring the parts failed: " + m_error);
		}
		repaint();
	}
}

void LomseScoreComponent::PrepareInstruments()
{
	m_instrNames.clear();
	m_instrAbbrevs.clear();
	m_instruments.clear();
	m_instrgroups.clear();

	ImoDocument* imoDoc = m_presenter->get_document_raw_ptr()->get_im_root();
	ImoScore* score = dynamic_cast<ImoScore*>(imoDoc->get_content_item(0));
	if (!score) return;

	m_scoreId = score->get_id();
	while (score->get_num_instruments() > 0)
	{
		ImoInstrument* instr = score->get_instrument(0);

		m_instruments.push_back(instr);
		m_instrNames.push_back(instr->get_name().text);
		m_instrAbbrevs.push_back(instr->get_abbrev().text);

		//show measure numbers
		instr->set_measures_numbering(ImoInstrument::k_system);

		// hide instrument
		score->get_instruments()->remove_child(instr);
	}

	while (score->get_instrument_groups() &&
		score->get_instrument_groups()->get_num_items() > 0)
	{
		ImoInstrGroup* group = (ImoInstrGroup*)score->get_instrument_groups()->get_child(0);
		m_instrgroups.push_back(group);
		score->get_instrument_groups()->remove_child(group);
	}

	score->end_of_changes();
}

void LomseScoreComponent::ConfigureInstruments()
{
	m_scoreInstrumentNames = m_settings.scoreInstrumentNames;
	m_scorePart = m_settings.scorePart;
	m_scoreShowMidiChannel = m_settings.scoreShowMidiChannel;

	ImoDocument* imoDoc = m_presenter->get_document_raw_ptr()->get_im_root();
	ImoScore* score = dynamic_cast<ImoScore*>(imoDoc->get_content_item(0));
	if (!score) return;

	// hide all instruments
	while (score->get_num_instruments() > 0)
	{
		ImoInstrument* instr = score->get_instrument(0);
		score->get_instruments()->remove_child(instr);
	}

	// hide all groups
	while (score->get_instrument_groups() &&
		score->get_instrument_groups()->get_num_items() > 0)
	{
		ImoInstrGroup* group = (ImoInstrGroup*)score->get_instrument_groups()->get_child(0);
		score->get_instrument_groups()->remove_child(group);
	}

	int num = 0;
	for (ImoInstrument* instr : m_instruments)
	{
		//hide instrument names if necessary or restore names if were previously hidden
		switch (m_settings.scoreInstrumentNames)
		{
			case Settings::siHidden:
				instr->set_name("");
				instr->set_abbrev("");
				break;
			case Settings::siShort:
				instr->set_name(m_instrAbbrevs[num]);
				instr->set_abbrev(m_instrAbbrevs[num]);
				break;
			case Settings::siMixed:
				instr->set_name(m_instrNames[num]);
				instr->set_abbrev(m_instrAbbrevs[num]);
				break;
			case Settings::siFull:
				instr->set_name(m_instrNames[num]);
				instr->set_abbrev(m_instrNames[num]);
				break;
		}

		// add midi-channel(s) to instrument name
		int midiChannel = MidiChannelOfInstrument(instr);
		if (midiChannel > 0 && m_settings.scoreShowMidiChannel)
		{
			instr->set_name((String("#") + String(midiChannel) + " " + String(instr->get_name().text)).toStdString());
			instr->set_abbrev((String("#") + String(midiChannel) + " " + String(instr->get_abbrev().text)).toStdString());
		}

		num++;
	}

	int rightChannel = m_pianoController.GetPartChannel(PianoController::paRight) - PianoController::chMidi0;
	int leftChannel = m_pianoController.GetPartChannel(PianoController::paLeft) - PianoController::chMidi0;

	// An instrument must not be added twice: Lomse does not unlink a node that is already
	// in the list, so the list of the instruments would loop on itself (and Lomse would
	// freeze counting them). This could happen when both hands have the same channel, or
	// when both are "none" (0) and an instrument has no MIDI channel (also 0): a hand set
	// to "none" therefore matches no instrument.
	std::vector<ImoInstrument*> added;
	auto addHand = [&](int handChannel, bool shown)
	{
		if (!shown || handChannel <= 0)
		{
			return;
		}
		for (ImoInstrument* instr : m_instruments)
		{
			if (MidiChannelOfInstrument(instr) == handChannel &&
				std::find(added.begin(), added.end(), instr) == added.end())
			{
				score->add_instrument(instr);
				added.push_back(instr);
			}
		}
	};

	// add right hand part to score
	addHand(rightChannel, m_settings.scorePart == Settings::spRight || m_settings.scorePart == Settings::spRightAndLeft);

	// add left hand part to score
	addHand(leftChannel, m_settings.scorePart == Settings::spLeft || m_settings.scorePart == Settings::spRightAndLeft);

	// add other parts to score
	for (ImoInstrument* instr : m_instruments)
	{
		if (m_settings.scorePart == Settings::spAll ||
			// add at least one instrument
			score->get_num_instruments() == 0)
		{
			score->add_instrument(instr);
		}
	}

	// add groups for added instruments
	for (ImoInstrGroup* group : m_instrgroups)
	{
		for (int i = 0; i < score->get_num_instruments(); i++)
		{
			ImoInstrument* instr = score->get_instrument(i);
			if (group->get_first_instrument() == instr)
			{
				score->add_instruments_group(group);
				break;
			}
		}
	}

	score->end_of_changes();
}

int LomseScoreComponent::MidiChannelOfInstrument(ImoInstrument* instr)
{
	int midiChannel = instr->get_num_sounds() > 0 && instr->get_sound_info(0)->get_midi_info() ?
		instr->get_sound_info(0)->get_midi_info()->get_midi_channel() + 1 : 0;

	return midiChannel;
}

void LomseScoreComponent::Cleanup()
{
	if (!m_presenter) return;

	ImoDocument* imoDoc = m_presenter->get_document_raw_ptr()->get_im_root();
	ImoScore* score = dynamic_cast<ImoScore*>(imoDoc->get_content_item(0));
	if (score)
	{
		// move all instruments back to score to ensure they are deleted with the score
		while (score->get_num_instruments() > 0)
		{
			score->get_instruments()->remove_child(score->get_instrument(0));
		}
		for (ImoInstrument* instr : m_instruments)
		{
			score->add_instrument(instr);
		}
	}

	m_presenter = nullptr; // this destroys the score object (and the A–B marks of its view)
	loopStartMark = nullptr;
	loopEndMark = nullptr;
}

void LomseScoreComponent::ApplySettings()
{
	pdfView->SetMaxPages(m_settings.pdfPages);
	if (m_scoreInstrumentNames != m_settings.scoreInstrumentNames ||
		m_scorePart != m_settings.scorePart ||
		m_scoreShowMidiChannel != m_settings.scoreShowMidiChannel)
	{
		UpdateInstruments(true);
		ShowStaff(); // (one staff of a piano score in one part)
	}
}

#endif
