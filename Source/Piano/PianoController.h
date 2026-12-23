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

#pragma once

#include "../JuceLibraryCode/JuceHeader.h"

#include "PianoConnector.h"
#include "PianoMessage.h"
#include "LocalSongPlayer.h"
#include "LiveRecorder.h"

#include "SysExSongDownloader.h"

#include <atomic>
#include <deque>

class SysExSongUploader;

class PianoController : public PianoConnector::Listener
{
public:
	struct Position
	{
		int measure;
		int beat;
		bool operator==(const Position& rhs) const { return rhs.measure == measure && rhs.beat == beat; }
	};

	struct Loop
	{
		Position begin;
		Position end;
	};

	enum Channel
	{
		chNone = -1,
		chMain = 0x00,
		chLayer = 0x01,
		chLeft = 0x02,
		chMidi0 = 0x0f,
		chMidi1 = 0x10,
		chMidi2, chMidi3, chMidi4, chMidi5, chMidi6, chMidi7, chMidi8,
		chMidi9, chMidi10, chMidi11, chMidi12, chMidi13, chMidi14, chMidi15,
		chMidi16 = 0x1F,
		chStylePart1 = 0x20, // the parts of the accompaniment: 0x20..0x27 (MIDI channel 9..16)
		chMic = 0x40,
		chAuxIn = 0x41,
		chWave = 0x44,
		chMidiMaster = 0x50,
		chStyle = 0x51,
	};

	static const std::vector<Channel> AllChannels;
	static const std::vector<Channel> MidiChannels;

	struct ChannelInfo
	{
		bool enabled = false; // channel is present in current song; only for Midi1..Midi16
		bool active = false; // channel is active for playback
		int volume = DefaultVolume; // 0..127
		int pan = DefaultPan; // 0..127
		int reverb = DefaultReverb; // 0..127
		int octave = DefaultOctave; // -2..+2
		String voice;
		// a voice sent to the piano (SetVoice) and not reported back yet; empty: none
		String requestedVoice;
	};

	enum Part
	{
		paRight = 0,
		paLeft = 1,
		paBacking = 2
	};

	enum GuideType
	{
		gtCorrectKey = 0,
		gtAnyKey = 1,
		gtYourTempo = 5
	};

	enum LidPosition
	{
		lpOpen = 0,
		lpHalf = 1,
		lpClose = 2
	};

	enum TouchCurve
	{
		tcSoft2 = 0,
		tcSoft1 = 1,
		tcMedium = 2,
		tcHard1 = 3,
		tcHard2 = 4
	};

	enum Aspect
	{
		apConnection,
		apLocalControl,
		apSongName,
		apSongLoaded,
		apLength,
		apPosition,
		apPlayback,
		apGuide,
		apStreamLights,
		apLoop,
		apTranspose,
		apTempo,
		apReverbEffect,
		apPart,
		apPartAuto,
		apPartChannel,
		apVolume,
		apPan,
		apReverb,
		apOctave,
		apEnable,
		apActive,
		apVoice,
		apSplitPoint,
		apLidPosition,
		apEnvironment,
		apBrightness,
		apTouchCurve,
		apFixedCurve,
		apFixedVelocity,
		apMasterTune,
		apKeyboardTranspose,
		apVrm,
		apDamperResonance,
		apStringResonance,
		apKeyOffSampling,
		apMetronome,
		apPlaybackSource,
		apStyle,
		apChorus, // the chorus of a keyboard part, a part of the accompaniment or a channel of the song: see GetChorus
		apSongAudio // the recorded sound of the song: see IsSongAudioActive, SongHasAudio
	};

	static const int MinVolume = 0;
	static const int MaxVolume = 127;
	static const int DefaultVolume = 100;
	static const int MinTempo = 5;
	static const int MaxTempo = 280;
	static const int DefaultTempo = 120;
	// speed of ConPianist's own player (USB, MIDI device), in percent
	static const int MinSpeed = 10;
	static const int MaxSpeed = 200;
	static const int DefaultSpeed = 100;
	static const int MinTranspose = -12;
	static const int MaxTranspose = +12;
	static const int DefaultTranspose = 0;
	static const int TransposeBase = 0x40;
	// -64 (value 0) is not the far left: the piano takes it as the random pan of XG and
	// plays the part in the middle; the far left is -63 (value 1)
	static const int MinPan = -63;
	static const int MaxPan = +63;
	static const int DefaultPan = 0;
	static const int PanBase = 0x40;
	static const int MinReverb = 0;
	static const int MaxReverb = 127;
	static const int DefaultReverb = 0;
	static const int GenericDefaultReverb = 40; // General MIDI default of CC91
	static const int DefaultReverbEffect = 0x0118; // Recital Hall
	static const int MinOctave = -2;
	static const int MaxOctave = +2;
	static const int DefaultOctave = 0;
	// The default state (Reset) is the one Smart Pianist sets when it is started, read
	// from a CSP-170. The piano itself starts with slightly different values: reverb effect
	// Real Medium Hall (0x0121), environment 10, chords detected on the whole keyboard,
	// split points F#2 (54). One value differs from Smart Pianist on purpose: the sound of
	// the keys below the split point ("Main voice below") is off.
	static const int DefaultLeftOctave = 1;   // of the default voice of the Left part
	static const int DefaultSplitPoint = 53;  // F2, of the Left part and of the accompaniment
	static const int DefaultStyleTempo = 100; // of the default style
	static const int OctaveBase = 0x40;
	static const int DefaultEnvironment = 23;
	static const int DefaultBrightness = 0x40;
	static const int MasterTuneBase = 0x400;
	static const int MasterTuneFactor = 4;
	static const int DefaultResonance = 5;
	static const int MaxResonance = 10;
	static const int DefaultKeyOffSampling = 0x40;
	static const int MaxKeyOffSampling = 0x50;
	static const int DefaultFixedVelocity = 95;
	static const LidPosition DefaultLidPosition = lpOpen;
	static const TouchCurve DefaultTouchCurve = tcMedium;
	static const int UploadPort = 10504; // TCP port of the piano for uploading songs

	class Listener
	{
	public:
		virtual ~Listener() {}
		virtual void PianoStateChanged(Aspect aspect, Channel channel) {}
		virtual void PianoNoteMessage(const MidiMessage& message) {}
	};

