#!/usr/bin/env python3
"""
Measures on the piano (Yamaha CSP-170) what its sound controllers do: plays single notes
on the piano over MIDI with different values of a controller, records the sound of the
piano from its USB audio input, and works out the change. XG gives no units for these
controllers; the built-in synthesizer of the program uses the numbers measured here.

  python vezerlo_meres.py --list                the MIDI ports and audio inputs of the computer
  python vezerlo_meres.py --proba               does the sound arrive, does brightness work? (seconds)
  python vezerlo_meres.py [--csak fenyesseg,...] the whole measurement (about 6 minutes)
  python vezerlo_meres.py --wav <folder>        the analysis of recordings made earlier
  python vezerlo_meres.py --onteszt             the test of the script itself, without a piano

What is measured (the names of the groups for --csak):
  fenyesseg   CC 74: where the filter closes (cents for a step of the controller)
  rezonancia  CC 71: the gain at the cutoff of the filter (dB)
  felfutas    CC 73: the attack time, and how much longer it is than with 64
  elhalas     CC 72: the release time
  lecsenges   CC 75: the rate of the decay (vibraphone and nylon guitar)
  dob         the level of a drum note (XG Drum Setup): the curve in dB
  zengetes    the reverb: its level against the note by the send (CC 91), and its level
              and decay time by the type
  variation   the Variation effect used as a reverb: its level by the send (CC 94)
  korus       the chorus: how much it changes the level, how deep and how fast its
              beating is and how wide it makes the sound, by the send (CC 93) and by the type

Needs the packages mido, python-rtmidi, sounddevice and numpy, the piano on USB, and its
MIDI port free: ConPianist and Smart Pianist must not run. The piano plays the notes
aloud. It gets XG System On at the start and at the end (it is left with its defaults).

The result (a summary and the recordings as WAV files) is written beside the settings of
the program (%APPDATA%\\ConPianist\\Meres). The recordings are sounds of the instrument:
they must not be put into the repository.
"""
import argparse
import datetime
import math
import os
import sys
import time
import wave

import numpy as np

XG_SYSTEM_ON = ('sysex', [0x43, 0x10, 0x4C, 0x00, 0x00, 0x7E, 0x00])
SOUND_CONTROLLERS = (71, 72, 73, 74, 75)
DRUM_CHANNEL = 9
DRUM_NOTE = 38                   # snare
PRE_ROLL = 0.25                  # seconds recorded before the note
GROUPS = ['fenyesseg', 'rezonancia', 'felfutas', 'elhalas', 'lecsenges', 'dob', 'zengetes', 'variation', 'korus']
# XG voices of bank 0 (program numbers from 0)
VOICES = {'szinti': 81, 'vonos': 48, 'orgona': 16, 'vibrafon': 11, 'gitar': 24, 'fuvola': 73, 'negyszog': 80}
ENVELOPE_WINDOW = 0.010          # seconds
SHORTEST_TIME = 0.030            # a time below this is not used for the step (the window hides it)


# ---------------------------------------------------------------------------------------
# what to play

def melodic(group, voice, note, controls, value, hold, tail):
    messages = [('cc', 0, 0, 0), ('cc', 0, 32, 0), ('pc', 0, VOICES[voice]), ('cc', 0, 7, 100), ('cc', 0, 11, 127),
                ('cc', 0, 91, 0), ('cc', 0, 93, 0), ('cc', 0, 94, 0)]
    messages += [('cc', 0, number, controls.get(number, 64)) for number in SOUND_CONTROLLERS]
    return {'group': group, 'voice': voice, 'value': value, 'name': '%s_%s_%03d' % (group, voice, value),
            'messages': messages, 'channel': 0, 'note': note, 'velocity': 100, 'hold': hold, 'tail': tail}


# The reverb types measured (the two bytes of the type): the defaults of XG, and the ones
# the songs of the piano use as the reverb or as the Variation effect.
REVERB_TYPES = (0x0100, 0x0101, 0x0111, 0x0120, 0x0121, 0x0200, 0x0214, 0x0220, 0x0221, 0x0300, 0x0400)
REVERB_HOLD, REVERB_TAIL = 0.3, 4.0


def reverb_take(series, value, send, reverb_type, variation_send=0, variation_type=None):
    """A short organ note with a send to the reverb; with variation_type the Variation
    effect is of that type and a system effect, else as XG has it (a delay, not sent to)."""
    take = melodic('zengetes', 'orgona', 60, {}, value, REVERB_HOLD, REVERB_TAIL)
    take['voice'] = series
    take['name'] = 'zengetes_%s_%s' % (series, '%04X' % value if series == 'tipus' else '%03d' % value)
    messages = [m for m in take['messages'] if not (m[0] == 'cc' and m[2] in (7, 91, 94))]
    messages += [('cc', 0, 7, 127), ('cc', 0, 91, send), ('cc', 0, 94, variation_send),
                 ('sysex', [0x43, 0x10, 0x4C, 0x02, 0x01, 0x00, reverb_type >> 8, reverb_type & 0x7F]),
                 ('sysex', [0x43, 0x10, 0x4C, 0x02, 0x01, 0x40, (variation_type or 0x0500) >> 8, (variation_type or 0x0500) & 0x7F]),
                 ('sysex', [0x43, 0x10, 0x4C, 0x02, 0x01, 0x5A, 1 if variation_type else 0])]
    take['messages'] = messages
    # (the piano seems to mute an effect for a moment when its type or connection is set:
    # the first Variation take of the first measurement was dry)
    take['settle'] = 1.0
    return take


# The chorus types measured: the ones the songs of the piano use, and the first of the
# kinds they do not (celeste 1, flanger 1).
CHORUS_TYPES = (0x4100, 0x4111, 0x4200, 0x4208, 0x4210, 0x4211, 0x4300, 0x4410, 0x5700, 0x5710)
CHORUS_HOLD = 8.0  # (long: the beating of a celeste takes seconds)


def chorus_take(series, voice, value, send, chorus_type):
    """A long note with a send to the chorus (and none to the reverb). The voices are plain
    ones, which may have no beating of their own and are the same on the two sides: a
    flute (it is so in the SoundFonts) and a square wave (it may be so on the piano); the
    take of a voice with no send shows what the voice does by itself."""
    take = melodic('korus', voice, 60, {}, value, CHORUS_HOLD, 1.0)
    take['voice'] = '%s_%s' % (series, voice)
    take['name'] = 'korus_%s_%s' % (take['voice'], '%04X' % value if series == 'tipus' else '%03d' % value)
    messages = [m for m in take['messages'] if not (m[0] == 'cc' and m[2] in (7, 93))]
    messages += [('cc', 0, 7, 127), ('cc', 0, 93, send),
                 ('sysex', [0x43, 0x10, 0x4C, 0x02, 0x01, 0x20, chorus_type >> 8, chorus_type & 0x7F])]
    take['messages'] = messages
    take['settle'] = 1.0
    return take


