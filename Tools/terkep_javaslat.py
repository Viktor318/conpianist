#!/usr/bin/env python3
"""
Suggests a voice map for a SoundFont: which preset of the SoundFont plays each voice and
drum kit of the piano (Yamaha CSP-170). The result is a text file to be checked and
corrected by ear; the program is to read it from beside the SoundFont (same name, .map).

  python terkep_javaslat.py <soundfont.sf2> [--presets Source/Piano/Presets.cpp]
                            [--songs <folder with MIDI files>] [--out <file.map>]
                            [--name <file name> --size <bytes>]

The file may also be only the end of a SoundFont (its preset tables), for a file too
large to be copied; then --name and --size tell the name and the size of the whole file.

The voices of the piano are read from Presets.cpp of the program (nothing of them is
stored here). With --songs the voices and drum keys the songs really use are counted:
those voices come first in the map, and the drum kits are checked key by key.

The program reads the map with the SoundFont (see Source/Piano/SoundFontMap.h).
"""
import argparse
import difflib
import os
import re
import struct
import sys
from collections import Counter, defaultdict

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from sf2 import Sf2

# ---------------------------------------------------------------------------------------
# the voices of the piano, from Presets.cpp

GM_NAMES = [
    'Acoustic Grand Piano', 'Bright Acoustic Piano', 'Electric Grand Piano', 'Honky-tonk Piano',
    'Electric Piano 1', 'Electric Piano 2', 'Harpsichord', 'Clavinet', 'Celesta', 'Glockenspiel',
    'Music Box', 'Vibraphone', 'Marimba', 'Xylophone', 'Tubular Bells', 'Dulcimer',
    'Drawbar Organ', 'Percussive Organ', 'Rock Organ', 'Church Organ', 'Reed Organ', 'Accordion',
    'Harmonica', 'Tango Accordion', 'Acoustic Guitar (nylon)', 'Acoustic Guitar (steel)',
    'Electric Guitar (jazz)', 'Electric Guitar (clean)', 'Electric Guitar (muted)',
    'Overdriven Guitar', 'Distortion Guitar', 'Guitar Harmonics', 'Acoustic Bass',
    'Electric Bass (finger)', 'Electric Bass (pick)', 'Fretless Bass', 'Slap Bass 1', 'Slap Bass 2',
    'Synth Bass 1', 'Synth Bass 2', 'Violin', 'Viola', 'Cello', 'Contrabass', 'Tremolo Strings',
    'Pizzicato Strings', 'Orchestral Harp', 'Timpani', 'String Ensemble 1', 'String Ensemble 2',
    'Synth Strings 1', 'Synth Strings 2', 'Choir Aahs', 'Voice Oohs', 'Synth Voice',
    'Orchestra Hit', 'Trumpet', 'Trombone', 'Tuba', 'Muted Trumpet', 'French Horn',
    'Brass Section', 'Synth Brass 1', 'Synth Brass 2', 'Soprano Sax', 'Alto Sax', 'Tenor Sax',
    'Baritone Sax', 'Oboe', 'English Horn', 'Bassoon', 'Clarinet', 'Piccolo', 'Flute', 'Recorder',
    'Pan Flute', 'Blown Bottle', 'Shakuhachi', 'Whistle', 'Ocarina', 'Lead 1 (square)',
    'Lead 2 (sawtooth)', 'Lead 3 (calliope)', 'Lead 4 (chiff)', 'Lead 5 (charang)',
    'Lead 6 (voice)', 'Lead 7 (fifths)', 'Lead 8 (bass + lead)', 'Pad 1 (new age)',
    'Pad 2 (warm)', 'Pad 3 (polysynth)', 'Pad 4 (choir)', 'Pad 5 (bowed)', 'Pad 6 (metallic)',
    'Pad 7 (halo)', 'Pad 8 (sweep)', 'FX 1 (rain)', 'FX 2 (soundtrack)', 'FX 3 (crystal)',
    'FX 4 (atmosphere)', 'FX 5 (brightness)', 'FX 6 (goblins)', 'FX 7 (echoes)', 'FX 8 (sci-fi)',
    'Sitar', 'Banjo', 'Shamisen', 'Koto', 'Kalimba', 'Bagpipe', 'Fiddle', 'Shanai', 'Tinkle Bell',
    'Agogo', 'Steel Drums', 'Woodblock', 'Taiko Drum', 'Melodic Tom', 'Synth Drum',
    'Reverse Cymbal', 'Guitar Fret Noise', 'Breath Noise', 'Seashore', 'Bird Tweet',
    'Telephone Ring', 'Helicopter', 'Applause', 'Gunshot']