	PianoController();
	~PianoController();
	void SetPianoConnector(PianoConnector* pianoConnector);
	void AddListener(Listener* listener);
	void RemoveListener(Listener* listener);
	void SetRemoteIp(const String& remoteIp) { m_remoteIp = remoteIp; }
	// The piano is connected over its MIDI port (USB): songs are uploaded in system
	// exclusive messages (over the network: over TCP).
	void SetUsbConnection(bool usb) { m_usbConnection = usb; }
	const String& GetRemoteIp() { return m_remoteIp; }
	void Connect();
	void Disconnect();
	void Reset();
	void Sync();
	// Local playback: ConPianist plays the MIDI file itself over the MIDI port (USB)
	// instead of uploading it to the piano's own player (network connection).
	void SetLocalPlayback(bool enabled);
	bool IsLocalPlayback() const { return m_localPlayback; }
	// The own player plays: when the beginning of the song was played (see
	// LocalSongPlayer::GetSongStartMs); 0: it does not play.
	double GetLocalSongStartMs() const { return m_localPlayback && m_localPlayer ? m_localPlayer->GetSongStartMs() : 0.0; }
	void ShutdownLocalPlayer();
	// On exit: stops the song if the piano plays it (network playback), so it does not go on
	// after the program is closed. Returns true if the stop message was sent.
	bool StopPianoSongOnExit();
	// Playback source:
	// - psPiano: the piano's own player (the song is uploaded over USB or the network,
	//   Stream Lights and Guide work),
	// - psLocal: ConPianist's own player, sending to the piano's MIDI port (USB),
	// - psMidiDevice: ConPianist's own player, sending to another MIDI device (MIDI Out,
	//   e.g. loopMIDI to a software instrument); the mixer settings are sent as standard
	//   MIDI controllers and the voices are General MIDI voices.
	// The availability is decided by the caller (connections, network check).
	// - psAudioFile: ConPianist's own player moves the score, and the recorded sound of the
	//   song is played on the audio output instead of its notes (see SongAudioPlayer). In
	//   everything else it is the playback on a MIDI device (the Mixer, the Live Play).
	//   Only for a song that has a recording: when a song without one is loaded, another
	//   player is chosen for it (GetAudioFallbackSource), and this one again for the next
	//   song with a recording, as long as it is the choice of the user (IsAudioWanted).
	enum PlaybackSource { psPiano, psLocal, psMidiDevice, psAudioFile };
	// the own player sending to the MIDI device (or the recorded sound in its place)
	static bool IsDeviceSource(PlaybackSource source) { return source == psMidiDevice || source == psAudioFile; }
	void SetPlaybackAvailability(bool network, bool local, bool midiDevice);
	bool IsNetworkPlaybackAvailable() const { return m_networkPlaybackAvailable; }
	bool IsLocalPlaybackAvailable() const { return m_localPlaybackAvailable; }
	bool IsMidiDevicePlaybackAvailable() const { return m_midiDevicePlaybackAvailable; }
	// Switches the player; a loaded song is loaded again into the other player
	// at the same measure. Ignored if the requested source is not available.
	// "automatic": chosen by the program (not by the user).
	void SetPlaybackSource(PlaybackSource source, bool automatic = false);
	PlaybackSource GetPlaybackSource() const { return m_playbackSource; }
	bool IsPlaybackSourceAutomatic() const { return m_playbackSourceAutomatic; }
	bool IsMidiDevicePlayback() const { return IsDeviceSource(m_playbackSource); }
	// The recorded sound of the songs. The player of it belongs to the main window (it is
	// the callback of the audio output); nullptr before the main window is destroyed.
	void SetSongAudioPlayer(SongAudioPlayer* player);
	// The recorded sound is played for the loaded song (psAudioFile, and the song has a
	// recording): its speed and transposition cannot be changed, its volume and (if the
	// parts were recorded separately) its parts can.
	bool IsSongAudioActive() const { return m_audioActive; }
	bool HasSongAudioParts() const;
	// The loaded song has a recording that can be played (whatever the player is now).
	bool SongHasAudio();
	// The recordings of the songs have changed (Convert to FLAC): looked up again.
	void SongAudioChanged();
	// The recorded sound is the choice of the user (psAudioFile was chosen, not by the
	// program, and no other player since).
	bool IsAudioWanted() const { return m_audioWanted; }
	// The player for a song without a recording: the piano's own player, the own player on
	// the piano, the MIDI device - the first one available (psAudioFile: none is).
	PlaybackSource GetAudioFallbackSource() const;
	// While held, the player is not changed for the song being loaded (Convert to FLAC).
	void SetSourceHeld(bool held) { m_sourceHeld = held; }
	bool IsSourceHeld() const { return m_sourceHeld; }
	// The volume of the recorded sound in percent: the master volume of the song (0..127,
	// the Volume of the left panel) on a scale of 0..100, 127 being 100% (the level of the
	// recording) and the default 100 being 79%. Setting the percent the volume already
	// shows leaves the volume as it is, so going there and back does not change it.
	static int VolumeToPercent(int volume) { return jlimit(0, 100, roundToInt(volume * 100.0 / MaxVolume)); }
	static int PercentToVolume(int percent) { return jlimit((int)MinVolume, (int)MaxVolume, roundToInt(percent * MaxVolume / 100.0)); }
	int GetSongAudioVolume() { return VolumeToPercent(GetVolume(chMidiMaster)); }
	void SetSongAudioVolume(int percent);
	// The level of a part of the recorded sound, 0..100 percent (100: as recorded). Every
	// new song starts at DefaultAudioLevel: about as loud as the MIDI Out at the same
	// Volume (Viktor measured 60% on 18 Dec 2026, and chose 70% after trying it), with room
	// to make a part louder. A recording in one file has one level: the three are set together.
	static const int DefaultAudioLevel = 70;
	void SetSongAudioLevel(Part part, int percent);
	int GetSongAudioLevel(Part part) const { return m_audioLevels[part]; }
	bool HasSongAudioPart(Part part) const;
	// Loads a song into the current player. If the upload to the piano fails and
	// the own player is available, playback continues with the own player.
	bool LoadSong(const File& file);
	// Songs can be played and mixed: a piano is connected or a MIDI device is used
	bool IsReady() const { return m_connected || IsMidiDevicePlayback(); }
	// The MIDI device (MIDI Out): messages to it, and messages from MIDI In, which are
	// played through to the MIDI device in psMidiDevice mode.
	std::function<void(const MidiMessage&)> sendToMidiDevice;
	// A message for the built-in synthesizer only (nothing is sent if the MIDI device is
	// another one): the XG setup of the songs, see LocalSongPlayer::sendSetupSysEx.
	std::function<void(const MidiMessage&)> sendToBuiltInSynth;
	void IncomingMidiDeviceMessage(const MidiMessage& message);
	// Live Play: notes and controllers played on the virtual keyboard or on MIDI In are
	// sent on every Live Play channel (bit 0 = MIDI channel 1), to the piano or, with
	// playback via the MIDI device, to MIDI Out. The channel of the message is ignored.
	void SetLiveChannels(int channelMask);
	// Live-only Mixer channels: song channels (Midi1..Midi16) not used in the song but
	// chosen for Live Play. Their voice, volume, pan and reverb are kept here (also while
	// the channel is not used for Live Play) and sent again when the channel is used for
	// Live Play again, after a song is loaded and when the player changes. A song using
	// the channel overrides them (then it is a song channel).
	struct LiveChannelState
	{
		bool set = false;      // false: the defaults (piano voice, volume 100, pan centre)
		int voice = 0;         // 0x00MMLLPP
		bool gmVoice = false;  // a General MIDI voice (MIDI device playback)
		int volume = DefaultVolume;
		int pan = DefaultPan;
		int reverb = DefaultReverb;
	};
	bool IsLiveOnlyChannel(Channel ch) const;
	LiveChannelState GetLiveChannelState(Channel ch) const;
	void SetLiveChannelState(Channel ch, const LiveChannelState& state);
	void RestoreLiveChannels();
	// Live Play octave of a Mixer channel (-2..+2): only for the notes played live on
	// the channel, not for the song; not on the drum channel (10).
	int GetLiveOctave(Channel ch) const { return IsSongChannel(ch) ? m_liveOctave[ch - chMidi1] : 0; }
	void SetLiveOctave(Channel ch, int octave);
	// Copies the voice, volume, pan, reverb and octave of a keyboard part (Voice tab:
	// Main, Layer, Left) to a Mixer channel; possible if the voice of the part is known.
	bool CanTakeKeyboardPart(Channel part) const;
	void TakeKeyboardPart(Channel mixerChannel, Channel part);
	// Resets the voice, volume, pan, reverb and Live Play octave of a Mixer channel: to
	// the values of the song on a channel used in the song, otherwise to the defaults of
	// a live-only channel. On/off, the part and the Live Play selection are kept.
	void ResetChannelSettings(Channel ch);
	void PlayLive(const MidiMessage& message);
	// Recording of what is played live (Live Play, the piano's own keys and the piano's
	// accompaniment). autoStart: the recording starts with the first played note.
	// Accompaniment (style) of the piano. It needs the piano: nothing happens without it.
	enum StyleSection
	{
		ssIntro1 = 0x00,    // .. Intro 4 = 0x03
		ssMainA = 0x08,     // .. Main D = 0x0b
		ssFillInAA = 0x10,  // .. Fill In DD = 0x13
		ssBreak = 0x18,
		ssEnding1 = 0x20,   // .. Ending 4 = 0x23
		ssNone = 0x7f
	};
	struct StyleChord
	{
		int root = 0x7f;     // 0fffnnnn: fff - 0 bbb, 1 bb, 2 b, 3 natural, 4 #, 5 ##, 6 ###;
		                     // nnnn - 1 C, 2 D, 3 E, 4 F, 5 G, 6 A, 7 B; 0x7f - no chord
		int type = 0x7f;     // 0 Maj, 8 min, 19 7th, ... (Yamaha chord types)
		int bassRoot = 0x7f; // bass note, like the root
		int bassType = 0x7f;
	};
	// Preset path of the style, e.g. PRESET:/STYLE/Pop & Rock/Pop/Contemp Gtr Pop.T308.prs
	String GetStyleName();
	void SetStyle(const String& path);
	bool GetStylePlaying() const { return m_stylePlaying; }
	void SetStylePlaying(bool playing);
	// Sync Start is kept: the piano switches it off when the accompaniment starts; if it
	// was on, it is switched on again when the accompaniment stops (or ends).
	bool GetStyleSyncStart() const { return m_styleSyncStart; }
	void SetStyleSyncStart(bool on);
	int GetStyleSection() const { return m_styleSection; }         // playing now
	int GetStyleNextSection() const { return m_styleNextSection; } // played after it
	// Switches to the section (like pressing its button on an arranger keyboard and
	// keeping it pressed).
	void SetStyleSection(int section);
	// Plays the section once (pressing and releasing its button): a fill in or the break
	// is played for one measure and the accompaniment goes on with its main section.
	void PlayStyleSection(int section);
	// Changes to the main section (ssMainA..) with its fill in played first.
	void ChangeStyleMainWithFill(int main);
	Position GetStylePosition() const;
	StyleChord GetStyleChord() const;
	// The tempo of the piano: of the accompaniment, the metronome and the recording
	// (Accompaniment and Recording window). The song has its own tempo (GetTempo, the
	// Playback panel): while the song does not play, setting this one does not change it,
	// and the song's tempo goes to the piano when the song starts. While the song plays,
	// the two follow each other.
	int GetStyleTempo() const { return m_pianoTempo; }
	// The piano has reported its style since it was connected (GetStyleName may be the
	// style it had before the connection was lost).
	bool IsStyleKnown() const { return m_styleNameKnown; }
	void SetStyleTempo(int tempo);
	// Where the chords of the accompaniment are recognized: below the split point or on
	// the whole keyboard (caUnknown: the piano has not reported it yet).
	enum StyleChordArea { caUnknown = -1, caLower = 5, caFull = 6 };
	int GetStyleChordArea() const { return m_styleChordArea; }
	void SetStyleChordArea(int area);
	// The sound of the keys below the split point while the accompaniment is playing:
	// 1 on, 0 off, -1 not known. The piano does not report its changes: it is asked for
	// when connecting and when the accompaniment starts or stops.
	int GetStyleLeftSound() const { return m_styleLeftSound; }
	void SetStyleLeftSound(bool on);
	// The parts of the accompaniment (0..NumStyleParts-1) are mixer channels: their
	// volume, pan, reverb, voice and on/off are read and set like those of any channel.
	static Channel StylePartChannel(int part) { return (Channel)(chStylePart1 + part); }
	static const char* StylePartName(int part);
	// Asks the piano for the settings of the parts (they change with the style).
	// Which answers are noted as the values the style came with (see ResetStyleValue):
	// all of them (a style was loaded), only those not known yet (connecting again: the
	// values may have been changed meanwhile), or none.
	enum StyleDefaults { sdNone, sdUnknown, sdAll };
	void QueryStyleParts(StyleDefaults defaults);
	// The accompaniment as a whole (the channel chStyle) is on while any of its parts is
	// on. Switching it off switches every part off; switching it on switches on the parts
	// that were on before (all of them, if that is not known).
	void SetStyleOn(bool on);
	// The parts of the accompaniment in three groups, as in Smart Pianist's Style screen:
	// Rhythm (Rhythm 1, 2), Bass, Others (Chord 1, 2, Pad, Phrase 1, 2). A group is on
	// while any of its parts is on; switching it on switches on the parts that were on
	// before it was switched off (all of them, if that is not known).
	enum StyleGroup { sgRhythm, sgBass, sgOthers, NumStyleGroups };
	static int StyleGroupParts(int group); // the parts of the group as bits
	bool GetStyleGroupOn(int group);
	void SetStyleGroupOn(int group, bool on);
	// The values of a part (or of chStyle, the whole accompaniment) as the style came with
	// them: what the piano reported when the style was loaded (or when connecting). Sets
	// the volume, the pan or the reverb (apVolume, apPan, apReverb) back to it; false if
	// it is not known.
	bool ResetStyleValue(Channel ch, Aspect aspect);
	// The settings of the accompaniment that are saved with the state of the program
	// (last state, registration memory file) and restored from it.
	struct StyleState
	{
		String style;               // preset path of the style (empty: not saved)
		int tempo = 0;              // 0: not saved
		int chordArea = caUnknown;
		int leftSound = -1;         // -1: not saved
		int splitPoint = 0;         // of the accompaniment (0: not saved)
		bool hasMixer = false;      // the values below were saved
		int volume = DefaultVolume; // of the whole accompaniment
		int pan = DefaultPan;
		int reverb = DefaultReverb;
		struct Part
		{
			bool active = true;
			int volume = DefaultVolume;
			int pan = DefaultPan;
			int reverb = DefaultReverb;
		};
		Part parts[8];              // NumStyleParts
	};
	StyleState GetStyleState();
	// Sends the saved settings to the piano: the style first (if it is another one), the
	// tempo and the mixer of the accompaniment when the piano has loaded it, since a new
	// style brings its own values. Called on the message thread.
	// reload: the style is loaded again also if the piano has it (see ReloadStyle).
	void RestoreStyleState(const StyleState& state, bool reload = false);

