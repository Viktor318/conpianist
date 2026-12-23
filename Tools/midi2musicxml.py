# -*- coding: utf-8 -*-
"""Piano score (MusicXML) from a Yamaha song MIDI file, with chord symbols and lyrics.

Right hand = channel 1, left hand = channel 2. Where the file has guide tracks (channels
whose notes all have velocity 1, a copy of the two hands on the beat grid), the note starts
are taken from them; elsewhere the played notes are quantized beat by beat. Chord symbols
come from the XF chord events, lyrics from the XF lyric events (whole words in the file:
the words of more syllables are split, the syllables go on the following notes), time and
key signatures and the starting tempo from the meta events.

In a piano piece with no chord symbols and no lyrics (as the 50 Greats for the Piano), a hand
whose guide track holds all its notes (channel 15 for the right hand, 16 for the left) is taken
from the guide track itself, as the played notes may be far from the beat (rubato); where both
hands are taken so, each hand is quantized by itself (one may play triplets while the other plays
16ths), with the subdivision its notes fit exactly. A guide track may have a few notes louder
than velocity 1. In these pieces a written-out ornament of three quick notes (the note, its
neighbour, the note) becomes one note with a mordent (neighbour below) or an inverted mordent
(neighbour above) sign above the staff, and a rolled chord (three or more notes starting quickly
one after the other, upwards, all held on) becomes a chord with an arpeggio sign.

A piano piece with no guide tracks (a sequenced file, as the Bach inventions, whose ornaments are
played out in quick notes) is quantized hand by hand on the grid its notes fit, and its written-out
ornaments are folded back first: a mordent or an inverted mordent (three quick notes), a trill (two
neighbouring notes alternating at least four times, with a turn into it or out of it). Where the
file has no key signature, the key is found from the notes.

In every score a staff is written in the other clef where its notes go beyond the second ledger
line on the far side (the left hand above the two ledger lines over the bass staff, the right hand
below the two ledger lines under the treble staff) in at least two measures one after the other; a
single such measure does not change the clef. Only the notes struck count, not the ones held over. The other clef stays while the notes still reach the second ledger line, and changes back
where they stay within one ledger line. The clef changes only at a barline that no held note
crosses, never under a tie, and not there and back within a few measures.
A note of one beat from the middle of a beat (an eighth, a quarter, an eighth) is written as one
note, not as two tied ones (in 4/4 where it does not cross the middle of the measure). A piano
piece ends with the measure of its last struck note: the last notes held on past it (the fermata
played out in the file) end at its barline, with a fermata.
A note before a rest that is longer than half a beat and shorter than a beat (and starts on a half
beat, in simple time) is rounded to half a beat or a beat, halfway to the shorter: an eighth, not
an eighth tied to a 16th.

Lyrics with no right-hand note under them: where the left hand plays the melody (three or more
words in a row, each on a single note of the left hand), the syllables go on the left-hand notes,
between the staves; the others (sung by the backing vocals, or where neither hand plays the
melody) are written as text between the staves, word by word as in the file.

As in the hand-made scores: the setup measure(s) at the start of the file, where nothing
sounds, are left out; the section marks INTRODUCTION and END are written as INTRO (first
measure) and END (in an empty closing measure), these and the other section marks between the
staves; the score ends with a final barline. The
notes are beamed by the rules of engraving, a note starting off the beat is tied over at the
next beat, and a sung note (and the left-hand note in the same rhythm) is held until the next
note, as the singer holds the syllable.

Simplifications: one voice per staff - a note held under shorter notes of the same hand is
cut at the next note, and a short gap before the next note is closed (written legato); no
dynamics, slurs, pedal or repeat signs; no title or composer.

Usage: see USAGE (Python 3 with the pyphen and cmudict packages; syllables.py beside it).
"""
import os
import struct
import sys
from xml.sax.saxutils import escape

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))   # (syllables.py is beside it)
try:
    import syllables
except ImportError as err:
    if err.name == 'syllables':
        sys.exit('A syllables.py nincs a midi2musicxml.py mellett (a repó Tools mappájában van).')
    sys.exit('Hiányzik egy Python-csomag (%s). Telepítés:  pip install pyphen cmudict' % err.name)

USAGE = r"""Zongorakotta (MusicXML) a Yamaha dalok MIDI-fájljaiból, akkordjelekkel és dalszöveggel.

Használat:
    python midi2musicxml.py [bemeneti mappa vagy fájl] [kimeneti mappa]

Bemeneti mappa nélkül az aktuális mappát nézi; kimeneti mappa nélkül a kották a bemeneti
mappán belül a MusicXML mappába kerülnek. Például a MIDI-fájlok mappájában:
    python C:\...\conpianist\Tools\midi2musicxml.py
ekkor a kották helye: .\MusicXML

A bemeneti mappa összes MIDI-fájlját (az almappákkal együtt) átalakítja; a kották a
kimeneti mappába kerülnek, a MIDI-fájl nevével (.musicxml kiterjesztéssel), ugyanazokkal
az almappákkal. A kimeneti mappát magát nem nézi át. A MIDI-fájlokat nem változtatja meg;
a kimeneti mappában a korábbi, azonos nevű kottát felülírja.
"""

# ---------------------------------------------------------------- MIDI reading

class Song:
    def __init__(self, path):
        d = open(path, 'rb').read()
        hl, self.fmt, ntr, self.ppq = struct.unpack('>IHHH', d[4:14])
        pos = 8 + hl
        self.notes = []          # (start, end, pitch, channel 1-16, velocity)
        self.timesigs, self.keys, self.tempos = [], [], []
        self.chords, self.lyrics = [], []
        for _ in range(ntr):
            while d[pos:pos + 4] != b'MTrk':
                pos += 8 + struct.unpack('>I', d[pos + 4:pos + 8])[0]
            ln = struct.unpack('>I', d[pos + 4:pos + 8])[0]
            self._track(d[pos + 8:pos + 8 + ln])
            pos += 8 + ln
        self.notes.sort()

    def _track(self, t_):
        i = t = status = 0
        on = {}

        def vlq():
            nonlocal i
            v = 0
            while True:
                b = t_[i]
                i += 1
                v = (v << 7) | (b & 0x7F)
                if b < 0x80:
                    return v
        while i < len(t_):
            t += vlq()
            b = t_[i]
            if b == 0xFF:
                ty = t_[i + 1]
                i += 2
                ln = vlq()
                data = t_[i:i + ln]
                i += ln
                if ty == 0x58:
                    self.timesigs.append((t, data[0], 2 ** data[1]))
                elif ty == 0x59:
                    self.keys.append((t, struct.unpack('b', data[:1])[0]))
                elif ty == 0x51:
                    self.tempos.append((t, 60e6 / int.from_bytes(data, 'big')))
                elif ty == 0x7F and data[:3] == b'\x43\x7b\x01' and len(data) >= 7:
                    self.chords.append((t, data[3], data[4], data[5], data[6]))
                elif ty == 0x05:
                    self.lyrics.append((t, data.decode('latin-1')))
                continue
            if b in (0xF0, 0xF7):
                i += 1
                ln = vlq()
                i += ln
                continue
            if b & 0x80:
                status = b
                i += 1
            hi, ch = status & 0xF0, status & 0x0F
            if hi in (0xC0, 0xD0):
                i += 1
                continue
            a, v = t_[i], t_[i + 1]
            i += 2
            if hi == 0x90 and v > 0:
                on.setdefault((ch, a), []).append((t, v))
            elif hi == 0x80 or (hi == 0x90 and v == 0):
                if on.get((ch, a)):
                    s, vel = on[(ch, a)].pop(0)
                    self.notes.append((s, t, a, ch + 1, vel))


# ---------------------------------------------------------------- measures

SECTION_LABELS = ('INTRODUCTION', 'INTRO', 'INTERLUDE', 'ENDING', 'END')


def measures_of(song):
    ppq = song.ppq
    sigs = sorted(song.timesigs) or [(0, 4, 4)]
    end = max([n[1] for n in song.notes] + [t for t, *_ in song.chords] + [t for t, _ in song.lyrics] + [1])
    out, t, k = [], 0, 0
    num, den = 4, 4
    while t < end:
        while k < len(sigs) and sigs[k][0] <= t:
            num, den = sigs[k][1], sigs[k][2]
            k += 1
        length = ppq * 4 * num // den
        out.append((t, num, den, length))
        t += length
    return out


def beats_of(num, den, ppq):
    """Beat length and the subdivisions allowed in it (with their penalty, in ticks)."""
    if den == 8 and num % 3 == 0 and num > 3:            # compound: dotted quarter beats
        return ppq * 3 // 2, [(1, 0), (3, 10), (6, 30), (12, 70)]
    beat = ppq * 4 // den
    return beat, [(1, 0), (2, 10), (4, 25), (3, 35), (8, 60), (6, 60), (12, 90)]