# the second level of the voice tree of the piano -> General MIDI program (as
# GmProgramForCategory of Presets.cpp)
CATEGORY_PROGRAM = {
    'Grand Piano': 0, 'Upright Piano': 0, 'Piano Layer': 0, 'Electric Piano': 4, 'FM E.Piano': 5,
    'Clavi': 7, 'Harpsichord': 6, 'Tonewheel Organ': 16, 'Transistor Organ': 16,
    'Classical Pipe': 19, 'Theatre Pipe': 19, 'Organ Flutes': 16, 'Harmonica': 22,
    'Accordion': 21, 'Nylon Acoustic': 24, 'Steel Acoustic': 25, 'Clean Solid': 27,
    'Distortion Solid': 30, 'World': 25, 'Bass': 33, 'Synth Bass': 38, 'String Solo': 40,
    'String Ensemble': 48, 'Orchestral Layers': 48, 'Choir': 52, 'Brass Solo': 56,
    'Brass Ensemble': 61, 'Sax Solo': 65, 'Sax Ensemble': 65, 'Woodwind Solo': 73,
    'Woodwind Ens': 73, 'Woodwind World': 75, 'Chromatic Perc': 11, 'Orchestral Perc': 46,
    'Synth Lead': 80, 'Synth Perc': 88, 'Synth Strings': 50, 'Synth Brass': 62, 'Synth Pad': 89,
    'Synth Dance': 81, 'Synth Effects': 96}

# the categories of the voices that are not on the panel (Mega Voices) -> a program of the family
EXTRA_CATEGORY_PROGRAM = {'Guitar': 25, 'Bass': 33, 'Strings': 48, 'Brass': 61, 'Woodwind': 65,
                          'Choir': 52, 'Piano': 0}

# Bank MSB 8 (Super Articulation voices and the Mega Voices): the program numbers are not
# those of General MIDI. Read from the names of the voices of these programs.
MSB8_PROGRAM = {0: 24, 1: 25, 2: 25, 3: 27, 4: 29, 5: 30, 6: 26, 16: 32, 17: 33, 18: 34, 19: 35,
                48: 48, 49: 48, 56: 61, 60: 60, 64: 56, 66: 65, 82: 66}

# the XG kits that are not on the panel (names of the XG specification)
XG_KITS = {0: 'Standard Kit', 1: 'Standard Kit 2', 8: 'Room Kit', 16: 'Rock Kit',
           24: 'Electro Kit', 25: 'Analog Kit', 27: 'Dance Kit', 32: 'Jazz Kit', 40: 'Brush Kit',
           48: 'Symphony Kit'}


class Voice:
    def __init__(self, num, title, set_, category):
        self.num = num
        self.msb, self.lsb, self.program = (num >> 16) & 0x7f, (num >> 8) & 0x7f, num & 0x7f
        self.title = title
        self.set = set_            # 'Panel', 'XG', 'GM2', 'GS', 'Mega Voice'
        self.category = category   # panel: 'Guitar & Bass/Nylon Acoustic'; others: 'Guitar'

    @property
    def key(self):
        return '%d:%d:%d' % (self.msb, self.lsb, self.program)

    def is_kit(self):
        return self.msb in (126, 127, 120, 118)


def load_voices(presets_cpp):
    text = open(presets_cpp, encoding='utf-8').read()
    voices = {}
    for m in re.finditer(r'\{(\d+),\s*(?:U\()?"PRESET:/VOICE/([^/"]+)/([^/"]+)/([^"]+?)\.T\d+\.\w+"', text):
        num = int(m.group(1))
        voices.setdefault(num, Voice(num, m.group(4), 'Panel', m.group(2) + '/' + m.group(3)))
    for m in re.finditer(r'\{(\d+),\s*"(XG|GM2|GS|Mega Voice)",\s*"([^"]*)",\s*"([^"]*)"\}', text):
        num = int(m.group(1))
        voices.setdefault(num, Voice(num, m.group(4), m.group(2), m.group(3)))
    for program, title in XG_KITS.items():
        num = (127 << 16) | program
        voices.setdefault(num, Voice(num, title, 'XG', 'Drum Kits'))
    return voices


def gm_target(voice):
    """The General MIDI program the voice is nearest to (as the program chooses today), or None."""
    for i, name in enumerate(GM_NAMES):
        if name.lower() == voice.title.lower():
            return i
    if voice.msb == 64:
        return 120 + voice.program // 16     # XG SFX voices, in groups of 16 (as XgMapper)
    if voice.msb == 8 and voice.program in MSB8_PROGRAM:
        return MSB8_PROGRAM[voice.program]
    if voice.set in ('XG', 'GM2', 'GS') or voice.msb in (0, 104, 108, 119, 121):
        return voice.program
    if voice.set == 'Panel':
        return CATEGORY_PROGRAM.get(voice.category.split('/')[-1])
    return EXTRA_CATEGORY_PROGRAM.get(voice.category)