	LiveRecorder& GetRecorder() { return m_recorder; }
	void StartRecording(bool autoStart);
	void StopRecording();
	// Passes the current voices and mixer settings to the recorder (message thread).
	void UpdateRecorderSetups();
	void UpdateRecorderStyleSetups();
	static const int NumStyleParts = 8;
	static const int GsBank = 119; // bank MSB of the GS voices
	// keep: the recording counts as saved (false for the temporary file of listening back)
	// quantizeTicks, quantizeEnds, tripletTicks, fillGaps: see LiveRecorder::Save
	// styleOnly: only the accompaniment (see LiveRecorder::Save)
	bool SaveRecording(const File& file, bool includeStyle, String& error, bool keep = true,
		int quantizeTicks = 0, bool quantizeEnds = false, int tripletTicks = 0, bool fillGaps = false,
		bool styleOnly = false);
	// tempo (quarter notes per minute) and time signature of the recording
	int GetRecordedTempo() const { return m_recordedTempo; }
	int GetRecordedNumerator() const { return m_recordedNumerator; }
	int GetRecordedDenominator() const { return m_recordedDenominator; }
	// Manual recording with a count-in: starts on the downbeat after the given number
	// of measures (counted by the metronome or the playing song).
	void StartRecordingWithCountIn(int measures);
	// The activity of the Mixer channels 1..16, for their meters: a started note raises
	// the level of its channel to its velocity (0..1), from where it falls to 0 in
	// NoteActivityDecayMs. The notes come from the program's own player (also of a muted
	// channel) and from Live Play on the Mixer channels; the songs the piano plays itself
	// are not seen. Thread safe, without waiting.
	static const int NoteActivityDecayMs = 300;
	void AddNoteActivity(int midiChannel, int velocity); // midiChannel: 1..16
	float GetNoteActivity(Channel ch) const;             // 0 if not a Mixer channel 1..16

	// The playback of the program's own player (USB, MIDI device: a song, or a recording
	// listened back) is recorded too, on the tracks of the Mixer channels; the recording
	// gets the time signature of the song. Thread safe.
	void SetRecordPlayback(bool record) { m_recordPlayback = record; }
	bool GetRecordPlayback() const { return m_recordPlayback; }

