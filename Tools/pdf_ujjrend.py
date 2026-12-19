# -*- coding: utf-8 -*-
"""Fingerings from a vector piano score PDF into the MusicXML score of the same piece.

The PDF is read with pdf_vektor.py: each fingering digit belongs to the nearest notehead, and the
noteheads are matched with the notes of the score hand by hand over the whole piece, by their steps
(lines and spaces) in the same order, so a note more or less on either side leaves out only itself;
a passage the score (the MIDI file) plays twice gets the fingerings in both passes. A fingering goes
onto its note as <technical><fingering> on the side the PDF has it (above or below); the fingers of
one note (e.g. of an ornament, "3 2") as separate elements, from left to right. Fingerings already
in the score are replaced. The report lists the fingerings whose note was not found.

Usage: see USAGE (Python 3 with the pymupdf package; pdf_vektor.py beside it).
"""
import os
import sys
import xml.etree.ElementTree as ET

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))   # (pdf_vektor.py is beside it)
try:
    import pdf_vektor
except ImportError as err:
    if err.name == 'pdf_vektor':
        sys.exit('A pdf_vektor.py nincs a pdf_ujjrend.py mellett (a repó Tools mappájában van).')
    raise

USAGE = '''Ujjrend átvezetése a kotta-PDF-ből a MusicXML-kottába.

Használat:
  python pdf_ujjrend.py "kotta.pdf" "kotta.musicxml" ["kimenet.musicxml"]

A kimenet nélkül az ujjrend a megadott kottába kerül (a benne lévő ujjrendek helyére).
Csak vektoros PDF-fel működik, amelynek kottafontja az Opus (Sibelius-kiadás).'''


def transfer(pdf, score, out_path):
    """Writes the score with the fingerings of the PDF; returns (fingerings of the PDF placed, number
    written - more where a passage is played twice -, fingerings of the PDF, report lines)."""
    pdf_measures, stats = pdf_vektor.read_pdf(pdf)
    header = pdf_vektor.score_header(score)
    root = ET.parse(score).getroot()
    measures = list(root.iter('measure'))
    report = []
    if stats['lost']:
        report.append('  %d ujjrendszám mellett nem találtam hangot.' % stats['lost'])

    # the fingerings already in the score go
    for note in root.iter('note'):
        nots = note.find('notations')
        tech = nots.find('technical') if nots is not None else None
        if tech is None:
            continue
        for f in tech.findall('fingering'):
            tech.remove(f)
        if not len(tech):
            nots.remove(tech)
        if not len(nots):
            note.remove(nots)

    written = 0
    placed = set()                                        # (the noteheads whose fingering went in)
    all_pairs, occ_of, order, extra = pdf_vektor.align(pdf_measures, measures, report)
    for pairs in all_pairs:
        for head, note, staff in pairs:
            if not head[2]:
                continue
            placed.add(id(head))
            nots = note.find('notations')
            if nots is None:
                nots = ET.SubElement(note, 'notations')
            tech = nots.find('technical')
            if tech is None:
                tech = ET.SubElement(nots, 'technical')
            for x, digit in sorted(head[2]):
                f = ET.SubElement(tech, 'fingering', {'placement': head[3]})
                f.text = digit
                written += 1
    with open(out_path, 'w', encoding='utf-8') as f:
        f.write(header + ET.tostring(root, encoding='unicode'))
    fingers = {id(h): len(h[2]) for m in pdf_measures for st in (1, 2) for h in m[st]}
    return sum(fingers[i] for i in placed), written, stats['digits'] + stats['lost'], report


def main(args):
    if not args or args[0] in ('-h', '--help', '/?') or len(args) < 2:
        print(USAGE)
        return 0 if args and args[0] in ('-h', '--help', '/?') else 1
    pdf, score = args[0], args[1]
    out_path = args[2] if len(args) > 2 else score
    for path in (pdf, score):
        if not os.path.isfile(path):
            print('Nincs ilyen fájl: %s' % path)
            return 1
    try:
        placed, written, total, report = transfer(pdf, score, out_path)
    except pdf_vektor.PdfScoreError as err:
        print(err)
        return 1
    print('%s: %d ujjrend a PDF-ben, %d került a kottába%s.' % (
        os.path.basename(out_path), total, placed,
        ' (az ismétlésben is: összesen %d)' % written if written > placed else ''))
    if report:
        print('\n'.join(report))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
