# -*- coding: utf-8 -*-
"""Reading a vector piano score PDF, for pdf_ujjrend.py and pdf_json.py.

Works with PDFs whose music font is Opus (the Sibelius editions, e.g. the Piano Street scores of
the 50 Greats for the Piano): the noteheads are characters of that font, the fingerings small bold
digits, the staff lines and barlines drawn lines. Two staves per system (piano).

read_pdf() gives, measure by measure, the noteheads of the two staves (with the fingerings that
belong to them and their steps from the clefs) and the place of the measure on its page. align()
matches the noteheads with the notes of a MusicXML score of the piece (as midi2musicxml.py makes it:
one part, staff 1 = right hand, staff 2 = left hand) by their steps, in the same order: first over
the whole piece, to find the PDF measure of each measure of the score, then measure by measure. A
note more or less on either side (an ornament written out, a tied note drawn only once) leaves out
only itself. A passage the score (the MIDI file) plays twice, where the PDF has it once with repeat
signs, gets the noteheads of its first pass; a PDF measure may hold two measures of the score.

Python 3 with the pymupdf package (pip install pymupdf).
"""
import collections

try:
    import pymupdf
except ImportError:
    raise SystemExit('Hiányzik a pymupdf csomag. Telepítés:  pip install pymupdf')

# the noteheads of the Opus font (filled, half, whole)
NOTEHEADS = {0xf0cf, 0xf0fa, 0xf077}
# the clefs of the Opus font, with the step of the lowest line of the staff (C0 = 0): G clef E4, F clef G2
CLEFS = {0xf026: 30, 0xf03f: 18}


class PdfScoreError(Exception):
    """The PDF is not a vector score this reader knows."""


def read_pdf(path):
    """([measure, ...], statistics). A measure: {1: [notehead, ...], 2: [...], 'geo': {...}};
    a notehead: [x, y, [(x, digit), ...], 'above' | 'below', step] (the fingerings and their side,
    the step of the note from the clef before it: C0 = 0, one step per line or space)."""
    doc = pymupdf.open(path)
    measures = []
    stats = collections.Counter()
    for page in doc:
        heads, digits, clefs = [], [], []
        for block in page.get_text('rawdict')['blocks']:
            for line in block.get('lines', []):
                for span in line['spans']:
                    for ch in span['chars']:
                        x, y = ch['origin']
                        if 'Opus' in span['font'] and ord(ch['c']) in NOTEHEADS and span['size'] > 17:
                            heads.append([x, y, [], 'above', None])
                        elif span['font'] == 'Opus' and ord(ch['c']) in CLEFS:
                            clefs.append((x, y, CLEFS[ord(ch['c'])]))
                        elif 'Bold' in span['font'] and ch['c'] in '12345' and span['size'] < 9:
                            x0, y0, x1, y1 = ch['bbox']
                            digits.append(((x0 + x1) / 2, (y0 + y1) / 2, ch['c']))
        # staff lines: long horizontal lines; barlines: vertical lines as tall as a system
        hlines, vlines = [], []
        for drawing in page.get_drawings():
            for item in drawing['items']:
                if item[0] == 'l':
                    p, q = item[1], item[2]
                    if abs(p.y - q.y) < 0.5 and abs(p.x - q.x) > 200:
                        hlines.append(round((p.y + q.y) / 2, 1))
                    elif abs(p.x - q.x) < 0.5 and abs(p.y - q.y) > 30:
                        vlines.append((round(p.x, 1), min(p.y, q.y), max(p.y, q.y)))
                elif item[0] == 're':
                    r = item[1]
                    if r.height < 1.5 and r.width > 200:
                        hlines.append(round((r.y0 + r.y1) / 2, 1))
                    elif r.width < 3 and r.height > 30:
                        vlines.append((round((r.x0 + r.x1) / 2, 1), r.y0, r.y1))
        ys = sorted(set(hlines))
        staves = [ys[i:i + 5] for i in range(0, len(ys) - 4, 5)]
        if not staves:
            continue
        step = (staves[0][4] - staves[0][0]) / 8          # a step of the staff (a line or a space)
        systems = [(staves[i], staves[i + 1]) for i in range(0, len(staves) - 1, 2)]
        stats['systems'] += len(systems)
        for si, (up, low) in enumerate(systems):
            top, bottom = up[0], low[4]
            middle = (up[4] + low[0]) / 2
            bars = sorted({x for x, a, b in vlines if a <= top + 1 and b >= bottom - 1})
            bars = [x for k, x in enumerate(bars) if k == 0 or x - bars[k - 1] > 8]   # (double barlines)
            lo = (systems[si - 1][1][4] + top) / 2 if si else top - 60
            hi = (bottom + systems[si + 1][0][0]) / 2 if si + 1 < len(systems) else bottom + 60
            hs = [h for h in heads if lo <= h[1] < hi]
            ds = [d for d in digits if lo <= d[1] < hi]
            stats['noteheads'] += len(hs)
            # the step of each notehead, from the clef before it on its staff (a clef change in the
            # system is a smaller one)
            mine = [c for c in clefs if lo <= c[1] < hi]
            c_up, c_low = (up[0] + up[4]) / 2, (low[0] + low[4]) / 2
            for staff in (up, low):
                cs = sorted((cx, base) for cx, cy, base in mine
                            if (abs(cy - c_up) < abs(cy - c_low)) == (staff is up))
                for h in hs:
                    on_staff = (h[1] < middle) == (staff is up)
                    if not on_staff:
                        continue
                    before = [base for cx, base in cs if cx < h[0]]
                    if before:
                        h[4] = before[-1] + int(round((staff[4] - h[1]) / step))
            for d in ds:
                # the nearest notehead, mostly right above or below the digit
                near = [h for h in hs if abs(h[0] + 3 - d[0]) <= 9]
                if not near:
                    stats['lost'] += 1
                    continue
                side = 1 if d[1] < middle else 2
                same = [h for h in near if (1 if h[1] < middle else 2) == side] or near
                h = min(same, key=lambda h: (abs(h[0] + 3 - d[0]) > 4.5, abs(h[1] - d[1])))
                h[2].append((d[0], d[2]))
                h[3] = 'above' if d[1] < h[1] else 'below'
                stats['digits'] += 1
            # (a start-repeat barline after the clef and key: the space before it is no measure)
            left = bars[0] if bars else top
            if len(bars) > 2 and not [h for h in hs if bars[0] <= h[0] < bars[1]]:
                bars = bars[1:]
            for a, b in zip(bars, bars[1:]):
                box = [h[1] for h in hs] + [d[1] for d in ds] + [top - 4, bottom + 4]
                m = {1: [], 2: [], 'geo': dict(page=page.number, row=(page.number, si), x0=a, x1=b,
                                               top=top, bottom=bottom, left=left, right=bars[-1],
                                               rtop=min(box) - 8, rbottom=max(box) + 4, step=step,
                                               W=page.rect.width, H=page.rect.height)}
                for h in sorted(hs):
                    if a <= h[0] < b:
                        m[1 if h[1] < middle else 2].append(h)
                measures.append(m)
    if not stats['noteheads']:
        raise PdfScoreError('Ebben a PDF-ben nem találtam hangjegyfejet. Csak vektoros kotta-PDF '
                            'használható, amelynek kottafontja az Opus (Sibelius-kiadás).')
    return measures, stats