	// Metronome: the piano's own metronome; ConPianist's own clicks on the MIDI device
	// (drum channel) when the piano is not used for playing.
	bool GetMetronome() const { return m_metronome; }
	void SetMetronome(bool on);
	// bell on the first beat of the measure
	bool GetMetronomeBell() const { return m_metronomeBell; }
	void SetMetronomeBell(bool on);
	int GetMetronomeVolume() const { return m_metronomeVolume; } // 0..127
	void SetMetronomeVolume(int volume);
	int GetMetronomeBeatNumerator() const { return m_metronomeNumerator; }
	int GetMetronomeBeatDenominator() const { return m_metronomeDenominator; }
	void SetMetronomeBeat(int numerator, int denominator);
	// true if the beats of the metronome or of a playing song are known now
	bool HasBeats() const;
	// Releases every note and the sustain pedal still held by Live Play, at once (not
	// through the queue): on application exit the note-offs from MIDI In or the
	// virtual keyboard would never arrive, and the notes would sound on.
	void ReleaseLive();
	// Live Play on the piano's own keyboard parts (the piano's second MIDI port, channel 1:
	// the Voice tab settings) instead of the Mixer channels; used when "enabled" and the
	// port is "available", but not with MIDI device playback (then Live Play sounds on the
	// MIDI Out, on the Mixer channels, as the song); otherwise the Mixer channels are used
	void SetLivePianoKeyboard(bool enabled, bool available);
	bool GetLivePianoKeyboard() const { return m_liveKeyboardEnabled; }
	bool IsLivePianoKeyboardAvailable() const { return m_liveKeyboardAvailable && !m_genericDevice; }
	bool IsLivePlayOnPianoKeyboard() const { return m_liveKeyboardEnabled && IsLivePianoKeyboardAvailable(); }
	std::function<void(const MidiMessage&)> sendToPianoKeyboard;
	// True once after the song was loaded again because the player was switched: the
	// settings are then restored from before the switch, not from the registration memory.
	// OTS Link (OneTouchSettings) does not recall factory settings for a while: e.g. while
	// a registration memory is loaded, whose voices must stay.
	void SuspendOtsLink(int milliseconds) { m_otsLinkSuspendedUntil = Time::getMillisecondCounter() + (uint32)milliseconds; }
	bool IsOtsLinkSuspended() const { return (int32)(m_otsLinkSuspendedUntil - Time::getMillisecondCounter()) > 0; }
	bool TakeSkipRegistrationMemory() { const bool skip = m_skipRegistrationMemory; m_skipRegistrationMemory = false; return skip; }
	// Called (on the message thread) when a song could not be uploaded to the piano over
	// USB and playback switched to ConPianist's own player.
	std::function<void()> onSongUploadFailed;
	// The MIDI file of a song that is not a file (one of the piano's own songs, by the name
	// the piano reports), for the other player when the player is switched; a non-existing
	// file if there is none.
	std::function<File(const String& songName)> findSongFile;
	// The other way round: the path of the piano's own song ("PRESET:/SONG/...") whose MIDI
	// file this is, or empty; with the piano's player that song is loaded, not the file.
	std::function<String(const File& file)> findPianoSong;
	void InitEvents();
	bool UploadSong(const File& file);
	// For personal use only: downloads the song loaded in the piano's player
	// over USB into data, first as the Smart Pianist asks for it (empty path), then, if the
	// piano refuses that, by its own path (PRESET:/SONG/...). The downloader keeps the
	// piano's answer (path, protection, result code).
	SysExSongDownloader::Result DownloadPianoSong(MemoryBlock& data);
	// The same by the path of one of the piano's songs (PRESET:/SONG/...), without loading it.
	SysExSongDownloader::Result DownloadSongByPath(const String& path, MemoryBlock& data);
	const SysExSongDownloader& GetSongDownloader() const { return *m_sysExDownloader; }
	// Loads one of the piano's own songs by its path (PRESET:/SONG/...); the piano's player only.
	bool LoadPresetSong(const String& path);
	void ResetSong();
	void Play();
	void Pause();
	void Stop();
	// (the texts written by the piano's messages on other threads are returned as copies)
	String GetModel() const { const ScopedLock lock(m_stringLock); return m_model; }
	String GetVersion() const { const ScopedLock lock(m_stringLock); return m_version; }
	bool IsConnected() { return m_connected; }
	bool IsSongLoaded();
	bool GetPlaying();
	bool GetGuide() { return m_guide; }
	void SetGuide(bool enable);
	GuideType GetGuideType() { return m_guideType; }
	void SetGuideType(GuideType type);
	bool GetLocalControl() { return m_localControl; }
	void SetLocalControl(bool enabled);
	bool GetStreamLights() { return m_streamLights; }
	void SetStreamLights(bool enable);
	bool GetStreamFast() { return m_streamFast; }
	void SetStreamFast(bool fast);
	Position GetLength();
	Position GetPosition();
	void SetPosition(const Position position);
	// The end of the score shown for the song (set by the score window): its last played
	// beat; {0,0}: no score. If the song goes on after it, the playback stops there (the
	// score comes first), and the song ends with the last measure of the score.
	void SetScoreEnd(const Position lastBeat);
	Position GetScoreEnd() const { return {m_scoreEndMeasure, m_scoreEndBeat}; }
	// The last measure of the song that can be played (jumping to the end of the song):
	// the last measure of the score, or of the file if it is shorter or there is no score.
	int GetLastMeasure();
	Loop GetLoop() { return m_loop; }
	void SetLoop(Loop loop);
	Position GetLoopStart() { return m_loopStart; }
	void SetLoopStart(const Position loopStart);
	void ResetLoop();
	int GetVolume(Channel ch) { return m_channels[ch].volume; }
	void SetVolume(Channel ch, int volume);
	void ResetVolume(Channel ch);
	int GetPan(Channel ch) { return m_channels[ch].pan; }
	void SetPan(Channel ch, int pan);
	void ResetPan(Channel ch);
	int GetReverb(Channel ch) { return m_channels[ch].reverb; }
	void SetReverb(Channel ch, int reverb);
	void ResetReverb(Channel ch);
	int GetOctave(Channel ch) { return m_channels[ch].octave; }
	void SetOctave(Channel ch, int octave);
	// Before the voices of the keyboard parts change (OTS): the notes they sound are
	// silenced - the notes of Live Play are released, and the piano's keyboard parts get
	// All Sound Off on its second MIDI port (also the notes played on its own keys and
	// held by the pedal; the accompaniment goes on).
	void SilenceKeyboardParts();
	// The chorus send (0..127) of a keyboard part of the piano (Main, Layer, Left), set
	// with the part message of XG on the piano's second MIDI port: the piano takes it there
	// for one part (Control Change 93 goes to the three parts together), and the chorus
	// cannot be set over the control connection. The piano sets the chorus of a part itself
	// when the voice of the part changes (to the value of the voice): this is to be sent
	// after the voice. False: not sent (not a keyboard part, or the second port of the
	// piano is not open: the piano is not connected over USB). When it is sent, the value
	// is the chorus of the part from then on (GetChorus), and apChorus is notified.
	bool SetKeyboardPartChorus(Channel ch, int chorus);
	// The message of SetKeyboardPartChorus (F0 43 10 4C 08 nn 12 vv F7; nn: Main 01,
	// Layer 02, Left 03 - as the CSP-170 answers on its second port); for another channel an
	// empty message (F0 F7).
	static MidiMessage KeyboardPartChorusMessage(Channel ch, int chorus);
	// The same for any part that has a chorus here: a keyboard part or a part of the
	// accompaniment (on the second port of the piano the parts 08..0F: Rhythm 1 .. Phrase 2).
	// The piano sets the chorus of the parts of the accompaniment itself when a style is
	// loaded and when a section with its own chorus plays for the first time: what the style
	// has is in force. A chorus set by hand stays until the piano sets one itself (it does
	// not send again what it thinks the part has, so that may be as late as the next
	// loading of the style); the program only asks the piano again when the section changes
	// or the style is started, and shows what it has.
	// The channels of the song (chMidi1..chMidi16) have a chorus too. While the piano's own
	// player plays the song, it is set with the same message on the first port of the piano
	// (parts 00..0F), where the control connection runs; what the song sets itself during
	// playback is in force. While ConPianist's own player plays it (to the piano or to a
	// MIDI device), the chorus is Control Change 93, which the player sends instead of the
	// song's own from then on (see LocalSongPlayer::SetControllerOverride). A channel used
	// only by Live Play has no chorus here.
	bool SetChorus(Channel ch, int chorus);
	// The message for a part of the second port (F0 43 10 4C 08 nn 12 vv F7).
	static MidiMessage PartChorusMessage(int part, int chorus);
	static const int MinChorus = 0;
	static const int MaxChorus = 127;
	// The chorus send of a keyboard part or of a part of the accompaniment as the piano has
	// it; -1: not known (another channel, not asked yet, or the piano did not answer). The
	// piano does not report it over the control connection: it is asked with an XG Dump
	// Request on its second MIDI port, and the answer comes on the first one - so only
	// while the piano is controlled over USB. It is asked when the piano is connected, when
	// its second port is opened, after the voice of a keyboard part has changed (the piano
	// then sets the chorus the voice comes with), and for the parts of the accompaniment
	// after a style was loaded and after its section has changed.
	// A channel of the song: with the piano's own player it is asked on the first port
	// (over the network too, if the piano answers there) after the song was loaded, when the
	// piano is connected, and when playback starts and stops; with ConPianist's own player it
	// is what the song has before its first note (0 if nothing) or what was set here.
	int GetChorus(Channel ch) const;
	// The chorus the voice of the keyboard part (the style, for a part of the
	// accompaniment) came with: what the piano had after the last change of the voice (the
	// style), or at connecting, if the program has not set the chorus since; -1: not known.
	// ResetChorus sets it again (a double click on the knob). For a channel of the song:
	// the chorus of the song; with ConPianist's own player ResetChorus also gives the
	// chorus back to the song (its later Control Change 93 messages are sent again).
	int GetVoiceChorus(Channel ch) const;
	void ResetChorus(Channel ch);
	// The chorus of the part can be set and read: a keyboard part or a part of the
	// accompaniment, the piano is controlled over USB and its second MIDI port is open; or
	// a channel of the loaded song that the song uses, while the piano is connected or
	// ConPianist's own player plays the song.
	bool IsChorusAvailable(Channel ch) const;
	// A whole part of the piano as it answers an XG Dump Request (F0 43 0n 4C, byte count,
	// address 08 nn 00, the values, checksum): the number of the part and its chorus send.
	// False: another message.
	static bool ParsePartDump(const MidiMessage& message, int& part, int& chorus);
	// The request for it (F0 43 20 4C 08 nn 00 F7).
	static MidiMessage PartDumpRequest(int part);
	int GetTempo() { return m_tempo; }
	void SetTempo(int tempo);
	void ResetTempo();
	// The speed of ConPianist's own player: one factor relative to the song's own tempo
	// (1.0 = 100% = as written; the tempo changes of the song are played faster or slower
	// in proportion). Setting the tempo (SetTempo: left panel; the piano while the song plays)
	// calculates the speed, setting the speed changes the tempo; GetTempo is the song's tempo
	// at the current position. The accompaniment has its own tempo (GetStyleTempo). The Speed slider sets
	// 10..200%; a tempo may give more or less (shown, not limited). With the piano's own
	// player it is always 100% and cannot be set.
	int GetSpeed() const { return roundToInt(m_speedFactor * 100.0); }
	void SetSpeed(int percent);
	// the exact factor (saved in the registration memory)
	double GetSpeedFactor() const { return m_speedFactor; }
	void SetSpeedFactor(double factor);
	int GetTranspose() { return m_transpose; }
	void SetTranspose(int transpose);
	bool GetPart(Part part) { return m_parts[part]; }
	void SetPart(Part part, bool enable);
	Channel GetPartChannel(Part part) { return m_partChannels[part]; }
	// The loaded song has notes in the part: on the channel of the right or the left hand,
	// or (the backing) on any other channel. In a song of our own player only the notes
	// that can be heard count (see LocalSongPlayer::IsAudibleChannel).
	bool HasPartNotes(Part part) const;
	void SetPartChannel(Part part, Channel channel);
	int GetPartAuto() { return m_partAuto; }
	void SetPartAuto(bool enable);
	String GetVoice(Channel ch) const { return VoiceOf(ch); }
	// The voice the channel will have: the one last sent to the piano while the piano has
	// not reported it back yet, otherwise the one reported. For "send only if it differs"
	// checks: GetVoice() changes only when the piano reports the new voice.
	String GetTargetVoice(Channel ch) const;
	void SetVoice(Channel ch, const String& voice);
	void SetSongChannelVoice(Channel ch, int voiceNum);
	// The voice to send for a saved voice number (see the function).
	static int RealSongVoice(int voiceNum);
	// sets a song channel voice from a saved state: a Yamaha voice ("gmVoice" false) or a
	// General MIDI voice, converted to the kind of voices of the current player
	void SetSavedSongChannelVoice(Channel ch, int voiceNum, bool gmVoice);
	// the Yamaha voice that was converted to the current General MIDI voice of the
	// channel (MIDI device playback), or -1: saved instead of the converted voice
	int GetOriginalSongChannelVoice(Channel ch) const;
	bool GetActive(Channel ch) { return m_channels[ch].active; }
	void SetActive(Channel ch, bool active);
	bool GetEnabled(Channel ch) { return m_channels[ch].enabled; }
	int GetReverbEffect() { return m_reverbEffect; }
	void SetReverbEffect(int effect);
	// The split point of the Left part (Voice tab): the Left voice sounds below it.
	int GetSplitPoint() { return m_splitPoint; }
	void SetSplitPoint(int splitPoint);
	// The split point of the accompaniment: the chords are recognized below it (with the
	// chord detection area Lower). It is another setting than the split point of the Left
	// part, but the piano keeps it at or below that one: moving the split point of the
	// Left part below it takes it along.
	int GetStyleSplitPoint() { return m_styleSplitPoint; }
	void SetStyleSplitPoint(int splitPoint);
	String GetSongName() const { const ScopedLock lock(m_stringLock); return m_songName; }
	LidPosition GetLidPosition() { return m_lidPosition; }
	void SetLidPosition(LidPosition position);
	int GetEnvironment() { return m_environment; }
	void SetEnvironment(int environment);
	int GetBrightness() { return m_brightness; }
	void SetBrightness(int brightness);
	TouchCurve GetTouchCurve() { return m_touchCurve; }
	void SetTouchCurve(TouchCurve touchCurve);
	bool GetFixedCurve(Channel ch) { return m_fixedCurve[ch]; }
	void SetFixedCurve(Channel ch, bool active);
	int GetFixedVelocity() { return m_fixedVelocity; }
	void SetFixedVelocity(int fixedVelocity);
	int GetMasterTune() { return m_masterTune; }
	void SetMasterTune(int masterTune);
	// Transposition of the piano's own keyboard, in semitones (Piano Room). The piano
	// adds it to Live Play on its keyboard parts, too. The transposition of the Playback
	// panel (SetTranspose) is for the song and all Live Play, not for the piano's own keys.
	int GetKeyboardTranspose() { return m_keyboardTranspose; }
	void SetKeyboardTranspose(int transpose);
	int GetVrm() { return m_vrm; }
	void SetVrm(bool vrm);
	int GetDamperResonance() { return m_damperResonance; }
	void SetDamperResonance(int damperResonance);
	int GetStringResonance() { return m_stringResonance; }
	void SetStringResonance(int stringResonance);
	int GetKeyOffSampling() { return m_keyOffSampling; }
	void SetKeyOffSampling(int keyOffSampling);

