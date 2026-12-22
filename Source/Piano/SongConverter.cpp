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


#include "SongConverter.h"

SongConverter::SongConverter(Host& host) : m_host(host)
{
}

SongConverter::~SongConverter()
{
	stopTimer();
	m_saveCancel = true;
	joinSave();
}

String SongConverter::GetCurrentTitle() const
{
	return m_current >= 0 && m_current < (int)m_songs.size() ? m_songs[(size_t)m_current].title : String();
}

double SongConverter::GetElapsedSeconds()
{
	return m_state == stPlaying ? jmax(0.0, (m_host.NowMs() - m_startMs) / 1000.0) : 0.0;
}

void SongConverter::setState(State state)
{
	m_state = state;
	m_stateMs = m_host.NowMs();
	changed();
}

void SongConverter::changed()
{
	m_listeners.call([](Listener& listener) { listener.ConverterChanged(); });
}

int SongConverter::GetPassPart() const
{
	return m_pass >= 0 && m_pass < (int)m_passes.size() ? m_passes[(size_t)m_pass] : -1;
}

// Writes an audio file again as FLAC with a gain (the files of the parts of a song, which
// get their common gain only when all of them are recorded).
static bool WriteWithGain(const File& source, const File& target, float gain, const std::atomic<bool>& cancel)
{
	FlacAudioFormat flac;
	std::unique_ptr<FileInputStream> in(source.createInputStream());
	if (in == nullptr)
	{
		return false;
	}
	std::unique_ptr<AudioFormatReader> reader(flac.createReaderFor(in.release(), true));
	if (reader == nullptr)
	{
		return false;
	}
	TemporaryFile temporary(target);
	{
		std::unique_ptr<OutputStream> out(temporary.getFile().createOutputStream());
		if (out == nullptr)
		{
			return false;
		}
		std::unique_ptr<AudioFormatWriter> writer = flac.createWriterFor(out, AudioFormatWriterOptions()
			.withSampleRate(reader->sampleRate).withNumChannels((int)reader->numChannels).withBitsPerSample(24));
		if (writer == nullptr)
		{
			return false;
		}
		const int BlockFrames = 32768;
		AudioBuffer<float> buffer((int)reader->numChannels, BlockFrames);
		for (int64 position = 0; position < reader->lengthInSamples; position += BlockFrames)
		{
			const int count = (int)jmin((int64)BlockFrames, reader->lengthInSamples - position);
			if (cancel || !reader->read(&buffer, 0, count, position, true, true))
			{
				return false;
			}
			for (int ch = 0; ch < buffer.getNumChannels(); ch++)
			{
				float* samples = buffer.getWritePointer(ch);
				for (int i = 0; i < count; i++)
				{
					samples[i] = jlimit(-1.0f, 1.0f, samples[i] * gain);
				}
			}
			if (!writer->writeFromAudioSampleBuffer(buffer, 0, count))
			{
				return false;
			}
		}
	}
	return temporary.overwriteTargetFileWithTemporary();
}

void SongConverter::Start(const std::vector<Song>& songs, bool separate)
{
	if (IsRunning())
	{
		return;
	}
	m_separate = separate;
	m_songs = songs;
	m_wanted.assign(songs.size(), false);
	m_report = Report();
	m_current = -1;
	bool any = false;
	for (size_t i = 0; i < songs.size(); i++)
	{
		const Song& song = songs[i];
		if (!song.file.existsAsFile())
		{
			m_report.skippedNoFile.add(song.title);
		}
		else if (separate ? SongAudio::GetAvailable(song.file).parts : SongAudio::GetAvailable(song.file).single)
		{
			m_report.skippedExisting.add(song.title);
		}
		else
		{
			m_wanted[i] = true;
			any = true;
		}
	}
	if (!any)
	{
		finish(); // nothing to do: only the report
		return;
	}
	m_host.BeginSession();
	m_session = true;
	startTimer(TickMs);
	setState(stBeginning);
}

void SongConverter::Cancel()
{
	if (!IsRunning())
	{
		return;
	}
	m_report.cancelled = true;
	dropSong();
	finish();
}

void SongConverter::beginTest()
{
	AudioCapture& capture = m_host.GetCapture();
	capture.Clear();
	if (!capture.Arm())
	{
		abort("the audio input is not running");
		return;
	}
	m_testTry = 0;
	m_testPrepared = true;
	m_host.PrepareTest();
	setTestStep(tsPause);
}

