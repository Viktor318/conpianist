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


#include "SongAudioPlayer.h"
#include "AudioCapture.h"

SongAudioPlayer::SongAudioPlayer()
{
	m_alive = std::make_shared<bool>(true);
	for (int part = 0; part < SongAudio::NumParts; part++)
	{
		m_partOn[part] = true;
		m_partLevel[part] = 1.0f;
		m_partPresent[part] = false;
	}
}

SongAudioPlayer::~SongAudioPlayer()
{
	m_alive.reset();
	m_loadCancel = true;
	joinLoad();
}

void SongAudioPlayer::joinLoad()
{
	if (m_loadThread.joinable())
	{
		m_loadThread.join();
	}
}

void SongAudioPlayer::SetPartOn(int part, bool on)
{
	if (part >= 0 && part < SongAudio::NumParts)
	{
		m_partOn[part] = on;
	}
}

void SongAudioPlayer::SetPartLevel(int part, float level)
{
	if (part >= 0 && part < SongAudio::NumParts)
	{
		m_partLevel[part] = jlimit(0.0f, 1.0f, level);
	}
}

//==============================================================================
// Loading

// Reads a whole FLAC file into the memory (two channels).
static bool ReadFlac(const File& file, AudioBuffer<float>& buffer, double& sampleRate, const std::atomic<bool>& cancel)
{
	FlacAudioFormat flac;
	std::unique_ptr<FileInputStream> in(file.createInputStream());
	std::unique_ptr<AudioFormatReader> reader(in != nullptr ? flac.createReaderFor(in.release(), true) : nullptr);
	if (reader == nullptr || reader->lengthInSamples <= 0 || reader->lengthInSamples > 0x7fffff00)
	{
		return false;
	}
	const int length = (int)reader->lengthInSamples;
	buffer.setSize(2, length, false, false, false);
	const int BlockFrames = 1 << 18;
	for (int position = 0; position < length; position += BlockFrames)
	{
		if (cancel || !reader->read(&buffer, position, jmin(BlockFrames, length - position), position, true, true))
		{
			return false;
		}
	}
	sampleRate = reader->sampleRate;
	return true;
}

bool SongAudioPlayer::Load(const File& midiFile)
{
	Unload();
	const SongAudio::Available available = SongAudio::GetAvailable(midiFile);
	if (!available.single && !available.parts)
	{
		return false;
	}
	m_songFile = midiFile;
	const bool separate = available.parts;
	m_hasParts = separate;
	for (int part = 0; part < SongAudio::NumParts; part++)
	{
		m_partPresent[part] = separate && available.info.parts.parts[part];
	}
	m_loading = true;
	m_loadCancel = false;
	const int id = ++m_loadId;
	const SongAudio::Info info = available.info;
	std::weak_ptr<bool> alive = m_alive;
	m_loadThread = std::thread([this, alive, midiFile, separate, info, id]()
		{
			std::unique_ptr<Data> data = std::make_unique<Data>();
			data->separate = separate;
			bool ok = true;
			double sampleRate = 0.0;
			for (int part = 0; part < SongAudio::NumParts && ok; part++)
			{
				const bool wanted = separate ? info.parts.parts[part] : part == 0;
				if (wanted)
				{
					const File file = separate ? SongAudio::GetPartFile(midiFile, (SongAudio::Part)part) : SongAudio::GetSingleFile(midiFile);
					double rate = 0.0;
					ok = ReadFlac(file, data->buffers[part], rate, m_loadCancel) && (sampleRate == 0.0 || rate == sampleRate);
					sampleRate = rate;
					data->present[part] = ok;
					data->length = jmax(data->length, (int64)data->buffers[part].getNumSamples());
				}
			}
			if (ok)
			{
				data->sampleRate = sampleRate;
				// The parts together must not go over full scale. A recording made before the
				// sum of its parts was measured may: it is measured now (and written into the
				// info file of the song), and the parts are played that much quieter.
				double mixPeak = separate ? info.parts.mixPeak : 0.0;
				if (separate && mixPeak <= 0.0)
				{
					float peak = 0.0f;
					const int BlockFrames = 1 << 16;
					AudioBuffer<float> sum(2, BlockFrames);
					for (int64 position = 0; position < data->length && !m_loadCancel; position += BlockFrames)
					{
						const int count = (int)jmin((int64)BlockFrames, data->length - position);
						sum.clear();
						for (int part = 0; part < SongAudio::NumParts; part++)
						{
							const int available = (int)jmin((int64)count, (int64)data->buffers[part].getNumSamples() - position);
							if (data->present[part] && available > 0)
							{
								for (int ch = 0; ch < 2; ch++)
								{
									sum.addFrom(ch, 0, data->buffers[part], ch, (int)position, available);
								}
							}
						}
						peak = jmax(peak, sum.getMagnitude(0, count));
					}
					mixPeak = peak;
					if (!m_loadCancel && peak > 0.0f)
					{
						SongAudio::Info updated;
						if (SongAudio::ReadInfo(midiFile, updated) && updated.parts.exists && updated.parts.mixPeak <= 0.0)
						{
							updated.parts.mixPeak = peak;
							SongAudio::WriteInfo(midiFile, updated);
						}
					}
				}
				data->scale = mixPeak > AudioCapture::NormalizeLevel ? (float)(AudioCapture::NormalizeLevel / mixPeak) : 1.0f;
			}
			ok = ok && !m_loadCancel;
			Data* loaded = ok ? data.release() : nullptr;
			MessageManager::callAsync([this, alive, loaded, id, ok]()
				{
					std::unique_ptr<Data> data(loaded);
					if (!alive.lock() || id != m_loadId)
					{
						return; // (another song was asked for meanwhile)
					}
					{
						const SpinLock::ScopedLockType lock(m_lock);
						std::swap(m_data, data);
						m_current = Voice();
						m_previous = Voice();
						m_running = false;
						m_serial = -1;
					}
					m_loading = false;
					m_ready = ok;
					if (onLoaded)
					{
						onLoaded(ok);
					}
				});
		});
	return true;
}