# ---------------------------------------------------------------------------------------
# names

ABBREVIATIONS = {
    'gtr': 'guitar', 'guit': 'guitar', 'gt': 'guitar', 'pno': 'piano', 'grnd': 'grand',
    'gr': 'grand', 'ep': 'epiano', 'elpiano': 'epiano', 'elec': 'electric', 'el': 'electric',
    'org': 'organ', 'str': 'strings', 'strs': 'strings', 'string': 'strings', 'syn': 'synth',
    'synthe': 'synth', 'ac': 'acoustic', 'aco': 'acoustic', 'nyl': 'nylon', 'dist': 'distortion',
    'distorted': 'distortion', 'overdriven': 'overdrive', 'od': 'overdrive', 'vib': 'vibraphone',
    'vibes': 'vibraphone', 'orch': 'orchestra', 'orchestral': 'orchestra', 'chr': 'choir',
    'tp': 'trumpet', 'trp': 'trumpet', 'tb': 'trombone', 'trb': 'trombone', 'hrn': 'horn',
    'horns': 'horn', 'sect': 'section', 'sec': 'section', 'bs': 'bass', 'ba': 'bass',
    'sax': 'sax', 'saxophone': 'sax', 'fl': 'flute', 'cl': 'clarinet', 'clavi': 'clavinet',
    'clav': 'clavinet', 'harpsi': 'harpsichord', 'accord': 'accordion', 'harmo': 'harmonica',
    'pizz': 'pizzicato', 'trem': 'tremolo', 'mute': 'muted', 'sq': 'square', 'sqr': 'square',
    'saw': 'sawtooth', 'ld': 'lead', 'pd': 'pad', 'vox': 'voice', 'vocal': 'voice',
    'voices': 'voice', 'aah': 'aahs', 'ooh': 'oohs', 'jazzguitar': 'jazz', 'fingered': 'finger',
    'picked': 'pick', 'std': 'standard', 'electro': 'electronic', 'elct': 'electronic',
    'pwr': 'power', 'perc': 'percussion', 'e': 'electric', 'a': 'acoustic', 'solid': 'electric',
    'tonk': 'honky', 'honkytonk': 'honky', 'glock': 'glockenspiel', 'cym': 'cymbal',
    'symphony': 'orchestra', 'symphonic': 'orchestra', 'tenorsax': 'tenor', 'altosax': 'alto',
    'fx': 'effect', 'sfx': 'effect', 't8': '808', 't9': '909', 'tr': '',
    'fngr': 'finger', 'brite': 'bright', 'brit': 'bright', 'mello': 'mellow', 'stand': 'standard',
    'oekestral': 'orchestra', 'chor': 'chorus', 'det': 'detuned', 'drk': 'dark', 'dk': 'dark',
    'bas': 'bass', 'clk': 'click', 'jaz': 'jazz', 'hnky': 'honky', 'mrmba': 'marimba',
    'pn': 'piano'}

# words that say nothing about which instrument it is
TRIVIAL = {'1', '2', '3', '4', 'the', 'and', 'of', 'kit', 'gm', 'gs', 'xg'}
# words of the character of a voice: left out of the name of a voice of the piano (a
# "Mellow Harp" is a harp), but they count in the name of a preset (a "Mellow Brass" is
# not the brass itself)
WEAK = TRIVIAL | {'new', 'live', 'real', 'sweet', 'cool', 'super', 'pop', 'classic', 'big', 'soft',
                  'hard', 'bright', 'warm', 'mellow', 'studio', 'concert', 'stereo', 'mono', 'dx'}


def tokens(name):
    name = re.sub(r'^(XG|GM|GS)\s*(?=[A-Z0-9])', '', name)     # XGGrandPiano (a prefix of some SoundFonts)
    name = re.sub(r'([A-Z]{2,})([A-Z][a-z])', r'\1 \2', name)  # SFXKit -> SFX Kit
    name = re.sub(r'([a-z])([A-Z])', r'\1 \2', name)          # GrandPiano -> Grand Piano
    name = name.lower().replace('e.piano', 'epiano').replace('e. piano', 'epiano')
    name = name.replace('electric piano', 'epiano').replace('honky-tonk', 'honky')
    name = name.replace('honky tonk', 'honky').replace('hip hop', 'hiphop')
    name = name.replace('pop latin', 'poplatin').replace('drum machine', '707')
    name = re.sub(r'\bt8\b', '808', name)
    name = re.sub(r'\bt9\b', '909', name)
    name = name.replace('brushes', 'brush')
    out = []
    for t in re.findall(r'[a-z]+|\d+', name):
        t = ABBREVIATIONS.get(t, t)
        if t:
            if t == 'piano' and out and out[-1] == 'electric':
                out[-1] = 'epiano'                           # El.Piano1 -> epiano 1
            else:
                out.append(t)
    return out