	// e.g. the virtual keyboard: goes to the MIDI device in psMidiDevice mode
	void SendMidiMessage(const MidiMessage& message);
	void IncomingMidiMessage(const MidiMessage& message) override;
	void IncomingPianoMessage(const PianoMessage& message) override;
	void IncomingTransferMessage(const MidiMessage& message) override;

private:
	// The messages of the piano are taken on the thread of the connection (see
	// IncomingPianoMessage) and handled on the message thread, in the order they came.
	struct PendingPianoMessage
	{
		PianoMessage message;
		uint32 arrivalMs = 0;       // when it came (Time::getMillisecondCounter)
		bool pianoTempoOnly = false; // only the piano's tempo is taken from it (see IncomingPianoMessage)
	};
	CriticalSection m_pendingPianoLock;
	std::deque<PendingPianoMessage> m_pendingPianoMessages; // m_pendingPianoLock
	bool m_pendingPianoScheduled = false;                    // m_pendingPianoLock
	// what must be done when the message comes; false: nothing more is done with it
	bool TakePianoMessageNow(const PianoMessage& message);
	void QueuePianoMessage(const PianoMessage& message, uint32 arrivalMs, bool pianoTempoOnly);
	void ProcessPianoMessages();
	void HandlePianoMessage(const PianoMessage& message, uint32 arrivalMs, bool pianoTempoOnly);