def plan(groups):
    """The takes of the groups: (the messages sent first, the takes)."""
    takes = []
    if 'fenyesseg' in groups:
        for voice, note in (('szinti', 36), ('vonos', 48)):
            for value in (0, 16, 32, 48, 64, 80, 96, 112, 127):
                takes.append(melodic('fenyesseg', voice, note, {74: value}, value, 1.2, 0.8))
    if 'rezonancia' in groups:
        for value in (0, 32, 64, 96, 127):
            takes.append(melodic('rezonancia', 'szinti', 36, {74: 40, 71: value}, value, 1.2, 0.8))
    if 'felfutas' in groups:
        # (on the piano the attack of 96 and above is longer than 2.5 seconds: long notes)
        for voice, values in (('orgona', (0, 32, 64, 68, 72, 76, 80, 84, 88, 92, 96, 104, 112, 127)), ('vonos', (64, 80, 96, 112))):
            for value in values:
                takes.append(melodic('felfutas', voice, 60, {73: value}, value, 6.0, 0.8))
    if 'elhalas' in groups:
        for value in (0, 16, 32, 48, 56, 64, 72, 80, 88, 96, 104, 112, 120, 127):
            takes.append(melodic('elhalas', 'vonos', 60, {72: value}, value, 1.0, 8.0 if value >= 112 else 4.0))
    if 'lecsenges' in groups:
        # (the grand piano voice of the piano does not answer this controller)
        for voice in ('vibrafon', 'gitar'):
            for value in (0, 32, 64, 96, 127):
                takes.append(melodic('lecsenges', voice, 60, {75: value}, value, 3.0, 0.8))
    if 'dob' in groups:
        for value in (127, 112, 96, 80, 64, 48, 32):
            messages = [('cc', DRUM_CHANNEL, 91, 0), ('cc', DRUM_CHANNEL, 93, 0), ('cc', DRUM_CHANNEL, 94, 0),
                        ('sysex', [0x43, 0x10, 0x4C, 0x30, DRUM_NOTE, 0x02, value])]
            takes.append({'group': 'dob', 'voice': 'pergo', 'value': value, 'name': 'dob_pergo_%03d' % value,
                          'messages': messages, 'channel': DRUM_CHANNEL, 'note': DRUM_NOTE, 'velocity': 100,
                          'hold': 0.3, 'tail': 0.9})
    if 'zengetes' in groups:
        for send in (0, 16, 32, 48, 64, 96, 127):
            takes.append(reverb_take('kuldes', send, send, 0x0121))
        for reverb_type in REVERB_TYPES:
            takes.append(reverb_take('tipus', reverb_type, 127, reverb_type))
    if 'variation' in groups:
        # the Variation effect as a hall and a system effect, with no send to the reverb
        # (value: its send). The first take is there to see whether the first note after
        # the effect is switched over differs from the same note later.
        takes.append(reverb_take('variation_elso', 127, 0, 0x0121, 127, 0x0101))
        for send in (32, 64, 96, 127):
            takes.append(reverb_take('variation', send, 0, 0x0121, send, 0x0101))
    if 'korus' in groups:
        # (the first take: is the first note after the type is set as the same note later?)
        takes.append(chorus_take('elso', 'fuvola', 127, 127, 0x4211))
        for send in (0, 32, 64, 96):  # (127: among the types)
            takes.append(chorus_take('kuldes', 'fuvola', send, send, 0x4211))
        takes.append(chorus_take('kuldes', 'negyszog', 0, 0, 0x4211))
        for voice in ('fuvola', 'negyszog'):
            for chorus_type in CHORUS_TYPES:
                takes.append(chorus_take('tipus', voice, chorus_type, 127, chorus_type))
    return [XG_SYSTEM_ON], takes


# ---------------------------------------------------------------------------------------
# the analysis

def decibels(ratio):
    return 20.0 * math.log10(max(ratio, 1e-9))


