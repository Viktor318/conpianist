# -*- coding: utf-8 -*-
"""Reading a vector piano score PDF, for pdf_ujjrend.py and pdf_json.py.

Works with PDFs whose music font is Opus (the Sibelius editions, e.g. the Piano Street scores of
the 50 Greats for the Piano): the noteheads are characters of that font, the fingerings small bold
digits, the staff lines and barlines drawn lines. Two staves per system (piano).

read_pdf() gives, measure by measure, the noteheads of the two staves (with the fingerings that
belong to them) and the place of the measure on its page. pairs_of() matches the noteheads of each
measure with the notes of the same measure of a MusicXML score of the piece (as midi2musicxml.py
makes it: one part, staff 1 = right hand, staff 2 = left hand): the n-th notehead of a staff is the
n-th note of that staff. Where the two differ by one note (a tied note drawn only once, a note of an
ornament), the note that fits worst into the line of the melody is left out; a note drawn near the
other staff changes staves when the two staves together have as many notes as the score.

Python 3 with the pymupdf package (pip install pymupdf).
"""
import collections

try:
    import pymupdf
except ImportError:
    raise SystemExit('Hiányzik a pymupdf csomag. Telepítés:  pip install pymupdf')

# the noteheads of the Opus font (filled, half, whole)
NOTEHEADS = {0xf0cf, 0xf0fa, 0xf077}


class PdfScoreError(Exception):
    """The PDF is not a vector score this reader knows."""


def read_pdf(path):
    """([measure, ...], statistics). A measure: {1: [notehead, ...], 2: [...], 'geo': {...}};
    a notehead: [x, y, [(x, digit), ...], 'above' | 'below'] (the fingerings and their side)."""
    doc = pymupdf.open(path)
    measures = []
    stats = collections.Counter()
    for page in doc:
        heads, digits = [], []
        for block in page.get_text('rawdict')['blocks']:
            for line in block.get('lines', []):
                for span in line['spans']:
                    for ch in span['chars']:
                        x, y = ch['origin']
                        if 'Opus' in span['font'] and ord(ch['c']) in NOTEHEADS and span['size'] > 17:
                            heads.append([x, y, [], 'above'])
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
            for a, b in zip(bars, bars[1:]):
                box = [h[1] for h in hs] + [d[1] for d in ds] + [top - 4, bottom + 4]
                m = {1: [], 2: [], 'geo': dict(page=page.number, row=(page.number, si), x0=a, x1=b,
                                               top=top, bottom=bottom, left=bars[0], right=bars[-1],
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


def pairs_of(pdf_measures, score_measures, report):
    """For each measure: [(notehead, note of the score, staff), ...] where the two match. Where a
    staff of a measure does not match, a line goes into the report (if it has fingerings)."""
    out = []
    for m, mel in zip(pdf_measures, score_measures):
        count = {st: len(staff_notes(mel, st)) for st in (1, 2)}
        # a note drawn near the other staff: the notes nearest to the other staff change sides
        if len(m[1]) + len(m[2]) == count[1] + count[2] and len(m[1]) != count[1]:
            while len(m[1]) > count[1]:
                h = max(m[1], key=lambda h: h[1])
                m[1].remove(h)
                m[2].append(h)
            while len(m[2]) > count[2]:
                h = min(m[2], key=lambda h: h[1])
                m[2].remove(h)
                m[1].append(h)
            m[1].sort()
            m[2].sort()
        pairs = []
        out.append(pairs)
        step = m['geo']['step']
        for st in (1, 2):
            notes = staff_notes(mel, st)
            heads = m[st]
            if abs(len(notes) - len(heads)) == 1 and min(len(notes), len(heads)) >= 3:
                # one note more on one side: the one is left out with which the line of the melody
                # fits best (the same steps up and down in the PDF and in the score)
                def fit(hs, ns):
                    a = [round(h[1] / step) for h in hs]
                    b = [score_step(n) for n in ns]
                    return sum((a[i + 1] - a[i]) == -(b[i + 1] - b[i]) for i in range(len(a) - 1))
                longer_heads = len(heads) > len(notes)
                seq = heads if longer_heads else notes
                best = None
                for i in range(len(seq)):
                    cut = seq[:i] + seq[i + 1:]
                    score = fit(cut, notes) if longer_heads else fit(heads, cut)
                    if best is None or score > best[0]:
                        best = (score, cut)
                if best[0] >= len(best[1]) - 2:
                    if longer_heads:
                        heads = best[1]
                    else:
                        notes = best[1]
            if len(notes) != len(heads):
                fingers = ' '.join(d for h in heads for x, d in sorted(h[2]))
                if fingers:
                    report.append('  %s. ütem, %s kéz: a PDF-ben %d hang, a kottában %d – az ujjrend '
                                  'kimaradt (%s)' % (mel.get('number'), 'jobb' if st == 1 else 'bal',
                                                     len(heads), len(notes), fingers))
                continue
            pairs.extend((h, n, st) for h, n in zip(heads, notes))
    return out


def score_header(path):
    """The XML declaration and doctype of a MusicXML file (kept when the file is written again)."""
    with open(path, encoding='utf-8') as f:
        return f.read().split('<score-partwise', 1)[0]