# ---------------------------------------------------------------- quantizing

def quantize(song, measures, hand_notes, exact=False, exact_ends=False):
    """Returns the notes with quantized start and end, and for each beat (start tick)
    the subdivision chosen. exact_ends: an end that is on the grid of a subdivision stays there
    (in a sequenced file, where a beat with a single note would get the coarse grid of that note)."""
    ppq = song.ppq
    beats = []                                            # (start, length, choices)
    for ms, num, den, length in measures:
        b, choices = beats_of(num, den, ppq)
        for k in range(length // b):
            beats.append((ms + k * b, b, choices))
    early = ppq // 24                                     # a note this much early belongs to the next beat

    def beat_index(t):
        lo, hi = 0, len(beats) - 1
        while lo < hi:
            mid = (lo + hi + 1) // 2
            if beats[mid][0] <= t + early:
                lo = mid
            else:
                hi = mid - 1
        return lo
    by_beat = {}
    for n in hand_notes:
        by_beat.setdefault(beat_index(n[0]), []).append(n)
    division = {}
    for bi, ns in by_beat.items():
        bs, bl, choices = beats[bi]
        best = None
        for d, pen in choices:
            u = bl / d
            err = sum(abs((n[0] - bs) - round((n[0] - bs) / u) * u) for n in ns) / len(ns)
            if exact:                                     # (guide notes on the grid: the subdivision that fits,
                pen = pen - 1000 if err <= 1 else pen / 5  # or else the nearest; an ornament may stay off)
            if best is None or err + pen < best[0]:
                best = (err + pen, d)
        division[bi] = best[1]
    out = []
    for n in hand_notes:
        bi = beat_index(n[0])
        bs, bl, _ = beats[bi]
        u = bl / division[bi]
        start = bs + int(round(round((n[0] - bs) / u) * u))
        ebi = beat_index(n[1])
        ebs, ebl, ebc = beats[ebi]
        eu = ebl / division.get(ebi, max(1, ebl // (ppq // 4)))   # (no notes start there: 16ths)
        if exact_ends:
            fit = [ebl / d for d, _ in sorted(ebc) if abs((n[1] - ebs) / (ebl / d)
                                                          - round((n[1] - ebs) / (ebl / d))) * ebl / d <= 1]
            if fit:
                eu = fit[0]
        end = ebs + int(round(round((n[1] - ebs) / eu) * eu))
        if end <= start:
            end = start + int(round(u))
        out.append((start, end, n[2], n[3], n[4]))
    # (beat length, subdivision, in triplets?) - in a compound beat 3, 6 and 12 are the plain ones
    return out, {beats[bi][0]: (beats[bi][1], d, d % 3 == 0 and beats[bi][1] != ppq * 3 // 2)
                 for bi, d in division.items()}


CLEFS = {'G': ('<sign>G</sign><line>2</line>', 30, 38),    # (the lowest and the highest line of the staff,
         'F': ('<sign>F</sign><line>4</line>', 18, 26)}    #  in steps from C0: E4 and F5, G2 and A3)


LH_WORDS_MIN = 3          # so many words in a row on the notes of the left hand: it plays the melody
MELISMA_MAX = 4           # a syllable is sung on at most this many more notes (a slur joins them)
CLEF_MIN_MEASURES = 2     # a passage is written in the other clef from this many measures


def staff_step(pitch):
    return (pitch // 12 - 1) * 7 + (0, 0, 1, 1, 2, 3, 3, 4, 4, 5, 5, 6)[pitch % 12]


def ledger_lines(pitch, clef):
    step = staff_step(pitch)
    low, high = CLEFS[clef][1:]
    return max(0, (low - step) // 2, (step - high) // 2)


def clef_plan(events, measures, home):
    """The clef of a staff measure by measure, for a score that reads well:
    - a passage is written in the other clef where the notes go beyond the second ledger line on the
      far side - the left hand above the two ledger lines over the bass staff (F4 and higher), the
      right hand below the two ledger lines under the treble staff (G3 and lower) - in at least two
      measures one after the other (CLEF_MIN_MEASURES); one such measure does not change the clef;
    - only the notes struck in a measure count: a note merely held over does not start a change;
    - a measure where the other clef would need more ledger lines altogether does not count;
    - the other clef stays while the measures still reach the second ledger line on that side, and
      it changes back where the notes stay within one ledger line of the staff of the hand;
    - the clef changes only at a barline that no held note of the staff crosses: the change moves to
      the nearest such barline (so the clef never changes under a tied note);
    - two such passages with one or two measures between them that are not worse in the other clef
      are one passage (the clef does not change there and back within a few measures)."""
    other = 'F' if home == 'G' else 'G'
    low, high = CLEFS[home][1:]
    n = len(measures)
    trigger, stay, near, free = [], [], [], []
    for ms, num, den, length in measures:
        free.append(not any(s < ms < e for s, e, pitches in events))      # (no note held over this barline)
        ps = [p for s, e, pitches in events if ms <= s < ms + length for p in pitches]
        if not ps:
            trigger.append(None)                          # nothing struck here: neither for nor against
            stay.append(False)
            near.append(True)
            continue
        steps = [staff_step(p) for p in ps]
        beyond = [st > high + 4 if home == 'F' else st < low - 4 for st in steps]
        second = any(st >= high + 4 if home == 'F' else st <= low - 4 for st in steps)
        near.append(sum(ledger_lines(p, other) for p in ps) <= sum(ledger_lines(p, home) for p in ps))
        trigger.append(any(beyond) and near[-1])
        stay.append(second and near[-1])
    runs = []                                             # [first measure, last measure] in the other clef
    i = 0
    while i < n:
        if trigger[i]:
            j, last, count = i, i, 0
            while j < n and trigger[j] is not False:
                if trigger[j]:
                    last, count = j, count + 1
                j += 1
            if count >= CLEF_MIN_MEASURES:
                runs.append([i, last])
            i = j
        else:
            i += 1
    for run in runs:                                      # it stays while the second ledger line is reached
        j = run[1] + 1
        while j < n and (trigger[j] is None or stay[j]):
            if trigger[j] is not None:
                run[1] = j
            j += 1
    fixed = []
    for a, b in runs:                                     # the changes only at barlines free of held notes
        while b + 1 < n and not free[b + 1]:
            b += 1
        if not free[a]:
            if a >= 1 and free[a - 1] and near[a - 1] and not (fixed and fixed[-1][1] >= a - 1):
                a -= 1
            else:
                while a <= b and not free[a]:
                    a += 1
        if b - a + 1 < CLEF_MIN_MEASURES:                 # (shortened by the held notes)
            continue
        if fixed and (a <= fixed[-1][1] + 1 or (a - fixed[-1][1] - 1 <= 2 and all(near[k] for k in range(fixed[-1][1] + 1, a)))):
            fixed[-1][1] = max(fixed[-1][1], b)
        else:
            fixed.append([a, b])
    plan = [home] * n
    for a, b in fixed:
        plan[a:b + 1] = [other] * (b + 1 - a)
    return plan


def fold_arpeggios(notes, ppq):
    """The rolled chords of the guide notes (both hands together) put back on their beat: three or more
    notes starting quickly one after the other, upwards, from a note on the 16th grid, all of them held
    on together. Returns the notes and the set of (hand, start) of the chords that get an arpeggio sign."""
    quick = ppq // 8 + ppq // 48
    ns = sorted(notes)
    starts = sorted({n[0] for n in ns})
    at = {t: [n for n in ns if n[0] == t] for t in starts}
    moved, marks = {}, set()
    i = 0
    while i < len(starts):
        t0 = starts[i]
        j = i
        while j + 1 < len(starts) and starts[j + 1] - starts[j] <= quick:
            j += 1
        chain = starts[i:j + 1]
        group = [n for t in chain for n in at[t]]
        rising = all(max(n[2] for n in at[a]) < min(n[2] for n in at[b]) for a, b in zip(chain, chain[1:]))
        held = all(n[1] >= chain[-1] + ppq // 4 for n in group)
        if len(chain) >= 2 and len(group) >= 3 and t0 % (ppq // 4) == 0 and rising and held \
                and chain[-1] - t0 <= ppq // 2:
            for n in group:
                moved[id(n)] = (t0, n[1], n[2], n[3], n[4])
                marks.add((n[3], t0))
        i = j + 1
    return [moved.get(id(n), n) for n in ns], marks


def fold_ornaments(notes, ppq):
    """The written-out ornaments of a hand (guide notes, on the grid) folded back into one note with
    its sign: three quick notes, the note - its neighbour - the note, are a mordent (neighbour below)
    or an inverted mordent (neighbour above). The note before them is at least a 16th away and is not
    the end of quick notes itself (otherwise they close a trill or are a part of a run); longer trills
    stay written out.
    Returns the notes and {(start, pitch): sign}."""
    quick = ppq // 8 + ppq // 48                          # (a 32nd, or a little more)
    ns = sorted(notes)
    starts = sorted({n[0] for n in ns})
    alone = {t for t in starts if sum(1 for n in ns if n[0] == t) == 1}
    out, signs, skip = [], {}, set()
    i = 0
    single = [n for n in ns if n[0] in alone]
    while i < len(single):
        run = [single[i]]
        while i + len(run) < len(single) and single[i + len(run)][0] - run[-1][0] <= quick \
                and not any(run[-1][0] < t < single[i + len(run)][0] for t in starts):
            run.append(single[i + len(run)])
        first, last = run[0], run[-1]
        pitches = [n[2] for n in run]
        two = sorted(set(pitches))
        prev = max((t for t in starts if t < first[0]), default=None)
        nxt = min((t for t in starts if t > last[0]), default=None)
        prev2 = max((t for t in starts if prev is not None and t < prev), default=None)
        after_trill = prev2 is not None and prev - prev2 <= ppq // 6 + ppq // 48   # (the closing notes of a trill)
        ok = len(run) >= 3 and len(two) == 2 and two[1] - two[0] <= 2 \
            and all(a != b for a, b in zip(pitches, pitches[1:])) \
            and first[0] % (ppq // 4) == 0 \
            and (prev is None or first[0] - prev >= ppq // 4) and (nxt is None or nxt - last[0] > quick) \
            and not after_trill
        if ok and len(run) == 3:
            main = pitches[0]
            signs[(first[0], main)] = 'mordent' if pitches[1] < main else 'inverted-mordent'
        else:
            ok = False
        if ok:
            skip.update(id(n) for n in run)
            out.append((first[0], last[1], main, first[3], first[4]))
            i += len(run)
        else:
            i += 1
    return out + [n for n in ns if id(n) not in skip], signs


def fold_played_ornaments(notes, ppq, figures=True):
    """The written-out ornaments of a hand in a sequenced file with no guide tracks (as the Bach
    inventions), folded back into one note with its sign, before quantizing. Quick notes (closer than
    a 16th) one after the other make a run; in a run
    - three notes, the note - its neighbour - the note, are a mordent (neighbour below) or an inverted
      mordent (neighbour above); where the same note sounds right before them and they start off
      the 16th grid, it is the same note (the ornament comes in the middle of it);
    - two neighbouring notes alternating at least four times are a trill on the lower one, with at
      most two notes before (a turn into it) and two after (a turn out of it); a short one (at most
      five notes, plain) is written as an inverted mordent, a longer one as a trill (tr).
    The last note of a run belongs to the ornament if it is the main note; a longer last note of
    another pitch is the next note of the melody. Three notes as a mordent with quick notes right
    before or after them are a written figure, not an ornament; where a piece has more such figures
    than mordents (as the 32nds of the Invention 6), its mordents are written figures too.
    figures=False: only the trills are folded (the piece is full of such figures written out).
    Returns the notes, {(start, pitch): sign} and the number of figures left written out."""
    quick = ppq // 5                                      # (a little less than a 16th apart)
    ns = sorted(notes)
    starts = [n[0] for n in ns]
    single = [n for n in ns if starts.count(n[0]) == 1]
    out, signs, skip = [], {}, set()
    written = 0
    i = 0
    while i < len(single):
        run = [single[i]]
        while i + len(run) < len(single) and single[i + len(run)][0] - run[-1][0] <= quick \
                and run[-1][1] - run[-1][0] <= quick:
            run.append(single[i + len(run)])
        if len(run) < 3:
            i += 1
            continue
        pitches = [n[2] for n in run]
        folded = None
        if len(run) == 3 and pitches[0] == pitches[2] and 0 < abs(pitches[1] - pitches[0]) <= 2:
            main = pitches[0]
            folded = (run, main, 'mordent' if pitches[1] < main else 'inverted-mordent')
        else:
            # the longest stretch of two neighbouring notes alternating
            best = (0, 0)
            for a in range(len(pitches) - 1):
                if not 0 < abs(pitches[a + 1] - pitches[a]) <= 2:
                    continue
                b = a + 2
                while b < len(pitches) and pitches[b] == pitches[b - 2]:
                    b += 1
                if b - a > best[1] - best[0]:
                    best = (a, b)
            a, b = best
            main = min(pitches[a], pitches[a + 1]) if b else None
            tail = run[b:]
            if tail and tail[-1][2] != main and tail[-1][1] - tail[-1][0] > quick:
                tail = tail[:-1]                          # (the next note of the melody)
            if b - a >= 4 and a <= 2 and len(tail) <= 2 + (len(tail) and tail[-1][2] == main):
                run = run[:b] + tail
                plain = a == 0 and len(run) <= 5
                folded = (run, main, 'inverted-mordent' if plain else 'trill-mark')
        if folded is None:
            i += 1
            continue
        run, main, sign = folded
        first = run[0]
        k = ns.index(first)
        prev = ns[k - 1] if k else None
        nxt = ns[ns.index(run[-1]) + 1] if ns.index(run[-1]) + 1 < len(ns) else None
        if len(run) == 3 and (not figures or prev is not None and prev[1] - prev[0] <= quick
                              or nxt is not None and nxt[1] - nxt[0] <= quick):
            written += 1                                  # (a figure of written quick notes)
            i += 1
            continue
        if prev is not None and prev[2] == main and prev[1] >= first[0] - ppq // 48 \
                and first[0] % (ppq // 4) and starts.count(prev[0]) == 1 and id(prev) not in skip:
            out = [n for n in out if n is not prev]
            skip.add(id(prev))
            first = prev
        skip.update(id(n) for n in run)
        # (the ornamented note lasts until the next note: its quick notes may stop a little before)
        end = run[-1][1]
        later = [n[0] for n in ns if n[0] > run[-1][0]]
        if later and 0 < min(later) - end <= ppq // 2:
            end = min(later)
        out.append((first[0], end, main, first[3], first[4]))
        signs[(first[0], main)] = sign
        i += len(run)
    return out + [n for n in ns if id(n) not in skip], signs, written


# ---------------------------------------------------------------- durations

STRAIGHT = []                                             # (ticks, type, dots) for ppq 1920, longest first

def init_values(ppq):
    STRAIGHT.clear()
    for typ, q in (('whole', 4), ('half', 2), ('quarter', 1), ('eighth', .5), ('16th', .25), ('32nd', .125), ('64th', .0625)):
        base = int(ppq * q)
        for dots, f in ((2, 1.75), (1, 1.5), (0, 1)):
            STRAIGHT.append((int(base * f), typ, dots))
    STRAIGHT.sort(key=lambda x: -x[0])


def simpler_end(s, end, nxt, measures, ppq):
    """The end of a long note before a rest, on a coarser grid: the key is let go a little early
    or late, the value meant is simpler (a dotted half, not a half tied to an eighth). A note of
    two beats or more ends on the nearest beat, one of a beat or more on the nearest half beat;
    never after the next note."""
    m = [x for x in measures if x[0] <= end][-1] if measures[0][0] <= end else measures[0]
    beat = beats_of(m[1], m[2], ppq)[0]
    dur = end - s
    if dur >= 2 * beat:
        grid = beat
    elif dur >= beat:
        grid = beat // 2
    else:
        return end
    new = m[0] + int(round((end - m[0]) / grid)) * grid
    if new <= s:
        return end
    return min(new, nxt) if nxt is not None else new


def straight_parts(ticks):
    parts = []
    while ticks > 0:
        for v, typ, dots in STRAIGHT:
            if v <= ticks:
                parts.append((v, typ, dots, None))
                ticks -= v
                break
        else:
            break                                         # (less than a 64th: dropped)
    return parts


def triplet_parts(ticks, ppq):
    """Values under a 3:2 bracket (actual = normal * 2/3)."""
    vals = []
    for typ, q in (('half', 2), ('quarter', 1), ('eighth', .5), ('16th', .25), ('32nd', .125)):
        base = int(ppq * q)
        vals.append((base * 3 // 2 * 2 // 3, typ, 1))     # dotted
        vals.append((base * 2 // 3, typ, 0))
    vals.sort(key=lambda x: -x[0])
    parts = []
    while ticks > 0:
        for v, typ, dots in vals:
            if v <= ticks:
                parts.append((v, typ, dots, 'tri'))
                ticks -= v
                break
        else:
            break
    return parts


# ---------------------------------------------------------------- beams

BEAM_MARK = '\x00beam\x00'
BEAM_LEVELS = {'eighth': 1, '16th': 2, '32nd': 3, '64th': 4}


def beams_of(events, ms, num, den, ppq):
    """The <beam> marks of the notes of one staff in one measure, by output line.

    The rules of engraving (as MuseScore writes them): notes are beamed by beat - by the dotted
    quarter in 6/8, 9/8, 12/8 - a group of eighths only may run over two beats within a half
    of a 4/4 (or the whole of a 2/4) measure; a triplet is beamed in its own beat; a rest or a
    note of a quarter or longer breaks the beam; the shorter values get second (third...) beams,
    and a lone short note a hook toward the note it belongs to."""
    compound = den == 8 and num % 3 == 0 and num > 3
    beat = ppq * 3 // 2 if compound else ppq * 4 // den
    length = ppq * 4 * num // den

    def window(e):
        if e[4] is not None:                               # triplets: their own beat
            return ('t', e[4])
        return ('b', (e[0] - ms) // beat)

    # windows of beats; eighths-only halves of 4/4 (and 2/4 measures) are joined
    halves = {}
    if not compound and den == 4 and num in (2, 4):
        half = length // 2 if num == 4 else length
        for e in events:
            halves.setdefault((e[0] - ms) // half, []).append(e)
        joined = {h for h, es in halves.items()
                  if all(not x[3] and x[2] == 'eighth' and x[4] is None for x in es) and len(es) > 1}
    else:
        half, joined = None, set()

    groups, cur, cur_w = [], [], None
    for e in events:
        w = window(e)
        if half and e[4] is None and (e[0] - ms) // half in joined:
            w = ('h', (e[0] - ms) // half)
        if e[3] or e[2] not in BEAM_LEVELS:                # rest or long note: the beam stops
            groups.append(cur)
            cur, cur_w = [], None
            continue
        if w != cur_w:
            groups.append(cur)
            cur, cur_w = [], w
        cur.append(e)
    groups.append(cur)

    marks = {}
    for g in groups:
        if len(g) < 2:
            continue
        lv = [BEAM_LEVELS[e[2]] for e in g]
        for i, e in enumerate(g):
            m = []
            for level in range(1, max(lv) + 1):
                if lv[i] < level:
                    continue
                prev = i > 0 and lv[i - 1] >= level
                nxt = i < len(g) - 1 and lv[i + 1] >= level
                if level == 1:
                    kind = 'begin' if i == 0 else 'end' if i == len(g) - 1 else 'continue'
                elif prev and nxt:
                    kind = 'continue'
                elif nxt:
                    kind = 'begin'
                elif prev:
                    kind = 'end'
                elif i == 0:
                    kind = 'forward hook'
                elif i == len(g) - 1:
                    kind = 'backward hook'
                else:                                      # toward the note of its own half of the value above
                    unit = ppq * 4 // (2 ** (level + 1)) * 2
                    kind = 'forward hook' if (e[0] - ms) % unit == 0 else 'backward hook'
                m.append('<beam number="%d">%s</beam>' % (level, kind))
            marks[e[5]] = ''.join(m)
    return marks


# ---------------------------------------------------------------- spelling

SHARP = ['C', 'C', 'D', 'D', 'E', 'F', 'F', 'G', 'G', 'A', 'A', 'B']
SHARP_ALT = [0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 1, 0]
FLAT = ['C', 'D', 'D', 'E', 'E', 'F', 'G', 'G', 'A', 'A', 'B', 'B']
FLAT_ALT = [0, -1, 0, -1, 0, 0, -1, 0, -1, 0, -1, 0]
STEP_PC = {'C': 0, 'D': 2, 'E': 4, 'F': 5, 'G': 7, 'A': 9, 'B': 11}
ORDER_SHARPS = 'FCGDAEB'


def spell(pitch, fifths, minor=None):
    pc, octave = pitch % 12, pitch // 12 - 1
    if minor is not None:
        # (a key found from the notes: the names of the twelve notes along the line of fifths from two
        #  fifths below the key - the leading tone and the raised fourth of a minor key are sharp, as
        #  G# and D# in A minor, F# and C# in G minor; the lowered seventh of a major key is flat)
        lo = fifths - 2
        for i in range(lo, lo + 12):
            step, alter = 'FCGDAEB'[(i + 1) % 7], (i + 1) // 7
            v = STEP_PC[step] + alter
            if v % 12 == pc:                              # (C flat is in the next octave, B sharp in the last)
                return step, alter, octave + (1 if v < 0 else 0) - (1 if v > 11 else 0)
    if fifths >= 0:
        step, alter = SHARP[pc], SHARP_ALT[pc]
    else:
        step, alter = FLAT[pc], FLAT_ALT[pc]
    # B sharp / E sharp keys and C flat are left out: good enough for these songs
    return step, alter, octave


# the key profiles of Krumhansl and Kessler (major, minor), from the tonic up
MAJOR_PROFILE = [6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88]
MINOR_PROFILE = [6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17]


def key_of_notes(notes):
    """The key signature (fifths) and the mode (minor?) of a file with no key events: the major or minor key whose profile
    fits best the time each pitch class sounds (the Krumhansl-Schmuckler method) - the one on the
    lowest of the last notes, if it fits nearly as well (a piece ends on its tonic)."""
    weight = [0.0] * 12
    for n in notes:
        weight[n[2] % 12] += n[1] - n[0]
    if not any(weight):
        return 0

    def corr(a, b):
        ma, mb = sum(a) / 12, sum(b) / 12
        num = sum((x - ma) * (y - mb) for x, y in zip(a, b))
        den = (sum((x - ma) ** 2 for x in a) * sum((y - mb) ** 2 for y in b)) ** 0.5
        return num / den if den else 0
    fits = sorted(((corr(weight, [profile[(pc - tonic) % 12] for pc in range(12)]), tonic, minor)
                   for tonic in range(12)
                   for profile, minor in ((MAJOR_PROFILE, False), (MINOR_PROFILE, True))), reverse=True)
    # a piece ends on its tonic: the lowest of the last notes, where its key fits nearly as well
    end = max(n[1] for n in notes)
    final = min(n[2] for n in notes if n[1] >= end - 1) % 12
    on_final = [f for f in fits if f[1] == final and f[0] >= fits[0][0] - 0.15]
    _, tonic, minor = (on_final or fits)[0]
    major_tonic = (tonic + 3) % 12 if minor else tonic
    fifths = (major_tonic * 7) % 12                       # (C 0, G 1, D 2 ... F 11)
    return (fifths - 12 if fifths > 6 else fifths), minor  # (F# major: 6 sharps; C# / Db: 5 flats)


def key_alters(fifths):
    alt = {}
    if fifths > 0:
        for s in ORDER_SHARPS[:fifths]:
            alt[s] = 1
    elif fifths < 0:
        for s in ORDER_SHARPS[::-1][:-fifths]:
            alt[s] = -1
    return alt


ACC_NAME = {-2: 'flat-flat', -1: 'flat', 0: 'natural', 1: 'sharp', 2: 'double-sharp'}

# ---------------------------------------------------------------- chords (XF)

XF_NOTE = {1: 'C', 2: 'D', 3: 'E', 4: 'F', 5: 'G', 6: 'A', 7: 'B'}
XF_ACC = {0: -3, 1: -2, 2: -1, 3: 0, 4: 1, 5: 2, 6: 3}
# XF chord type -> (MusicXML kind, degrees [(value, alter, type)], text shown)
XF_KIND = {
    0: ('major', [], ''), 1: ('major-sixth', [], '6'), 2: ('major-seventh', [], 'maj7'),
    3: ('major-seventh', [(11, 1, 'add')], 'maj7(#11)'), 4: ('major', [(9, 0, 'add')], 'add9'),
    5: ('major-ninth', [], 'maj9'), 6: ('major-sixth', [(9, 0, 'add')], '6/9'), 7: ('augmented', [], 'aug'),
    8: ('minor', [], 'm'), 9: ('minor-sixth', [], 'm6'), 10: ('minor-seventh', [], 'm7'),
    11: ('half-diminished', [], 'm7b5'), 12: ('minor', [(9, 0, 'add')], 'm(add9)'), 13: ('minor-ninth', [], 'm9'),
    14: ('minor-11th', [], 'm11'), 15: ('major-minor', [], 'm(maj7)'), 16: ('major-minor', [(9, 0, 'add')], 'm(maj9)'),
    17: ('diminished', [], 'dim'), 18: ('diminished-seventh', [], 'dim7'), 19: ('dominant', [], '7'),
    20: ('suspended-fourth', [(7, -1, 'add')], '7sus4'), 21: ('dominant', [(5, -1, 'alter')], '7(b5)'),
    22: ('dominant-ninth', [], '9'), 23: ('dominant', [(11, 1, 'add')], '7(#11)'), 24: ('dominant-13th', [], '13'),
    25: ('dominant', [(9, -1, 'add')], '7(b9)'), 26: ('dominant', [(13, -1, 'add')], '7(b13)'),
    27: ('dominant', [(9, 1, 'add')], '7(#9)'), 28: ('major-seventh', [(5, 1, 'alter')], 'maj7(#5)'),
    29: ('augmented-seventh', [], '7(#5)'), 30: ('none', [], ''), 31: ('power', [], '5'),
    32: ('suspended-fourth', [], 'sus4'), 33: ('suspended-second', [], 'sus2'),
}


def xf_note(b):
    n, a = b & 0x0F, b >> 4
    if n not in XF_NOTE:
        return None
    return XF_NOTE[n], XF_ACC.get(a, 0)


def harmony_xml(root, ctype, bass, offset):
    r = xf_note(root)
    if r is None or ctype not in XF_KIND:
        return ''
    kind, degrees, text = XF_KIND[ctype]
    s = '<harmony print-frame="no"><root><root-step>%s</root-step>%s</root>' % (
        r[0], '<root-alter>%d</root-alter>' % r[1] if r[1] else '')
    s += '<kind text="%s">%s</kind>' % (escape(text), kind)
    b = xf_note(bass) if bass != 0x7F else None
    if b:
        s += '<bass><bass-step>%s</bass-step>%s</bass>' % (b[0], '<bass-alter>%d</bass-alter>' % b[1] if b[1] else '')
    for value, alter, typ in degrees:
        s += '<degree><degree-value>%d</degree-value><degree-alter>%d</degree-alter><degree-type>%s</degree-type></degree>' % (value, alter, typ)
    if offset:
        s += '<offset>%d</offset>' % offset
    return s + '<staff>1</staff></harmony>'


# ---------------------------------------------------------------- the score

def build(path, out_path):
    song = Song(path)
    ppq = song.ppq
    init_values(ppq)
    measures = measures_of(song)
    # the setup measure(s) at the start, where nothing plays at all, are left out
    # (as in the hand-made scores): the score starts with the first measure that sounds
    first = min(n[0] for n in song.notes)
    dropped = 0
    while len(measures) > 1 and measures[1][0] <= first:
        measures.pop(0)
        dropped += 1
    # (guide tracks: their notes have velocity 1 - in some files a few of them have more)
    guide_ch = {c for c in range(1, 17) if [n for n in song.notes if n[3] == c] and
                sum(n[4] <= 1 for n in song.notes if n[3] == c) >= 0.9 * sum(n[3] == c for n in song.notes)}
    guide = sorted(n for n in song.notes if n[3] in guide_ch)
    hands = []
    snapped = 0
    # a hand whose guide track holds all its notes (channel 15 for the right, 16 for the left) is taken
    # from the guide track: the played notes may be far from the beat (rubato)
    # (only in piano pieces with no chord symbols and no lyrics: in the songs the guide tracks hold
    #  the hands only in part, and they merge the repeated notes of the accompaniment)
    whole_guide = set()
    for ch, gch in ((1, 15), (2, 16)) if not song.chords and not song.lyrics else ():
        pl = sorted(n for n in song.notes if n[3] == ch)
        gs = sorted(n for n in song.notes if n[3] == gch)
        if gch not in guide_ch or not pl or not 0.95 <= len(gs) / len(pl) <= 1.05:
            continue
        # (the same notes: the n-th note of each pitch in both, within a quarter)
        by_p = {}
        for n in pl:
            by_p.setdefault(n[2], []).append(n[0])
        seen = {}
        same = 0
        for n in gs:
            k = seen.get(n[2], 0)
            seen[n[2]] = k + 1
            if k < len(by_p.get(n[2], [])) and abs(by_p[n[2]][k] - n[0]) <= ppq:
                same += 1
        if same >= len(gs) * 0.95:
            whole_guide.add(ch)
    ornaments = {}                                        # {(staff, start, pitch): sign}
    gs_all = [(n[0], n[1], n[2], ch, n[4]) for ch, gch in ((1, 15), (2, 16)) if ch in whole_guide
              for n in song.notes if n[3] == gch]
    snapped += len(gs_all)
    gs_all, arpeggios = fold_arpeggios(gs_all, ppq)       # {(staff, start)} of the rolled chords
    for ch in sorted(whole_guide):
        gs, signs = fold_ornaments([n for n in gs_all if n[3] == ch], ppq)
        hands += gs
        ornaments.update({(ch, t, p): sign for (t, p), sign in signs.items()})
    for n in song.notes:
        if n[3] not in (1, 2) or n[3] in whole_guide:
            continue
        start = n[0]
        best = None
        for g in guide:                                   # (small files: plain search is fast enough)
            if g[2] == n[2] and abs(g[0] - start) <= ppq // 6:
                if best is None or abs(g[0] - start) < abs(best - start):
                    best = g[0]
        if best is not None:
            snapped += 1
            start = best
        hands.append((start, n[1] - n[0] + start, n[2], n[3], n[4]))
    # a piano piece with no guide tracks (a sequenced file, as the Bach inventions): the written-out
    # ornaments are folded back before quantizing (their quick notes are off the grid)
    pending = {}                                          # {index in hands: (staff, sign)}
    sequenced = not song.chords and not song.lyrics and not guide_ch
    if sequenced:
        played, hands = hands, []
        by_hand = {ch: fold_played_ornaments([n for n in played if n[3] == ch], ppq) for ch in (1, 2)}
        written = sum(r[2] for r in by_hand.values())
        if written > sum(1 for r in by_hand.values() for sign in r[1].values() if sign != 'trill-mark'):
            # (more written figures than mordents: the mordents are written figures too)
            by_hand = {ch: fold_played_ornaments([n for n in played if n[3] == ch], ppq, figures=False)
                       for ch in (1, 2)}
        for ch in (1, 2):
            ns, signs, _ = by_hand[ch]
            for n in ns:
                if (n[0], n[2]) in signs:
                    pending[len(hands)] = (ch, signs[(n[0], n[2])])
                hands.append(n)
    # (where both hands come from guide tracks, each hand by itself: one may play triplets while
    #  the other plays 16ths; elsewhere the two hands together, as the played notes are less exact)
    # (so too in a sequenced piano piece: its notes are on the grid, as the guide notes)
    if whole_guide == {1, 2} or sequenced:
        q, divisions_of = [], {}
        for ch in (1, 2):
            qh, dh = quantize(song, measures, [n for n in hands if n[3] == ch], exact=True,
                              exact_ends=sequenced)
            q += qh
            divisions_of[ch] = dh
    else:
        q, dh = quantize(song, measures, hands)
        divisions_of = {1: dh, 2: dh}
    for k, (ch, sign) in pending.items():
        ornaments[(ch, q[k][0], q[k][2])] = sign

    # events per staff: (start, end, [pitches]) - one voice, chords by start
    staves = {}
    for st, ch in ((1, 1), (2, 2)):
        ns = sorted(n for n in q if n[3] == ch)
        starts = sorted({n[0] for n in ns})
        evs = []
        for k, s in enumerate(starts):
            chord = [n for n in ns if n[0] == s]
            end = max(n[1] for n in chord)
            if k + 1 < len(starts):
                nxt = starts[k + 1]
                end = min(end, nxt)
                # a short gap before the next note is the touch, not a rest (legato in the score);
                # in a sequenced file a gap from the 16th grid is a written rest
                if 0 < nxt - end <= min(ppq // 2, (nxt - s) // 2) \
                        and not (sequenced and end % (ppq // 4) == 0 and (nxt - end) % (ppq // 4) == 0):
                    end = nxt
            nxt = starts[k + 1] if k + 1 < len(starts) else None
            if nxt is None or end < nxt:
                end = simpler_end(s, end, nxt, measures, ppq)
            evs.append((s, end, sorted({n[2] for n in chord})))
        staves[st] = evs

    found_key = None if song.keys else key_of_notes(song.notes)   # (fifths, minor)
    keys = sorted(song.keys) or [(0, found_key[0])]
    tempos = sorted(song.tempos)
    chords = []
    for t, r, ct, bn, bt in sorted(song.chords):
        if ct == 34:                                      # "cancel": no chord
            continue
        g = ppq // 2
        chords.append((int(round(t / g) * g), r, ct, bn))

    # lyrics: text per word piece, words joined across events, line marks dropped
    lyr = []
    words_end, label_next = True, False
    breaks = []                                            # line breaks and section starts of the lyrics

    def close_word():
        # a word end mark ("^" or a line break) in an event of its own ends the word before it
        if lyr and lyr[-1][1] == 'lyric' and lyr[-1][3] in ('begin', 'middle'):
            t_, kind, tx, sy = lyr[-1]
            lyr[-1] = (t_, kind, tx, 'single' if sy == 'begin' else 'end')

    for t, raw in sorted(song.lyrics):
        raw = raw.replace('\\', '').replace('\r', '').replace('\n', '')   # (XF escapes parentheses: "\(")
        body = raw.lstrip('/')
        if raw.strip() == '/':
            breaks.append(('lone', t))
        elif raw.startswith('/'):
            breaks.append(('before', t))
        elif raw.endswith('/'):
            breaks.append(('after', t))
        if raw.startswith('/'):
            close_word()
            words_end = True
        if label_next and body.replace('/', '').replace('^', '').strip().upper() not in SECTION_LABELS:
            label_next = False                             # ("<" alone before a lyric: a section start without name)
        if label_next or body.startswith('<'):
            name = (body[1:] if body.startswith('<') else body).replace('/', '').replace('^', ' ').strip()
            close_word()
            words_end = True
            label_next = not name                          # ("<" alone: the label is in the next event)
            if name:
                lyr.append((t, 'label', name, None))
                breaks.append(('before', t))
            continue
        text = body.replace('/', '')
        ends = text.endswith('^') or text.endswith(' ') or raw.endswith('/')
        text = text.replace('^', ' ').strip()
        if len(text) > 1 and text.endswith('-'):           # a syllable already split in the file ("E-", "I-")
            text, ends = text[:-1], False
        if not text:
            if ends:
                close_word()
                words_end = True
            continue
        if words_end and ends:
            syl = 'single'
        elif words_end:
            syl = 'begin'
        elif ends:
            syl = 'end'
        else:
            syl = 'middle'
        lyr.append((t, 'lyric', text, syl))
        words_end = ends

    # lyric -> the right-hand note start nearest to it
    rh_starts = [e[0] for e in staves[1] if e[2]]
    lyric_at, labels, off_rh, loose, placed = {}, [], [], [], []
    stats_split = [0]
    stats_held = [0]
    for t, kind, text, syl in lyr:
        if kind == 'label':
            labels.append((t, text))
            continue
        s = min(rh_starts, key=lambda x: abs(x - t)) if rh_starts else None
        if s is None or abs(s - t) > ppq:
            off_rh.append((t, text, syl))                  # the right hand does not play the sung melody here
            continue
        if s in lyric_at:
            prev_text, prev_syl = lyric_at[s]
            starts = prev_syl in ('single', 'begin')
            ends = syl in ('single', 'end')
            lyric_at[s] = (prev_text + ' ' + text, {(1, 1): 'single', (1, 0): 'begin', (0, 1): 'end', (0, 0): 'middle'}[(starts, ends)])
        else:
            lyric_at[s] = (text, syl)
        placed.append((s, t))

    # Where the left hand plays the melody instead (LH_WORDS_MIN or more words in a row, each on a
    # single note of the left hand of its own), the words go on the left-hand notes; the other words go under
    # the staff as text.
    lh_single = {e[0] for e in staves[2] if e[2] and len(e[2]) == 1}
    lyric_lh, placed_lh = {}, []
    groups = []
    for x in off_rh:
        if groups and x[0] - groups[-1][-1][0] < 6 * ppq \
                and not any(groups[-1][-1][0] < t < x[0] for s, t in placed):
            groups[-1].append(x)
        else:
            groups.append([x])
    for group in groups:
        at = [min(lh_single, key=lambda x: abs(x - t)) if lh_single else None for t, text, syl in group]
        if len(group) >= LH_WORDS_MIN and len(set(at)) == len(at) \
                and all(s is not None and abs(s - t) <= ppq // 4 for s, (t, _, _) in zip(at, group)):
            for s, (t, text, syl) in zip(at, group):
                lyric_lh[s] = (text, syl)
                placed_lh.append((s, t))
        else:
            loose += [(int(round(t / (ppq / 4)) * (ppq // 4)), text) for t, text, syl in group]   # (on the 16th grid)

    # The lyric events hold whole words: a word of more syllables is split, its syllables go on
    # the notes of the same hand after the word's note, up to the next word (as many as there are).
    later = sorted([x[0] for x in lyr if x[1] == 'lyric'] + [s for s, _ in placed + placed_lh])
    lh_starts = [e[0] for e in staves[2] if e[2]]
    for at, starts_of_hand, words in ((lyric_at, rh_starts, placed), (lyric_lh, lh_starts, placed_lh)):
        for s, t in words:
            if s not in at or ' ' in at[s][0]:
                continue                                   # (two words on one note stay as they are)
            text, syl = at[s]
            limit = min([x for x in later if x > max(s, t)], default=1 << 62)
            if at is lyric_lh:
                limit = min(limit, s + 4 * ppq)            # (then the left hand may go on with the accompaniment)
            free = [x for x in starts_of_hand if s < x < limit and x not in at][:8]
            parts = syllables.split(text, min(syllables.count(text), 1 + len(free)))
            if len(parts) < 2:
                continue
            starts_word = syl in ('single', 'begin')
            ends_word = syl in ('single', 'end')
            for k, (x, piece) in enumerate(zip([s] + free, parts)):
                first, last = k == 0, k == len(parts) - 1
                kind = ('begin' if starts_word else 'middle') if first else (('end' if ends_word else 'middle') if last else 'middle')
                at[x] = (piece, kind)
            stats_split[0] += 1

    # A sung syllable lasts until the next note (the piano part may play it short): the right-hand
    # note under a syllable is held to the next note, unless the line of the text ends there, the
    # gap is a beat or more, or no more text follows (neither a syllable on the next note nor the
    # rest of the word).
    tol = ppq // 4
    held = set()
    evs = staves[1]
    for k in range(len(evs) - 1):
        s, e, ps = evs[k]
        if not ps or s not in lyric_at:
            continue
        nxt = evs[k + 1][0]
        if e >= nxt:
            continue
        m = [x for x in measures if x[0] <= s][-1] if measures[0][0] <= s else measures[0]
        if nxt - e >= beats_of(m[1], m[2], ppq)[0]:
            continue
        if any((kind == 'after' and s - tol <= b < nxt - tol) or (kind == 'before' and s + tol < b <= nxt + tol)
               or (kind == 'lone' and s < b < nxt + tol) for kind, b in breaks):
            continue
        if not (nxt in lyric_at or lyric_at[s][1] in ('begin', 'middle')):
            continue
        evs[k] = (s, nxt, ps)
        held.add((s, nxt))
        stats_held[0] += 1
    # where the left hand plays the same rhythm (a note at the same start, the next one at the
    # same next start), it is held the same way
    lh = staves[2]
    for k in range(len(lh) - 1):
        s, e, ps = lh[k]
        if ps and e < lh[k + 1][0] and (s, lh[k + 1][0]) in held:
            lh[k] = (s, lh[k + 1][0], ps)
            stats_held[0] += 1

    # A note before a rest, longer than half a beat and shorter than a beat, starting on a half beat:
    # half a beat or a whole one, whichever is nearer, halfway the shorter (an eighth, not an eighth
    # tied to a 16th: the key is let go a little late). In simple time; not the notes held above.
    for evs in (staves[1], staves[2]):
        for k, (s, e, ps) in enumerate(evs):
            nxt = evs[k + 1][0] if k + 1 < len(evs) else None
            m = [x for x in measures if x[0] <= s][-1] if measures[0][0] <= s else measures[0]
            beat = beats_of(m[1], m[2], ppq)[0]
            half = beat // 2
            if not ps or beat == ppq * 3 // 2 or (s - m[0]) % half or not half < e - s < beat \
                    or (nxt is not None and e >= nxt):
                continue
            new = s + (half if 2 * (e - s) <= 3 * half else beat)
            evs[k] = (s, min(new, nxt) if nxt is not None else new, ps)

    # A melisma: the right-hand notes with no syllable after the note of a syllable (up to the next
    # syllable, a rest of a beat or more, or the end of the line of the text) are sung on that
    # syllable; a slur joins them, from the note of the syllable to the last one, on the side of the noteheads
    # (opposite to the stems: Lomse chooses it), and the syllable gets an extender line up to the last
    # one (as in vocal scores). The words stay where
    # the file has them. More than MELISMA_MAX such notes are taken for a passage of the piano, not
    # for singing: no slur there.
    # Where the left hand plays the melody, the same on its single notes, but only between two syllables on
    # the left hand: after the last one it may go on with the accompaniment.
    slur_start, slur_stop = {1: set(), 2: set()}, {1: set(), 2: set()}
    for st, k, sung, at in [(st, k, sung, at) for st, at in ((1, lyric_at), (2, lyric_lh))
                            for sung in [[x for x in staves[st] if x[2]]] for k in range(len(sung))]:
        s, e, ps = sung[k]
        if s not in at:
            continue
        run, end, j = [], e, k + 1
        while j < len(sung) and sung[j][0] not in at:
            nxt = sung[j][0]
            m = [x for x in measures if x[0] <= end][-1] if measures[0][0] <= end else measures[0]
            if nxt - end >= beats_of(m[1], m[2], ppq)[0]:
                break
            if any(s - tol <= b < nxt + tol if kind != 'before' else s + tol < b <= nxt + tol for kind, b in breaks):
                break
            run.append(nxt)
            end = sung[j][1]
            j += 1
        if st == 2 and (not run or any(x not in lh_single for x in run)
                        or not any(run[-1] < x <= run[-1] + 4 * ppq for x in lyric_lh)
                        or any(s < x <= run[-1] for x in lyric_at)):
            continue
        if 1 <= len(run) <= MELISMA_MAX:
            slur_start[st].add(s)
            slur_stop[st].add(run[-1])

    o = ['<?xml version="1.0" encoding="UTF-8"?>',
         '<!DOCTYPE score-partwise PUBLIC "-//Recordare//DTD MusicXML 4.0 Partwise//EN" "http://www.musicxml.org/dtds/partwise.dtd">',
         '<score-partwise version="4.0">',
         ' <identification><encoding><software>ConPianist midi2musicxml</software></encoding></identification>',
         ' <part-list><score-part id="P1"><part-name print-object="no">Piano</part-name></score-part></part-list>',
         ' <part id="P1">']
    A = o.append
    prev_sig = prev_key = None
    stats = {'measures': len(measures), 'dropped': dropped, 'notes': 0, 'snapped': snapped, 'hand_notes': len(hands),
             'chords': 0, 'lyrics': 0, 'split_words': stats_split[0], 'held': stats_held[0], 'guide': sorted(guide_ch)}
    # the score ends with the last measure in which a note sounds or a chord is marked (the empty
    # measures after it - made only by lyric events of the file - are left out); a song with an END mark of
    # the file gets one more, empty closing measure with the END mark in it
    # a piano piece (no chord symbols, no lyrics) ends with the measure of its last struck note: the
    # last notes held on past it (the fermata played out in the file) end at its barline and get a
    # fermata - above the notes on the upper staff, below them on the lower one
    fermata_ends = set()
    if not song.chords and not song.lyrics:
        last_start = max(e[0] for st in (1, 2) for e in staves[st] if e[2])
        lm = [m for m in measures if m[0] <= last_start][-1]
        bar_end = lm[0] + lm[3]
        for st in (1, 2):
            for k, (s_, e_, ps_) in enumerate(staves[st]):
                if ps_ and e_ > bar_end:
                    staves[st][k] = (s_, bar_end, ps_)
                    fermata_ends.add((st, bar_end))
    last_sound = max([e[1] for st in (1, 2) for e in staves[st] if e[2]] + [1])
    last_sound = max([last_sound] + [t + 1 for t, cr, ct, *_ in song.chords if ct != 34])   # (the accompaniment plays on)
    measures = [m for m in measures if m[0] < last_sound] or measures[:1]
    end_mi = None
    if any(text.upper() == 'END' for _, text in labels):
        ms_, num_, den_, len_ = measures[-1]
        measures.append((ms_ + len_, num_, den_, len_))
        end_mi = len(measures) - 1
    stats['measures'] = len(measures)

    def between_staves(text):
        # a section mark at the start of the measure, between the two staves, in plain letters
        # (placed as INTRO in the hand-made scores: below the upper staff; every section mark so)
        A('   <direction placement="below"><direction-type><words default-y="-40" relative-y="-37.41">%s</words>'
          '</direction-type><staff>1</staff></direction>' % text)

    clefs = {1: clef_plan(staves[1], measures, 'G'), 2: clef_plan(staves[2], measures, 'F')}
    for mi, (ms, num, den, length) in enumerate(measures):
        me = ms + length
        fifths = [f for t, f in keys if t <= ms + ppq // 4][-1] if [f for t, f in keys if t <= ms + ppq // 4] else 0
        A('  <measure number="%d">' % (mi + 1))
        attrs = ''
        if mi == 0:
            attrs += '<divisions>%d</divisions>' % ppq
        if fifths != prev_key:
            attrs += '<key><fifths>%d</fifths></key>' % fifths
            prev_key = fifths
        if (num, den) != prev_sig:
            attrs += '<time><beats>%d</beats><beat-type>%d</beat-type></time>' % (num, den)
            prev_sig = (num, den)
        if mi == 0:
            attrs += '<staves>2</staves>'
        for st in (1, 2):
            if mi == 0 or clefs[st][mi] != clefs[st][mi - 1]:
                attrs += '<clef number="%d">%s</clef>' % (st, CLEFS[clefs[st][mi]][0])
                if mi:
                    stats['clefs'] = stats.get('clefs', 0) + 1
        if attrs:
            A('   <attributes>%s</attributes>' % attrs)
        if mi == end_mi:
            between_staves('END')
        # only the tempo at the start, above the first measure (the later small changes of
        # the MIDI file - ritardandos played in - would only clutter the score)
        here = [max((x for x in tempos if x[0] <= ms + ppq // 4), default=tempos[0])] if mi == 0 and tempos else []
        for t, bpm in here:
            if True:
                compound = den == 8 and num % 3 == 0 and num > 3   # (12/8, 6/8: dotted quarter beats)
                A('   <direction placement="above"><direction-type><metronome parentheses="no"><beat-unit>quarter</beat-unit>%s'
                  '<per-minute>%d</per-minute></metronome></direction-type><staff>1</staff><sound tempo="%.1f"/></direction>' % (
                      '<beat-unit-dot/>' if compound else '', round(bpm / 1.5 if compound else bpm), bpm))
                break
        for t, text in labels:
            if ms <= t < me or (mi == 0 and t < ms):
                if text.upper() in ('INTRODUCTION', 'INTRO'):
                    between_staves('INTRO')
                elif text.upper() == 'END':
                    pass                                   # (written at the last measure, below)
                else:                                      # (INTERLUDE, ENDING: in the same place)
                    between_staves(escape(text))
        for st in (1, 2):
            if st == 2:
                A('   <backup><duration>%d</duration></backup>' % length)
            voice = 1 if st == 1 else 5
            divisions = divisions_of[st]
            # pieces in this measure: (start, end, pitches or None for rest, tie in, tie out)
            pieces = []
            pos = ms
            for s, e, ps in staves[st]:
                if e <= ms or s >= me:
                    continue
                s2, e2 = max(s, ms), min(e, me)
                if s2 > pos:
                    pieces.append((pos, s2, None, False, False))
                pieces.append((s2, e2, ps, s < ms, e > me))
                pos = e2
            if pos < me:
                pieces.append((pos, me, None, False, False))
            if all(p[2] is None for p in pieces):
                if st == 1:
                    for h in [c for c in chords if ms <= c[0] < me]:
                        A('   ' + harmony_xml(h[1], h[2], h[3], h[0] - ms))
                        stats['chords'] += 1
                    for lt, w in [x for x in loose if ms <= x[0] < me]:
                        A('   <direction placement="below"><direction-type><words default-y="-40" relative-y="-37.41" font-style="italic">%s</words></direction-type>'
                          '%s<staff>1</staff></direction>' % (escape(w), '<offset>%d</offset>' % (lt - ms) if lt > ms else ''))
                        stats['lyric_text'] = stats.get('lyric_text', 0) + 1
                    loose = [x for x in loose if not ms <= x[0] < me]
                A('   <note><rest measure="yes"/><duration>%d</duration><voice>%d</voice><staff>%d</staff></note>' % (length, voice, st))
                continue
            # split pieces at beat boundaries where the beat is in triplets
            split = []
            for s, e, ps, tin, tout in pieces:
                cuts = [s]
                # (a note held over a whole beat in triplets - the triplets are in the other hand - is not split:
                #  only where the note starts or ends within the triplets)
                for bstart, (blen, d, trip) in divisions.items():
                    if not trip or (ps is not None and s <= bstart and e >= bstart + blen):
                        continue
                    if s < bstart < e:
                        cuts.append(bstart)
                    if s < bstart + blen < e:
                        cuts.append(bstart + blen)
                # a note starting off the beat is tied over at the next beat (the beat stays visible);
                # but a note of one beat from the middle of a beat (an eighth, a quarter, an eighth) is
                # written as one note, as the rules of engraving have it - in 4/4 only where it does not
                # cross the middle of the measure
                bl = beats_of(num, den, ppq)[0]
                syncope = (bl == ppq * 4 // den and (s - ms) % bl == bl // 2 and e - s == bl
                           and not (num == 4 and s < ms + 2 * bl < e))
                if (s - ms) % bl and not syncope and not any(trip and bs <= s < bs + bln for bs, (bln, d, trip) in divisions.items()):
                    nb = ms + ((s - ms) // bl + 1) * bl
                    if nb < e:
                        cuts.append(nb)
                cuts = sorted(set(cuts)) + [e]
                for k in range(len(cuts) - 1):
                    split.append((cuts[k], cuts[k + 1], ps, tin or k > 0, tout or k < len(cuts) - 2))
            state = dict(key_alters(fifths))
            state_oct = {}
            open_tuplet = None
            events = []                                    # (start, ticks, type, rest?, triplet beat, line)
            for s, e, ps, tin, tout in split:
                bstart = max((b for b in divisions if b <= s), default=None)
                tri = bstart is not None and divisions[bstart][2] and s < bstart + divisions[bstart][0] \
                    and not (s == bstart and e >= bstart + divisions[bstart][0])
                parts = triplet_parts(e - s, ppq) if tri else straight_parts(e - s)
                t = s
                for k, (v, typ, dots, mark) in enumerate(parts):
                    first, last = k == 0, k == len(parts) - 1
                    tup = ''
                    if mark:
                        if open_tuplet != bstart:
                            tup += '<tuplet type="start" bracket="yes"/>'
                            open_tuplet = bstart
                        if t + v >= bstart + divisions[bstart][0]:
                            tup += '<tuplet type="stop"/>'
                            open_tuplet = None
                    tm = '<time-modification><actual-notes>3</actual-notes><normal-notes>2</normal-notes></time-modification>' if mark else ''
                    if st == 1 and ps is not None and tin is False and first:
                        for h in [c for c in chords if c[0] == t] + [c for c in chords if t < c[0] < t + v]:
                            A('   ' + harmony_xml(h[1], h[2], h[3], h[0] - t))
                            stats['chords'] += 1
                    elif st == 1:
                        for h in [c for c in chords if t <= c[0] < t + v]:
                            A('   ' + harmony_xml(h[1], h[2], h[3], h[0] - t))
                            stats['chords'] += 1
                    if st == 1:
                        here = [w for lt, w in loose if t <= lt < t + v]
                        if here:
                            first_t = min(lt for lt, w in loose if t <= lt < t + v)
                            A('   <direction placement="below"><direction-type><words default-y="-40" relative-y="-37.41" font-style="italic">%s</words></direction-type>'
                              '%s<staff>1</staff></direction>' % (escape(' '.join(here)), '<offset>%d</offset>' % (first_t - t) if first_t > t else ''))
                            loose = [(lt, w) for lt, w in loose if not t <= lt < t + v]
                            stats['lyric_text'] = stats.get('lyric_text', 0) + len(here)
                    if ps is None:
                        A('   <note><rest/><duration>%d</duration><voice>%d</voice><type>%s</type>%s%s<staff>%d</staff>%s</note>' % (
                            v, voice, typ, '<dot/>' * dots, tm, st, '<notations>%s</notations>' % tup if tup else ''))
                        events.append((t, v, typ, True, bstart if mark else None, None))
                    else:
                        for j, p in enumerate(sorted(ps)):
                            step, alter, octv = spell(p, fifths, found_key[1] if found_key else None)
                            acc = ''
                            cur = state_oct.get((step, octv), state.get(step, 0))
                            if alter != cur and not (tin and first):
                                acc = '<accidental>%s</accidental>' % ACC_NAME[alter]
                            state_oct[(step, octv)] = alter
                            tie_start = tout or not last
                            tie_stop = tin or not first
                            ties = ('<tie type="stop"/>' if tie_stop else '') + ('<tie type="start"/>' if tie_start else '')
                            tied = ('<tied type="stop"/>' if tie_stop else '') + ('<tied type="start"/>' if tie_start else '')
                            lyr_xml = ''
                            lyric_of = lyric_at if st == 1 else lyric_lh
                            if j == 0 and first and not tin and t in lyric_of:
                                text, syl = lyric_of.pop(t)
                                # (a melisma on the end of a word: the extender line after the syllable; within
                                #  a word the hyphen goes on to the next syllable)
                                ext = '<extend/>' if t in slur_start[st] and syl in ('single', 'end') else ''
                                # (the syllables of the left hand stand above its staff: between the staves, as the others)
                                lyr_xml = '<lyric number="1"%s><syllabic>%s</syllabic><text>%s</text>%s</lyric>' % (
                                    '' if st == 1 else ' placement="above"', syl, escape(text), ext)
                                stats['lyrics'] += 1
                            nots = tied + (tup if j == 0 else '')
                            if j == 0 and first and not tin and (t in slur_start[st] or t in slur_stop[st]):
                                # (on the side of the noteheads: no placement given, Lomse puts it opposite to the stems)
                                nots += ('<slur type="start" number="1"/>'
                                         if t in slur_start[st] else '<slur type="stop" number="1"/>')
                                stats['melismas'] = stats.get('melismas', 0) + (t in slur_start[st])
                            if j == 0 and last and not tout and t + v == e and (st, e) in fermata_ends:
                                nots += '<fermata type="%s"/>' % ('upright' if st == 1 else 'inverted')
                                stats['fermatas'] = stats.get('fermatas', 0) + 1
                            if first and not tin and (st, t) in arpeggios:
                                nots += '<arpeggiate/>'
                                stats['arpeggios'] = stats.get('arpeggios', 0) + 1
                            if first and not tin and (st, t, p) in ornaments:
                                # (always above the staff, whichever way the stem goes)
                                nots += '<ornaments><%s placement="above"/></ornaments>' % ornaments[(st, t, p)]
                                stats['ornaments'] = stats.get('ornaments', 0) + 1
                            A('   <note>%s<pitch><step>%s</step>%s<octave>%d</octave></pitch><duration>%d</duration>%s<voice>%d</voice>'
                              '<type>%s</type>%s%s%s<staff>%d</staff>%s%s%s</note>' % (
                                  '<chord/>' if j else '', step, '<alter>%d</alter>' % alter if alter else '', octv, v, ties, voice,
                                  typ, '<dot/>' * dots, acc, tm, st, BEAM_MARK if j == 0 else '',
                                  '<notations>%s</notations>' % nots if nots else '', lyr_xml))
                            if j == 0:
                                events.append((t, v, typ, False, bstart if mark else None, len(o) - 1))
                            if j == 0 and first and not tin:
                                stats['notes'] += 1
                    t += v
            for idx, marks in beams_of(events, ms, num, den, ppq).items():
                o[idx] = o[idx].replace(BEAM_MARK, marks, 1)
        if mi == len(measures) - 1:
            A('   <barline location="right"><bar-style>light-heavy</bar-style></barline>')
        A('  </measure>')
    A(' </part>')
    A('</score-partwise>')
    with open(out_path, 'w', encoding='utf-8') as f:
        f.write('\n'.join(line.replace(BEAM_MARK, '') for line in o) + '\n')
    return stats


def convert_all(src, dst):
    """Converts one file or every MIDI file of a folder; one line per file, then a summary."""
    if os.path.isfile(src):
        jobs = [(src, os.path.join(dst, os.path.splitext(os.path.basename(src))[0] + '.musicxml'))]
    else:
        jobs = []
        skip = os.path.normcase(os.path.abspath(dst))
        for root, dirs, files in os.walk(src):
            dirs[:] = sorted(d for d in dirs if os.path.normcase(os.path.abspath(os.path.join(root, d))) != skip)
            for name in sorted(files):
                if name.lower().endswith(('.mid', '.midi')):
                    rel = os.path.relpath(os.path.join(root, name), src)
                    jobs.append((os.path.join(root, name), os.path.join(dst, os.path.splitext(rel)[0] + '.musicxml')))
    if not jobs:
        print('Nem találtam MIDI-fájlt: %s' % src)
        return 1
    done = failed = 0
    for path, out in jobs:
        name = os.path.relpath(path, src) if os.path.isdir(src) else os.path.basename(path)
        try:
            song = Song(path)
            if not [n for n in song.notes if n[3] in (1, 2)]:
                print('%s: nincs hang az 1. és a 2. csatornán (jobb és bal kéz), MIDI-fájl kihagyva.' % name)
                failed += 1
                continue
            os.makedirs(os.path.dirname(out) or '.', exist_ok=True)
            st = build(path, out)
        except Exception as err:                         # (a broken file must not stop the others)
            print('%s: a konvertálás nem sikerült, hibás a MIDI-fájl (%s).' % (name, err))
            failed += 1
            continue
        done += 1
        print('%s: kotta kész – %d ütem, %d akkordjel, %d szótag a hangokon%s.' % (
            name, st['measures'], st['chords'], st['lyrics'],
            ', %d szó a hangok alatt' % st['lyric_text'] if st.get('lyric_text') else ''))
    print()
    print('Összesen: %d kotta elkészült%s. Helyük: %s' % (
        done, ', %d fájl kihagyva' % failed if failed else '', os.path.abspath(dst)))
    return 0 if done else 1


if __name__ == '__main__':
    args = sys.argv[1:]
    if args and args[0] in ('-h', '--help', '/?'):
        print(USAGE)
        sys.exit(0)
    src = args[0] if args else '.'
    if not os.path.exists(src):
        print('Nincs ilyen fájl vagy mappa: %s' % src)
        print(USAGE)
        sys.exit(1)
    base = src if os.path.isdir(src) else os.path.dirname(os.path.abspath(src))
    dst = args[1] if len(args) > 1 else os.path.join(base, 'MusicXML')
    sys.exit(convert_all(src, dst))