void SongAudioPlayer::Unload()
{
	++m_loadId; // (what is being loaded is not wanted any more, even if it has just arrived)
	m_loadCancel = true;
	joinLoad();
	std::unique_ptr<Data> old;
	{
		const SpinLock::ScopedLockType lock(m_lock);
		std::swap(m_data, old);
		m_current = Voice();
		m_previous = Voice();
		m_running = false;
		m_serial = -1;
	}
	m_songFile = File();
	m_loading = false;
	m_ready = false;
	m_hasParts = false;
	for (auto& present : m_partPresent)
	{
		present = false;
	}
}

//==============================================================================
// Sounding

double SongAudioPlayer::GetFilePosition() const
{
	const SpinLock::ScopedLockType lock(const_cast<SpinLock&>(m_lock));
	return m_running && m_data != nullptr ? m_current.position / m_data->sampleRate : -1.0;
}

// A sample of a buffer at a place between its frames (four-point Hermite; past the ends silence).
static inline float SampleAt(const float* samples, int length, int64 index, float fraction)
{
	auto at = [samples, length](int64 i) { return i >= 0 && i < length ? samples[i] : 0.0f; };
	if (fraction == 0.0f)
	{
		return at(index);
	}
	const float y0 = at(index - 1), y1 = at(index), y2 = at(index + 1), y3 = at(index + 2);
	const float c1 = 0.5f * (y2 - y0);
	const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
	const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
	return ((c3 * fraction + c2) * fraction + c1) * fraction + y1;
}

void SongAudioPlayer::renderVoice(Voice& voice, bool fadeIn, float* const* output, int numChannels, int numSamples, double ratio, double sampleRate)
{
	const Data& data = *m_data;
	const float fadeStep = (float)(1.0 / (FadeSeconds * sampleRate));
	const float gainStep = fadeStep; // (the parts and the volume change as fast as the fades)
	const float volume = m_volume.load() * data.scale;
	float targets[SongAudio::NumParts];
	for (int part = 0; part < SongAudio::NumParts; part++)
	{
		targets[part] = !data.separate ? 1.0f : m_partOn[part].load() ? m_partLevel[part].load() : 0.0f;
	}
	// (the gains of the parts and the volume are moved by the voice that fades in or sounds)
	for (int i = 0; i < numSamples; i++)
	{
		voice.gain = fadeIn ? jmin(1.0f, voice.gain + fadeStep) : jmax(0.0f, voice.gain - fadeStep);
		if (!fadeIn && voice.gain <= 0.0f)
		{
			voice.active = false;
			return;
		}
		if (fadeIn)
		{
			for (int part = 0; part < SongAudio::NumParts; part++)
			{
				m_partGain[part] += jlimit(-gainStep, gainStep, targets[part] - m_partGain[part]);
			}
			m_volumeGain += jlimit(-gainStep, gainStep, volume - m_volumeGain);
		}
		const int64 index = (int64)std::floor(voice.position);
		const float fraction = (float)(voice.position - (double)index);
		if (index < data.length + 2)
		{
			float left = 0.0f, right = 0.0f;
			for (int part = 0; part < SongAudio::NumParts; part++)
			{
				if (data.present[part] && m_partGain[part] > 0.0f)
				{
					const AudioBuffer<float>& buffer = data.buffers[part];
					const int length = buffer.getNumSamples();
					left += m_partGain[part] * SampleAt(buffer.getReadPointer(0), length, index, fraction);
					right += m_partGain[part] * SampleAt(buffer.getReadPointer(1), length, index, fraction);
				}
			}
			const float gain = voice.gain * m_volumeGain;
			if (numChannels >= 2)
			{
				output[0][i] += gain * left;
				output[1][i] += gain * right;
			}
			else if (numChannels == 1)
			{
				output[0][i] += gain * 0.5f * (left + right);
			}
		}
		voice.position += ratio;
	}
}