def plain(name):
    """The letters and digits of a name, without the prefix of the SoundFont."""
    return re.sub(r'[^a-z0-9]', '', re.sub(r'^(XG|GM|GS)\s*(?=[A-Z0-9])', '', name).lower())


def short_name_score(a, b):
    """0..1 for the short names of the XG voice lists: MellowGrPno / MelloGrP, FingerDark / FngrDrk."""
    pa, pb = plain(a), plain(b)
    if not pa or not pb:
        return 0.0
    if pa == pb:
        return 1.0
    score = difflib.SequenceMatcher(None, pa, pb).ratio()
    short, long_ = (pa, pb) if len(pa) <= len(pb) else (pb, pa)
    it = iter(long_)
    if len(short) >= 4 and all(ch in it for ch in short):    # an abbreviation of the other
        score = max(score, 0.85)
    return max(score, name_score(a, b))


def is_sequential(presets):
    """The variation banks are numbered 0, 1, 2 ... instead of by the program of the voices."""
    banks = defaultdict(list)
    for p in presets:
        if 0 < p['bank'] < 120:
            banks[p['bank']].append(p['program'])
    large = [sorted(v) for v in banks.values() if len(v) >= 3]
    counted = [v for v in large if v == list(range(len(v)))]
    return len(counted) >= 3 and len(counted) >= 0.8 * len(large)


def align_xg(presets, voices):
    """For a SoundFont whose bank numbers are the bank LSB of XG and whose presets are numbered
    in the order of the XG program numbers: which preset is which XG voice. In each bank
    the two lists are paired in order, by their names. Sets p['gm'] (the program of the
    voice) and returns {voice number: (preset, score)}."""
    by_bank, by_lsb = defaultdict(list), defaultdict(list)
    for p in presets:
        if 0 < p['bank'] < 120:
            by_bank[p['bank']].append(p)
    for v in voices.values():
        if v.set == 'XG' and v.msb == 0 and v.lsb != 0:
            by_lsb[v.lsb].append(v)
    result = {}
    for bank, ps in by_bank.items():
        vs = sorted(by_lsb.get(bank, []), key=lambda v: v.program)
        ps = sorted(ps, key=lambda p: p['program'])
        n, m = len(vs), len(ps)
        score = [[short_name_score(v.title, p['name']) for p in ps] for v in vs]
        best = [[0.0] * (m + 1) for _ in range(n + 1)]
        for i in range(n - 1, -1, -1):
            for j in range(m - 1, -1, -1):
                best[i][j] = max(best[i + 1][j], best[i][j + 1])
                if score[i][j] >= 0.5:
                    best[i][j] = max(best[i][j], best[i + 1][j + 1] + score[i][j])
        i = j = 0
        while i < n and j < m:
            if score[i][j] >= 0.5 and abs(best[i][j] - (best[i + 1][j + 1] + score[i][j])) < 1e-9:
                ps[j]['gm'] = vs[i].program
                result[vs[i].num] = (ps[j], score[i][j])
                i += 1; j += 1
            elif best[i + 1][j] >= best[i][j + 1]:
                i += 1
            else:
                j += 1
    return result


def name_score(a, b):
    """0..1: how much the name of a voice of the piano (a) and of a preset (b) say the same."""
    ta, tb = tokens(a), tokens(b)
    if not ta or not tb:
        return 0.0
    if ta == tb:
        return 1.0
    sa, sb = set(ta) - WEAK, set(tb) - TRIVIAL
    if not sa or not sb:
        sa, sb = set(ta), set(tb)
    common = sa & sb
    # a word also counts when it is nearly the same (strings / string, sax / saxes)
    near = 0.0
    for x in sa - common:
        best = max((difflib.SequenceMatcher(None, x, y).ratio() for y in sb - common), default=0)
        if best >= 0.8:
            near += 0.7
    overlap = (len(common) + near) / max(len(sa), len(sb))
    contained = (len(common) + near) / min(len(sa), len(sb))
    text = difflib.SequenceMatcher(None, ' '.join(ta), ' '.join(tb)).ratio()
    return min(1.0, 0.5 * overlap + 0.3 * contained + 0.2 * text)


# ---------------------------------------------------------------------------------------
# the songs: which voices and which drum keys they play