	PianoConnector* m_pianoConnector = nullptr;
	std::unique_ptr<SysExSongUploader> m_sysExUploader;
	std::unique_ptr<SysExSongDownloader> m_sysExDownloader;
	bool m_usbConnection = false;
	// If the piano took an upload over USB only under the fixed name of the Smart Pianist,
	// the name it reports is turned back into the path of the uploaded file. m_stringLock.
	String m_uploadAliasName;
	String m_uploadAliasPath;
	// The name of a file on the piano: "EXTERNAL:" and the path, at most 255 bytes.
	static String UploadName(const File& file);
	bool UploadSongSysEx(const MemoryBlock& data, const String& name, const File& file);
	bool UploadSongNetwork(const MemoryBlock& data, const String& name);
	// Notifications come from several threads (piano messages, the local player, the UI),
	// while the UI adds and removes listeners: the list is locked while it is used, so a
	// listener cannot be removed (and deleted) while it is being notified.
	ListenerList<Listener, Array<Listener*, CriticalSection>> m_listeners;
	String m_remoteIp;
	String m_model;
	String m_version;
	bool m_connected = false;
	bool m_playing = false;
	bool m_localControl = true;
	bool m_guide = false;
	GuideType m_guideType = gtCorrectKey;
	bool m_streamLights = false;
	bool m_streamFast = false;
	Position m_length{0,0};
	Position m_position{0,0};
	bool m_parts[3]{false,false,false};
	Channel m_partChannels[2]{chMidi0,chMidi0};
	bool m_partAuto = true;
	int m_tempo = DefaultTempo;
	double m_speedFactor = 1.0; // speed of the own player relative to the song (1.0 = 100%)
	// The texts (song name, voices, model, version) are written on the threads of the
	// piano's messages and of the own player and read everywhere: a String must not be
	// copied while it is replaced, so they are only accessed under this lock.
	mutable CriticalSection m_stringLock;
	String VoiceOf(Channel ch) const { const ScopedLock lock(m_stringLock); return m_channels[ch].voice; }
	void SetVoiceOf(Channel ch, const String& voice) { const ScopedLock lock(m_stringLock); m_channels[ch].voice = voice; m_channels[ch].requestedVoice.clear(); }
	void SetSongNameValue(const String& name) { const ScopedLock lock(m_stringLock); m_songName = name; }
	int m_transpose = DefaultTranspose;
	Position m_loopStart{0,0};
	Loop m_loop{{0,0},{0,0}};
	ChannelInfo m_channels[128]; // indexed by the channel number sent by the piano (a 7-bit value: 0..127)
	int m_reverbEffect = 0;
	String m_songName;
	bool m_songLoaded = false;
	bool m_songLoading = false;
	// a MIDI file uploaded to the piano while a song played: started when the piano has
	// loaded it (the piano's player does not start an uploaded song by itself). Message thread.
	String m_autoPlaySong;
	uint32 m_autoPlayAskedMs = 0;
	void StartAutoPlaySong();
	int m_splitPoint = 0;
	int m_styleSplitPoint = 0;
	LidPosition m_lidPosition = DefaultLidPosition;
	int m_environment = 0;
	int m_brightness = DefaultBrightness;
	TouchCurve m_touchCurve = DefaultTouchCurve;
	bool m_fixedCurve[3]{false,false,false};
	int m_fixedVelocity = DefaultFixedVelocity;
	int m_masterTune = 0;
	int m_keyboardTranspose = 0;
	bool m_vrm = false;
	int m_damperResonance = DefaultResonance;
	int m_stringResonance = DefaultResonance;
	int m_keyOffSampling = DefaultKeyOffSampling;
	std::unique_ptr<PianoMessage> lastMessage; // (used on the thread of the connection only)
	// also read on the thread of the connection (see IncomingPianoMessage)
	std::atomic<bool> m_localPlayback{false};
	std::unique_ptr<LocalSongPlayer> m_localPlayer;
	bool m_networkPlaybackAvailable = true;
	bool m_localPlaybackAvailable = false;
	int m_pendingMeasure = 0; // measure to jump to after the song is loaded again
	// the tempo was set (in the program) since the piano's player loaded the song: only then
	// is a speed other than 100% taken over by the own player when the player is switched
	// (the tempo the piano reports may differ from the file's even at the same measure)
	bool m_networkTempoSet = false;
	int m_networkTempo = DefaultTempo; // the tempo set then
	// switching from the piano's player to the own one after a tempo was set: the piano is
	// first put to the beginning of the measure, so its tempo there can be compared with
	// the tempo of the file at the same place. Pending: waiting for that (to m_pendingSource);
	// a request to another player meanwhile cancels it (m_switchRequest: the number of the
	// delayed switch). At measure start: the delayed switch is being done.
	bool m_switchPending = false;
	PlaybackSource m_pendingSource = psPiano;
	int m_switchRequest = 0;
	bool m_switchAtMeasureStart = false;
	bool m_shownNotes[16][128] = {}; // notes of the local player shown on the virtual keyboard
	PlaybackSource m_playbackSource = psPiano;
	std::atomic<bool> m_genericDevice{false}; // playback to a MIDI device (psMidiDevice, psAudioFile)
	SongAudioPlayer* m_songAudio = nullptr;
	std::atomic<bool> m_audioActive{false};  // see IsSongAudioActive: the notes of the song are not sent
	void UpdateSongAudio();                  // the parts and the volume of the recorded sound
	String m_audioCheckedSong;               // SongHasAudio: the song it was looked up for ...
	bool m_audioCheckedResult = false;       // ... and the answer
	// The speed and the transposition set before the recorded sound took over (it has its
	// own): they come back with the notes (another player, a song without a recording).
	double m_audioKeptSpeed = 0.0;           // (0: none; of the song m_audioKeptSong)
	int m_audioKeptTranspose = 0;
	String m_audioKeptSong;
	String m_audioFailedSong;
	bool m_audioWanted = false;              // see IsAudioWanted
	bool m_sourceHeld = false;               // see SetSourceHeld
	bool m_switchForNewSong = false;         // SetPlaybackSource: the loaded song is not loaded again (another one follows)
	int m_audioLevels[3] = {DefaultAudioLevel, DefaultAudioLevel, DefaultAudioLevel}; // see SetSongAudioLevel
	String m_audioLevelSong;                 // the song the levels belong to
	// Before a song is loaded: the player for it, if the recorded sound is wanted. True: changed.
	bool ChooseSourceForSong(const File& file);                // its recording could not be loaded: played on the MIDI device
	CriticalSection m_liveLock;
	int m_liveChannels = 1;       // the channels used now (bit 16: the piano's keyboard)
	int m_liveMixerChannels = 1;  // the Mixer channels chosen for Live Play
	bool m_liveKeyboardEnabled = false;
	bool m_liveKeyboardAvailable = false;
	void UpdateLiveTarget();
	const static int LiveKeyboardBit = 1 << 16;
	void ApplyLiveChannels(int channelMask);
	void ReleaseLiveChannels(int channelMask);
	void SuspendLive();
	void ResumeLivePedal();
	void PressLivePedal(int channelMask);
	void SendLive(int channel, const MidiMessage& message);
	LiveRecorder m_recorder;
	std::atomic<bool> m_recordPlayback{false}; // see SetRecordPlayback
	// see AddNoteActivity: the level (0..1000) in the low 16 bits, the time of the last
	// raise (Time::getMillisecondCounter) above them
	std::atomic<uint64> m_noteActivity[16] = {};
	int m_recordedTempo = DefaultTempo;   // tempo and time signature when the recording started
	int m_recordedNumerator = 4;
	int m_recordedDenominator = 4;
	std::atomic<bool> m_metronome{false};
	// see SetScoreEnd (also read on the thread of the piano's messages)
	std::atomic<int> m_scoreEndMeasure{0};
	std::atomic<int> m_scoreEndBeat{0};
	std::atomic<bool> m_metronomeBell{false};
	std::atomic<int> m_metronomeVolume{100};
	std::atomic<int> m_metronomeNumerator{4};
	std::atomic<int> m_metronomeDenominator{4};
	std::atomic<uint32> m_lastBeatMs{0};
	class SoftMetronome;
	std::unique_ptr<HighResolutionTimer> m_softMetronome;
	int m_softBeat = 0;
	std::atomic<bool> m_stylePlaying{false};
	std::atomic<bool> m_styleSyncStart{false};
	std::atomic<bool> m_styleSyncWanted{false}; // switched on again when the style stops
	std::atomic<bool> m_styleSyncSuspended{false}; // switched off while a song is loaded or played
	void SuspendStyleSyncStart();
	void ResumeStyleSyncStartLater();
	std::atomic<int> m_styleSection{ssNone};
	std::atomic<int> m_styleNextSection{ssNone};
	std::atomic<int> m_stylePosition{0}; // measure << 16 | beat
	std::atomic<int> m_styleChord{0x7f7f7f7f}; // root, type, bass root, bass type
	std::atomic<int> m_pianoTempo{DefaultTempo};
	std::atomic<bool> m_pianoTempoKnown{false};  // the piano has reported its tempo
	// The Tempo of the Playback panel with the piano's player, while the song does not play
	// (see the Tempo report): only a song loaded changes it. When the piano has just loaded
	// a song (the time of its name report), its tempo reports are the song's for a while;
	// the song's tempo is also reported (index 1) just before the name: kept until then.
	std::atomic<uint32> m_songLoadedMs{0};
	std::atomic<int> m_songTempoReport{0};
	std::atomic<uint32> m_songTempoReportMs{0};
	// when the accompaniment's tempo was last sent to the piano: its echo is not the song's
	std::atomic<uint32> m_styleSentMs{0};
	int m_songOwnTempo = 0; // the tempo of the piano's song when it was loaded (0: not known)
	std::atomic<int> m_styleChordArea{caUnknown};
	std::atomic<int> m_styleLeftSound{-1};
	int m_styleOffParts = 0; // the parts that were on when the accompaniment was switched off (bits)
	int m_styleGroupOffParts[NumStyleGroups] = {}; // the same for the groups
	void ForgetStyleOffParts();
	// default volume, pan and reverb of the parts and (last) of the whole accompaniment;
	// -1000: not known. "Pending": the next value reported by the piano is the default.
	static const int NoStyleDefault = -1000;
	std::atomic<int> m_styleDefaults[NumStyleParts + 1][3];
	std::atomic<bool> m_styleDefaultPending[NumStyleParts + 1][3];
	static int StyleDefaultIndex(Channel ch);
	void NoteStyleDefault(Channel ch, int which, int value);
	void UpdateStyleOn();
	std::atomic<uint32> m_tempoSentMs{0};        // when the own player's tempo was sent to the piano
	void SendStyleSection(int section, bool on);
	std::atomic<int> m_styleFillTarget{ssNone}; // main section to go on with after the fill in
	std::atomic<uint32> m_styleFillTargetMs{0}; // when it was asked for
	CriticalSection m_styleLock; // guards m_styleName and m_styleRestoreName
	String m_styleName;
	// RestoreStyleState in progress
	enum StyleRestoreStage
	{
		srNone,
		srWaitName, // the piano has not reported its style yet
		srWaitLoad  // the style was sent, the piano is loading it
	};
	std::atomic<int> m_styleRestoreStage{srNone};
	std::atomic<bool> m_styleNameKnown{false}; // the piano has reported its style
	std::atomic<bool> m_styleMixerKnown{false}; // the piano has reported the parts of the accompaniment
	std::atomic<bool> m_forgetLastMessage{false}; // lastMessage is dropped (the connection was lost)
	String m_styleRestoreName;  // the style that is being restored
	StyleState m_styleRestore;  // used on the message thread
	int m_styleRestoreSerial = 0;
	bool m_styleRestoreReload = false;  // see RestoreStyleState
	// A song loaded into the piano's player sets its own values on the parts the
	// accompaniment plays on (e.g. the expression, controller 11, that the mixer does not
	// show), and only loading the style again sets the style's values back. So after such
	// a song the style is loaded again (its mixer, chord area, left sound and split point
	// sent back, not its tempo): when the accompaniment starts (from the program: before it
	// starts), at once when the song is loaded while the accompaniment plays, and when Sync
	// Start is switched on (also by the program after the song was loaded), so that the
	// first key starts the accompaniment with its own values.
	std::atomic<bool> m_styleNeedsReload{false};
	bool m_styleReloadStart = false;    // the accompaniment starts when it is loaded again
	bool m_styleReloadSync = false;     // Sync Start is switched on again when it is loaded again
	void ReloadStyle(bool start, const String& reason);
	void StyleRestoreAfter(int ms, int stage);
	void StyleRestoreSendStyle();
	void StyleRestoreFinish();
	int m_pianoCount = 0; // (used on the thread of the connection only)
	std::atomic<int> m_pianoCountPeriod{0};
	double m_softNextMs = 0;
	void SoftMetronomeTick();
	void OnBeat(int beat);
	int m_recKeyboardSources[128] = {}; // keyboard parts a live note was recorded on (bits 0..2)
	void RecordLiveKeyboard(const MidiMessage& message);
	LiveRecorder::Setup RecorderSetup(Channel ch);
	int m_liveNoteChannels[128] = {}; // channels on which each held note was started
	int m_liveNoteTranspose[128] = {}; // transposition used when each held note was started
	int m_liveSustainChannels = 0;    // channels on which the sustain pedal is down
	int m_liveSustainValue = 0;       // the last sustain pedal value played (0: up)
	int m_liveSuspendedPiano = 0;     // channels released by SuspendLive on the piano
	int m_liveSuspendedDevice = 0;    // ... and on the MIDI device (MIDI Out)
	LiveChannelState m_liveState[16];
	int m_liveOctave[16] = {};        // Live Play octave of each Mixer channel
	int LiveOctaveShift(int midiChannel) const;
	// a Yamaha voice of a live-only channel converted to General MIDI (-1: none): used
	// again when switching back to the piano, if the voice was not changed meanwhile
	int m_liveOriginalVoice[16];
	int m_liveConvertedVoice[16];
	LiveChannelState& LiveStateFor(Channel ch);
	void ApplyLiveChannel(Channel ch);