void SongConverter::setTestStep(TestStep step)
{
	m_testStep = step;
	m_host.GetCapture().TakeRecentPeak(); // (the level is measured from here on)
	setState(stTesting);
}

void SongConverter::tickTest(double inState)
{
	AudioCapture& capture = m_host.GetCapture();
	if (!m_host.IsSessionIntact())
	{
		abort("another player was chosen");
		return;
	}
	if (capture.HasFailed())
	{
		abort("the audio input has stopped");
		return;
	}
	switch (m_testStep)
	{
		case tsPause:
			if (inState >= TestPauseMs)
			{
				setTestStep(tsQuiet);
			}
			break;

		case tsQuiet:
			if (inState >= TestQuietMs)
			{
				m_testNoise = capture.TakeRecentPeak();
				m_testNoteOn = true;
				m_host.TestNote(true);
				setTestStep(tsNote);
			}
			break;

		case tsNote:
			if (inState >= TestNoteMs)
			{
				const float level = capture.TakeRecentPeak();
				const bool arrived = level >= jmax(TestMinLevel, m_testNoise * TestNoiseFactor);
				m_testNoteOn = false;
				m_host.TestNote(false);
				m_testTry++;
				Logger::writeToLog("Convert to FLAC: test note " + String(m_testTry) + ": " +
					String(Decibels::gainToDecibels(level), 1) + " dBFS, without it " +
					String(Decibels::gainToDecibels(m_testNoise), 1) + " dBFS: " + (arrived ? "arrived" : "not arrived"));
				if (!arrived && m_testTry >= TestTries)
				{
					m_report.noTestSound = true;
					finish();
					return;
				}
				if (arrived)
				{
					endTest(); // (its settings arrive at the piano before those of the song)
				}
				setTestStep(arrived ? tsDone : tsPause);
			}
			break;

		case tsDone:
			if (inState >= TestPauseMs)
			{
				next();
			}
			break;
	}
}

void SongConverter::endTest()
{
	if (m_testNoteOn)
	{
		m_testNoteOn = false;
		m_host.TestNote(false);
	}
	if (m_testPrepared)
	{
		m_testPrepared = false;
		m_host.EndTest();
	}
}

void SongConverter::next()
{
	for (int index = m_current + 1; index < (int)m_songs.size(); index++)
	{
		if (m_wanted[(size_t)index])
		{
			beginSong(index);
			return;
		}
	}
	finish();
}

void SongConverter::beginSong(int index)
{
	m_current = index;
	const File& file = m_songs[(size_t)index].file;
	m_fingerprint = SongAudio::GetFingerprint(file);
	m_measure = 0;
	m_startMs = 0.0;
	if (!m_fingerprint.IsValid())
	{
		failSong("the MIDI file cannot be read");
		return;
	}
	// A file of the name of the recording that the info file of the song does not know
	// was not made here: it is not written over.
	SongAudio::Info info;
	const bool read = SongAudio::ReadInfo(file, info);
	bool foreign = false;
	if (m_separate)
	{
		for (int part = 0; part < SongAudio::NumParts; part++)
		{
			foreign = foreign || (!(read && info.parts.exists && info.parts.parts[part]) &&
				SongAudio::GetPartFile(file, (SongAudio::Part)part).existsAsFile());
		}
	}
	else
	{
		foreign = !(read && info.single.exists) && SongAudio::GetSingleFile(file).existsAsFile();
	}
	if (foreign)
	{
		failSong("a file of this name exists already");
		return;
	}
	m_passes.clear();
	m_pass = -1;
	deleteResults();
	beginPass();
}

// The song is loaded for each of its passes: every pass begins from the same state.
void SongConverter::beginPass()
{
	m_startMs = 0.0;
	m_measure = 0;
	m_loadCount = m_host.GetLoadCount();
	m_host.LoadFile(m_songs[(size_t)m_current].file);
	setState(stLoading);
}

void SongConverter::deleteResults()
{
	for (const PassResult& result : m_results)
	{
		result.file.deleteFile();
	}
	m_results.clear();
}

void SongConverter::failSong(const String& reason)
{
	m_report.failed.add(GetCurrentTitle());
	m_report.failedReasons.add(reason);
	Logger::writeToLog("Convert to FLAC: " + GetCurrentTitle() + ": not recorded: " + reason);
	dropSong();
	setState(stGap);
}

