# -*- coding: utf-8 -*-
"""The bar-following data (JSON) of a vector piano score PDF, as the Yamaha scores have it.

ConPianist follows the playback on a PDF score with the JSON file of the same name beside it: for
each measure its page and rectangle and the places of its beats, the rectangles of the systems and
the playback order. This script makes that file from the PDF and from the MusicXML score of the
piece: the measures from the barlines and staff lines of the PDF (read with pdf_vektor.py), the
beats from the noteheads matched with the notes of the score - a beat is at the notehead of the note
that starts on it; where no note starts on it (a rest, a held note), it is placed between the
neighbouring noteheads in proportion to the time.

The measures of the score are those of the MIDI file. Where it plays a passage twice that the PDF
has once with repeat signs, the playback order goes back to the same measures of the PDF, as in the
Yamaha files; where a PDF measure holds two measures of the score (a MIDI file in double note
values), each of them is a part of the PDF measure, up to the first note of the next.

The empty measures at the beginning of the MIDI file beside the PDF: the first one (the setup
measure) is left out by the piano and by ConPianist, the others are played - they go into the JSON
as measures not in the score, as in the Yamaha files.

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


def beat_xs(points, num, beat_len, x0, x1, number, report):
    """The places of the beats of a measure between x0 and x1, from [(onset, x), ...] of its notes."""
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
            x = xa + (x1 - 4 - xa) * (t0 - ta) / (num * beat_len - ta)
        else:
            x = x0 + (x1 - x0) * (b + 0.15) / num
            report.append('  %s. ütem: nem találtam hozzá hangot, a %d. ütemrész helye becsült.'
                          % (number, b + 1))
        xs.append(x - 1.5)
    lo = x0 + 3
    for b in range(num):                                  # inside the measure and in order
        xs[b] = max(xs[b], lo)
        lo = xs[b] + 4
    return xs


def make(pdf, score, midi, out_path):
    pdf_measures, stats = pdf_vektor.read_pdf(pdf)
    measures = list(ET.parse(score).getroot().iter('measure'))
    report = []
    all_pairs, pdf_of = pdf_vektor.align(pdf_measures, measures, [])
    # the PDF measure of each measure of the score: where its notes are; a measure with no note
    # found goes after the one before it
    for j in range(len(pdf_of)):
        if pdf_of[j] is None:
            prev = pdf_of[j - 1] if j else -1
            nxt = next((k for k in pdf_of[j + 1:] if k is not None), len(pdf_measures))
            pdf_of[j] = min(prev + 1, max(nxt - 1, prev), len(pdf_measures) - 1)
            report.append('  %s. ütem: nem találtam a hangjait a PDF-ben, a helye: a PDF %d. üteme.'
                          % (measures[j].get('number'), pdf_of[j] + 1))
    # where a PDF measure holds several measures of the score one after the other (the MIDI file in
    # double note values), each gets its part of it; a passage played twice uses the same bars
    run = [1] * len(pdf_of)
    part = [0] * len(pdf_of)
    for j in range(1, len(pdf_of)):
        if pdf_of[j] == pdf_of[j - 1]:
            part[j] = part[j - 1] + 1
    for j in range(len(pdf_of) - 1, -1, -1):
        run[j] = part[j] + 1 if j + 1 == len(pdf_of) or part[j + 1] == 0 else run[j + 1]
    r4 = lambda v: round(v, 4)
    bars, rows, row_ids, bar_of = [], [], {}, {}
    num, den, divisions = 4, 4, 1
    order = []
    for j, mel in enumerate(measures):
        t = mel.find('attributes/time')
        if t is not None:
            num, den = int(t.findtext('beats')), int(t.findtext('beat-type'))
        on, divisions = onsets(mel, divisions)
        key = (pdf_of[j], part[j], run[j])
        order.append(key)
        if key in bar_of:
            continue
        k = pdf_of[j]
        g = pdf_measures[k]['geo']
        if g['row'] not in row_ids:
            row_ids[g['row']] = len(rows) + 1
            same = [x['geo'] for x in pdf_measures if x['geo']['row'] == g['row']]
            top, bottom = min(x['rtop'] for x in same), max(x['rbottom'] for x in same)
            rows.append(dict(h=r4((bottom - top) / g['H']), id=len(rows) + 1, page=g['page'] + 1,
                             w=r4((g['right'] - g['left']) / g['W']), x=r4(g['left'] / g['W']),
                             y=r4(top / g['H'])))
        points = {}
        for h, n, st in all_pairs[j]:
            if id(n) in on:
                points[on[id(n)]] = min(points.get(on[id(n)], 1e9), h[0])
        points = sorted(points.items())
        # the part of the PDF measure: from its first note (the first part from the barline) to the
        # first note of the next part
        x0, x1 = g['x0'], g['x1']
        if run[j] > 1:
            starts = []
            for jj in range(j - part[j], j - part[j] + run[j]):
                xs_ = [h[0] for h, n, st in all_pairs[jj]]
                starts.append(min(xs_) - 3 if xs_ else None)
            w = (g['x1'] - g['x0']) / run[j]
            edges = [g['x0']] + [starts[p] if starts[p] is not None else g['x0'] + p * w
                                 for p in range(1, run[j])] + [g['x1']]
            x0, x1 = edges[part[j]], edges[part[j] + 1]
        xs = beat_xs(points, num, 4 / den, x0, x1, mel.get('number'), report)
        end = x1 - 4
        beats = [dict(isInScore=True, w=r4(((xs[b + 1] if b + 1 < num else end) - xs[b]) / g['W']),
                      x=r4(xs[b] / g['W'])) for b in range(num)]
        bar_of[key] = dict(beats=beats, h=r4((g['bottom'] - g['top']) / g['H']), id=0,
                           len=float(num * 4 / den), page=g['page'] + 1, row=row_ids[g['row']],
                           timeSignatureBottom=den, timeSignatureTop=num,
                           w=r4((x1 - x0) / g['W']), x=r4(x0 / g['W']), y=r4(g['top'] / g['H']))
    keys = sorted(bar_of)                                 # (the bars in the order of the PDF)
    bars = [bar_of[key] for key in keys]
    seqs = [keys.index(key) for key in order]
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
    seqs = list(range(lead)) + [i + lead for i in seqs]
    for i, b in enumerate(bars):
        b['id'] = i + 1
    data = dict(auftakt=0.0, bars=bars, rows=rows, seqs=[[i] for i in seqs], version='1.1.0')
    with open(out_path, 'w', encoding='utf-8') as f:
        f.write(json.dumps(data))
    return len(bars), len(seqs), len(rows), lead, report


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
        bars, played, rows, lead, report = make(pdf, score, midi, out_path)
    except pdf_vektor.PdfScoreError as err:
        print(err)
        return 1
    print('%s: %d ütem (ebből %d üres kezdő ütem), %d kottasor%s.' % (
        os.path.basename(out_path), bars, lead, rows,
        ', ismétlésekkel %d ütem a lejátszásban' % played if played != bars else ''))
    if report:
        print('\n'.join(report))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