def read_midi(path):
    """Channel messages and system exclusive messages of all tracks, in time order."""
    data = open(path, 'rb').read()
    pos = 0
    events = []
    order = 0
    while pos + 8 <= len(data):
        cid, size = struct.unpack('>4sI', data[pos:pos + 8])
        chunk = data[pos + 8:pos + 8 + size]
        pos += 8 + size
        if cid != b'MTrk':
            continue                     # the header, and the XF chunks of Yamaha files
        i, time, status = 0, 0, 0
        while i < len(chunk):
            delta = 0
            while True:
                b = chunk[i]; i += 1
                delta = (delta << 7) | (b & 0x7f)
                if not b & 0x80:
                    break
            time += delta
            b = chunk[i]
            if b == 0xff:
                i += 2
                length = 0
                while True:
                    c = chunk[i]; i += 1
                    length = (length << 7) | (c & 0x7f)
                    if not c & 0x80:
                        break
                i += length
            elif b in (0xf0, 0xf7):
                i += 1
                length = 0
                while True:
                    c = chunk[i]; i += 1
                    length = (length << 7) | (c & 0x7f)
                    if not c & 0x80:
                        break
                events.append((time, order, bytes([b]) + chunk[i:i + length])); order += 1
                i += length
            else:
                if b & 0x80:
                    status = b; i += 1
                n = 1 if (status & 0xf0) in (0xc0, 0xd0) else 2
                events.append((time, order, bytes([status]) + chunk[i:i + n])); order += 1
                i += n
    events.sort(key=lambda e: (e[0], e[1]))
    return [e[2] for e in events]


def scan_songs(folder):
    """notes[voice number] of the melodic parts; drum_keys[kit number][key] of the drum parts."""
    notes, songs, drum_keys = Counter(), defaultdict(set), defaultdict(Counter)
    files = []
    for root, _, names in os.walk(folder):
        files += [os.path.join(root, n) for n in names if n.lower().endswith(('.mid', '.midi'))]
    for path in sorted(files):
        msb, lsb, program = [0] * 16, [0] * 16, [0] * 16
        drums = [ch == 9 for ch in range(16)]
        received = list(range(16))                     # the channel each part receives
        for e in read_midi(path):
            s = e[0]
            if s == 0xf0:
                # XG Multi Part: F0 43 1n 4C 08 pp aa vv F7 (07: part mode, 04: receive channel)
                if len(e) >= 9 and e[1] == 0x43 and (e[2] & 0xf0) == 0x10 and e[3] == 0x4c and e[4] == 0x08 and e[5] < 16:
                    if e[6] == 0x07:
                        drums[e[5]] = e[7] != 0
                    elif e[6] == 0x04:
                        received[e[5]] = e[7] if e[7] < 16 else -1
                continue
            ch = s & 0x0f
            kind = s & 0xf0
            if kind == 0xb0 and e[1] == 0:
                msb[ch] = e[2]
            elif kind == 0xb0 and e[1] == 32:
                lsb[ch] = e[2]
            elif kind == 0xc0:
                program[ch] = e[1]
            elif kind == 0x90 and e[2] > 0 and ch in received:
                if msb[ch] in (126, 127) or drums[ch]:
                    kit_msb = msb[ch] if msb[ch] in (126, 127) else 127
                    drum_keys[(kit_msb << 16) | program[ch]][e[1]] += 1
                else:
                    num = (msb[ch] << 16) | (lsb[ch] << 8) | program[ch]
                    notes[num] += 1
                    songs[num].add(path)
    return notes, songs, drum_keys, len(files)


# ---------------------------------------------------------------------------------------
# the drum kits of the SoundFont

# words of the sample names that tell the key layout below key 35
XG_SIGNS = {25: ('brush', 'tap'), 26: ('swirl', 'brush'), 27: ('brush', 'slap'), 28: ('swirl', 'brush', 'tap'),
            29: ('roll', 'snare'), 31: ('snare', 'sd'), 32: ('stick',), 33: ('kick', 'bd', 'bass'),
            34: ('rim', 'side')}
GS_SIGNS = {25: ('roll',), 26: ('snap',), 27: ('high q', 'hi q', 'zip'), 28: ('slap',),
            29: ('scratch',), 30: ('scratch',), 31: ('stick',), 32: ('click', 'square'),
            33: ('metro', 'click', 'met '), 34: ('bell',)}


def kit_layout(key_samples):
    def count(signs):
        n = 0
        for key, words in signs.items():
            text = ' '.join(key_samples.get(key, [])).lower()
            if any(w in text for w in words):
                n += 1
        return n
    xg, gs = count(XG_SIGNS), count(GS_SIGNS)
    if xg >= 4 and xg > gs + 1:
        return 'xg', xg, gs
    if gs >= 4 and gs > xg + 1:
        return 'gs', xg, gs
    return '?', xg, gs


def kit_layout_by_name(preset_name):
    """Where the names of the samples say nothing: a kit called "XG ..." has the keys of XG."""
    return 'xg' if re.match(r'^XG\s*[A-Z0-9]', preset_name) else '?'