void SongConverter::abort(const String& reason)
{
	m_report.aborted = reason;
	dropSong();
	finish();
}

void SongConverter::dropSong()
{
	m_saveCancel = true;
	joinSave();
	m_saveCancel = false;
	if (m_session)
	{
		if (m_host.IsPlaying() && (m_state == stStarting || m_state == stPlaying))
		{
			m_host.Stop();
		}
		m_host.GetCapture().Clear();
	}
	deleteResults();
	m_finalizing = false;
}

void SongConverter::finish()
{
	stopTimer();
	if (m_session)
	{
		endTest(); // (if it was going on)
		m_session = false;
		m_host.GetCapture().Clear();
		m_host.EndSession();
	}
	m_state = stIdle;
	Logger::writeToLog("Convert to FLAC: ended: " + String(m_report.converted.size()) + " recorded, " +
		String(m_report.skippedExisting.size()) + " recorded already, " + String(m_report.skippedNoFile.size()) + " without MIDI file, " +
		String(m_report.failed.size()) + " not recorded" + (m_report.cancelled ? ", stopped by the user" : "") +
		(m_report.noTestSound ? ", the test note did not arrive" : "") +
		(m_report.aborted.isNotEmpty() ? ", ended early: " + m_report.aborted : String()));
	changed();
	if (onFinished)
	{
		onFinished(m_report);
	}
}

void SongConverter::timerCallback()
{
	Tick();
}

void SongConverter::Tick()
{
	if (!IsRunning())
	{
		return;
	}
	const double now = m_host.NowMs();
	const double inState = now - m_stateMs;
	if (m_state == stBeginning)
	{
		if (m_host.IsSessionReady())
		{
			beginTest();
		}
		else if (inState > BeginTimeoutMs)
		{
			abort("the own player on the piano could not be chosen");
		}
		return;
	}
	if (m_state == stTesting)
	{
		tickTest(inState);
		return;
	}
	const File file = m_songs[(size_t)m_current].file;
	AudioCapture& capture = m_host.GetCapture();

	if (m_state != stGap && m_state != stPassGap && m_state != stSaving && !m_host.IsSessionIntact())
	{
		abort("another player was chosen");
		return;
	}

	switch (m_state)
	{
		case stIdle:
		case stBeginning:
		case stTesting:
			break;

		case stLoading:
			if (m_host.GetLoadCount() != m_loadCount && m_host.IsFileLoaded(file))
			{
				if (m_passes.empty())
				{
					// the passes of the song: known now that it is loaded
					if (m_separate)
					{
						bool present[SongAudio::NumParts] = {false, false, false};
						m_host.GetPartsPresent(present);
						for (int part = 0; part < SongAudio::NumParts; part++)
						{
							if (present[part])
							{
								m_passes.push_back(part);
							}
						}
						if (m_passes.empty())
						{
							failSong("the song has no notes");
							return;
						}
					}
					else
					{
						m_passes.push_back(-1);
					}
					m_pass = 0;
				}
				m_host.PrepareSong();
				m_host.SelectPart(GetPassPart());
				capture.Clear();
				if (!capture.Arm())
				{
					abort("the audio input is not running");
					return;
				}
				m_loadCount = m_host.GetLoadCount();
				setState(stSettling);
			}
			else if (inState > LoadTimeoutMs)
			{
				failSong("the song could not be loaded");
			}
			break;

		case stSettling:
			if (!m_host.IsFileLoaded(file))
			{
				abort("another song was loaded");
			}
			else if (m_host.GetLoadCount() != m_loadCount)
			{
				// loaded once more meanwhile (e.g. when the player was switched): prepared again
				m_loadCount = m_host.GetLoadCount();
				m_host.PrepareSong();
				m_host.SelectPart(GetPassPart());
				setState(stSettling);
			}
			else if (inState >= SettleMs)
			{
				if (!capture.BeginWriting())
				{
					abort("the temporary file of the recording cannot be written");
					return;
				}
				m_host.Play();
				setState(stStarting);
			}
			break;

		case stStarting:
			if (m_host.IsPlaying())
			{
				m_startMs = m_host.GetSongStartMs();
				setState(stPlaying);
			}
			else if (inState > StartTimeoutMs)
			{
				failSong("the playback did not start");
			}
			break;

		case stPlaying:
			if (capture.HasFailed())
			{
				abort("the audio input has stopped");
			}
			else if (capture.GetState() != AudioCapture::stWriting)
			{
				abort("the recording of the sound was interrupted"); // (e.g. by the Recording window)
			}
			else if (!m_host.IsFileLoaded(file))
			{
				abort("another song was loaded");
			}
			else if (m_host.IsPlaying())
			{
				const int measure = m_host.GetMeasure();
				if (measure > 0 && measure != m_measure)
				{
					m_measure = measure;
				}
			}
			else
			{
				const int last = m_host.GetLastMeasure();
				if (last > 0 && m_measure < last - (EndMeasures - 1))
				{
					abort("the playback was stopped");
					return;
				}
				// the song has ended: the audio goes on until the sound has faded
				capture.EndAt(now, true);
				capture.TakeRecentPeak();
				m_tailSeconds.clear();
				m_tailPeak = 0.0f;
				m_tailSecondMs = now;
				setState(stTail);
			}
			break;

		case stTail:
			capture.Poll();
			if (capture.GetState() == AudioCapture::stReady)
			{
				if (capture.HasFailed())
				{
					abort("the audio input has stopped");
					return;
				}
				beginSave();
			}
			else if (capture.GetState() == AudioCapture::stIdle)
			{
				abort("the audio input has stopped");
			}
			else if (inState > TailTimeoutMs)
			{
				capture.StopNow();
			}
			else
			{
				// a sound that does not fade any more is not waited for
				m_tailPeak = jmax(m_tailPeak, capture.TakeRecentPeak());
				if (now - m_tailSecondMs >= 1000.0)
				{
					m_tailSeconds.push_back(m_tailPeak);
					m_tailPeak = 0.0f;
					m_tailSecondMs = now;
					const int count = (int)m_tailSeconds.size();
					if (count >= SteadySeconds)
					{
						bool steady = true;
						for (int i = count - SteadySeconds; i < count; i++)
						{
							steady = steady && m_tailSeconds[(size_t)i] < SteadyLevel;
						}
						if (steady && m_tailSeconds[(size_t)(count - 1)] >= 0.67f * m_tailSeconds[(size_t)(count - SteadySeconds)])
						{
							Logger::writeToLog("Convert to FLAC: " + GetCurrentTitle() + ": the sound does not fade (" +
								String(Decibels::gainToDecibels(m_tailSeconds.back()), 1) + " dBFS): cut");
							capture.StopNow();
						}
					}
				}
			}
			break;

		case stSaving:
			if (m_saveDone)
			{
				if (m_finalizing)
				{
					endFinalize();
				}
				else if (m_separate)
				{
					endPass();
				}
				else
				{
					endSave();
				}
			}
			break;

		case stPassGap:
			if (inState >= GapMs)
			{
				beginPass();
			}
			break;

		case stGap:
			if (inState >= GapMs)
			{
				next();
			}
			break;
	}
}

