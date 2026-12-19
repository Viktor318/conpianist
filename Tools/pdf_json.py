# -*- coding: utf-8 -*-
"""The bar-following data (JSON) of a vector piano score PDF, as the Yamaha scores have it.

ConPianist follows the playback on a PDF score with the JSON file of the same name beside it: for
each measure its page and rectangle and the places of its beats, the rectangles of the systems and
the playback order. This script makes that file from the PDF and from the MusicXML score of the
piece: the measures from the barlines and staff lines of the PDF (read with pdf_vektor.py), the
beats from the noteheads matched with the notes of the score - a beat is at the notehead of the note
that starts on it; where no note starts on it (a rest, a held note), it is placed between the
neighbouring noteheads in proportion to the time.

The empty measures at the beginning of the MIDI file beside the PDF: the first one (the setup
measure) is left out by the piano and by ConPianist, the others are played - they go into the JSON
as measures not in the score, as in the Yamaha files. The playback order is straight (no repeats).

Usage: see USAGE (Python 3 with the pymupdf package; pdf_vektor.py and midi2musicxml.py beside it).
"""
import json
import os
import sys
import xml.etree.ElementTree as ET

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))   # (the helpers are beside it)
try:
    import pdf_vektor
except ImportError as err:
    if err.name == 'pdf_vektor':
        sys.exit('A pdf_vektor.py nincs a pdf_json.py mellett (a repó Tools mappájában van).')
    raise

USAGE = '''Ütemkövetési adatok (JSON) készítése egy kotta-PDF-hez a ConPianist számára.

Használat:
  python pdf_json.py "kotta.pdf" "kotta.musicxml" ["dal.mid"]

A JSON a PDF mellé kerül, azonos néven. A MIDI-fájl nélkül a PDF melletti, azonos nevű .mid
fájlt keresi; abból számolja ki az üres kezdő ütemeket.
Csak vektoros PDF-fel működik, amelynek kottafontja az Opus (Sibelius-kiadás).'''


def onsets(measure, divisions):
    """{id(note): onset in quarters} of the pitched notes of a measure of the score; and the
    divisions (they may change in the measure)."""
    d = measure.find('attributes/divisions')
    if d is not None:
        divisions = int(d.text)
    pos = last = 0
    out = {}
    for e in measure:
        if e.tag == 'backup':
            pos -= int(e.findtext('duration'))
        elif e.tag == 'forward':
            pos += int(e.findtext('duration'))
        elif e.tag == 'note':
            dur = int(e.findtext('duration') or 0)
            start = last if e.find('chord') is not None else pos
            if e.find('pitch') is not None:
                out[id(e)] = start / divisions
            if e.find('chord') is None:
                last = pos
                pos += dur
    return out, divisions


def empty_lead_measures(midi):
    """The empty measures at the beginning of the MIDI file that are played (all but the setup
    measure); 0 without a file."""
    if not midi or not os.path.isfile(midi):
        return 0, False
    import midi2musicxml                                   # (its MIDI reader)
    song = midi2musicxml.Song(midi)
    measures = midi2musicxml.measures_of(song)
    if not song.notes:
        return 0, True
    first = min(n[0] for n in song.notes)
    empty = len([m for m in measures if m[0] + m[3] <= first])
    return max(0, empty - 1), True