# the character of a kit, by the words of its name (the first that fits)
KIT_CLASSES = [
    ('poplatin', ('poplatin', 'latin')), ('brush', ('brush',)), ('jazz', ('jazz',)),
    ('room', ('room',)), ('power', ('power', 'rock')), ('909', ('909',)), ('707', ('707',)),
    ('analog', ('analog', '808')), ('house', ('house',)), ('techno', ('techno', 'dance')),
    ('hiphop', ('hiphop', 'break')), ('electronic', ('electronic', 'electric')),
    ('orchestra', ('orchestra',)), ('effect', ('effect', 'noises')),
    ('standard', ('standard', 'acoustic', 'studio', 'drums', 'hit'))]


def kit_class(name):
    t = tokens(name)
    for cls, words in KIT_CLASSES:
        if any(w in t for w in words):
            return cls
    return None


# what to take when the SoundFont has no kit of the same character
KIT_FALLBACK = {'909': ['analog', 'electronic'], '707': ['electronic', 'analog'],
                'house': ['techno', 'electronic'], 'techno': ['house', 'electronic'],
                'hiphop': ['analog', 'electronic'], 'analog': ['electronic'],
                'electronic': ['analog'], 'orchestra': ['standard'], 'poplatin': [],
                'brush': ['jazz', 'standard'], 'jazz': ['standard'], 'room': ['standard'],
                'power': ['standard'], 'effect': []}


# ---------------------------------------------------------------------------------------

def program_is_gm(voice):
    """The program number of the voice is that of General MIDI (not only its category)."""
    return voice.set in ('XG', 'GM2', 'GS') and voice.msb != 64 or voice.msb in (0, 104, 108, 119, 121) \
        or (voice.msb == 8 and voice.program in MSB8_PROGRAM)