void SongConverter::beginSave()
{
	joinSave();
	m_saveDone = false;
	m_saveOk = false;
	m_savePeak = 0.0f;
	m_saveGain = 1.0f;
	m_saveError.clear();
	// the whole song: beside the song at once, normalized; a part: a temporary file as it
	// was recorded (its gain is known only when every part is recorded)
	const bool separate = m_separate;
	File target = SongAudio::GetSingleFile(m_songs[(size_t)m_current].file);
	if (separate)
	{
		PassResult result;
		result.part = GetPassPart();
		result.file = File::createTempFile(".flac");
		m_results.push_back(result);
		target = result.file;
	}
	const double startMs = m_startMs;
	AudioCapture* capture = &m_host.GetCapture();
	setState(stSaving);
	m_saveThread = std::thread([this, capture, target, startMs, separate]()
		{
			AudioCapture::SaveOptions options;
			options.format = AudioCapture::fmtFlac;
			options.normalize = !separate;
			options.cancel = &m_saveCancel;
			options.peak = &m_savePeak;
			options.gain = &m_saveGain;
			String error;
			m_saveOk = capture->Save(target, startMs, options, error);
			m_saveError = error;
			m_saveDone = true;
		});
}

void SongConverter::joinSave()
{
	if (m_saveThread.joinable())
	{
		m_saveThread.join();
	}
}