def score_step(note):
    """The step of a pitched note of the score (C0 = 0, one step per line or space)."""
    return int(note.findtext('pitch/octave')) * 7 + 'CDEFGAB'.index(note.findtext('pitch/step'))


def staff_notes(measure, staff):
    return [n for n in measure.findall('note')
            if n.find('pitch') is not None and n.findtext('staff') == str(staff)]


def signature(measure):
    """The notes and rests of a measure (to find the passages the score plays twice)."""
    return tuple((n.findtext('staff'), n.findtext('pitch/step'), n.findtext('pitch/octave'),
                  n.findtext('pitch/alter'), n.findtext('duration'), n.find('chord') is not None)
                 for n in measure.findall('note'))


def repeats_of(score_measures, pdf_count):
    """{measure index: the index of the same measure in the first pass} for the passages the score
    (the MIDI file) plays twice where the PDF has them once, with repeat signs: a passage of at least
    four measures followed by the same measures (but the first and the last one, and one in ten of
    the others). Only where the score has more measures than the PDF."""
    same = {}
    if len(score_measures) <= pdf_count + 2:
        return same
    sig = [signature(m) for m in score_measures]
    n = len(sig)
    a = 0
    while a < n:
        for length in range((n - a) // 2, 3, -1):
            # (the first and the last measure of the passes may differ: a note tied over into the
            #  passage, the end of the piece; in a long passage a few more, as an ornament played
            #  otherwise)
            differ = sum(x != y for x, y in zip(sig[a + 1:a + length - 1], sig[a + length + 1:a + 2 * length - 1]))
            if a + 2 * length - 1 <= n and differ <= (length - 2) // 10:
                for k in range(length):
                    if a + length + k < n:
                        same[a + length + k] = a + k
                a += 2 * length
                break
        else:
            a += 1
    return same


def common_series(a, b):
    """The longest series of equal items in the same order in a and b (None equals nothing):
    [(index in a, index in b), ...] (dynamic programming)."""
    rows, cols = len(a), len(b)
    table = [[0] * (cols + 1)]
    for i in range(rows):
        prev, cur, ai = table[-1], [0] * (cols + 1), a[i]
        for j in range(cols):
            if ai is not None and ai == b[j]:
                cur[j + 1] = prev[j] + 1
            else:
                cur[j + 1] = cur[j] if cur[j] >= prev[j + 1] else prev[j + 1]
        table.append(cur)
    out = []
    i, j = rows, cols
    while i > 0 and j > 0:
        if a[i - 1] is not None and a[i - 1] == b[j - 1] and table[i][j] == table[i - 1][j - 1] + 1:
            out.append((i - 1, j - 1))
            i -= 1
            j -= 1
        elif table[i][j - 1] >= table[i - 1][j]:
            j -= 1
        else:
            i -= 1
    return out[::-1]


def align(pdf_measures, score_measures, report):
    """The noteheads of the PDF matched with the notes of the score by their steps (lines and
    spaces), so a note more or less on either side (an ornament written out, a tied note drawn once,
    a note drawn on the other staff) leaves out only itself. First hand by hand over the whole piece,
    to find the PDF measure of each measure of the score; then measure by measure, where between
    two matched notes as many noteheads as notes left go together in order. A passage the
    score plays twice where the PDF has repeat signs gets the noteheads of the first pass; a PDF
    measure may hold two of the score (the MIDI file in double note values).
    Returns, for each measure of the score, [(notehead, note, staff), ...] and the index of the PDF
    measure it is in (None where none of its notes matched). Lines go into the report for the PDF
    measures whose fingered noteheads found no note."""
    same = repeats_of(score_measures, len(pdf_measures))
    first_pass = [j for j in range(len(score_measures)) if j not in same]

    def heads_of(k, st):
        return sorted(pdf_measures[k][st], key=lambda h: (round(h[0] / 3), h[4] if h[4] is not None else 0))

    # the whole piece: the PDF measure of each measure of the score (where most of its notes are)
    votes = {j: [] for j in first_pass}
    for st in (1, 2):
        heads = [(k, h) for k in range(len(pdf_measures)) for h in heads_of(k, st)]
        notes = [(j, n) for j in first_pass for n in staff_notes(score_measures[j], st)]
        for hi, ni in common_series([h[4] for k, h in heads], [score_step(n) for j, n in notes]):
            votes[notes[ni][0]].append(heads[hi][0])
    pdf_of = [None] * len(score_measures)
    for j, ks in votes.items():
        pdf_of[j] = max(set(ks), key=ks.count) if ks else None
    # measure by measure: the measures of the score in one PDF measure (one after the other) with
    # its noteheads
    pairs = [[] for _ in score_measures]
    groups = []
    for j in first_pass:
        if pdf_of[j] is None:
            continue
        if groups and groups[-1][0] == pdf_of[j] and groups[-1][1][-1] == j - 1:
            groups[-1][1].append(j)
        else:
            groups.append((pdf_of[j], [j]))
    used = set()
    for k, js in groups:
        for st in (1, 2):
            heads = heads_of(k, st)
            notes = [(j, n) for j in js for n in staff_notes(score_measures[j], st)]
            matched = common_series([h[4] for h in heads], [score_step(n) for j, n in notes])
            # between two matched notes, as many noteheads as notes left: these go together in
            # order too (a note spelled otherwise, as B sharp for C, or drawn an octave off)
            filled = []
            for (h0, n0), (h1, n1) in zip([(-1, -1)] + matched, matched + [(len(heads), len(notes))]):
                if h1 - h0 == n1 - n0:
                    filled += [(h0 + d, n0 + d) for d in range(1, h1 - h0)]
                if h1 < len(heads):
                    filled.append((h1, n1))
            for hi, ni in filled:
                if id(heads[hi]) in used:
                    continue
                used.add(id(heads[hi]))
                pairs[notes[ni][0]].append((heads[hi], notes[ni][1], st))
    for st in (1, 2):
        for k, m in enumerate(pdf_measures):
            fingers = [d for h in sorted(m[st]) if h[2] and id(h) not in used for x, d in sorted(h[2])]
            if fingers:
                report.append('  %d. ütem (PDF), %s kéz: nem találtam a kottában a hangját, az ujjrend '
                              'kimaradt (%s)' % (k + 1, 'jobb' if st == 1 else 'bal', ' '.join(fingers)))
    # the second pass of a repeated passage: the noteheads of the first pass, note by note (a
    # measure played otherwise: matched again with the PDF measure)
    for j, first in sorted(same.items()):
        pdf_of[j] = pdf_of[first]
        by = {id(n): h for h, n, st in pairs[first]}
        for st in (1, 2):
            n0s, ns = staff_notes(score_measures[first], st), staff_notes(score_measures[j], st)
            if [score_step(n) for n in n0s] == [score_step(n) for n in ns]:
                pairs[j] += [(by[id(n0)], n, st) for n0, n in zip(n0s, ns) if id(n0) in by]
            elif pdf_of[j] is not None:
                heads = heads_of(pdf_of[j], st)
                pairs[j] += [(heads[hi], ns[ni], st) for hi, ni in
                             common_series([h[4] for h in heads], [score_step(n) for n in ns])]
    return pairs, pdf_of


def score_header(path):
    """The XML declaration and doctype of a MusicXML file (kept when the file is written again)."""
    with open(path, encoding='utf-8') as f:
        return f.read().split('<score-partwise', 1)[0]