def suggest_voice(voice, melodic, aligned=None):
    """(preset, how, score): how is 'exact', 'name', 'xg', 'program', 'family' or 'none'.
    aligned: of align_xg, for a SoundFont numbered in the order of the XG voices (else None)."""
    target = gm_target(voice)
    if aligned is not None and voice.set == 'XG' and voice.msb == 0:
        if voice.num in aligned:
            return aligned[voice.num][0], 'xg', aligned[voice.num][1]
        p = next((p for p in melodic if p['bank'] == 0 and p['program'] == voice.program), None)
        return (p, 'program', 0.0) if p else (None, 'none', 0.0)
    scored = [(name_score(voice.title, p['name']), p) for p in melodic]
    by_program = None
    if target is not None:
        by_program = next((p for p in melodic if p['bank'] == 0 and p['program'] == target), None)

    # a voice of XG, GM2 or GS is a variation of a General MIDI voice: the preset of the
    # same program, in another bank only if its name says it is that variation
    if voice.set in ('XG', 'GM2', 'GS') and voice.msb != 64:
        same = [(s, p) for s, p in scored if p['gm'] == voice.program]
        if same:
            s, p = max(same, key=lambda x: (x[0], -x[1]['bank']))
            if s >= 0.999:
                return p, 'exact', s
            # (a voice of bank 0:0 is the General MIDI voice itself: no variation for it)
            if s >= 0.6 and ((p['bank'] != 0 and (voice.msb, voice.lsb) != (0, 0)) or by_program is None):
                return p, 'name', s
        exact = [(s, p) for s, p in scored if s >= 0.999]
        if exact and by_program is None:
            return exact[0][1], 'exact', 1.0
        if by_program is not None:
            return by_program, 'program', 0.0
        return None, 'none', 0.0

    def total(s, p):
        t = s
        if target is not None:
            if p['gm'] == target:
                t += 0.30
            elif p['gm'] is not None and p['gm'] // 8 == target // 8:
                t += 0.12
            else:
                t -= 0.25
        return t - (0.06 if p['bank'] != 0 else 0)   # (the voice itself rather than a variation)
    best_name, best = max(scored, key=lambda x: total(*x)) if scored else (0.0, None)
    if best is not None and best_name >= 0.999:
        return best, 'exact', best_name
    in_family = target is None or best is None or (best['gm'] is not None and best['gm'] // 8 == target // 8)
    if best is not None and best_name >= 0.6 and (in_family or best_name >= 0.9):
        return best, 'name', best_name
    if target is not None:
        # nothing of this name: within the instrument family the nearest name, if any
        family = [(s, p) for s, p in scored if p['bank'] == 0 and p['program'] // 8 == target // 8]
        if program_is_gm(voice) and by_program is not None:
            return by_program, 'program', 0.0
        if family:
            s, p = max(family, key=lambda x: (x[0], x[1]['program'] == target))
            if s >= 0.3 or by_program is None:
                return p, 'family', s
        if by_program is not None:
            return by_program, 'family', 0.0
    if best is not None and best_name >= 0.4 and target is None:
        return best, 'name', best_name
    return None, 'none', 0.0


def suggest_kit(voice, kits):
    """(preset, how): how is 'name', 'similar' or 'none'."""
    cls = kit_class(voice.title)
    by_class = defaultdict(list)
    for p in kits:
        by_class[kit_class(p['name'])].append(p)
    if cls is not None and cls in by_class:
        # (of several kits of the character the one with the nearest name: SFX Kit 2 -> SFXKit2)
        return max(by_class[cls], key=lambda p: (name_score(voice.title, p['name']), -p['bank'], -p['program'])), 'name'
    for other in KIT_FALLBACK.get(cls, ['standard']):
        if other in by_class:
            return by_class[other][0], 'similar'
    return None, 'none'


def main():
    ap = argparse.ArgumentParser(description='Térképjavaslat egy SoundFont hangkészlethez.')
    ap.add_argument('soundfont')
    ap.add_argument('--presets', default=os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'Source', 'Piano', 'Presets.cpp'))
    ap.add_argument('--songs', help='mappa MIDI-fájlokkal (a dalok hangszínhasználatához)')
    ap.add_argument('--name', help='a hangkészlet fájlneve, ha a megadott fájl csak a vége (a hangszíntáblák)')
    ap.add_argument('--size', type=int, help='a hangkészlet mérete bájtban, ha a megadott fájl csak a vége')
    ap.add_argument('--out', help='a térképfájl (alapértelmezés: a hangkészlet mellett, .map)')
    args = ap.parse_args()

    sf = Sf2(args.soundfont)
    sf_name = args.name or os.path.basename(args.soundfont)
    sf_size = args.size or os.path.getsize(args.soundfont)
    voices = load_voices(args.presets)
    melodic = [p for p in sf.presets if p['bank'] < 120]
    # the percussion bank, and the banks XG SoundFonts keep the kits of XG in
    kits = [p for p in sf.presets if p['bank'] in (126, 127, 128)]
    # the General MIDI program of a preset: its number, but in a SoundFont whose variation
    # banks are numbered in the order of the XG voices only where the voice was found
    sequential = is_sequential(sf.presets)
    for p in melodic:
        p['gm'] = p['program'] if p['bank'] == 0 or not sequential else None
    aligned = align_xg(sf.presets, voices) if sequential else None
    kit_keys = {(p['bank'], p['program']): sf.key_samples(p) for p in kits}
    notes, songs, drum_keys, song_count = (Counter(), {}, {}, 0)
    if args.songs:
        notes, songs, drum_keys, song_count = scan_songs(args.songs)

    out = []
    w = out.append
    w('# ConPianist voice map (suggestion; check and correct by ear)')
    w('# SoundFont: %s (%d bytes, %d presets)' % (sf_name, sf_size, len(sf.presets)))
    if args.songs:
        w('# Usage counted in %d songs' % song_count)
    w('#')
    w('# A line:  <voice of the piano> = <preset of the SoundFont>   ; names, how it was found, usage')
    w('#   voice of the piano: bank MSB:bank LSB:program;  preset: bank:program')
    w('#   how: exact = same name, name = similar name (0..1), xg = the XG voice of the same\n#        bank LSB, paired in order by name (0..1), program = the General MIDI')
    w('#        program of the voice, family = only its instrument family, none = nothing fits')
    w('# A voice without a line is chosen by the built-in rules of the program.')
    w('')
    w('[soundfont]')
    w('file = %s' % sf_name)
    w('size = %d' % sf_size)
    w('')

    # --- voices
    stats = Counter()
    used_stats = Counter()
    lines_used, lines_rest = [], []
    for v in voices.values():
        if v.is_kit():
            continue
        used = notes.get(v.num, 0)
        # not used and of XG, GM2 or GS: the built-in rule (the General MIDI program) is right,
        # but in a SoundFont numbered in the order of the XG voices the variations found get a
        # line, and the XG SFX voices too (its bank 64 is not theirs)
        special = aligned is not None and (v.msb == 64 or v.num in aligned)
        if v.set in ('XG', 'GM2', 'GS') and not used and not special:
            continue
        preset, how, score = suggest_voice(v, melodic, aligned)
        stats[how] += 1
        if used:
            used_stats[how] += 1
        target = '%d:%d' % (preset['bank'], preset['program']) if preset else '-'
        text = '%-12s = %-7s ; %s [%s] -> %s ; %s' % (
            v.key, target, v.title, v.set if v.set != 'Panel' else v.category, preset['name'] if preset else '?',
            how if how not in ('name', 'family', 'xg') or score <= 0 else '%s %.2f' % (how, score))
        if used:
            text += ' ; %d notes in %d songs' % (used, len(songs[v.num]))
            lines_used.append((-used, text))
        else:
            lines_rest.append(((v.set != 'Panel', v.category, v.title), text))
    # played by the songs, but not in the voice lists of the program: by the program number
    for n, c in notes.items():
        if n not in voices:
            v = Voice(n, '(not in the voice lists)', '?', '')
            target = v.program if v.msb in (0, 104, 108, 119, 121) else None
            preset = next((p for p in melodic if p['bank'] == 0 and p['program'] == target), None)
            how = 'program' if preset else 'none'
            stats[how] += 1
            used_stats[how] += 1
            lines_used.append((-c, '%-12s = %-7s ; %s -> %s ; %s ; %d notes in %d songs' % (
                v.key, '%d:%d' % (preset['bank'], preset['program']) if preset else '-', v.title,
                preset['name'] if preset else '?', how, c, len(songs[n]))))
    w('[voices]')
    if lines_used:
        w('# used by the songs, the most played first')
        for _, text in sorted(lines_used):
            w(text)
        w('')
        w('# not used by the songs')
    for _, text in sorted(lines_rest):
        w(text)
    w('')

    # --- the kits of the SoundFont
    w('[kits]')
    w('# the drum kits of the SoundFont: the layout of the keys below 35 (xg: as the kits of the')
    w('# piano, gs: as General MIDI / GS kits; the program translates the keys for gs),')
    w('# ?: cannot be told), by the names of the samples (signs of xg / gs), and the keys with a sample')
    layouts = {}
    for p in kits:
        ks = kit_keys[(p['bank'], p['program'])]
        layout, xg, gs = kit_layout(ks)
        by_name = ''
        if layout == '?' and kit_layout_by_name(p['name']) != '?':
            layout, by_name = kit_layout_by_name(p['name']), ' (by the name of the kit)'
        layouts[(p['bank'], p['program'])] = layout
        have = sorted(ks)
        w('%d:%-3d = %-2s ; %s ; signs xg %d / gs %d%s ; keys 13-84 with a sample: %d of 72' % (
            p['bank'], p['program'], layout, p['name'], xg, gs, by_name, len([k for k in have if 13 <= k <= 84])))
    w('')

    # --- drum kits of the piano
    w('[drums]')
    w('# <drum kit of the piano> = <kit of the SoundFont> ; names, how (name: same character,')
    w('# similar: the nearest character, none) ; in the songs: notes, and notes on keys the')
    w('# kit of the SoundFont has no sample for (with the keys)')
    kit_stats = Counter()
    total_drum, total_missing = 0, 0
    drum_lines = []
    for v in voices.values():
        if v.msb not in (126, 127):
            continue
        preset, how = suggest_kit(v, kits)
        kit_stats[how] += 1
        target = '%d:%d' % (preset['bank'], preset['program']) if preset else '-'
        text = '%-12s = %-7s ; %s -> %s ; %s' % (v.key, target, v.title, preset['name'] if preset else '?', how)
        played = drum_keys.get(v.num)
        n = 0
        if played:
            n = sum(played.values())
            total_drum += n
            if preset:
                ks = kit_keys[(preset['bank'], preset['program'])]
                missing = {k: c for k, c in played.items() if k not in ks}
                total_missing += sum(missing.values())
                text += ' ; %d notes, %d without a sample' % (n, sum(missing.values()))
                if missing:
                    text += ' (keys ' + ', '.join('%d: %d' % kc for kc in sorted(missing.items())) + ')'
            else:
                text += ' ; %d notes' % n
        drum_lines.append((-n, v.msb != 127, v.program, text))
    for _, _, _, text in sorted(drum_lines):
        w(text)
    w('')

    path = args.out or os.path.splitext(args.soundfont)[0] + '.map'
    with open(path, 'w', encoding='utf-8', newline='\r\n') as f:
        f.write('\n'.join(out) + '\n')

    print('Hangkészlet: %s – %d hangszín, ebből %d dallamhang, %d dobkészlet (128-as bank)' % (
        sf_name, len(sf.presets), len(melodic), len(kits)))
    print('Térkép: %s' % path)
    print('Hangszínek a térképben: %d (%s)' % (sum(stats.values()), ', '.join('%s: %d' % kv for kv in stats.most_common())))
    if args.songs:
        print('Ebből a dalokban használt: %d (%s)' % (sum(used_stats.values()), ', '.join('%s: %d' % kv for kv in used_stats.most_common())))
        print('Dobhangok a dalokban: %d, minta nélküli billentyűn: %d' % (total_drum, total_missing))
    print('Dobkészletek: %s' % ', '.join('%s: %d' % kv for kv in kit_stats.most_common()))
    print('A készletek kiosztása: %s' % ', '.join('%s: %d' % kv for kv in Counter(layouts.values()).most_common()))


if __name__ == '__main__':
    main()