void SongConverter::endSave()
{
	joinSave();
	const File midiFile = m_songs[(size_t)m_current].file;
	const File target = SongAudio::GetSingleFile(midiFile);
	AudioCapture& capture = m_host.GetCapture();
	if (!m_saveOk)
	{
		Logger::writeToLog("Convert to FLAC: " + target.getFullPathName() + ": " + m_saveError);
		failSong("the file could not be written");
		return;
	}
	if (m_savePeak < AudioCapture::SilenceLevel)
	{
		// nothing came in on the audio input: not a recording of the song
		target.deleteFile();
		failSong("no sound arrived on the audio input");
		return;
	}
	if (SongAudio::GetFingerprint(midiFile) != m_fingerprint)
	{
		target.deleteFile();
		failSong("the MIDI file has changed meanwhile");
		return;
	}

	SongAudio::Recording recording;
	recording.lengthSeconds = capture.GetLengthSeconds(m_startMs);
	recording.gain = m_saveGain;
	if (!writeInfo(midiFile, recording))
	{
		target.deleteFile();
		failSong("the info file could not be written");
		return;
	}
	capture.Clear();
	m_report.converted.add(GetCurrentTitle());
	Logger::writeToLog("Convert to FLAC: " + target.getFullPathName() + ": " + String(recording.lengthSeconds, 1) +
		" s, gain " + String(recording.gain, 2));
	setState(stGap);
}

// The info file of the song gets the recording made now (of the kind of the run); the
// recording of the other kind is kept if it belongs to this MIDI file.
bool SongConverter::writeInfo(const File& midiFile, const SongAudio::Recording& made)
{
	SongAudio::Info info;
	const bool read = SongAudio::ReadInfo(midiFile, info);
	if (read && info.midi != m_fingerprint)
	{
		// The info file belonged to another version of the MIDI file: its recording of the
		// other kind is dropped from it, so its files are deleted too. Left there, they
		// would be files the info file does not know, and a later run would not write
		// over them (see beginSong).
		if (m_separate && info.single.exists)
		{
			SongAudio::GetSingleFile(midiFile).deleteFile();
		}
		for (int part = 0; part < SongAudio::NumParts && !m_separate; part++)
		{
			if (info.parts.exists && info.parts.parts[part])
			{
				SongAudio::GetPartFile(midiFile, (SongAudio::Part)part).deleteFile();
			}
		}
	}
	if (!read || info.midi != m_fingerprint)
	{
		info = SongAudio::Info();
	}
	info.midi = m_fingerprint;
	SongAudio::Recording recording = made;
	recording.exists = true;
	recording.date = Time::getCurrentTime().toISO8601(true);
	recording.sampleRate = m_host.GetCapture().GetSampleRate();
	recording.latencySamples = m_host.GetLatencySamples();
	recording.piano = m_host.GetPianoModel();
	(m_separate ? info.parts : info.single) = recording;
	return SongAudio::WriteInfo(midiFile, info);
}

// A pass of a part has been written into its temporary file.
void SongConverter::endPass()
{
	joinSave();
	AudioCapture& capture = m_host.GetCapture();
	PassResult& result = m_results.back();
	if (!m_saveOk)
	{
		Logger::writeToLog("Convert to FLAC: " + result.file.getFullPathName() + ": " + m_saveError);
		failSong("the file could not be written");
		return;
	}
	result.peak = m_savePeak;
	result.lengthSeconds = capture.GetLengthSeconds(m_startMs);
	const String partId = SongAudio::GetPartId((SongAudio::Part)result.part);
	if (result.peak < AudioCapture::SilenceLevel)
	{
		// nothing sounded in this part: it gets no file
		Logger::writeToLog("Convert to FLAC: " + GetCurrentTitle() + ": " + partId + ": silent, no file");
		result.file.deleteFile();
		m_results.pop_back();
	}
	else
	{
		Logger::writeToLog("Convert to FLAC: " + GetCurrentTitle() + ": " + partId + ": " +
			String(result.lengthSeconds, 1) + " s, peak " + String(result.peak, 3));
	}
	capture.Clear();
	if (m_pass + 1 < (int)m_passes.size())
	{
		m_pass++;
		setState(stPassGap);
		return;
	}
	if (m_results.empty())
	{
		failSong("no sound arrived on the audio input");
		return;
	}
	if (SongAudio::GetFingerprint(m_songs[(size_t)m_current].file) != m_fingerprint)
	{
		failSong("the MIDI file has changed meanwhile");
		return;
	}
	beginFinalize();
}