void SongAudioPlayer::Render(float* const* output, int numChannels, int numSamples, double sampleRate, double nowMs, double latencyMs)
{
	const SpinLock::ScopedTryLockType lock(m_lock);
	if (!lock.isLocked() || m_data == nullptr || numChannels < 1 || sampleRate <= 0.0)
	{
		return; // (a song is being put in or taken out: silence for this block)
	}
	const Data& data = *m_data;
	SongClock* clock = m_clock.load();
	const SongTimeline timeline = clock != nullptr ? clock->GetTimeline() : SongTimeline();
	const bool play = m_enabled.load() && timeline.playing;
	const double ratio = data.sampleRate / sampleRate;
	if (play)
	{
		// where the song is when the first sample of this block is heard
		const double expected = (timeline.songSeconds + (nowMs + latencyMs - timeline.wallMs) / 1000.0) * data.sampleRate;
		if (!m_running || timeline.serial != m_serial ||
			std::abs(expected - m_current.position) > ResyncSeconds * data.sampleRate)
		{
			// started, jumped, or drifted apart: from the place of the clock; what sounded fades out
			if (m_running && m_current.gain > 0.0f)
			{
				m_previous = m_current;
				m_previous.active = true;
			}
			m_current.position = (ratio == 1.0) ? std::round(expected) : expected;
			m_current.gain = 0.0f;
			m_current.active = true;
			m_running = true;
			m_serial = timeline.serial;
		}
	}
	else if (m_running)
	{
		// stopped: what sounded fades out
		m_previous = m_current;
		m_previous.active = m_current.gain > 0.0f;
		m_current.active = false;
		m_running = false;
	}
	if (m_previous.active)
	{
		renderVoice(m_previous, false, output, numChannels, numSamples, ratio, sampleRate);
	}
	if (m_running && m_current.active)
	{
		renderVoice(m_current, true, output, numChannels, numSamples, ratio, sampleRate);
	}
}

//==============================================================================
// The audio output

void SongAudioPlayer::SetNext(AudioIODeviceCallback* next)
{
	AudioIODeviceCallback* old = nullptr;
	AudioIODevice* device = nullptr;
	{
		const SpinLock::ScopedLockType lock(m_nextLock);
		if (next == m_next)
		{
			return;
		}
		old = m_next;
		m_next = nullptr; // (not called while it is told about the device)
		device = m_device;
	}
	if (old != nullptr && device != nullptr)
	{
		old->audioDeviceStopped();
	}
	if (next != nullptr && device != nullptr)
	{
		next->audioDeviceAboutToStart(device);
	}
	const SpinLock::ScopedLockType lock(m_nextLock);
	m_next = next;
}

void SongAudioPlayer::audioDeviceAboutToStart(AudioIODevice* device)
{
	m_deviceRate = device->getCurrentSampleRate();
	m_latencyMs = device->getCurrentSampleRate() > 0.0 ?
		device->getOutputLatencyInSamples() * 1000.0 / device->getCurrentSampleRate() : 0.0;
	AudioIODeviceCallback* next = nullptr;
	{
		const SpinLock::ScopedLockType lock(m_nextLock);
		m_device = device;
		next = m_next;
	}
	if (next != nullptr)
	{
		next->audioDeviceAboutToStart(device);
	}
}

void SongAudioPlayer::audioDeviceStopped()
{
	AudioIODeviceCallback* next = nullptr;
	{
		const SpinLock::ScopedLockType lock(m_nextLock);
		m_device = nullptr;
		next = m_next;
	}
	if (next != nullptr)
	{
		next->audioDeviceStopped();
	}
}

void SongAudioPlayer::audioDeviceIOCallbackWithContext(const float* const* inputChannelData, int numInputChannels,
	float* const* outputChannelData, int numOutputChannels, int numSamples, const AudioIODeviceCallbackContext& context)
{
	bool rendered = false;
	{
		const SpinLock::ScopedTryLockType lock(m_nextLock);
		if (lock.isLocked() && m_next != nullptr)
		{
			m_next->audioDeviceIOCallbackWithContext(inputChannelData, numInputChannels, outputChannelData, numOutputChannels, numSamples, context);
			rendered = true;
		}
	}
	if (!rendered)
	{
		for (int ch = 0; ch < numOutputChannels; ch++)
		{
			if (outputChannelData[ch] != nullptr)
			{
				FloatVectorOperations::clear(outputChannelData[ch], numSamples);
			}
		}
	}
	// (the recording sounds on the first two channels)
	if (numOutputChannels >= 1 && outputChannelData[0] != nullptr && (numOutputChannels < 2 || outputChannelData[1] != nullptr))
	{
		Render(outputChannelData, jmin(2, numOutputChannels), numSamples, m_deviceRate.load(), Time::getMillisecondCounterHiRes(), m_latencyMs.load());
	}
}