	// Mixer and playback settings kept when the player is switched (the song is loaded
	// again into the other player and would otherwise start with its own settings).
	struct MixSnapshot
	{
		bool valid = false;
		PlaybackSource source = psPiano;
		// voiceSet: the voice was set in the program (see m_songVoiceSet)
		struct ChannelState { bool enabled; bool active; int volume; int pan; int reverb; String voice; bool voiceSet; } channels[16];
		int masterVolume = DefaultVolume;
		bool masterActive = true;
		bool parts[3];
		Channel partChannels[2];
		int tempo = DefaultTempo;
		// the speed of the own player (0: taken from the piano's player); the tempo of a
		// song may differ between the file and the piano's own copy (e.g. a first measure
		// the piano skips), so with the speed the tempo is taken over in proportion
		double speedFactor = 0.0;
		int transpose = 0;
		Loop loop{{0,0},{0,0}};
	};
	MixSnapshot m_pendingSnapshot;
	// The piano's own player sets the song's own settings again when the song ends (and
	// jumps back to the beginning): the settings during playback are kept here and
	// restored then.
	MixSnapshot m_playingSnapshot;
	int m_lastPlayedMeasure = 0;
	bool m_stopRequested = false; // stopped or paused by the user (not the end of the song)
	bool m_skipRegistrationMemory = false;
	uint32 m_otsLinkSuspendedUntil = 0; // see SuspendOtsLink
	void CreateLocalPlayer();
	MixSnapshot TakeSnapshot();
	void ApplySnapshot(const MixSnapshot& snapshot);
	bool m_playbackSourceAutomatic = false;
	bool m_midiDevicePlaybackAvailable = false;
	int m_genericBank[16] = {};       // bank select (MSB << 8 | LSB) sent on each channel
	// Yamaha voices converted to General MIDI voices (per song channel, -1: none): when
	// switching back to the piano, the original voice is used if it was not changed
	int m_originalVoice[16];
	int m_sentSongVoice[16] = {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1}; // voice sent to each song channel
	void ClearSentSongVoices();
	// The song channels whose voice was set in the program since the song was loaded (in the
	// Mixer, by a voice taken over or by a registration memory), and not by the song itself.
	// Only these voices are sent to the piano's own player when the playback is switched to
	// it: there the song sets its own voices, and those of the piano's own songs may differ
	// from the voices of the song's MIDI file (which are known in the program only as the
	// nearest voice of its list). Kept through the switches of the player (see MixSnapshot).
	bool m_songVoiceSet[16] = {};
	int m_convertedVoice[16];
	int ConvertSongChannelVoice(Channel ch, int voiceNum, bool fromGm, bool toGm);
	void ClearConvertedVoices();
	std::shared_ptr<bool> m_alive = std::make_shared<bool>(true); // for delayed callbacks

