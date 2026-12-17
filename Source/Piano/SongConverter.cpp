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

void SongConverter::Start(const std::vector<Song>& songs)
{
	if (IsRunning())
	{
		return;
	}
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
		else if (SongAudio::GetAvailable(song.file).single)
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
	const bool known = SongAudio::ReadInfo(file, info) && info.single.exists;
	if (!known && SongAudio::GetSingleFile(file).existsAsFile())
	{
		failSong("a file of this name exists already");
		return;
	}
	m_loadCount = m_host.GetLoadCount();
	m_host.LoadFile(file);
	setState(stLoading);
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
}

void SongConverter::finish()
{
	stopTimer();
	if (m_session)
	{
		m_session = false;
		m_host.GetCapture().Clear();
		m_host.EndSession();
	}
	m_state = stIdle;
	Logger::writeToLog("Convert to FLAC: ended: " + String(m_report.converted.size()) + " recorded, " +
		String(m_report.skippedExisting.size()) + " recorded already, " + String(m_report.skippedNoFile.size()) + " without MIDI file, " +
		String(m_report.failed.size()) + " not recorded" + (m_report.cancelled ? ", stopped by the user" : "") +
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
			next();
		}
		else if (inState > BeginTimeoutMs)
		{
			abort("the own player on the piano could not be chosen");
		}
		return;
	}
	const File file = m_songs[(size_t)m_current].file;
	AudioCapture& capture = m_host.GetCapture();

	if (m_state != stGap && m_state != stSaving && !m_host.IsSessionIntact())
	{
		abort("another player was chosen");
		return;
	}

	switch (m_state)
	{
		case stIdle:
		case stBeginning:
			break;

		case stLoading:
			if (m_host.GetLoadCount() != m_loadCount && m_host.IsFileLoaded(file))
			{
				m_host.PrepareSong();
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
			else if (inState > TailTimeoutMs)
			{
				capture.StopNow();
			}
			else if (capture.GetState() == AudioCapture::stIdle)
			{
				abort("the audio input has stopped");
			}
			break;

		case stSaving:
			if (m_saveDone)
			{
				endSave();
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
	const File target = SongAudio::GetSingleFile(m_songs[(size_t)m_current].file);
	const double startMs = m_startMs;
	AudioCapture* capture = &m_host.GetCapture();
	setState(stSaving);
	m_saveThread = std::thread([this, capture, target, startMs]()
		{
			AudioCapture::SaveOptions options;
			options.format = AudioCapture::fmtFlac;
			options.normalize = true;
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

	// the info file: the recording of the parts is kept if it belongs to this MIDI file
	SongAudio::Info info;
	if (!SongAudio::ReadInfo(midiFile, info) || info.midi != m_fingerprint)
	{
		info = SongAudio::Info();
	}
	info.midi = m_fingerprint;
	info.single = SongAudio::Recording();
	info.single.exists = true;
	info.single.date = Time::getCurrentTime().toISO8601(true);
	info.single.sampleRate = capture.GetSampleRate();
	info.single.lengthSeconds = capture.GetLengthSeconds(m_startMs);
	info.single.gain = m_saveGain;
	info.single.latencySamples = m_host.GetLatencySamples();
	info.single.piano = m_host.GetPianoModel();
	if (!SongAudio::WriteInfo(midiFile, info))
	{
		target.deleteFile();
		failSong("the info file could not be written");
		return;
	}
	capture.Clear();
	m_report.converted.add(GetCurrentTitle());
	Logger::writeToLog("Convert to FLAC: " + target.getFullPathName() + ": " + String(info.single.lengthSeconds, 1) +
		" s, gain " + String(info.single.gain, 2));
	setState(stGap);
}