def make(pdf, score, midi, out_path):
    pdf_measures, stats = pdf_vektor.read_pdf(pdf)
    measures = list(ET.parse(score).getroot().iter('measure'))
    report = []
    if len(pdf_measures) != len(measures):
        report.append('  Az ütemek száma eltér: a PDF-ben %d, a kottában %d.' % (len(pdf_measures), len(measures)))
    all_pairs = pdf_vektor.pairs_of(pdf_measures, measures, [])
    r4 = lambda v: round(v, 4)
    bars, rows, row_ids = [], [], {}
    num, den, divisions = 4, 4, 1
    for k, (m, mel) in enumerate(zip(pdf_measures, measures)):
        g = m['geo']
        t = mel.find('attributes/time')
        if t is not None:
            num, den = int(t.findtext('beats')), int(t.findtext('beat-type'))
        beat_len = 4 / den
        if g['row'] not in row_ids:
            row_ids[g['row']] = len(rows) + 1
            same = [x['geo'] for x in pdf_measures if x['geo']['row'] == g['row']]
            top, bottom = min(x['rtop'] for x in same), max(x['rbottom'] for x in same)
            rows.append(dict(h=r4((bottom - top) / g['H']), id=len(rows) + 1, page=g['page'] + 1,
                             w=r4((g['right'] - g['left']) / g['W']), x=r4(g['left'] / g['W']),
                             y=r4(top / g['H'])))
        on, divisions = onsets(mel, divisions)
        points = {}
        for h, n, st in all_pairs[k]:
            if id(n) in on:
                points[on[id(n)]] = min(points.get(on[id(n)], 1e9), h[0])
        points = sorted(points.items())
        xs = []
        for b in range(num):
            t0 = b * beat_len
            exact = [x for tt, x in points if abs(tt - t0) < 1e-6]
            if exact:
                x = exact[0]
            elif len(points) >= 2:
                before = [p for p in points if p[0] < t0]
                after = [p for p in points if p[0] > t0]
                if before and after:
                    (ta, xa), (tb, xb) = before[-1], after[0]
                else:
                    (ta, xa), (tb, xb) = (after[0], after[1]) if after else (before[-2], before[-1])
                x = xa + (xb - xa) * (t0 - ta) / (tb - ta)
            elif len(points) == 1 and t0 > points[0][0]:
                # one note (a held chord): the other beats evenly up to the barline
                ta, xa = points[0]
                x = xa + (g['x1'] - 4 - xa) * (t0 - ta) / (num * beat_len - ta)
            else:
                x = g['x0'] + (g['x1'] - g['x0']) * (b + 0.15) / num
                report.append('  %s. ütem: nem találtam hozzá hangot, a %d. ütemrész helye becsült.'
                              % (mel.get('number'), b + 1))
            xs.append(x - 1.5)
        lo = g['x0'] + 3
        for b in range(num):                              # inside the measure and in order
            xs[b] = max(xs[b], lo)
            lo = xs[b] + 4
        end = g['x1'] - 4
        beats = [dict(isInScore=True, w=r4(((xs[b + 1] if b + 1 < num else end) - xs[b]) / g['W']),
                      x=r4(xs[b] / g['W'])) for b in range(num)]
        bars.append(dict(beats=beats, h=r4((g['bottom'] - g['top']) / g['H']), id=0,
                         len=float(num * beat_len), page=g['page'] + 1, row=row_ids[g['row']],
                         timeSignatureBottom=den, timeSignatureTop=num,
                         w=r4((g['x1'] - g['x0']) / g['W']), x=r4(g['x0'] / g['W']),
                         y=r4(g['top'] / g['H'])))
    lead, found = empty_lead_measures(midi)
    if not found:
        report.append('  Nem találtam a MIDI-fájlt, üres kezdő ütem nélkül készült.')
    first = bars[0]
    for _ in range(lead):                                 # (as in the Yamaha files)
        bars.insert(0, dict(beats=[dict(isInScore=False, w=0.0, x=first['beats'][0]['x'])
                                   for b in first['beats']],
                            h=first['h'], id=0, len=first['len'], page=first['page'], row=first['row'],
                            timeSignatureBottom=first['timeSignatureBottom'],
                            timeSignatureTop=first['timeSignatureTop'], w=0.0, x=first['x'], y=first['y']))
    for i, b in enumerate(bars):
        b['id'] = i + 1
    data = dict(auftakt=0.0, bars=bars, rows=rows, seqs=[[i] for i in range(len(bars))], version='1.1.0')
    with open(out_path, 'w', encoding='utf-8') as f:
        f.write(json.dumps(data))
    return len(bars), len(rows), lead, report


def main(args):
    if not args or args[0] in ('-h', '--help', '/?') or len(args) < 2:
        print(USAGE)
        return 0 if args and args[0] in ('-h', '--help', '/?') else 1
    pdf, score = args[0], args[1]
    for path in (pdf, score):
        if not os.path.isfile(path):
            print('Nincs ilyen fájl: %s' % path)
            return 1
    if len(args) > 2:
        midi = args[2]
    else:
        base = os.path.splitext(pdf)[0]
        midi = next((base + e for e in ('.mid', '.MID', '.midi', '.MIDI') if os.path.isfile(base + e)), None)
    out_path = os.path.splitext(pdf)[0] + '.json'
    try:
        bars, rows, lead, report = make(pdf, score, midi, out_path)
    except pdf_vektor.PdfScoreError as err:
        print(err)
        return 1
    print('%s: %d ütem (ebből %d üres kezdő ütem), %d kottasor.' % (
        os.path.basename(out_path), bars, lead, rows))
    if report:
        print('\n'.join(report))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