	// The chorus of the keyboard parts and of the parts of the accompaniment (see
	// GetChorus); in the arrays the keyboard parts come first. The parts are asked one at a time:
	// the answer does not tell on which port of the piano the part was asked for (part 1 is
	// the Main part on the second port and channel 2 of the song on the first), so the
	// program remembers which answer it waits for. An answer waited for is not a message of
	// the accompaniment: it is not recorded.
	static const int NumKeyboardParts = 3; // Main, Layer, Left
	static const int FirstSongChorusPart = NumKeyboardParts + 8; // after the parts of the accompaniment (NumStyleParts)
	static const int NumChorusParts = FirstSongChorusPart + 16;  // and the channels of the song
	static const int KeyboardChorusBits = (1 << NumKeyboardParts) - 1;
	static const int AllChorusBits = (1 << NumChorusParts) - 1;
	static const int SecondPortChorusBits = (1 << FirstSongChorusPart) - 1; // asked on the second port of the piano
	static const int StyleChorusBits = SecondPortChorusBits & ~KeyboardChorusBits;
	static const int SongChorusBits = AllChorusBits & ~SecondPortChorusBits; // asked on the first port
	static const int ChorusAnswerMs = 500; // the piano answers in a few milliseconds
	static int KeyboardPartIndex(Channel ch); // 0..2; -1: not a keyboard part
	static int ChorusPartIndex(Channel ch);   // 0..NumChorusParts-1; -1: a channel without chorus here
	static int ChorusPartNumber(int index);   // the XG part (a channel of the song: on the first port of the piano, else on the second)
	static bool IsSongChorusPart(int index) { return index >= FirstSongChorusPart; }
	static Channel ChorusPartChannel(int index);
	std::atomic<int> m_partChorus[NumChorusParts];
	std::atomic<int> m_partChorusDefault[NumChorusParts];
	std::atomic<bool> m_chorusSetSinceDefault[NumChorusParts]; // the program has set it since the voice (style) changed
	std::atomic<int> m_chorusToAsk{0};   // bits: the parts to ask yet
	void StyleSectionChangedForChorus(); // the thread of the connection
	std::atomic<int> m_chorusAsking{-1}; // the index of the part whose answer is waited for
	int m_chorusAskSerial = 0;           // (message thread) tells the requests apart for their timeouts
	bool IsChorusReadable() const;
	bool IsSongChorusReadable() const; // the piano's own player plays the song, the piano is connected
	// ConPianist's own player has loaded a song: the chorus of its channels is the song's.
	void InitLocalSongChorus();
	// The song is gone, or another player takes it over: the chorus of its channels is not known.
	void ForgetSongChorus();
	// The piano's own player has loaded a song: its chorus is asked for.
	void SongLoadedForChorus(); // the thread of the connection
	// Asks the parts ("bits") after "delayMs"; from any thread.
	void RequestChorus(int bits, int delayMs);
	void AskNextChorus(); // message thread
	bool TakeChorusAnswer(const MidiMessage& message); // the thread of the connection

	void NotifyChanged(Aspect aspect, Channel channel = chNone);
	void NotifyNoteMessage(const MidiMessage& message);
	// the same from the player's thread (with its lock held): on the message thread
	void NotifyChangedLater(Aspect aspect, Channel channel = chNone);
	void NotifyNoteMessageLater(const MidiMessage& message);
	void ResyncStateFromPiano();
	// the measure and the settings after the piano's player loaded the song again
	void RestorePendingSongState(int measure, int attempt);
	String DecodeSongName(String rawValue);
	bool LoadLocalSong(const File& file);
	bool LoadSongInternal(const File& file);
	void ReloadSong();
	void ApplyPlaybackSource(PlaybackSource source);
	void SendToOutput(const MidiMessage& message);
	void ShowLocalNote(const MidiMessage& message);
	void OnLocalMessage(const MidiMessage& message);
	void InitGenericMixer();
	int GenericSetupValue(Channel ch, int controller, int defaultValue);
	void ClearSongState();
	// own player: plays with m_speedFactor; the tempo at the current position follows
	// (tempo: shown as it is, if it was set exactly)
	void ApplyLocalSpeed(int tempo = 0);
	// own player: the tempo is set (the speed is calculated from it)
	void SetLocalTempo(int tempo);
	// own player: the tempo at the current position (the song may change it); sent to the
	// piano (its metronome and accompaniment follow it) if it changed
	void UpdateLocalTempo();
	// own player: the tempo goes to the piano (or to the recording without a piano)
	// the tempo of the own player to the piano (for its metronome and accompaniment): while
	// the song plays (force: also before it starts)
	void SendLocalTempo(bool force = false);
	// the song starts: the piano gets the song's tempo
	void SongTempoToPiano();
	// the tempo the piano plays with now: the song's while it plays, otherwise the
	// accompaniment's
	int CurrentTempo();
	bool IsLocalSongLoaded() const { return m_localPlayback && m_localPlayer && m_localPlayer->IsLoaded(); }
	void ResetLocalMixState();
	void UpdateLocalMutes();
	static bool IsSongChannel(Channel ch) { return chMidi1 <= ch && ch <= chMidi16; }
	// In MIDI device playback the mixer of the song channels and the master volume go to
	// the MIDI device (the own player); the keyboard parts, the accompaniment and the
	// microphone are still on the piano.
	bool IsDeviceChannel(Channel ch) const { return m_genericDevice && (IsSongChannel(ch) || ch == chMidiMaster); }
};