def envelope(mono, rate):
    """The RMS level in a sliding window."""
    size = max(1, int(ENVELOPE_WINDOW * rate))
    sums = np.cumsum(np.concatenate(([0.0], mono.astype(np.float64) ** 2)))
    env = np.sqrt(np.maximum(sums[size:] - sums[:-size], 0.0) / size)
    return np.concatenate((np.zeros(size // 2), env))[:len(mono)]


def find_onset(env):
    """The index where the sound starts (2% of the peak); None: silence."""
    peak = float(env.max()) if len(env) else 0.0
    if peak < 1e-4:
        return None
    return int(np.argmax(env >= 0.02 * peak))


def attack_time(env, rate, onset, hold):
    """Seconds from the start of the sound to 70% of the peak it has while the note is held;
    None: the sound is still rising when the note ends (the attack is longer than the note)."""
    end = min(len(env), onset + int(hold * rate))
    width = int(0.3 * rate)
    middle = onset + int(0.7 * hold * rate)
    if float(env[end - width:end].mean()) > 1.19 * float(env[middle - width:middle].mean()):  # (1.5 dB)
        return None
    peak = float(env[onset:end].max())
    return int(np.argmax(env[onset:end] >= 0.7 * peak)) / rate


def release_time(env, rate, onset, hold):
    """Seconds from the note off to 30 dB below the level the note was held at; None: not
    reached. (The level at the very moment of the note off cannot be used: with a short
    release the sound may be gone by then.)"""
    off = onset + int(hold * rate)
    first, last = onset + int(0.5 * hold * rate), onset + int(0.8 * hold * rate)
    if off >= len(env) or last <= first:
        return None
    held = float(np.median(env[first:last]))
    below = env[last:] < held * 10 ** (-30 / 20.0)
    if held <= 0 or not below.any():
        return None
    return max(0, last + int(np.argmax(below)) - off) / rate


def decay_rate(env, rate, onset, hold):
    """dB per second between 0.2 s after the start and 0.2 s before the note off."""
    first, last = onset + int(0.2 * rate), onset + int((hold - 0.2) * rate)
    if last >= len(env) or env[first] <= 0:
        return None
    return (decibels(env[first]) - decibels(env[last])) / (hold - 0.4)


def harmonics(mono, rate, onset, hold, f0):
    """The power of the harmonics of the note in its sustained part: (frequencies, powers)."""
    segment = mono[onset + int(0.3 * rate):onset + int((hold - 0.1) * rate)].astype(np.float64)
    power = np.abs(np.fft.rfft(segment * np.hanning(len(segment)))) ** 2
    hz = rate / float(len(segment))
    freqs, powers = [], []
    k = 1
    while k * f0 * 1.03 < min(18000.0, rate / 2.0):
        low, high = int(k * f0 * 0.97 / hz), int(k * f0 * 1.03 / hz) + 1
        freqs.append(k * f0)
        powers.append(power[low:high + 1].sum())
        k += 1
    return np.array(freqs), np.array(powers)


def cutoff(freqs, powers, reference):
    """Where the take falls 3 dB below the reference take (Hz, between the harmonics on a
    log scale); 0: already at the first harmonic; None: nowhere (or no harmonic to judge by)."""
    valid = reference > reference.max() * 1e-7
    ratio = 10.0 * np.log10(np.maximum(powers, 1e-30) / np.maximum(reference, 1e-30))
    index = [i for i in range(len(freqs)) if valid[i]]
    for n, i in enumerate(index):
        following = index[n + 1] if n + 1 < len(index) else None
        if ratio[i] < -3.0 and (following is None or ratio[following] < -3.0):
            if n == 0:
                return 0.0
            before = index[n - 1]
            part = (ratio[before] + 3.0) / (ratio[before] - ratio[i])
            return float(freqs[before] * (freqs[i] / freqs[before]) ** part)
    return None


def high_share(freqs, powers, above=3000.0):
    """The power of the harmonics above a frequency, in dB relative to all of them."""
    return 10.0 * math.log10(max(powers[freqs >= above].sum(), 1e-30) / max(powers.sum(), 1e-30))


def reverb_measure(mono, rate, onset, hold):
    """The sound after a short note: (the power in the 0.1..0.3 s after the note off, the
    power while the note sounds, the decay time for 60 dB in seconds or None). The decay
    time is from the backward integral of the power (Schroeder), between -5 and -25 dB
    (-15 where it does not get that far), after taking the noise of the last 0.3 s off."""
    off = onset + int(hold * rate)
    power = mono.astype(np.float64) ** 2
    note = float(power[onset + int(0.05 * rate):off - int(0.02 * rate)].mean())
    early = float(power[off + int(0.1 * rate):off + int(0.3 * rate)].mean())
    tail = power[off + int(0.1 * rate):]
    noise = float(tail[-int(0.3 * rate):].mean())
    remaining = np.cumsum((tail - noise)[::-1])[::-1]
    decay = None
    if remaining[0] > 0:
        level = 10.0 * np.log10(np.maximum(remaining, 1e-30) / remaining[0])
        first = int(np.argmax(level <= -5.0))
        for bottom in (-25.0, -15.0):
            last = int(np.argmax(level <= bottom))
            if level[first] <= -5.0 and last > first + int(0.02 * rate):
                slope = np.polyfit(np.arange(first, last) / float(rate), level[first:last], 1)[0]
                if slope < 0:
                    decay = -60.0 / slope
                break
    return early, note, decay


def chorus_measure(audio, rate, onset, hold, f0):
    """A held note with a chorus: (the level in dB, the depth of the beating of the left
    channel in dB, its rate in Hz or None, the correlation of the two channels, the spread
    of the pitch in cents: the width of the fundamental in the spectrum of the left
    channel, which the moving delay of a chorus makes wider). The
    beating is that of the level (in 50 ms windows, which hide the periods of the note);
    its rate is from the autocorrelation of the level: the lag of its highest peak (a deep
    chorus makes several waves of the level in one turn of its LFO, which are not alike; a
    beating slower than one in 4 seconds is not found in a note of 8)."""
    first, last = onset + int(0.5 * rate), onset + int((hold - 0.3) * rate)
    left, right = audio[first:last, 0].astype(np.float64), audio[first:last, -1].astype(np.float64)
    level = 10.0 * math.log10(max(float(((left + right) ** 2).mean()) / 4.0, 1e-30))
    denominator = math.sqrt(float((left ** 2).sum()) * float((right ** 2).sum()))
    correlation = float((left * right).sum()) / denominator if denominator > 0 else 1.0
    hop = max(1, rate // 100)
    size = int(0.05 * rate)
    sums = np.cumsum(np.concatenate(([0.0], audio[:, 0].astype(np.float64) ** 2)))
    power = (sums[size:] - sums[:-size]) / size  # (the window that starts at each sample)
    env_db = 10.0 * np.log10(np.maximum(power[first:last - size:hop], 1e-18))
    depth = float(np.percentile(env_db, 95) - np.percentile(env_db, 5))
    beat = None
    x = env_db - env_db.mean()
    if depth >= 0.3 and len(x) > 100:
        full = np.correlate(x, x, 'full')[len(x) - 1:]
        lags = np.arange(len(x))
        normal = full / np.maximum(len(x) - lags, 1) / max(full[0] / len(x), 1e-30)
        low, high = 10, int(len(x) * 0.6)
        peaks = [i for i in range(low + 1, high - 1) if normal[i] > normal[i - 1] and normal[i] >= normal[i + 1]]
        if peaks:
            best = max(normal[i] for i in peaks)
            if best >= 0.3:
                beat = 100.0 / next(i for i in peaks if normal[i] >= 0.97 * best) * (rate / 100.0 / hop)
    spectrum = np.abs(np.fft.rfft(left * np.hanning(len(left)))) ** 2
    freqs = np.fft.rfftfreq(len(left), 1.0 / rate)
    band = (freqs > f0 * 0.97) & (freqs < f0 * 1.03)
    weight = spectrum[band]
    centre = float((weight * freqs[band]).sum() / max(weight.sum(), 1e-30))
    spread = math.sqrt(float((weight * (freqs[band] - centre) ** 2).sum() / max(weight.sum(), 1e-30))) / f0 * 1731.0
    return level, depth, beat, correlation, spread


def step(values, numbers):
    """The slope of the numbers over the values (least squares); None: fewer than 3 points."""
    if len(values) < 3:
        return None
    return float(np.polyfit(np.array(values, dtype=float), np.array(numbers, dtype=float), 1)[0])


def note_frequency(note):
    return 440.0 * 2 ** ((note - 69) / 12.0)


def analyse(results):
    """results: [(take, stereo samples, sample rate)]. Returns (the lines of the report, numbers)."""
    lines, numbers = [], {}
    measured = {}
    for take, audio, rate in results:
        mono = audio.mean(axis=1) if audio.ndim == 2 else audio
        env = envelope(mono, rate)
        onset = find_onset(env)
        item = {'take': take, 'mono': mono, 'audio': audio if audio.ndim == 2 else np.stack((audio, audio), axis=1), 'env': env, 'rate': rate,
                'onset': onset, 'peak': float(env.max()) if len(env) else 0.0}
        if onset is not None and take['group'] in ('fenyesseg', 'rezonancia'):
            item['harmonics'] = harmonics(mono, rate, onset, take['hold'], note_frequency(take['note']))
        measured.setdefault((take['group'], take['voice']), []).append(item)

    def silent(item):
        if item['onset'] is None:
            lines.append('  %3d   nincs hang' % item['take']['value'])
            return True
        return False

    for (group, voice), items in measured.items():
        items.sort(key=lambda item: item['take']['value'])
        by_value = {item['take']['value']: item for item in items}
        if group == 'fenyesseg':
            lines.append('\nFényesség (CC 74), %s – a 127-es értékhez képest' % voice)
            lines.append('  érték  szűrő (Hz)  3 kHz fölött (dB)  szint (dB)')
            reference = by_value.get(127)
            if reference is None or reference['onset'] is None:
                lines.append('  nincs hang a 127-es értéknél')
                continue
            ref_freqs, ref_powers = reference['harmonics']
            xs, ys = [], []
            for item in items:
                if silent(item):
                    continue
                freqs, powers = item['harmonics']
                fc = cutoff(freqs, powers, ref_powers)
                text = '-' if fc is None else '< %.0f' % freqs[0] if fc == 0 else '%.0f' % fc
                if fc:
                    xs.append(item['take']['value'])
                    ys.append(1200.0 * math.log2(fc))
                lines.append('  %3d   %9s   %8.1f           %6.1f' % (item['take']['value'], text,
                             high_share(freqs, powers) - high_share(ref_freqs, ref_powers), decibels(item['peak'] / reference['peak'])))
            slope = step(xs, ys)
            numbers['fenyesseg_' + voice] = slope
            lines.append('  lépés: ' + ('%.0f cent értékenként (%d pontból: %s)' % (slope, len(xs), ', '.join(map(str, xs))) if slope is not None
                                         else 'nem számolható (kevés pont)'))
        elif group == 'rezonancia':
            lines.append('\nRezonancia (CC 71), %s, fényesség 40 – a 64-es értékhez képest' % voice)
            lines.append('  érték  legnagyobb kiemelés (dB)  helye (Hz)  szint (dB)')
            reference = by_value.get(64)
            if reference is None or reference['onset'] is None:
                lines.append('  nincs hang a 64-es értéknél')
                continue
            ref_powers = reference['harmonics'][1]
            valid = ref_powers > ref_powers.max() * 1e-5
            for item in items:
                if silent(item):
                    continue
                freqs, powers = item['harmonics']
                ratio = 10.0 * np.log10(np.maximum(powers, 1e-30) / np.maximum(ref_powers, 1e-30))
                ratio[~valid] = -999.0
                best = int(np.argmax(ratio))
                numbers['rezonancia_%d' % item['take']['value']] = float(ratio[best])
                lines.append('  %3d   %10.1f               %7.0f     %6.1f' % (item['take']['value'], ratio[best], freqs[best],
                             decibels(item['peak'] / reference['peak'])))
        elif group in ('felfutas', 'elhalas'):
            attack = group == 'felfutas'
            lines.append('\n%s, %s' % ('Felfutás (CC 73)' if attack else 'Elhalás (CC 72)', voice))
            lines.append('  érték  idő (ms)' + ('   a 64-eshez képest (ms)' if attack else ''))
            xs, ys = [], []
            measure = attack_time if attack else release_time
            base = by_value.get(64)
            base = measure(base['env'], base['rate'], base['onset'], base['take']['hold']) if base and base['onset'] is not None else None
            for item in items:
                if silent(item):
                    continue
                seconds = measure(item['env'], item['rate'], item['onset'], item['take']['hold'])
                longest = item['take']['hold'] if attack else item['take']['tail']
                text = '%7.0f' % (seconds * 1000) if seconds is not None else '   > %.0f' % (longest * 1000)
                if attack and seconds is not None and base is not None:
                    text += '   %+7.0f' % ((seconds - base) * 1000)
                    numbers['felfutas_tobblet_%s_%d' % (voice, item['take']['value'])] = seconds - base
                lines.append('  %3d   %s' % (item['take']['value'], text))
                if seconds is not None and seconds >= SHORTEST_TIME:
                    xs.append(item['take']['value'])
                    ys.append(1200.0 * math.log2(seconds))
            slope = step(xs, ys)
            numbers[group + '_' + voice] = slope
            lines.append('  lépés: ' + ('%.0f timecent értékenként (%d pontból: %s; 1200 = kétszer annyi idő)' % (slope, len(xs), ', '.join(map(str, xs)))
                                         if slope is not None else 'nem számolható (kevés pont %.0f ms fölött)' % (SHORTEST_TIME * 1000)))
        elif group == 'lecsenges':
            lines.append('\nLecsengés (CC 75), %s' % voice)
            lines.append('  érték  halkulás (dB/s)')
            xs, ys = [], []
            for item in items:
                if silent(item):
                    continue
                rate = decay_rate(item['env'], item['rate'], item['onset'], item['take']['hold'])
                lines.append('  %3d   %s' % (item['take']['value'], '%7.1f' % rate if rate is not None else '      -'))
                if rate is not None and rate > 0.5:
                    xs.append(item['take']['value'])
                    ys.append(-1200.0 * math.log2(rate))
            slope = step(xs, ys)
            numbers['lecsenges_' + voice] = slope
            lines.append('  lépés: ' + ('%.0f timecent értékenként (%d pontból)' % (slope, len(xs)) if slope is not None else 'nem számolható'))
        elif group == 'zengetes':
            titles = {'kuldes': 'Zengetés a küldés (CC 91) szerint, 0121-es típus', 'tipus': 'Zengetés a típus szerint, 127-es küldés',
                      'variation': 'Variation effekt zengetésként (0101-es típus, rendszereffekt; zengetésküldés 0), a küldése (CC 94) szerint',
                      'variation_elso': 'Variation effekt zengetésként: az első hang az átkapcsolás után (CC 94: 127)'}
            lines.append('\n%s' % titles.get(voice, voice))
            lines.append('  %s  zengés a hanghoz képest (dB)  lecsengés 60 dB-re (s)' % ('típus' if voice == 'tipus' else 'érték'))
            # the sound of the voice itself after the note off: the take with no send
            dry = [i for i in measured.get(('zengetes', 'kuldes'), []) if i['take']['value'] == 0 and i['onset'] is not None]
            dry_early = reverb_measure(dry[0]['mono'], dry[0]['rate'], dry[0]['onset'], REVERB_HOLD)[0] if dry else 0.0
            for item in items:
                if silent(item):
                    continue
                value = item['take']['value']
                early, note, decay = reverb_measure(item['mono'], item['rate'], item['onset'], item['take']['hold'])
                label = '%04X ' % value if voice == 'tipus' else ' %3d ' % value
                wet = early - dry_early
                if wet <= dry_early or note <= 0:  # (less than 3 dB above the voice itself)
                    lines.append('  %s  nem mérhető (a hang saját lecsengése: %.1f dB)' % (label, 10 * math.log10(max(dry_early, 1e-30) / max(note, 1e-30))))
                    continue
                level = 10 * math.log10(wet / note)
                numbers['zengetes_%s_%s' % (voice, label.strip())] = level
                if decay is not None:
                    numbers['zengetes_ido_%s_%s' % (voice, label.strip())] = decay
                lines.append('  %s     %7.1f                     %s' % (label, level, '%5.2f' % decay if decay is not None else '    -'))
        elif group == 'korus':
            series, instrument = voice.split('_')
            titles = {'kuldes': 'Kórus a küldés (CC 93) szerint, 4211-es típus', 'tipus': 'Kórus a típus szerint, 127-es küldés',
                      'elso': 'Kórus: az első hang a típus beállítása után (4211, küldés 127)'}
            lines.append('\n%s – %s' % (titles.get(series, series), instrument))
            lines.append('  %s  szint (dB)  lebegés mélysége (dB)  sebessége (Hz)  a két csatorna egyezése  hangmagasság szórása (cent)' % ('típus' if series == 'tipus' else 'érték'))
            # (what the voice does by itself: its take with no send)
            dry = [i for i in measured.get(('korus', 'kuldes_' + instrument), []) if i['take']['value'] == 0 and i['onset'] is not None]
            dry_level = chorus_measure(dry[0]['audio'], dry[0]['rate'], dry[0]['onset'], CHORUS_HOLD, note_frequency(dry[0]['take']['note']))[0] if dry else None
            for item in items:
                if silent(item):
                    continue
                value = item['take']['value']
                level, depth, beat, correlation, spread = chorus_measure(item['audio'], item['rate'], item['onset'], item['take']['hold'],
                                                                         note_frequency(item['take']['note']))
                label = '%04X' % value if series == 'tipus' else '%3d' % value
                numbers['korus_%s_%s' % (voice, label.strip())] = (level - dry_level if dry_level is not None else None, depth, beat, correlation, spread)
                lines.append('  %-5s  %s      %6.1f               %s           %5.2f                 %5.1f' % (label, '%+6.1f' % (level - dry_level) if dry_level is not None else '     -',
                             depth, '%5.2f' % beat if beat is not None else '    -', correlation, spread))
            if dry_level is None:
                lines.append('  (a szint a 0-s küldés felvételéhez képest értendő; az most nincs meg)')
        elif group == 'dob':
            lines.append('\nDobhang hangereje (Drum Setup, %d-as hang) – a 127-es értékhez képest' % DRUM_NOTE)
            lines.append('  érték  szint (dB)   20·log(érték/127)   40·log(érték/127)')
            reference = by_value.get(127)
            if reference is None or reference['onset'] is None:
                lines.append('  nincs hang a 127-es értéknél')
                continue
            for item in items:
                if silent(item):
                    continue
                level = decibels(item['peak'] / reference['peak'])
                numbers['dob_%d' % item['take']['value']] = level
                value = item['take']['value']
                lines.append('  %3d   %7.1f      %7.1f             %7.1f' % (value, level, decibels(value / 127.0), 2 * decibels(value / 127.0)))
    return lines, numbers


# ---------------------------------------------------------------------------------------
# the piano, recordings, and a model of an instrument for the test

def write_wav(path, audio, rate):
    with wave.open(path, 'wb') as out:
        out.setnchannels(audio.shape[1])
        out.setsampwidth(2)
        out.setframerate(rate)
        out.writeframes((np.clip(audio, -1.0, 1.0) * 32767.0).astype('<i2').tobytes())


def read_wav(path):
    with wave.open(path, 'rb') as wav:
        if wav.getsampwidth() != 2:
            raise ValueError('16 bites WAV kell: %s' % path)
        data = np.frombuffer(wav.readframes(wav.getnframes()), dtype='<i2').astype(np.float32) / 32768.0
        return data.reshape(-1, wav.getnchannels()), wav.getframerate()


class PianoRig:
    """Plays on the piano over MIDI and records its USB audio."""

    def __init__(self, port_name, device, rate, folder):
        import mido
        import sounddevice
        self.mido, self.sd = mido, sounddevice
        self.output = mido.open_output(port_name)
        self.device, self.rate, self.folder = device, rate, folder

    def close(self):
        self.output.close()

    def send(self, messages):
        for message in messages:
            if message[0] == 'cc':
                self.output.send(self.mido.Message('control_change', channel=message[1], control=message[2], value=message[3]))
            elif message[0] == 'pc':
                self.output.send(self.mido.Message('program_change', channel=message[1], program=message[2]))
            else:
                self.output.send(self.mido.Message('sysex', data=message[1]))
        time.sleep(0.5 if messages and messages[0] == XG_SYSTEM_ON else 0.15)

    def take(self, take):
        self.send(take['messages'])
        time.sleep(take.get('settle', 0.0))
        frames = int((PRE_ROLL + take['hold'] + take['tail']) * self.rate)
        audio = self.sd.rec(frames, samplerate=self.rate, channels=2, dtype='float32', device=self.device)
        time.sleep(PRE_ROLL)
        self.output.send(self.mido.Message('note_on', channel=take['channel'], note=take['note'], velocity=take['velocity']))
        time.sleep(take['hold'])
        self.output.send(self.mido.Message('note_off', channel=take['channel'], note=take['note'], velocity=0))
        self.sd.wait()
        if self.folder:
            write_wav(os.path.join(self.folder, take['name'] + '.wav'), audio, self.rate)
        return audio, self.rate


class WavRig:
    """Recordings made earlier (the names of the files are the names of the takes)."""

    def __init__(self, folder):
        self.folder = folder

    def close(self):
        pass

    def send(self, messages):
        pass

    def take(self, take):
        path = os.path.join(self.folder, take['name'] + '.wav')
        if not os.path.exists(path):
            return np.zeros((1000, 2), dtype=np.float32), 44100
        return read_wav(path)


class FakeRig:
    """A simple instrument with known answers to the controllers (for --onteszt)."""
    BRIGHTNESS_CENTS, ATTACK_TIMECENTS, RELEASE_TIMECENTS, DECAY_TIMECENTS, RESONANCE_DB = 80.0, 100.0, 60.0, 50.0, 0.2
    RATE = 44100

    REVERB_SECONDS = {1: 2.0, 2: 0.7, 3: 1.2, 4: 1.5}  # the decay time of the kinds of reverb
    REVERB_GAIN = 0.3
    CHORUS = {0x41: (0.6, 0.002), 0x42: (0.3, 0.004), 0x43: (0.2, 0.001), 0x44: (0.8, 0.003), 0x57: (0.4, 0.0025)}  # Hz, seconds
    CHORUS_GAIN = 0.7

    def __init__(self, silent=False):
        self.silent = silent
        self.controls, self.programs, self.drum_levels = {}, {}, {}
        self.effects = {0x00: 0x0100, 0x20: 0x4100, 0x40: 0x0500, 0x5A: 0}
        self.random = np.random.RandomState(1)

    def close(self):
        pass

    def send(self, messages):
        for message in messages:
            if message == XG_SYSTEM_ON:
                self.controls, self.programs, self.drum_levels = {}, {}, {}
                self.effects = {0x00: 0x0100, 0x20: 0x4100, 0x40: 0x0500, 0x5A: 0}
            elif message[0] == 'sysex' and message[1][:5] == [0x43, 0x10, 0x4C, 0x02, 0x01]:
                data = message[1][6:]
                self.effects[message[1][5]] = (data[0] << 8) | data[1] if len(data) > 1 else data[0]
            elif message[0] == 'cc':
                self.controls[(message[1], message[2])] = message[3]
            elif message[0] == 'pc':
                self.programs[message[1]] = message[2]
            elif message[0] == 'sysex' and message[1][:4] == [0x43, 0x10, 0x4C, 0x30] and message[1][5] == 0x02:
                self.drum_levels[message[1][4]] = message[1][6]

    def take(self, take):
        self.send(take['messages'])
        rate = self.RATE
        count = int((PRE_ROLL + take['hold'] + take['tail']) * rate)
        t = np.arange(count) / float(rate) - PRE_ROLL
        out = self.random.randn(count) * 1e-5
        if self.silent:
            return np.stack((out, out), axis=1).astype(np.float32), rate
        channel = take['channel']
        if channel == DRUM_CHANNEL:
            gain = (self.drum_levels.get(take['note'], 127) / 127.0) ** 2
            out += np.where(t >= 0, self.random.randn(count) * 0.3 * gain * np.exp(-np.maximum(t, 0) / 0.05), 0.0)
            return np.stack((out, out), axis=1).astype(np.float32), rate
        control = lambda number: self.controls.get((channel, number), 64) - 64
        f0 = note_frequency(take['note'])
        fc = 4000.0 * 2 ** (control(74) * self.BRIGHTNESS_CENTS / 1200.0)
        q = 0.7071 * 10 ** (control(71) * self.RESONANCE_DB / 20.0)
        program = self.programs.get(channel, 0)
        partials = []
        for k in range(1, (8 if program in (16, 73, 80) else int(18000.0 / f0)) + 1):  # (these voices: a few harmonics)
            x = k * f0 / fc
            gain = 1.0 / math.sqrt((1 - x * x) ** 2 + (x / q) ** 2)
            if gain / k > 1e-6:
                partials.append((k, gain / k))

        def sound(times):
            total = np.zeros(len(times))
            for k, gain in partials:
                total += np.sin(2 * math.pi * k * f0 * times) * gain
            return total

        tone = sound(t)
        attack = 0.060 * 2 ** (control(73) * self.ATTACK_TIMECENTS / 1200.0)
        release = (0.030 if self.programs.get(channel, 0) == 16 else 0.200) * 2 ** (control(72) * self.RELEASE_TIMECENTS / 1200.0)
        env = np.clip(t / attack, 0.0, 1.0)
        if self.programs.get(channel, 0) in (0, 11, 24):  # (these voices decay while held)
            rate_db = 6.0 * 2 ** (-control(75) * self.DECAY_TIMECENTS / 1200.0)
            env = env * 10 ** (-rate_db * np.maximum(t, 0) / 20.0)
        hold = take['hold']
        at_off = env[min(count - 1, int((PRE_ROLL + hold) * rate))]
        env = np.where(t >= hold, at_off * 10 ** (-30.0 * np.maximum(t - hold, 0.0) / release / 20.0), env)
        dry = tone * env * 0.2
        out += dry
        # the reverb: noise that decays, driven by the level of the note; the Variation
        # effect is a second one where it is a reverb and a system effect
        sends = [(self.controls.get((channel, 91), 40), self.effects[0x00])]
        if self.effects[0x5A] == 1 and (self.effects[0x40] >> 8) in self.REVERB_SECONDS:
            sends.append((self.controls.get((channel, 94), 0), self.effects[0x40]))
        for send, kind in sends:
            seconds = self.REVERB_SECONDS.get(kind >> 8, 0.0)
            if send > 0 and seconds > 0:
                size = int(seconds * 1.5 * rate)
                # (the same response for every take of a kind: the levels can be compared)
                response = np.random.RandomState(kind >> 8).randn(size) * np.exp(-6.908 * np.arange(size) / (seconds * rate))
                response /= math.sqrt(float((response ** 2).sum()))
                wet = np.convolve(dry[::8], response[::8])[:len(dry[::8])]
                out += np.repeat(wet, 8)[:count] * self.REVERB_GAIN * send / 127.0
        left, right = out, out
        chorus = self.CHORUS.get(self.effects[0x20] >> 8)
        chorus_send = self.controls.get((channel, 93), 0)
        if chorus is not None and chorus_send > 0:
            # a copy with a delay that an LFO moves, a quarter of a period apart on the two sides
            beat, depth = chorus
            copies = []
            for phase in (0.0, math.pi / 2):
                delay = 0.010 + depth * np.sin(2 * math.pi * beat * t + phase)
                copies.append(sound(t - delay) * env * 0.2 * self.CHORUS_GAIN * chorus_send / 127.0)
            left, right = out + copies[0], out + copies[1]
        return np.stack((left, right), axis=1).astype(np.float32), rate


def measure(rig, groups, show=print):
    init, takes = plan(groups)
    rig.send(init)
    results = []
    for index, take in enumerate(takes):
        audio, rate = rig.take(take)
        results.append((take, audio, rate))
        if show:
            show('%2d/%d  %s' % (index + 1, len(takes), take['name']))
    rig.send(init)
    return results


def probe(rig):
    """Two takes: brightness 64 and 0. Returns (sound arrives, the change above 3 kHz in dB)."""
    init, takes = plan(['fenyesseg'])
    wanted = [t for t in takes if t['voice'] == 'szinti' and t['value'] in (64, 0)]
    rig.send(init)
    found = {}
    for take in sorted(wanted, key=lambda t: -t['value']):
        audio, rate = rig.take(take)
        mono = audio.mean(axis=1)
        env = envelope(mono, rate)
        onset = find_onset(env)
        peak = decibels(float(np.abs(audio).max()))
        print('fényesség %3d: csúcs %.1f dBFS%s' % (take['value'], peak, '' if onset is not None else '  (nincs hang)'))
        if onset is not None:
            found[take['value']] = high_share(*harmonics(mono, rate, onset, take['hold'], note_frequency(take['note'])))
    rig.send(init)
    if 64 not in found:
        return False, None
    return True, (found[0] - found[64]) if 0 in found else None


# ---------------------------------------------------------------------------------------

def self_test():
    failed = []

    def check(what, ok):
        print('%s  %s' % ('ok  ' if ok else 'HIBA', what))
        if not ok:
            failed.append(what)

    def near(got, expected, tolerance=0.10):
        return got is not None and abs(got - expected) <= abs(expected) * tolerance

    init, takes = plan(GROUPS)
    check('a terv: %d felvétel, %.0f másodperc hang' % (len(takes), sum(PRE_ROLL + t['hold'] + t['tail'] for t in takes)), len(takes) == 121)
    check('a felvételek neve egyedi', len(set(t['name'] for t in takes)) == len(takes))
    check('minden felvétel beállítja mind az öt vezérlőt', all(sum(1 for m in t['messages'] if m[0] == 'cc' and m[2] in SOUND_CONTROLLERS) == 5
                                                              for t in takes if t['channel'] == 0))
    lines, numbers = analyse(measure(FakeRig(), GROUPS, show=None))
    fake = FakeRig
    for voice in ('szinti', 'vonos'):
        check('fényesség, %s: %.0f cent (várt %.0f)' % (voice, numbers.get('fenyesseg_' + voice) or 0, fake.BRIGHTNESS_CENTS),
              near(numbers.get('fenyesseg_' + voice), fake.BRIGHTNESS_CENTS))
    for voice in ('vonos', 'orgona'):
        check('felfutás, %s: %.0f timecent (várt %.0f)' % (voice, numbers.get('felfutas_' + voice) or 0, fake.ATTACK_TIMECENTS),
              near(numbers.get('felfutas_' + voice), fake.ATTACK_TIMECENTS))
    check('elhalás: %.0f timecent (várt %.0f)' % (numbers.get('elhalas_vonos') or 0, fake.RELEASE_TIMECENTS),
          near(numbers.get('elhalas_vonos'), fake.RELEASE_TIMECENTS))
    check('lecsengés: %.0f timecent (várt %.0f)' % (numbers.get('lecsenges_vibrafon') or 0, fake.DECAY_TIMECENTS),
          near(numbers.get('lecsenges_vibrafon'), fake.DECAY_TIMECENTS))
    hall, room = numbers.get('zengetes_ido_tipus_0100'), numbers.get('zengetes_ido_tipus_0200')
    check('zengetés: a Hall lecsengése %.2f s (várt %.1f), a Roomé %.2f s (várt %.1f)' % (hall or 0, fake.REVERB_SECONDS[1], room or 0, fake.REVERB_SECONDS[2]),
          near(hall, fake.REVERB_SECONDS[1], 0.25) and near(room, fake.REVERB_SECONDS[2], 0.25))
    half = (numbers.get('zengetes_kuldes_64') or 0) - (numbers.get('zengetes_kuldes_127') or 99)
    check('zengetés: 64-es küldésnél %.1f dB a 127-eshez képest (várt %.1f)' % (half, decibels(64 / 127.0)), abs(half - decibels(64 / 127.0)) < 1.0)
    check('a Variation mérése külön csoport, 5 felvétel 1 s várakozással', len(plan(['variation'])[1]) == 5 and all(t.get('settle') == 1.0 for t in plan(['variation', 'zengetes'])[1]))
    same = (numbers.get('zengetes_variation_127') or 99) - (numbers.get('zengetes_tipus_0101') or 0)
    check('zengetés: a Variation zengetésként ugyanakkora (%.1f dB eltérés)' % same, abs(same) < 1.0)
    check('zengetés: 0-s küldésnél nem mér zengést', 'zengetes_kuldes_0' not in numbers and any('nem mérhető' in line for line in lines))
    chorus1, celeste = numbers.get('korus_tipus_fuvola_4100'), numbers.get('korus_tipus_negyszog_4200')
    check('kórus: a lebegés sebessége %.2f Hz (várt %.1f), a Celeste-é %.2f Hz (várt %.1f)' % (chorus1[2] or 0, fake.CHORUS[0x41][0], celeste[2] or 0, fake.CHORUS[0x42][0]),
          chorus1[2] is not None and abs(chorus1[2] - fake.CHORUS[0x41][0]) < 0.08 and celeste[2] is not None and abs(celeste[2] - fake.CHORUS[0x42][0]) < 0.05)
    none, weak, strong = numbers.get('korus_kuldes_fuvola_0'), numbers.get('korus_kuldes_fuvola_32'), numbers.get('korus_tipus_fuvola_4211')
    check('kórus: küldés nélkül nincs lebegés (%.1f dB), 32-nél %.1f, 127-nél %.1f dB' % (none[1], weak[1], strong[1]),
          none[1] < 0.3 and none[2] is None and none[1] < weak[1] < strong[1])
    check('kórus: a két csatorna küldés nélkül azonos (%.2f), kórussal eltér (%.2f)' % (none[3], strong[3]), none[3] > 0.999 and strong[3] < 0.99)
    extra = numbers.get('felfutas_tobblet_orgona_80')
    expected_extra = 0.7 * 0.060 * (2 ** (16 * fake.ATTACK_TIMECENTS / 1200.0) - 1)
    check('felfutás 80-nál: %.0f ms-mal hosszabb, mint 64-nél (várt %.0f)' % ((extra or 0) * 1000, expected_extra * 1000),
          extra is not None and abs(extra - expected_extra) < 0.015)
    env = np.concatenate((np.zeros(4410), np.linspace(0.0, 1.0, 44100 * 3), np.zeros(22050)))
    check('a hang végén még erősödő felfutás: nincs hamis idő', attack_time(env, 44100, 4410, 3.0) is None)
    env = np.concatenate((np.zeros(4410), np.ones(40000), np.full(40000, 1e-4)))
    check('a billentyű elengedése előtt elvágott hang: 0 ms elhalás', release_time(env, 44100, 4410, 1.0) == 0)
    expected = 63 * fake.RESONANCE_DB
    check('rezonancia 127-nél: %.1f dB kiemelés (várt %.1f)' % (numbers.get('rezonancia_127', 0), expected),
          abs(numbers.get('rezonancia_127', 0) - expected) < 1.5 and abs(numbers.get('rezonancia_64', 9)) < 0.01)
    check('dobhangerő 64-nél: %.1f dB (várt %.1f)' % (numbers.get('dob_64', 0), 2 * decibels(64 / 127.0)),
          abs(numbers.get('dob_64', 0) - 2 * decibels(64 / 127.0)) < 0.7)
    ok, change = probe(FakeRig())
    check('próba: jön hang, a fényesség hat (%.1f dB)' % (change or 0), ok and change is not None and change < -10)
    ok, change = probe(FakeRig(silent=True))
    check('próba néma bemenettel: nincs hang', not ok)
    lines, numbers = analyse(measure(FakeRig(silent=True), ['fenyesseg', 'dob'], show=None))
    check('néma bemenet: az elemzés nem áll le, jelzi a hiányt', any('nincs hang' in line for line in lines) and not numbers)
    import tempfile
    with tempfile.TemporaryDirectory() as folder:
        rig = FakeRig()
        for take in plan(['elhalas'])[1]:
            audio, rate = rig.take(take)
            write_wav(os.path.join(folder, take['name'] + '.wav'), audio, rate)
        lines, numbers = analyse(measure(WavRig(folder), ['elhalas'], show=None))
        check('felvételek visszaolvasva WAV-ból: elhalás %.0f timecent' % (numbers.get('elhalas_vonos') or 0),
              near(numbers.get('elhalas_vonos'), fake.RELEASE_TIMECENTS))
    print('\n%s' % ('Minden rendben.' if not failed else '%d hiba.' % len(failed)))
    return 1 if failed else 0


def find_input(sounddevice, wanted):
    """The audio input by a part of its name or by its number: (index, info), None: not found."""
    devices = sounddevice.query_devices()
    if wanted.isdigit():
        index = int(wanted)
        return (index, devices[index]) if index < len(devices) and devices[index]['max_input_channels'] >= 2 else None
    for index, info in enumerate(devices):
        if info['max_input_channels'] >= 2 and wanted.lower() in info['name'].lower():
            return index, info
    return None


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    ap = argparse.ArgumentParser(description='A zongora hangszínvezérlőinek mérése (CC 71–75, dobhangerő).')
    ap.add_argument('--list', action='store_true', help='a gép MIDI-portjai és hangbemenetei')
    ap.add_argument('--proba', action='store_true', help='csak próba: jön-e hang, hat-e a fényesség')
    ap.add_argument('--onteszt', action='store_true', help='a szkript saját próbája, zongora nélkül')
    ap.add_argument('--wav', default=None, help='korábbi felvételek mappájának elemzése (mérés nélkül)')
    ap.add_argument('--csak', default=','.join(GROUPS), help='a mérendő csoportok, vesszővel (alapérték: mind): ' + ', '.join(GROUPS))
    ap.add_argument('--port', default='CSP', help='a kimeneti MIDI-port nevének részlete (alapérték: CSP)')
    ap.add_argument('--hang', default='CSP', help='a hangbemenet nevének részlete vagy a sorszáma (alapérték: CSP)')
    ap.add_argument('--out', default=os.path.join(os.environ.get('APPDATA', here), 'ConPianist', 'Meres'))
    args = ap.parse_args()

    if args.onteszt:
        return self_test()
    groups = [g.strip() for g in args.csak.split(',') if g.strip()]
    unknown = [g for g in groups if g not in GROUPS]
    if unknown:
        print('Ismeretlen csoport: %s. Lehet: %s' % (', '.join(unknown), ', '.join(GROUPS)))
        return 2
    if args.wav:
        lines, _ = analyse(measure(WavRig(args.wav), groups, show=None))
        print('\n'.join(lines))
        return 0
    try:
        import mido
        import sounddevice
        outputs = mido.get_output_names()
    except Exception as error:  # (a package or its backend is missing)
        print('A MIDI vagy a hang nem érhető el: %s\nTelepítés: pip install mido python-rtmidi sounddevice numpy' % error)
        return 2
    if args.list:
        print('MIDI-kimenetek:\n  ' + '\n  '.join(outputs or ['(nincs)']))
        print('Hangbemenetek (sorszám, név, rendszer, csatornák, mintavétel):')
        apis = sounddevice.query_hostapis()
        for index, info in enumerate(sounddevice.query_devices()):
            if info['max_input_channels'] > 0:
                print('  %2d  %s  [%s]  %d  %d Hz' % (index, info['name'], apis[info['hostapi']]['name'],
                                                    info['max_input_channels'], info['default_samplerate']))
        return 0
    matches = sorted(n for n in outputs if args.port.lower() in n.lower())
    found = find_input(sounddevice, args.hang)
    if not matches or found is None:
        print('Nincs meg a MIDI-port ("%s": %s) vagy a kétcsatornás hangbemenet ("%s": %s). Lásd: --list'
              % (args.port, matches[0] if matches else 'nincs', args.hang, found[1]['name'] if found else 'nincs'))
        return 2
    device, info = found
    rate = int(info['default_samplerate'])
    print('MIDI-kimenet: %s\nHangbemenet: %d  %s, %d Hz' % (matches[0], device, info['name'], rate))
    folder = None
    if not args.proba:
        folder = args.out
        os.makedirs(folder, exist_ok=True)
    try:
        rig = PianoRig(matches[0], device, rate, folder)
    except Exception as error:
        print('A MIDI-port nem nyitható meg (fut a ConPianist vagy a Smart Pianist?): %s' % error)
        return 2
    try:
        if args.proba:
            ok, change = probe(rig)
            if not ok:
                print('\nEredmény: nem jön hang a bemeneten. Másik bemenet: --hang <sorszám> (lásd --list).')
                return 1
            print('\nEredmény: jön hang. ' + ('A fényesség 0-nál a 3 kHz fölötti tartalom %.1f dB-lel változik a 64-eshez képest.' % change
                                              if change is not None else 'A fényesség 0-nál nem szólt hang.'))
            return 0
        results = measure(rig, groups)
        lines, _ = analyse(results)
        stamp = datetime.datetime.now().strftime('%Y%m%d_%H%M')
        header = ['A zongora hangszínvezérlőinek mérése (%s)' % ', '.join(groups), '%s; %s; %d Hz' % (datetime.datetime.now().strftime('%Y-%m-%d %H:%M'), info['name'], rate),
                  'A felvételek (WAV) a zongora hangjai: nem kerülhetnek a repóba.']
        # (a file for each run: a run of some of the groups must not replace an earlier result)
        with open(os.path.join(folder, 'eredmeny_%s.txt' % stamp), 'w', encoding='utf-8') as out:
            out.write('\n'.join(header + lines) + '\n')
        print('\n'.join(lines))
        print('\nAz eredmény és a felvételek: %s' % folder)
        return 0
    finally:
        rig.close()


if __name__ == '__main__':
    sys.exit(main())
