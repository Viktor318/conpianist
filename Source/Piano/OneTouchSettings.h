/*
 *  This file is part of ConPianist. See <https://github.com/Viktor318/conpianist>.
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

#pragma once

#include "../JuceLibraryCode/JuceHeader.h"
#include "PianoController.h"

#include <set>

// The own One Touch Settings (OTS) of the styles: up to eight voice settings for each
// style, recalled with one press, as on Yamaha arranger keyboards. A setting holds the
// voice, the on / off state, the volume, the octave, the pan and the reverb of the Main,
// Layer and Left parts (not the split point, nor the tempo or the volume of the
// accompaniment). Before a recall that changes a voice or an octave, the notes of the
// keyboard parts are silenced (PianoController::SilenceKeyboardParts).
//
// The settings of a style are kept in a file of their own in the data folder of the
// program: OTS/<category>/<subcategory>/<style name>.ots (XML). The file is deleted when
// all eight places are empty.
//
// Only one setting is active at a time: the one recalled or stored last, while the
// style is on the piano. It is "modified" while the voices of the piano differ from it.
//
// The factory settings: the four OTS of the style files of Yamaha arranger keyboards, read
// by FactoryOts into OTS/Yamaha/<category>/<subcategory>/<style name>.ots (the same
// format). One of them or an own setting is active. A factory setting changed while it
// is active is "modified": the changed version is kept (and recalled, also by OTS Link)
// until another style is loaded, unless it is discarded, or saved into the factory file
// (the original is lost then; importing the style files again brings it back). A factory
// setting may have versions: the same OTS as other instruments have it (see Variant); the
// one chosen is used, its choice is kept for each style and OTS. With
// OTS Link on, the factory setting of the Main section (A-D: 1-4) is recalled when the
// style or its Main section changes (not while PianoController suspends it, e.g. while a
// registration memory is loaded), and when the style becomes known: at the start of the
// program (after the state of the last start has been restored) and when the piano is
// connected again.
//
// Used on the message thread only. The listeners are told of every change of the
// shown state (synchronously).
class OneTouchSettings : public ChangeBroadcaster, private Timer
{
public:
	static const int NumSettings = 8;
	static const int NumFactorySettings = 4;
	static const int NumParts = 3; // Main, Layer, Left
	static const PianoController::Channel PartChannels[NumParts];
	static const char* const PartNames[NumParts];

	struct Part
	{
		String voice;   // preset path of the voice; empty: the voice is not changed
		bool active = true;
		bool activeSet = true;  // false: the on / off state is not changed
		int volume = PianoController::DefaultVolume;
		int octave = PianoController::DefaultOctave;
		bool valuesSet = true;  // false: the volume and the octave are not changed
		int pan = PianoController::DefaultPan;       // -64..+63
		int reverb = PianoController::DefaultReverb; // 0..127
		bool effectsSet = true; // false: the pan and the reverb are not changed
		// the chorus: of the style files (and of the factory settings read from them), or as
		// it was when an own setting was stored. Set at a recall when the second MIDI port of
		// the piano is open (see PianoController::SetKeyboardPartChorus). The piano reports
		// it only when asked, over USB (PianoController::GetChorus): where it is known, it is
		// stored with a setting and compared like the other values (see Matches); the
		// versions of a factory setting are not told apart by it.
		int chorus = 0;         // 0..127
		bool chorusSet = false; // false: the chorus is not changed (it is as the voice sets it)
		bool operator==(const Part& other) const;
	};

	struct Setting
	{
		bool used = false;
		Part parts[NumParts];
	};

	// A version of a factory setting: as the style files of one or more instruments have
	// it (the folders of FactoryOts::Sources whose files give the same values).
	struct Variant
	{
		Setting setting;
		StringArray sources;
	};

	// folder: the OTS folder in the data folder of the program
	OneTouchSettings(const File& folder, PianoController& pianoController);
	~OneTouchSettings() override;

	// Creates the OTS folder and in it the folders of the categories and subcategories of
	// the styles of the program (the place of their files), if they do not exist yet.
	// Called when the program starts.
	static void CreateFolders(const File& folder);

	// Follows the style of the piano: when it changes, the settings of the new style are
	// loaded and no setting is active. Called on every change of the piano that may
	// matter (the style, the voices of the keyboard parts, the connection).
	void Update();

	const String& GetStyle() const { return m_style; }
	bool IsUsed(int index) const;
	const Setting& Get(int index) const { return m_settings[index]; }
	int GetActive() const { return m_active; }
	bool IsModified() const { return m_active >= 0 && m_modified; }
	// whether a style (its preset path) has own settings, for the icon in the style lists
	bool HasSettings(const String& stylePath) const;
	// the same for the factory settings
	bool HasFactorySettings(const String& stylePath) const;

	// The factory settings of the style of the piano.
	bool IsFactoryUsed(int index) const;
	// the factory setting as it is used: its changed version if it is modified
	const Setting& GetFactory(int index) const;
	int GetFactoryActive() const { return m_factoryActive; }
	bool HasAnyFactory() const;
	// The factory setting (its changed version, if modified) to the piano (it becomes the
	// active one).
	void RecallFactory(int index);
	// A factory setting has a changed version (not saved).
	bool IsFactoryModified(int index) const;
	bool IsActiveFactoryModified() const { return IsFactoryModified(m_factoryActive); }
	// The active factory setting: its changed version is written into the factory file
	// (Save; the original is lost), or dropped and the original goes to the piano (Discard).
	void SaveActiveFactory();
	void DiscardActiveFactory();
	// The four factory settings (their changed versions, if modified) into the own places
	// first..first + 3 (an empty factory setting leaves its place as it is).
	void CopyFactory(int first);
	String DescribeFactory(int index) const;
	// The value the active setting gives a part (a factory setting: its original value),
	// for a double click on the slider; the default value if no setting is active or it
	// does not set the value.
	// (The chorus: the value of the setting if it has one, else the chorus the voice came
	// with, see PianoController::GetVoiceChorus.)
	enum class Value { volume, pan, reverb, chorus };
	int StoredValue(PianoController::Channel ch, Value which) const;
	// OTS Link: see above. Turned on, it recalls the factory setting of the Main section
	// playing at once (like on the Yamaha instruments).
	void SetLink(bool link);
	bool GetLink() const { return m_link; }
	// The versions of a factory setting of the style of the piano (index 0..3); the first
	// one is the default (the one of the analysis of the style files). With one version
	// there is nothing to choose.
	int GetFactoryVariantCount(int index) const;
	const Variant& GetFactoryVariant(int index, int variant) const;
	int GetFactoryVariantSelected(int index) const;
	// Another version of a factory setting is used (and remembered for the style): its
	// changed version (not saved) is dropped; if it is active, the new version goes to the
	// piano.
	void SelectFactoryVariant(int index, int variant);
	// Two settings are the same version: every value the settings set is the same (the
	// chorus does not count: see Part).
	static bool SameVariant(const Setting& a, const Setting& b);

	// The factory settings were read again (FactoryOts): they are loaded anew.
	void ReloadFactory();
	const File& GetFactoryFolder() const { return m_factoryFolder; }

	// The file of the settings of a style in a folder of settings, and its reading and
	// writing (also used by FactoryOts). Write deletes the file if no place is used.
	static File FileIn(const File& folder, const String& stylePath);
	// Factory settings (variants given: an array of count): the versions of each setting
	// too. In the file the element of the setting holds the default version (the one used by
	// earlier versions of the program), the other versions follow it in elements of their
	// own. Reading a file without versions gives each setting as its only version; writing
	// with versions takes the versions (their first one as the setting) where there are any.
	static bool ReadFile(const File& file, const String& stylePath, Setting* settings, int count,
		std::vector<Variant>* variants = nullptr);
	static bool WriteFile(const File& file, const String& stylePath, const Setting* settings, int count,
		const std::vector<Variant>* variants = nullptr);

	// The voice settings of the piano into a place (it becomes the active one).
	void Store(int index);
	// The setting of a place to the piano (it becomes the active one). Nothing happens
	// if the place is empty.
	void Recall(int index);
	void Delete(int index);
	// The active setting: its place gets the voice settings of the piano (Save), or the
	// piano gets its stored values again (Discard).
	void SaveActive();
	void DiscardActive();

	// The file of the settings of a style.
	File FileOf(const String& stylePath) const;
	// A short description of a place for its tooltip: the voices of its parts.
	String Describe(int index) const;
	static String DescribeSetting(const Setting& setting);

private:
	File m_folder;
	PianoController& m_pianoController;
	String m_style; // preset path of the style whose settings are loaded
	Setting m_settings[NumSettings];
	int m_active = -1;
	bool m_modified = false;
	// after a recall the piano reports the new values one by one: until then (or for
	// at most this long) the setting is not taken for modified
	static const int RecallSettleMs = 2000;
	uint32 m_recallTime = 0;
	bool m_recallPending = false;
	std::set<String> m_stylesWithSettings; // preset paths
	File m_factoryFolder;
	Setting m_factory[NumFactorySettings];
	Setting m_factoryChanged[NumFactorySettings]; // the changed versions (used: modified)
	std::vector<Variant> m_factoryVariants[NumFactorySettings]; // the versions (m_factory: the one chosen)
	int m_factorySelected[NumFactorySettings] = {};
	// the versions chosen: "<style>|<number>" -> the first instrument of the version
	// (kept in a file of the OTS folder, so importing the factory settings again keeps them)
	std::map<String, String> m_variantChoices;
	File VariantChoicesFile() const;
	void LoadVariantChoices();
	void SaveVariantChoices() const;
	// logs the values of the parts the piano has not taken at a recall
	void LogNotTaken(int index, const Setting& target);
	int m_factoryActive = -1;
	std::set<String> m_stylesWithFactory; // preset paths
	bool m_link = true;
	int m_main = -1; // the Main section of the piano (0..3: A..D), -1 if none
	// the style has become known (start, connection): OTS Link recalls the factory setting
	// of the Main section as soon as it can (see Update)
	bool m_linkOnConnect = false;
	int CurrentMain() const;
	void LoadFactory();
	void ScanFactoryFolder();

	Setting Capture() const;
	// A setting with the values of the piano in place of the ones it sets (not the ones
	// it leaves unchanged).
	Setting Follow(const Setting& setting) const;
	static bool Same(const Setting& a, const Setting& b);
	void UpdateFactoryModified();
	bool Matches(const Setting& setting) const;
	void Apply(const Setting& setting);
	// The chorus of the parts goes to the piano after their voices: the piano sets the
	// chorus of a part itself when it takes a new voice, and the voice goes over another
	// connection (its order with the chorus is not kept). A part whose voice does not
	// change gets its chorus at once; the others this long after the voices were sent.
	static const int ChorusAfterVoiceMs = 400;
	struct DelayedCall : private Timer
	{
		std::function<void()> call;
		void Start(int milliseconds) { startTimer(milliseconds); }
		void Stop() { stopTimer(); }
		void timerCallback() override { stopTimer(); if (call) call(); }
	};
	DelayedCall m_chorusTimer;
	int m_chorusPending[NumParts] = {-1, -1, -1}; // the chorus to send (-1: none)
	void SendChorus(int partIndex, int chorus);
	void SendPendingChorus();
	void Load();
	void Save();
	void ScanFolder();
	void Changed();
	void timerCallback() override;
	static String VoicePath(const String& voice); // the preset path, if the voice is known
};