// The loudest sample of the files played together (they begin at the same moment; the
// shorter ones are silent after their end). Negative: a file cannot be read.
static float PeakOfSum(const std::vector<File>& files, const std::atomic<bool>& cancel)
{
	FlacAudioFormat flac;
	std::vector<std::unique_ptr<AudioFormatReader>> readers;
	int64 length = 0;
	for (const File& file : files)
	{
		std::unique_ptr<FileInputStream> in(file.createInputStream());
		std::unique_ptr<AudioFormatReader> reader(in != nullptr ? flac.createReaderFor(in.release(), true) : nullptr);
		if (reader == nullptr)
		{
			return -1.0f;
		}
		length = jmax(length, reader->lengthInSamples);
		readers.push_back(std::move(reader));
	}
	const int BlockFrames = 32768;
	AudioBuffer<float> sum(2, BlockFrames);
	AudioBuffer<float> buffer(2, BlockFrames);
	float peak = 0.0f;
	for (int64 position = 0; position < length; position += BlockFrames)
	{
		const int count = (int)jmin((int64)BlockFrames, length - position);
		sum.clear();
		for (auto& reader : readers)
		{
			// (past the end of a file the reader gives silence)
			if (cancel || !reader->read(&buffer, 0, count, position, true, true))
			{
				return -1.0f;
			}
			for (int ch = 0; ch < 2; ch++)
			{
				sum.addFrom(ch, 0, buffer, ch, 0, count);
			}
		}
		peak = jmax(peak, sum.getMagnitude(0, count));
	}
	return peak;
}

// Every pass of the song is done: the files of the parts are written beside the song, all
// by the same gain. The gain normalizes the files played together (or the loudest of them,
// if that is louder alone), so that the parts keep their proportions and do not go over
// full scale together.
void SongConverter::beginFinalize()
{
	float partPeak = 0.0f;
	for (const PassResult& result : m_results)
	{
		partPeak = jmax(partPeak, result.peak);
	}
	m_finalizing = true;
	m_saveDone = false;
	m_saveOk = false;
	const File midiFile = m_songs[(size_t)m_current].file;
	const std::vector<PassResult> results = m_results;
	setState(stSaving);
	m_saveThread = std::thread([this, midiFile, results, partPeak]()
		{
			std::vector<File> files;
			for (const PassResult& result : results)
			{
				files.push_back(result.file);
			}
			const float sumPeak = PeakOfSum(files, m_saveCancel);
			bool ok = sumPeak >= 0.0f;
			const float peak = jmax(sumPeak, partPeak);
			const float gain = AudioCapture::NormalizeLevel / jmax(peak, AudioCapture::SilenceLevel);
			m_commonGain = gain;
			m_mixPeak = sumPeak * gain;
			for (const PassResult& result : results)
			{
				ok = ok && WriteWithGain(result.file, SongAudio::GetPartFile(midiFile, (SongAudio::Part)result.part), gain, m_saveCancel);
			}
			m_saveOk = ok;
			m_saveDone = true;
		});
}

void SongConverter::endFinalize()
{
	joinSave();
	m_finalizing = false;
	const File midiFile = m_songs[(size_t)m_current].file;
	SongAudio::Recording recording;
	recording.gain = m_commonGain;
	recording.mixPeak = m_mixPeak;
	for (const PassResult& result : m_results)
	{
		recording.parts[result.part] = true;
		recording.lengthSeconds = jmax(recording.lengthSeconds, result.lengthSeconds);
	}
	// the files of the parts the song does not have (any more) do not stay from an earlier recording
	auto removeFiles = [&](bool all)
		{
			for (int part = 0; part < SongAudio::NumParts; part++)
			{
				if (all || !recording.parts[part])
				{
					SongAudio::GetPartFile(midiFile, (SongAudio::Part)part).deleteFile();
				}
			}
		};
	if (!m_saveOk)
	{
		removeFiles(true);
		failSong("the file could not be written");
		return;
	}
	removeFiles(false);
	if (!writeInfo(midiFile, recording))
	{
		removeFiles(true);
		failSong("the info file could not be written");
		return;
	}
	deleteResults();
	m_report.converted.add(GetCurrentTitle());
	Logger::writeToLog("Convert to FLAC: " + midiFile.getFullPathName() + ": " + String((int)m_passes.size()) + " passes, " +
		String(recording.lengthSeconds, 1) + " s, gain " + String(recording.gain, 2));
	setState(stGap);
}
