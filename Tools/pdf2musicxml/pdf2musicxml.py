#!/usr/bin/env python3
"""pdf2musicxml - converts vector piano score PDFs (exported from a notation program or Illustrator) to MusicXML.

The Hungarian usage text shown by --help is in USAGE.
"""

USAGE = """pdf2musicxml - vektoros (kottaszerkesztobol / Illustratorbol exportalt) zongorakotta PDF -> MusicXML.

Hasznalat:
    python pdf2musicxml.py kotta.pdf                 -> kotta.musicxml + kotta.report.txt
    python pdf2musicxml.py *.pdf -o kimenet_mappa
    python pdf2musicxml.py kotta.pdf --title "Cim" --composer "Szerzo" --tempo "Allegretto" --bpm 104

Fuggoseg: pip install pymupdf
Opcionalis: Tesseract OCR (a cim, szerzo es tempo kiolvasasahoz; nelkule a fajlnevbol veszi a cimet).
"""
import argparse
import copy
import glob
import json
import math
import os
import re
import shutil
import subprocess
import sys
import tempfile
import unicodedata
from fractions import Fraction as F

import pymupdf

from p2m import musicxml, compare
from p2m.midi import Midi
from p2m.musicxml import _jump_sound
from p2m.recognize import analyse_page, solve_measure


FULL_WORDS = {'dolce', 'legato', 'leggiero', 'cantabile', 'espressivo', 'sostenuto', 'tempo', 'fine', 'tranquillo',
              'grazioso', 'animato', 'agitato', 'marcato', 'staccato', 'simile', 'sempre', 'subito', 'morendo',
              'crescendo', 'diminuendo', 'ritardando', 'rallentando', 'accelerando', 'calando', 'smorzando'}


DYN_BEFORE_WORD = re.compile(r'(ppp|pp|p|mp|mf|fff|ff|f|sfz|sf|fz)\s?(?=(?:dim|cresc|decresc|rit|rall|dolce|legato|leggiero|espress|sempre)\b)')


def ocr(page, rect, psm=7):
    exe = shutil.which('tesseract') or next((p for p in (
        r'C:\Program Files\Tesseract-OCR\tesseract.exe',
        r'C:\Program Files (x86)\Tesseract-OCR\tesseract.exe') if os.path.exists(p)), None)
    if not exe:
        return None
    with tempfile.TemporaryDirectory() as td:
        png = os.path.join(td, 'a.png')
        page.get_pixmap(clip=rect + (-6, -4, 6, 4), dpi=400).save(png)
        try:
            r = subprocess.run([exe, png, 'stdout', '--psm', str(psm), '-l', 'eng'],
                               capture_output=True, text=True, encoding='utf-8', timeout=60)
            return r.stdout.strip()
        except Exception:
            return None


def text_lines(shapes, y_from, y_to):
    """Filled shapes in the given band, grouped into lines -> bounding rectangles."""
    items = sorted([s for s in shapes if s.kind != 's' and y_from <= s.cy <= y_to and s.h < 40], key=lambda s: s.y0)
    lines = []
    for s in items:
        if lines and s.y0 < lines[-1].y1 - 1:
            lines[-1] |= pymupdf.Rect(s.x0, s.y0, s.x1, s.y1)
        else:
            lines.append(pymupdf.Rect(s.x0, s.y0, s.x1, s.y1))
    return [r for r in lines if r.width > 15]


def title_from_name(name):
    """'Classic09 Polonaise op.53 Héroïque' -> 'Polonaise op.53 Héroïque'"""
    name = re.sub(r'^[0-9a-f]{8}-', '', name)
    name = re.sub(r'^[A-Za-z]+\d+[\s_]+', '', name)
    return unicodedata.normalize('NFC', name).strip()


def find_midi(pdf, where, exts=('.mid', '.midi')):
    """The MIDI file of the PDF: the given file, or the one with the most similar name in the folder."""
    if os.path.isfile(where):
        return where
    def norm(s):
        # comparison independent of accents, spaces and punctuation (Héroïque = Heroique = start of H_ro_que), NFC and NFD alike
        s = re.sub(r'^[0-9a-f]{8}-', '', os.path.splitext(os.path.basename(s))[0])
        s = ''.join(c for c in unicodedata.normalize('NFKD', s) if not unicodedata.combining(c))
        return re.sub(r'[^a-z0-9]', '', s.lower())
    a = norm(pdf)
    best = None
    for f in [f for e in exts for f in glob.glob(os.path.join(where, '*' + e))]:
        b = norm(f)
        n = 0
        while n < min(len(a), len(b)) and a[n] == b[n]: n += 1
        if best is None or n > best[0]: best = (n, f)
    return best[1] if best and best[0] >= 6 else None


def write_trimmed_midi(mid, md, measures, out_dir):
    """Cuts as many WHOLE measures from the start of the MIDI file as it starts later than the score.
    With a pickup the partial rest of the pickup measure stays (the first MIDI measure is whole).
    Barlines are counted by the time signature changes of the MIDI file (e.g. a 4/4 lead-in, then 3/4)."""
    from p2m.miditrim import trim
    L = ["", "=== MIDI vagas ==="]
    guide = [n for n in md.notes if n.chan in (14, 15)] or md.notes
    ts = sorted((t, a, b) for t, a, b in md.timesigs) or [(0, 4, 4)]
    if ts[0][0] > 0: ts.insert(0, (0, 4, 4))

    def bar_starts(limit):
        out, t, k = [], 0, 0
        while t <= limit:
            while k + 1 < len(ts) and ts[k + 1][0] <= t: k += 1
            out.append(t)
            t += md.ppq * 4 * ts[k][1] // ts[k][2]
        return out
    m0 = measures[0]
    ons = [e.onset for _, _, evs in m0.voices for e in evs if e.heads]
    out = os.path.join(out_dir, os.path.basename(mid))
    os.makedirs(out_dir, exist_ok=True)
    cut = 0
    if ons:
        offset = min(n.start for n in guide) - int(min(ons) * md.ppq)     # start of measure 1 of the score in the MIDI file
        if getattr(m0, 'implicit', False):
            bs = bar_starts(offset + 1)
            prev = max(b for b in bs if b <= offset)
            nxt = next((b for b in bar_starts(offset + 100000) if b > offset), offset)
            if offset in bs:
                # the pickup starts at a barline in the MIDI file too: the partial rest is in the preceding measure
                L.append(f"  felutes: {float(m0.length):g} negyed")
            else:
                L.append(f"  felutes: {float(m0.length):g} negyed, elotte {(nxt - offset - int(m0.length * md.ppq) + (offset - prev)) / md.ppq:g} negyed szunet marad")
            offset = prev
        bs = bar_starts(offset)
        if offset not in bs:
            L.append(f"  ! a kotta kezdete nem esik MIDI-utemvonalra (eltolas {offset} tick) - nem vagtam")
        else:
            cut = offset
    if any(n.start < cut for n in md.notes):
        L.append(f"  ! hang szol a levagando reszben - nem vagtam")
        cut = 0
    if cut:
        nbars = bar_starts(cut).index(cut)
        msg = trim(mid, out, cut_ticks=cut)
        L.append(f"  {nbars} ures utem levagva ({cut} tick); SysEx es minden mas uzenet megmaradt")
        if 'utemmutato elhagyva' in msg:
            L.append("  a levagott elouetem sajat utemmutatoja elmaradt (a 0. idoponton a darab utemmutatoja ervenyes)")
    else:
        shutil.copyfile(mid, out)
        L.append("  nincs plusz utem, a MIDI valtozatlan")
    return L


def join_wedges(measures):
    """A hairpin broken at the end of a system is drawn in two pieces, and the lines of one piece do not meet
    (crescendo: the second piece, diminuendo: the first one). The two pieces become one hairpin."""
    drop = []
    # (the hairpins between the staves and the ones below the lower staff separately: see the lane in d[1])
    for lane in (0, 1):
        _join_wedges_lane([(i, d) for i, m in enumerate(measures) for d in sorted(m.directions, key=lambda d: d[0])
                           if d[2] == 'wedge' and d[1] == lane], drop)
    for i, d in drop:
        if d in measures[i].directions: measures[i].directions.remove(d)


def _join_wedges_lane(seq, drop):
    for k, (i, d) in enumerate(seq):
        if len(d) < 5 or d[3] == 'stop':
            continue
        if d[3] == 'crescendo' and k >= 2 and seq[k - 1][1][3] == 'stop' and seq[k - 2][1][3] == 'crescendo' and i - seq[k - 1][0] <= 1:
            drop += [seq[k - 1], seq[k]]
        elif (d[3] == 'diminuendo' and k + 2 < len(seq) and seq[k + 1][1][3] == 'stop' and seq[k + 2][1][3] == 'diminuendo'
              and seq[k + 2][0] - seq[k + 1][0] <= 1):
            drop += [seq[k + 1], seq[k + 2]]


def link_curves(systems, measures):
    """Curves: tie (same note) or slur; joining the ones that cross a system break (within one part)."""
    order, voice_of = {}, {}
    for i, m in enumerate(measures):
        for st, vn, evs in m.voices:
            for e in evs: order[id(e)] = (i, e.onset); voice_of[id(e)] = (st, vn)
    # the order in which the notes are written to the file: measure, voice, onset
    forder = {id(e): (i, k, e.onset) for i, m in enumerate(measures) for k, (_, _, evs) in enumerate(m.voices) for e in evs}

    def notes_between(ea, eb):
        # notes of the same voice between the two ends: then the curve is a slur, not a tie
        if id(ea) not in order or id(eb) not in order:
            return False
        oa, ob, va = order[id(ea)], order[id(eb)], voice_of[id(ea)]
        for i in range(oa[0], min(ob[0], len(measures) - 1) + 1):
            for st, vn, evs in measures[i].voices:
                if (st, vn) == va and any(e.heads and not e.grace and oa < order[id(e)] < ob for e in evs):
                    return True
        return False
    slurs, pending = [], []
    cur = {'sy': None, 'c': None}

    def prev_tail(b):
        i = systems.index(cur['sy']); c = cur['c']
        if i == 0 or not systems[i - 1].measures: return None
        if c['R'][0] - c['L'][0] > 2.5 * cur['sy'].sp or abs(c['y'] - b.g.cy) > 1.3 * cur['sy'].sp: return None
        for e in sorted(systems[i - 1].measures[-1].events, key=lambda e: -e.x):
            for h in e.heads:
                if h.staff == b.staff and h.pos == b.pos: return (h, e)
        return None
    def off_staff(h, y, sp):
        # height of a point above the staff of a head (from its top line, downwards)
        return y - (h.g.cy + (h.pos - 8) * sp / 2)

    def goes_on(c, sy):
        # (Sibelius) a long slur drawn from the first note of a line, while a slur of the same staff ran out of
        # the line before at the same height, with no other rest of it here: one slur over both lines (Valse
        # op.64-2 m90-98, m141-147)
        if not getattr(sy, 'opus', False) or c['a'] is None or c['b'] is c['a'] or c['R'][0] - c['L'][0] < 10 * sy.sp:
            return None
        # (between two notes of the same pitch: a tie - Invention 4 m21, 10 m23)
        if c['b'] is not None and (c['b'].staff, c['b'].pos) == (c['a'].staff, c['a'].pos):
            return None
        if c['ea'].x > min(e.x for m in sy.measures for e in m.events if e.heads) + 0.1 * sy.sp:
            return None
        here = off_staff(c['a'], c['L'][1], sy.sp)
        best = None
        for k, p in enumerate(pending):
            if p.get('age') != 1 or p['a'].staff != c['a'].staff or p['over'] != c['over'] or p['R'][0] - p['L'][0] < 10 * sy.sp:
                continue
            there = p['y_off'] if 'y_off' in p else off_staff(p['a'], p['R'][1], sy.sp)
            if any(q['a'] is None and q['b'] is not None and q['b'].staff == p['a'].staff and q['over'] == p['over'] and
                   (q['R'][0] - q['L'][0] > 4 * sy.sp or abs(off_staff(q['b'], q['L'][1], sy.sp) - there) < abs(here - there))
                   for q in sy.curves):
                continue
            if abs(here - there) < 2 * sy.sp and (best is None or abs(here - there) < best[0]):
                best = (abs(here - there), k)
        return best[1] if best else None
    for sy in systems:
        cur['sy'] = sy
        for c in sorted(getattr(sy, 'curves', []), key=lambda c: c['y']):
            cur['c'] = c
            if c['a'] is None and c['b'] is None:
                # a slur over the whole line: it is still open in the next one (Valse op.64-2 m76-82)
                before = [p for p in pending if p.get('age') == 1]
                if before:
                    p = max(before, key=lambda p: (p['over'] == c['over'], p['R'][0] - p['L'][0]))
                    p['age'] = 0
                    # (its last piece is this one now)
                    h = next((h for m in sy.measures for e in m.events for h in e.heads if h.staff == p['a'].staff), None)
                    if h is not None:
                        p.update(L=c['L'], R=c['R'], y_off=off_staff(h, c['R'][1], sy.sp))
                continue
            k = goes_on(c, sy) if pending else None
            if k is not None:
                p = pending.pop(k)
                if c['b'] is None:
                    pending.append(dict(c, a=p['a'], ea=p['ea'], age=0, L=p['L']))
                    continue
                c = dict(c, a=p['a'], ea=p['ea'], stitched=True)
            if c['a'] is None and c['b'] is not None:
                same = [k for k in range(len(pending)) if pending[k]['a'].staff == c['b'].staff and pending[k]['a'].pos == c['b'].pos]
                # (a slur just seen over the whole line is not the one that ends here)
                same.sort(key=lambda k: pending[k].get('y_off') is not None and pending[k].get('age') == 0)
                if same:
                    p = pending.pop(same[0]); c = dict(c, a=p['a'], ea=p['ea'], stitched=True)
                elif pending and not prev_tail(c['b']):
                    k = min(range(len(pending)), key=lambda k: abs(pending[k]['a'].staff - c['b'].staff))
                    p = pending.pop(k); c = dict(c, a=p['a'], ea=p['ea'], stitched=True)
                else:
                    t_ = prev_tail(c['b'])
                    if not t_:
                        continue
                    c = dict(c, a=t_[0], ea=t_[1], stitched=True)
            elif c['b'] is None:
                if c['a'] is not None: pending.append(c)
                continue
            a, b = c['a'], c['b']
            art = lambda e: e.staccato or e.tenuto or e.stacciss
            # (paired: a page stored as an image, the curve was matched to two heads of the same pitch at its height)
            # (Sibelius: a tie begins and ends nearer to the middle of the heads - Invention 1, m15-18)
            off = 0.05 if getattr(sy, 'opus', False) else 0.2
            edge = (c.get('stitched') or c.get('paired') or 'L' not in c or
                    (c['L'][0] - a.g.cx > off * a.g.w or c['R'][0] - b.g.cx < -off * b.g.w))
            if (a.staff == b.staff and a.pos == b.pos and c['ea'] is not c['eb'] and not art(c['ea']) and not art(c['eb']) and edge
                    and not notes_between(c['ea'], c['eb']) and not c['ea'].grace):     # from a grace note: a slur
                a.tie_start = True; b.tie_stop = True
                a.tie_over = c.get('over')      # the side of the tie in the PDF
            elif c['ea'] is not c['eb']:
                slurs.append((c['ea'], c['eb'], c.get('over')))
        pending = [p for p in pending if p.get('age', 0) < 1]
        for p in pending: p['age'] = 1
    slurs = [s for s in slurs if id(s[0]) in order and id(s[1]) in order and order[id(s[0])] < order[id(s[1])]]
    slurs.sort(key=lambda s: forder[id(s[0])])
    active = {}
    for a, b, over in slurs:
        # a number is free again only when its slur has ended earlier in the file (or on this very note): a slur
        # of the other staff that ends at the same time is written later, and its number must not be reused yet
        for num in [k for k, v in active.items() if forder[id(v)] < forder[id(a)] or v is a]:
            del active[num]
        num = next(k for k in range(1, 9) if k not in active)
        active[num] = b
        a.slur_start.append(num); b.slur_stop.append(num)
        if over is not None:
            a.slur_place[num] = 'above' if over else 'below'


def implied_triplets(m, L, with_rests=True):
    """Triplets written without their number (after the first ones, "simile"): if a voice of a staff (the notes
    with the stems in the same direction) is too long for the measure, and it fits exactly when some of its beamed
    groups of three, six or twelve equal notes are triplets, they are triplets. A triplet may also be a flagged
    note and a beamed pair after it, with the stems in two directions (Czerny100 99: the first note of each beat,
    a bass note or a melody note with its stem down, then two eighths beamed with their stems up).
    A staff read as one voice that does not fit this way is tried as two voices, if each of them fits (Classic28
    Impromptu op.90-2 m84: a dotted half note of the melody with its stem up, under it a quarter rest, a triplet
    and a quarter with their stems down - the two voices are not at the same place at the beginning); there the
    rests belong to the voices too."""

    def plan(evs):
        """(fits, groups to make triplets)"""
        total = sum((e.dur for e in evs), F(0))
        if total <= L:
            return True, []
        if not with_rests and any(e.rest for e in evs):
            return False, []        # (a rest read with a wrong length would make false triplets of its neighbours)
        groups = {}
        for e in evs:
            if e.heads and e.beam_ids and e.tuplet is None:
                groups.setdefault(max(e.beam_ids), []).append(e)
        cand = [g for g in groups.values() if len(g) in (3, 6, 12) and len({e.dur for e in g}) == 1]
        # a triplet with a rest: a rest and two notes beamed together, of the same length, one after the other
        # (the rest before, between or after the notes); the beam holds these two notes only
        taken = {id(e) for g in cand for e in g}
        seq = sorted(evs, key=lambda e: e.x)
        k = 0
        while k + 3 <= len(seq):
            u = seq[k:k + 3]
            notes = [e for e in u if e.heads]
            whole_beams = all(len(groups.get(max(e.beam_ids), [])) == sum(1 for o in notes if o.beam_ids and max(o.beam_ids) == max(e.beam_ids))
                              for e in notes if e.beam_ids)
            paired = len(notes) == 2 and all(e.beam_ids for e in notes) and max(notes[0].beam_ids) == max(notes[1].beam_ids)
            # a flagged note (no beam), then a pair beamed together (the beam holds these two notes only)
            flagged = (len(notes) == 3 and notes[0] is u[0] and not u[0].beam_ids and u[1].beam_ids and u[2].beam_ids and
                       max(u[1].beam_ids) == max(u[2].beam_ids) and len(groups.get(max(u[1].beam_ids), [])) == 2)
            if (len({e.dur for e in u}) == 1 and ((paired and with_rests) or flagged) and whole_beams and
                    all(e.tuplet is None and id(e) not in taken and not getattr(e, 'whole_measure', False) for e in u)):
                cand.append(u); k += 3
            else:
                k += 1
        cand.sort(key=lambda g: min(e.x for e in g))
        gain = [sum((e.dur for e in g), F(0)) / 3 for g in cand]
        if cand and sum(gain, F(0)) == total - L:
            return True, cand
        return False, []

    def apply(chosen):
        for g in chosen:
            g.sort(key=lambda e: e.x)
            for k in range(0, len(g), 3):
                for e in g[k:k + 3]:
                    e.dur = e.dur * F(2, 3); e.tuplet = (3, 2)
                g[k].tuplet_start = True; g[k + 2].tuplet_stop = True

    for st in (0, 1):
        allv = [e for e in m.events if e.staff == st and not e.grace and e.dur]
        ups = [e for e in allv if e.heads and e.stem == 'up']; downs = [e for e in allv if e.heads and e.stem == 'down']
        # stems up and down at the same place: two voices; one after the other: one voice (with its rests)
        # (heads of two voices on the same pitch stand side by side: one head width apart)
        two = any(abs(a.x - b.x) < 1.3 * a.heads[0].g.w for a in ups for b in downs) or \
            any(e.heads and e.stem is None for e in allv)

        def split():
            """The two voices, with the rests: a rest goes to the other voice than a note at its place (m84: the
            quarter rest under the half note of the melody); a rest alone at its place goes to the voice whose
            notes are nearer to it"""
            vu, vd = list(ups), list(downs)
            def near(r, vs):
                return any(abs(r.x - a.x) < 1.3 * a.heads[0].g.w for a in vs)
            def mean_y(vs):
                ys = [h.g.cy for a in vs for h in a.heads]
                return sum(ys) / len(ys) if ys else None
            yu, yd = mean_y(ups), mean_y(downs)
            for r in allv:
                if r.heads:
                    continue
                nu, nd = near(r, ups), near(r, downs)
                if nu and not nd:
                    vd.append(r)
                elif nd and not nu:
                    vu.append(r)
                elif yu is not None and yd is not None:
                    (vu if abs(r.y - yu) <= abs(r.y - yd) else vd).append(r)
            return [vu, vd]

        if two:
            for evs in (ups, downs):
                ok, chosen = plan(evs)
                if ok:
                    apply(chosen)
        else:
            ok, chosen = plan(allv)
            if ok:
                apply(chosen)
            elif ups and downs:
                plans = [plan(evs) for evs in split()]
                if all(ok for ok, _ in plans) and any(ch for _, ch in plans):
                    for _, ch in plans:
                        apply(ch)


def _rests_to_voices(evs, ups, downs):
    """The two voices of a staff (the notes with their stems up and down) with the rests: a rest goes to the other
    voice than a note at its place; a rest alone at its place goes to the voice whose notes are nearer to it."""
    vu, vd = list(ups), list(downs)
    def near(r, vs):
        return any(abs(r.x - a.x) < 1.3 * a.heads[0].g.w for a in vs)
    def mean_y(vs):
        ys = [h.g.cy for a in vs for h in a.heads]
        return sum(ys) / len(ys) if ys else None
    yu, yd = mean_y(ups), mean_y(downs)
    for r in evs:
        if r.heads:
            continue
        nu, nd = near(r, ups), near(r, downs)
        if nu and not nd:
            vd.append(r)
        elif nd and not nu:
            vu.append(r)
        elif yu is not None and yd is not None:
            (vu if abs(r.y - yu) <= abs(r.y - yd) else vd).append(r)
    return vu, vd


def aligned_triplets(m, L, sp):
    """(Sibelius) Triplets without their number that implied_triplets() cannot see: a run of beamed groups of three
    equal notes whose time span is known from the other voices of the measure (Classic28 Impromptu op.90-2: m77 and
    m81, nine eighths running from one staff into the other over the three beats; m124, a triplet in the middle
    voice after a quarter rest; m280, two triplets running from the upper staff into the lower one, under them a
    chord on the first and the third beat). The run starts at a note of a complete voice (one filling the measure)
    or at the beginning of the measure; it ends at the next note of its voice, where it stands with a note of a
    complete voice (or the end of the measure less the notes after the run), or at the end of the measure. If the
    run lasts two thirds of its written length, its groups are triplets. A beam may run from one staff into the
    other: its notes are one group, in the voice of the staff holding most of them; its notes in the other staff go
    into that voice if nothing else is in their staff."""
    evs = [e for e in m.events if not e.grace and e.dur]
    if not evs:
        return
    tol = 0.9 * sp
    x_first = min(e.x for e in evs)
    groups = {}
    for e in evs:
        if e.heads and e.beam_ids:
            groups.setdefault(max(e.beam_ids), []).append(e)
    cand = []
    for g in groups.values():
        if (len(g) in (3, 6, 12) and len({e.dur for e in g}) == 1 and len({e.stem for e in g}) == 1 and
                g[0].stem in ('up', 'down') and all(e.tuplet is None for e in g)):
            n0 = sum(1 for e in g if e.staff == 0)
            home = 0 if n0 * 2 > len(g) else 1 if n0 * 2 < len(g) else None
            if home is not None:
                cand.append((sorted(g, key=lambda e: e.x), home))
    if not cand:
        return
    in_cand = {id(e) for g, _ in cand for e in g}
    # onsets known from the complete voices (without notes of the groups)
    anchors = []
    for st in (0, 1):
        se = [e for e in evs if e.staff == st]
        ups = [e for e in se if e.heads and e.stem == 'up']; downs = [e for e in se if e.heads and e.stem == 'down']
        vu, vd = _rests_to_voices(se, ups, downs)
        for v in (ups, downs, vu, vd, se):
            if v and not any(id(e) in in_cand for e in v) and sum((e.dur for e in v), F(0)) == L:
                t = F(0)
                for e in sorted(v, key=lambda e: e.x):
                    anchors.append((e, t)); t += e.dur

    def onset_at(n):
        # a note at the place of a note of a complete voice, or its head pushed to the right of that note's head
        # (a unison, a second or a third apart; m27: the first eighth of the triplets of the middle voice, its stem
        # down, on the pitch of the half note of the melody, its stem up)
        hit = {t for a, t in anchors if abs(a.x - n.x) < tol or
               (a.staff == n.staff and any(abs(h.pos - k.pos) <= 2 and 0 < h.g.x0 - k.g.x0 < 1.7 * sp
                                           for h in n.heads for k in a.heads))}
        return hit.pop() if len(hit) == 1 else None

    cand.sort(key=lambda c: c[0][0].x)

    def lane(home, stem):
        return [e for e in evs if e.staff == home and e.heads and e.stem == stem and id(e) not in in_cand]

    used = set()
    for i, (g, home) in enumerate(cand):
        if i in used:
            continue
        # the run: the groups one after the other, in either staff, with their stems in either direction (m81: from
        # the lower staff into the upper one; m225: the last group of three with its stems down), with no other
        # note of their voices between them
        run = [i]
        while True:
            last = cand[run[-1]]
            nxt = run[-1] + 1
            if nxt >= len(cand) or nxt in used or cand[nxt][0][0].x <= last[0][-1].x:
                break
            a, b = last[0][-1].x, cand[nxt][0][0].x
            lanes = lane(last[1], last[0][0].stem) + lane(cand[nxt][1], cand[nxt][0][0].stem)
            if any(a + tol < e.x < b - tol for e in lanes):
                break
            run.append(nxt)
        used.update(run)
        notes = [e for k in run for e in cand[k][0]]
        start, end = notes[0].x, notes[-1].x
        first_lane = lane(cand[run[0]][1], cand[run[0]][0][0].stem)
        last_lane = lane(cand[run[-1]][1], cand[run[-1]][0][0].stem)
        home = cand[run[-1]][1]
        after = sorted([e for e in last_lane if e.x > end], key=lambda e: e.x)
        t0 = onset_at(notes[0])
        if t0 is None and abs(start - x_first) < tol and not any(e.x < start - tol for e in first_lane):
            t0 = F(0)
        if after:
            t1 = onset_at(after[0])
            if t1 is None:
                t1 = L - sum((e.dur for e in after), F(0))
        else:
            t1 = L
        nominal = sum((e.dur for e in notes), F(0))
        if t0 is None or t1 <= t0 or t1 - t0 != nominal * F(2, 3):
            continue
        for k in run:
            gg = cand[k][0]
            for j in range(0, len(gg), 3):
                for o in gg[j:j + 3]:
                    o.dur = o.dur * F(2, 3); o.tuplet = (3, 2)
                gg[j].tuplet_start = True; gg[j + 2].tuplet_stop = True
        # notes of another voice with their stems in the same direction among the notes of the run (m77: the bass
        # line under the run of the left hand): the run is a voice of its own, with its onsets known here
        if any(start - tol <= e.x <= end + tol for k in run for e in lane(cand[k][1], cand[k][0][0].stem)):
            t = t0
            for o in notes:
                o.fixed_onset = t; t += o.dur
        for k in run:
            gg, h = cand[k]
            other = [o for o in gg if o.staff != h]
            if other and not any(o.staff != h and o not in notes for o in evs):
                for o in other:
                    o.staff = h


def midi_timing(measures, systems, sp, md, order):
    """Measures whose notes do not stand at the times of the MIDI file beside the PDF: triplets without their number
    in a voice that does not fill the measure alone (the melody runs from one hand into the other and the missing time
    is not written as rests - Harmonie des anges m10, Arabesque No.1 m1), or groups taken for triplets that are none
    (Nocturne KK4a-16 m62). The measures are timed on a copy first and compared with the MIDI file; where a measure
    differs, the notes get the times of the MIDI file as hints (Event.midi_onset), the beamed groups of three whose
    notes follow each other at two thirds of their length become triplets, and the measure is timed again. It is
    kept only if more of its notes agree with the MIDI file, and none of the voices runs over the measure.
    Returns: the numbers of the measures corrected."""
    ms, sy2 = copy.deepcopy((measures, systems))
    finish_part(ms, sy2, sp)
    musicxml.assign_pitches(ms)
    _, stats = compare.compare(ms, md, lambda *_: None, order=order)
    if not stats.get('at'):
        return []
    # where a measure is played: as the comparison found it, and by the playing order of the json file (the comparison
    # may take a measure read badly for a similar one elsewhere: Arabesque No.1 m8)
    at = {k: [t] for k, t in stats['at'].items()}
    t = stats['start']
    for k in order or []:
        if t not in at.setdefault(k, []): at[k].append(t)
        t += ms[k].length
    chans = stats['chans']
    notes = sorted((F(round(n.start / 5) * 5, md.ppq), n.pitch) for n in md.notes if n.chan in chans)
    eps = F(1, 40)
    done = []

    def agree(tm, src, M):
        """(notes of the measure at the time of a MIDI note, faults of the timing, of these: notes over the measure)"""
        idx = {id(e): i for i, e in enumerate(tm.events)}
        hit = over = runs = 0; places = []
        for _, _, evs in tm.voices:
            for e in evs:
                if e.grace or e.onset is None: continue
                if e.onset + e.dur > tm.length: runs += 1
                places.append((e.x, e.onset))
                for h in src.events[idx[id(e)]].heads:
                    if not h.tie_stop and any(p == h.midi and abs(q - e.onset) < eps for q, p in M): hit += 1
            if sum(e.tuplet_start for e in evs) != sum(e.tuplet_stop for e in evs): over += 100      # a triplet torn apart
        # notes standing apart in the PDF but at the same time, or going back in time from left to right
        places.sort()
        over += sum(1 for n, (x, q) in enumerate(places) for x2, q2 in places[n + 1:] if x2 - x > 2 * sp and q2 <= q)
        return hit, over + runs, runs

    for k, m in enumerate(measures):
        if k not in at or not ms[k].voices or not m.events:
            continue
        src = ms[k]
        if len(src.events) != len(m.events) or any(getattr(h, 'midi', None) is None for e in src.events for h in e.heads):
            continue
        L = src.length
        M = max(([(q - t, p) for q, p in notes if t - eps < q < t + L - eps] for t in at[k]), key=lambda M: agree(src, src, M)[0])
        old = agree(src, src, M)
        if old[0] >= sum(1 for e in src.events if not e.grace for h in e.heads if not h.tie_stop):
            continue        # (all its notes are at their times)
        evs = sorted([(e.x, i) for i, e in enumerate(src.events) if e.heads and not e.grace and not all(h.tie_stop for h in e.heads)])
        # the times of the notes in the MIDI file, never going back from left to right: the choice with the most notes
        best = [(0, F(-1), -1e9, None)]         # (notes placed, time and place of the last one, (note, time, before))
        for x, i in evs:
            ps = {h.midi for h in src.events[i].heads if not h.tie_stop}
            cand = sorted({q for q, p in M if p in ps and all(any(p2 == r and abs(q2 - q) < eps for q2, p2 in M) for r in ps)})
            more = []
            for q in cand:
                prev = [b for b in best if (b[1] < q - eps and b[2] < x - 0.3 * sp) or (abs(b[1] - q) < eps and x - b[2] < 1.8 * sp)]
                if prev:
                    b = max(prev, key=lambda b: (b[0], -b[1]))
                    more.append((b[0] + 1, q, x, (i, q, b[3])))
            best += more
        chain, hints = max(best, key=lambda b: (b[0], -b[1]))[3], {}
        while chain:
            hints[chain[0]] = chain[1]; chain = chain[2]
        if not hints:
            continue
        groups = {}
        for x, i in sorted((e.x, i) for i, e in enumerate(m.events)):
            e = m.events[i]
            if e.heads and not e.grace and e.beam_ids and e.tuplet is None:
                groups.setdefault(max(e.beam_ids), []).append(i)
        triplets = []
        for g in groups.values():
            if len(g) % 3 or len({m.events[i].dur for i in g}) != 1: continue
            step = m.events[g[0]].dur * F(2, 3)
            known = [(n, hints[i]) for n, i in enumerate(g) if i in hints]
            if len(known) >= 2 and all(abs((b[1] - a[1]) - (b[0] - a[0]) * step) < eps for a, b in zip(known, known[1:])):
                triplets += [g[j:j + 3] for j in range(0, len(g), 3)]
        # a rest and two notes beamed together, of the same length (m11: the last beat): the two notes tell it
        inside = {i for g in triplets for i in g}
        for st in (0, 1):
            seq = [i for _, i in sorted((e.x, i) for i, e in enumerate(m.events) if e.staff == st and not e.grace and e.dur)]
            for j in range(len(seq) - 2):
                u = seq[j:j + 3]
                es = [m.events[i] for i in u]
                pos = [n for n in range(3) if es[n].heads]
                if len(pos) != 2 or len({e.dur for e in es}) != 1 or any(e.tuplet for e in es) or inside & set(u): continue
                a, b = pos
                if not (es[a].beam_ids and es[b].beam_ids and max(es[a].beam_ids) == max(es[b].beam_ids)
                        and len(groups.get(max(es[a].beam_ids), ())) == 2 and u[a] in hints and u[b] in hints): continue
                if abs(hints[u[b]] - hints[u[a]] - (b - a) * es[0].dur * F(2, 3)) < eps:
                    triplets.append(u); inside |= set(u)
        # a beam running from one staff into the other: its notes are one voice, of the staff holding most of them
        # (the heads stay in their own staves)
        moved = {}
        for g in groups.values():
            if any(i in inside for i in g):
                n0 = sum(1 for i in g if m.events[i].staff == 0)
                home = 0 if 2 * n0 > len(g) else 1 if 2 * n0 < len(g) else m.events[g[0]].staff
                moved.update({i: home for i in g if m.events[i].staff != home})
        trials = []
        for implied in (True, False):
            t = copy.deepcopy(m)
            t.timed = implied
            for i, q in hints.items(): t.events[i].midi_onset = q
            for g in triplets: _make_triplet([t.events[i] for i in g])
            for i, st in moved.items(): t.events[i].staff = st
            if implied: implied_triplets(t, L, with_rests=not getattr(systems[0], 'image', False))
            solve_measure(t, L, sp, k == 0)
            hit, over, runs = agree(t, src, M)
            if not runs or runs <= old[2]: trials.append((hit, -over, implied))
        if not trials:
            continue
        hit, over, implied = max(trials)
        # (most of the notes must agree: a few may agree by chance, at a wrong place of the MIDI file)
        if hit > old[0] and -over <= old[1] % 100 and hit >= 0.6 * sum(1 for e in src.events if not e.grace for h in e.heads if not h.tie_stop):
            m.timed = implied
            for i, q in hints.items(): m.events[i].midi_onset = q
            for g in triplets: _make_triplet([m.events[i] for i in g])
            for i, st in moved.items(): m.events[i].staff = st
            done.append(k + 1)
    return done


def _make_triplet(g):
    for e in g:
        e.dur = e.dur * F(2, 3); e.tuplet = (3, 2)
    g[0].tuplet_start = True; g[-1].tuplet_stop = True


def finish_part(measures, systems, sp):
    """Measure lengths, voices, pickup, curves, voltas for one part."""
    time = (4, 4, None)
    for i, m in enumerate(measures):
        # a time signature not recognized in the PDF (e.g. drawn as outlines in the Bonus Songs): from the json
        # file, where it begins or changes (only the numbers; a C or cut C symbol is not known from there).
        # The first one recognized with other numbers than in the json file is a misreading (Czerny 88: 12/8 read as
        # 2/1). A later one is kept: around the zero-length bars of the json file (where a new piece begins, Beyer 1
        # and 2) the bars of the json file may belong to the measures one off
        jt = getattr(m, 'jtime', None)
        if i == 0 and m.time is not None and jt and tuple(jt) != tuple(m.time[:2]):
            m.time_misread = m.time
            m.time = (jt[0], jt[1], None)
        if m.time is None and jt and (i == 0 or tuple(jt) != tuple(time[:2])):
            m.time = (jt[0], jt[1], None)
        if m.time: time = m.time
        nominal = F(time[0] * 4, time[1])
        jl = getattr(m, 'jlen', None)
        if jl is not None:
            L = F(str(jl)).limit_denominator(96)
            # (on a page stored as an image the lengths of the rests are less certain: no triplets with rests there)
            # (Sibelius, in a compound time - 6/8, 9/8, 12/8: the groups of three are the beats, as without a json
            #  file - Invention 12 m16)
            compound = time[0] % 3 == 0 and time[0] > 3 and time[1] >= 8
            if not (systems and getattr(systems[0], 'opus', False) and compound) and getattr(m, 'timed', True):
                implied_triplets(m, L, with_rests=not (systems and getattr(systems[0], 'image', False)))
            solve_measure(m, L, sp, False)
            if i == 0 and L < nominal:
                m.implicit = True
        else:
            # (Sibelius: the triplets written without their number after the first ones, "simile" - Classic28
            #  Impromptu op.90-2; without a json file the length of the measure is its time signature)
            # (not in a compound time - 6/8, 9/8, 12/8: there the groups of three are the beats; Invention 12)
            compound = time[0] % 3 == 0 and time[0] > 3 and time[1] >= 8
            if systems and getattr(systems[0], 'opus', False) and not compound:
                implied_triplets(m, nominal, with_rests=False)
                aligned_triplets(m, nominal, sp)
            solve_measure(m, nominal, sp, i == 0)
    if len(measures) > 1 and getattr(measures[0], 'implicit', False):
        last = measures[-1]
        end = max([e.onset + e.dur for _, _, evs in last.voices for e in evs] or [F(0)])
        if end + measures[0].length == last.length:
            last.length = end; last.warnings = [w for w in last.warnings if 'rovidebb' not in w and 'utemhossz' not in w]
    link_curves(systems, measures)
    join_wedges(measures)
    # a volta bracket without a recognized number (the Bonus Songs: the numbers are drawn in a text font): the bracket
    # ending at a repeat sign is the first one, the one beginning after it the second. The line of a long first
    # bracket is drawn only over its first and last systems (Classic03, Figaro): a bracket not ending at a repeat
    # sign is the beginning of the first one if the line is there again at the next repeat sign.
    cur = None; open_first = False; closed = False
    for i, m in enumerate(measures):
        v = m.volta
        if isinstance(v, int):
            cur = v
            if v == 1: open_first = True
        elif v == 'cont':
            if closed:
                m.volta = cur = 2
            elif cur is None and not open_first:
                j = i
                while j + 1 < len(measures) and measures[j + 1].volta == 'cont' and measures[j].right_bar != 'repeat-end': j += 1
                if measures[j].right_bar != 'repeat-end':
                    j = next((k for k in range(j + 1, len(measures))
                              if measures[k].right_bar == 'repeat-end' or isinstance(measures[k].volta, int)), None)
                if j is not None and measures[j].right_bar == 'repeat-end' and measures[j].volta == 'cont':
                    m.volta = cur = 1; open_first = True
        else:
            cur = None
        closed = m.right_bar == 'repeat-end' and open_first and m.volta in (1, 'cont')
        if m.right_bar == 'repeat-end': open_first = False
    cur = None
    for i, m in enumerate(measures):
        v = m.volta
        if isinstance(v, int):
            m.ending_start = v; cur = v
        elif v != 'cont':
            cur = None
        if cur is not None:
            nxt = measures[i + 1].volta if i + 1 < len(measures) else None
            if nxt != 'cont':
                m.ending_stop = (cur, 'stop' if m.right_bar == 'repeat-end' else 'discontinue'); cur = None


def merge_split_measures(measures, log):
    """A measure drawn in two parts, at the end of a system and at the beginning of the next one (the
    pickup of a new section printed after a page turn, Valse 64-2): one measure in the score, as in
    the MIDI file. The second part follows the first; its key and clefs change within the measure."""
    time = (4, 4, None)
    key = None
    i = 0
    while i + 1 < len(measures):
        a, b = measures[i], measures[i + 1]
        if a.time: time = a.time
        if a.key is not None: key = a.key
        nominal = F(time[0] * 4, time[1])
        ends = lambda m: max([e.onset + e.dur for _, _, evs in m.voices for e in evs] or [F(0)])
        la, lb = ends(a), ends(b)
        if not (i > 0 and b.new_system and la < nominal and 0 < lb < nominal and la + lb == nominal
                and a.right_bar in (None, 'double') and b.left_bar is None and b.time is None
                and not a.volta and not b.volta):
            i += 1
            continue
        dx = a.x1 - b.x0
        for st, vn, evs in b.voices:
            for e in evs:
                e.onset += la
                e.x += dx
            own = next((v for v in a.voices if v[0] == st and v[1] == vn), None)
            if own is not None:
                own[2].extend(evs)
            else:
                a.voices.append((st, vn, evs))
        a.voices.sort(key=lambda v: (v[0], v[1]))
        a.directions.extend((d[0] + dx,) + tuple(d[1:]) for d in b.directions)
        if b.key is not None and b.key != key:
            a.directions.append((b.x0 + dx - 0.5, 0, 'key', b.key))
            key = b.key
        for st, c in b.clefs.items():
            a.directions.append((b.x0 + dx - 0.5, st, 'clef', c))
        a.x1 = b.x1 + dx
        a.right_bar = b.right_bar               # (the double barline before the new section is left out)
        a.length = nominal
        a.warnings = [w for w in a.warnings if 'rovidebb' not in w and 'utemhossz' not in w]
        nxt = measures[i + 2] if i + 2 < len(measures) else None
        if nxt is not None:
            nxt.new_system = nxt.new_system or b.new_system
            nxt.new_page = nxt.new_page or b.new_page
        log(f"  ket reszre tort utem egyesitve: {i + 1}. utem (+ a kovetkezo sor eleje, {lb} negyed)")
        del measures[i + 1]
        i += 1


def convert(pdf, out_dir, args):
    name = os.path.splitext(os.path.basename(pdf))[0]
    rep = []
    log = rep.append
    doc = pymupdf.open(pdf)
    unknown, texts = [], []
    part_measures, part_systems, part_names = {}, {}, {}
    meta = dict(title=args.title, composer=args.composer, tempo_text=args.tempo, bpm=args.bpm)
    sp = 5.0
    jfile = find_midi(pdf, args.json, ('.json',)) if args.json else None
    if jfile is None and os.path.exists(os.path.splitext(pdf)[0] + '.json'):
        jfile = os.path.splitext(pdf)[0] + '.json'
    jdata = None
    if jfile and not args.no_json:
        try:
            jdata = json.load(open(jfile, encoding='utf-8'))
        except Exception as ex:
            log(f"  ! a json nem olvashato: {ex}")
    for pi, page in enumerate(doc):
        jb = [dict(b, idx=i) for i, b in enumerate(jdata['bars']) if b['page'] == pi + 1 and b['w'] > 0] if jdata else None
        systems, glyphs, shapes = analyse_page(page, log, jb)
        if not systems:
            continue
        if getattr(systems[0], 'opus', False):
            meta['wedges_between'] = True     # (Sibelius: the hairpins between the staves, see musicxml)
        if pi == 0:
            top = min(sy.top for sy in systems) - 9 * systems[0].sp
            lines = text_lines(shapes, 0, top)
            got = [g for g in (ocr(page, r) for r in lines) if g]
            if got:
                if not meta['title']: meta['title'] = got[0]
                if len(got) > 2 and got[1].lstrip().startswith('('):
                    got = [got[0]] + got[2:]
                if not meta['composer'] and len(got) > 1: meta['composer'] = got[1]
            foot = text_lines(shapes, page.rect.height - 45, page.rect.height)
            if foot:
                meta['rights'] = (ocr(page, foot[0]) or '').replace('©', '(c)') or None
        groups = sorted({sy.group for sy in systems})
        if systems and getattr(systems[0], 'finale', False):
            finale_texts(page, pi, systems, meta, texts)
        for sy in systems:
            si = groups.index(sy.group)
            # the copyright line below the last system falls apart into pieces: the height of the pieces that show it
            foot_rows = [] if getattr(sy, 'image', False) else \
                [(c['y0'] + c['y1']) / 2 for c in getattr(sy, 'text_clusters', []) if c['y0'] > sy.staves[-1].bottom + 4 * sy.sp
                 and re.search(r'©|\([cC]\)|Yama|Entertain|Holding', ocr(page, pymupdf.Rect(c['x0'], c['y0'], c['x1'], c['y1']), 7) or '')]
            for c in getattr(sy, 'text_clusters', []):
                rect = pymupdf.Rect(c['x0'], c['y0'], c['x1'], c['y1'])
                pre = c.get('text')         # (a page stored as an image: the text is already read, see raster.py)
                big = max(g.h for g in c['g']) > 1.55 * sy.sp
                is_tempo = pi == 0 and si == 0 and sy.part == 0 and c['y1'] < sy.top and big and c['x0'] < sy.x0 + 14 * sy.sp
                tall = rect.height > 2.6 * sy.sp and not pre
                # (a page stored as an image) the texts are found and read in the image: a group of leftover shapes
                # is not a text there (it was read as one: "TT Sd 4"), except the tempo line with its metronome number
                if getattr(sy, 'image', False) and not pre and not is_tempo: continue
                t = pre or (ocr(page, rect, 6 if tall else 7) or '').strip()
                if tall and is_tempo: t = t.split('\n')[0]
                t = re.sub(r'\s+', ' ', t).strip(' _|~')
                if c['x1'] < sy.x0 + 0.5 * sy.sp:          # part name before the system (e.g. "Piano I")
                    t = re.sub(r'[^A-Za-z0-9 .\-]', '', t).strip()
                    m_ = re.match(r'(Piano|Pf|Klavier)\s*(I+|[12])', t, re.I)
                    if m_: t = 'Piano ' + {'1': 'I', '2': 'II'}.get(m_.group(2), m_.group(2).upper())
                    if t: part_names.setdefault(sy.part, t)
                    for g in c['g']: g.used = True
                elif is_tempo:
                    meta['tempo_left'] = (sy.x0, sy.sp)
                    log(f"tempo-sor OCR: {t!r}")
                    mm = re.search(r'[=:]\s*([0-9]{2,3})', t) or re.search(r'([0-9]{2,3})\s*\)?\s*$', t)
                    word = re.match(r'[A-Za-z][A-Za-z .]+(?:, [a-z][A-Za-z .]+)*', t)
                    if meta['bpm'] is None and mm:
                        meta['bpm'] = int(mm.group(1))
                        # the note of the metronome mark is not read: set_tempos chooses it with the MIDI file. Without
                        # a "=" read, a three-digit number may hold the "≈" sign read as a digit ("(♩.≈60)" -> "(360)")
                        meta['bpm_ocr'] = [meta['bpm']] + ([int(mm.group(1)[1:])] if '=' not in t and ':' not in t
                                                           and len(mm.group(1)) == 3 else [])
                    if not meta['tempo_text'] and word: meta['tempo_text'] = re.sub(r'\s+[A-Za-z]$', '', word.group(0).strip())
                    for g in c['g']: g.used = True
                elif re.match(r'[^A-Za-z]{0,4}(\(c\)|[cC@])?\s*Yamaha\s+Mus', t):
                    # the copyright line of Yamaha below the last system (Bonus Songs: "© Yamaha Music Entertainment
                    # Holdings, Inc."), and only that: not a text of the score, it is kept in the data of the file
                    # (the pedal mark would be drawn below it)
                    if len(t) > len(meta.get('rights') or ''): meta['rights'] = t.replace('©', '(c)')
                    for g in c['g']: g.used = True
                elif re.search(r'Entertainment\s+Holdings', t):
                    # the same line read without its beginning ("usic Entertainment Holdings,"): left out as well
                    for g in c['g']: g.used = True
                elif not pre and '=' not in t and re.search(r'[0-9]', t) and not re.search(r'[A-Za-z]', t) and \
                        ((abs(c['x0'] - sy.x0) < 3 * sy.sp and c['y1'] < sy.staves[0].top)
                         or not re.fullmatch(r'[1-5]{2}|[1-5](?:[ \-][1-5])+', t)):
                    # digits alone: the measure number at the beginning of the system, or digits misread ("238"); only
                    # what can be fingering ("5 3 2", "4-5") is kept elsewhere
                    log(f"szam, nem felirat: {t!r} (rendszer {si + 1})")
                    for g in c['g']: g.used = True
                elif c['y0'] > sy.staves[-1].bottom + 4 * sy.sp and any(abs((c['y0'] + c['y1']) / 2 - y) < sy.sp for y in foot_rows):
                    # the other pieces of the copyright line ("© Yan", "ment Holding")
                    for g in c['g']: g.used = True
                elif len(re.findall(r'[A-Za-z0-9]', t)) >= 2:
                    # "cresc." in italics is often misread ("CTESC.", "CreSC.", "CYESC"), also with a dash read
                    # from the line after it
                    if re.search(r'\b[Cc][RrTtYy][Ee][Ss][Cc]\b', t) and not re.search(r'\bcresc\.', t):
                        t = re.sub(r'\b[Cc][RrTtYy][Ee][Ss][Cc]\b\.?', 'cresc.', t).strip(' —–-:')
                    # a dynamic mark printed right before the word and drawn as one shape with it ("p dim.") is read
                    # as one word ("pdim."): the mark is written as a mark of its own, the word begins after it
                    mk = DYN_BEFORE_WORD.match(t)
                    if mk:
                        sy.measure_at(c['x0']).directions.append((c['x0'], 0, 'dynamics', mk.group(1)))
                        t = t[mk.end():]
                        c['x0'] += (0.4 + 1.5 * len(mk.group(1))) * sy.sp
                    # full words are not abbreviations: a dot read after them is OCR noise
                    if t.endswith('.') and t[:-1].split()[-1].lower() in FULL_WORDS: t = t[:-1]
                    place = 'above' if (c['y0'] + c['y1']) / 2 < sy.staves[0].top else 'below'
                    # texts below the top line of the lower staff are placed relative to the lower staff
                    ws = 1 if (c['y0'] + c['y1']) / 2 > sy.staves[1].top else 0
                    # D.C., Fine: written at the end of their section, they belong to the measure where the text ends
                    # (a long one, e.g. "Menuetto D.C. al Fine", begins a measure earlier)
                    tm = sy.measure_at(c['x1'] - sy.sp) if _jump_sound(t) else sy.measure_at(c['x0'])
                    # (pages stored as images) a title or tempo mark above the system begins with a capital letter and
                    # is printed bold; the playing instructions are lower case italics
                    bold = ('bold',) if pre and place == 'above' and ws == 0 and t[0].isupper() and not _jump_sound(t) else ()
                    tm.directions.append((c['x0'], ws, 'words', t, place,
                                                                 round((sy.staves[ws].top - c['y1']) / sy.sp * 10), sy.sp) + bold)
                    texts.append((pi + 1, si + 1, t))
                    for g in c['g']: g.used = True
            sy.unknown = [g for g in getattr(sy, 'unknown', []) if not g.used]
        for sy in systems:
            sp = sy.sp
            si = groups.index(sy.group)
            if sy.measures and si == 0 and pi > 0:
                sy.measures[0].new_page = True
            for m in sy.measures:
                m.page, m.system = pi + 1, si + 1
            part_measures.setdefault(sy.part, []).extend(sy.measures)
            part_systems.setdefault(sy.part, []).append(sy)
            for g in getattr(sy, 'unknown', []):
                unknown.append((pi + 1, si + 1, g))
            for s_ in getattr(sy, 'unused_strokes', []):
                from p2m.recognize import Glyph
                unknown.append((pi + 1, si + 1, Glyph('vonal', s_.x0, s_.y0, s_.x1, s_.y1, s_.ops)))
    if not args.title_from_pdf and not args.title:
        meta['title'] = title_from_name(name)
    if not meta['title']:
        meta['title'] = title_from_name(name)
    pkeys = sorted(part_measures)
    nparts = len(pkeys)
    mid = find_midi(pdf, args.midi) if args.midi else None
    if not args.midi:
        # the MIDI file beside the PDF with the same name is found without --midi (like the .json file)
        for ext in ('.mid', '.midi'):
            if os.path.isfile(os.path.splitext(pdf)[0] + ext):
                mid = os.path.splitext(pdf)[0] + ext; break
    md = Midi(mid) if mid else None
    if md and jdata and nparts == 1:
        ms = part_measures[pkeys[0]]
        for _ in range(3):      # (again: the measures corrected show better where the MIDI file is in the score)
            idx = {getattr(m, 'jid', None): i for i, m in enumerate(ms)}
            order = [idx[b] for e in jdata['seqs'] for b in e if b in idx] if jdata.get('seqs') else None
            timed = midi_timing(ms, part_systems[pkeys[0]], sp, md, order)
            if not timed: break
            log(f"  utemek a MIDI idejevel: {', '.join(map(str, timed))}")
    for k in pkeys:
        finish_part(part_measures[k], part_systems[k], sp)
    measures = part_measures[pkeys[0]] if pkeys else []
    counts = [len(part_measures[k]) for k in pkeys]
    if jdata:
        jreal = sum(1 for b in jdata['bars'] if b['len'] > 0 and b['w'] > 0)
        jhidden = sum(1 for b in jdata['bars'] if b['w'] <= 0)
        log(f"json: {os.path.basename(jfile)} - {jreal} utem (+{len(jdata['bars']) - jreal - jhidden} nulla hosszu"
            + (f", +{jhidden} a lapon nem szereplo eloutem" if jhidden else '') + f"), felutes elotti szunet: {jdata.get('auftakt')} negyed")
        for k in pkeys:
            if len(part_measures[k]) != jreal:
                log(f"  ! {part_names.get(k, k + 1)}: {len(part_measures[k])} utem, a json szerint {jreal}")
        for i, m in enumerate(measures):
            if getattr(m, 'time_misread', None):
                log(f"  ! {i + 1}. utem: a kottabol olvasott {m.time_misread[0]}/{m.time_misread[1]} utemmutato helyett"
                    f" a json szerinti {m.time[0]}/{m.time[1]}")
    if len(set(counts)) > 1:
        log(f"  ! a szolamok utemszama elter: {counts}")
    t0 = next((m.time for m in measures if m.time), (4, 4, None))
    if t0[1] == 8 and t0[0] % 3 == 0:
        meta['beat_dot'] = True
    if meta.get('tempo_left') and measures and measures[0].voices:
        # reference: the first column of the measure (a whole-measure rest stands in the middle, so not the first voice)
        xs = [e.x for _, _, evs in measures[0].voices for e in evs if e.onset == 0]
        if xs:
            x0, sp0 = meta['tempo_left']
            meta['tempo_dx'] = round((x0 - min(xs)) / sp0 * 10)
    if args.tempo_x is not None:
        meta['tempo_dx'] = args.tempo_x
    for k in pkeys:
        for m in part_measures[k]:
            if not hasattr(m, 'page'): m.page, m.system = 0, 0
        musicxml.assign_pitches(part_measures[k])
        if systems and getattr(systems[0], 'opus', False):
            merge_split_measures(part_measures[k], log)
    measures = part_measures[pkeys[0]] if pkeys else []
    # ---- MIDI comparison per part
    midi_lines, part_diffs, part_stats = [], {}, {}
    if args.midi and not mid:
        midi_lines = ["", "=== MIDI osszevetes ===", "  nem talaltam a PDF-hez tartozo MIDI fajlt"]
    tempo_lines = []
    if mid:
        start = None
        for k in pkeys:
            ms = part_measures[k]
            if k == 0:
                chans, tol = None, 0
            else:
                chans, tol = (2 * k, 2 * k + 1), md.ppq // 8
            order = None
            if jdata and jdata.get('seqs'):
                idx = {getattr(m, 'jid', None): i for i, m in enumerate(ms)}
                order = [idx[b] for e in jdata['seqs'] for b in e if b in idx]
            diffs, stats = compare.compare(ms, md, log, chans=chans, tol=tol, start=start, order=order)
            if stats.get('fixed'):
                musicxml.assign_pitches(ms)
                diffs, st2 = compare.compare(ms, md, log, chans=chans, tol=tol, start=start, order=order)
                st2['fixed'] = stats['fixed']; st2['fixed_at'] = stats['fixed_at']; st2['ott_conflict'] = stats['ott_conflict']; stats = st2
            if k == 0:
                start = stats.get('start')
                set_tempos(meta, ms, md, stats, tempo_lines)
            part_diffs[k], part_stats[k] = diffs, stats
            L = compare.report(diffs, stats, ms)
            if nparts > 1:
                L[1] = f"=== MIDI osszevetes: {part_names.get(k, f'{k + 1}. szolam')} (csatornak: {', '.join(str(c + 1) for c in stats.get('chans', ()))}" + \
                       (", idotures" if tol else "") + ") ==="
            midi_lines += L
        midi_lines.insert(2, f"  MIDI: {os.path.basename(mid)}")
        xf = [t for _, _, t in md.texts if t.startswith('XFln:')]
        if xf and len(xf[0].split(':')) > 3:
            midi_lines.insert(3, f"  MIDI szerinti cim/szerzo: {xf[0].split(':')[2]} / {xf[0].split(':')[3]}")
            if not args.composer and xf[0].split(':')[3].isascii() and xf[0].split(':')[3].strip():
                meta['composer'] = xf[0].split(':')[3].strip()
        if args.midi_out:
            midi_lines += write_trimmed_midi(mid, md, measures, args.midi_out)
    if nparts > 1:
        meta['parts'] = [(part_names.get(k, f'Piano {"I" * (k + 1)}'), part_measures[k]) for k in pkeys]
    meta['shown_parts'] = set(part_names.values())
    meta['measures'] = measures
    out = os.path.join(out_dir or os.path.dirname(os.path.abspath(pdf)), name + '.musicxml')
    musicxml.write(meta, out)
    # ---- report
    nwarn = 0
    lines = [f"Forras: {pdf}", f"Kimenet: {out}",
             f"Cim: {meta['title']!r}  Szerzo: {meta.get('composer')!r}  Tempo: {meta.get('tempo_text')!r} = {meta.get('bpm')}",
             f"Utemek szama: {len(measures)}" + (f"  Szolamok: {', '.join(part_names.get(k, str(k + 1)) for k in pkeys)} ({counts})" if nparts > 1 else ''), ""]
    for k in pkeys:
        for i, m in enumerate(part_measures[k], 1):
            for w in m.warnings:
                nwarn += 1
                pn = f"{part_names.get(k, k + 1)}, " if nparts > 1 else ''
                lines.append(f"  ! {pn}{i}. utem (oldal {m.page}, rendszer {m.system}): {w}")
    kinds = {}
    for p, s, g in unknown:
        k = f"vonal ({g.ops}, {g.w:.1f}x{g.h:.1f})" if g.name == 'vonal' else g.name if g.name != '?' else f"ismeretlen alak ({len(g.ops)} muvelet, {g.w:.1f}x{g.h:.1f})"
        kinds.setdefault(k, []).append(f"o{p}/r{s} x={g.x0:.0f} y={g.y0:.0f}")
    lines.append("")
    lines.append(f"Fel nem hasznalt jelek: {len(unknown)}")
    for k, v in sorted(kinds.items(), key=lambda kv: -len(kv[1])):
        lines.append(f"  {len(v):3d} x {k}: " + '; '.join(v[:6]) + (' ...' if len(v) > 6 else ''))
    lines += midi_lines
    lines += repeat_check(part_measures[pkeys[0]], part_stats.get(pkeys[0]) if mid else None)
    if tempo_lines:
        lines += ["", "=== Tempo ==="] + tempo_lines
    lines += ["", "OCR-rel olvasott szovegek (ellenorizd):"] + [f"  o{p}/r{s_}: {t}" for p, s_, t in texts] + [""] + rep
    with open(os.path.splitext(out)[0] + '.report.txt', 'w', encoding='utf-8') as f:
        f.write('\n'.join(lines) + '\n')
    ndiff = sum(len(d) for d in part_diffs.values())
    nfix = sum(st.get('fixed', 0) for st in part_stats.values())
    extra = (f", MIDI-elteres {ndiff} utemben" + (f", 8va-javitas {nfix} hang" if nfix else '')) if mid else ''
    pinfo = f" ({nparts} szolam)" if nparts > 1 else ''
    print(f"{os.path.basename(pdf)}: {len(measures)} utem{pinfo}, {nwarn} figyelmeztetes, {len(unknown)} fel nem hasznalt jel{extra} -> {out}")
    return measures, unknown


TEMPO_WORD = re.compile(r'(?i)^(molto |poco |un poco |pi[uù] |meno |tempo di |mouvement )?'
                        r'(allegr|andant|adagio|largo|larghetto|lento|lent\b|moderato|presto|prestissimo|vivace|vivo|'
                        r'maestoso|grave|comodo|mosso|marcia|valse|menuett|langsam|tempo giusto)')


def repeat_check(ms, stats=None):
    """Report lines about the repeat signs and voltas of a part: signs without a pair, voltas that do not fit a
    repeat, and the measure boundaries where two different barlines meet at a line break of the PDF."""
    L, names = [], {'double': 'kettos utemvonal', 'final': 'zaro utemvonal', 'repeat-end': 'zaro ismetlojel'}
    opened, firsts, meets, nrep = None, {}, [], 0
    for n, m in enumerate(ms, 1):
        if m.left_bar == 'repeat-start':
            if opened: L.append(f"  ! kezdo ismetlojel zaro par nelkul: {opened}. utem (a kovetkezo kezdo jel: {n}. utem)")
            opened = n
            if n > 1 and (m.new_system or m.new_page) and ms[n - 2].right_bar in names:
                meets.append(f"{n - 1}|{n} ({names[ms[n - 2].right_bar]} + kezdo ismetlojel)")
        vs = getattr(m, 'ending_start', None)
        if vs and str(vs) == '1': firsts[n] = False
        if vs and str(vs) != '1' and not (n > 1 and getattr(ms[n - 2], 'ending_stop', None)):
            L.append(f"  ! {vs}. kapu elozo kapu nelkul: {n}. utem")
        ve = getattr(m, 'ending_stop', None)
        if ve and str(ve[0]) == '1':
            if m.right_bar != 'repeat-end': L.append(f"  ! az 1. kapu vegen nincs zaro ismetlojel: {n}. utem")
            if n == len(ms) or not getattr(ms[n], 'ending_start', None):
                L.append(f"  ! az 1. kapu utan nincs 2. kapu: {n}. utem")
        if m.right_bar == 'repeat-end': opened = None; nrep += 1
    if opened: L.append(f"  ! kezdo ismetlojel zaro par nelkul: {opened}. utem")
    if stats and stats.get('jumps'):
        L.append(f"  ! a MIDI lejatszasi sorrendje {len(stats['jumps'])} helyen nem kovetkezik a kottabol (lasd a MIDI osszevetesnel)")
    if meets: L.append("  sortoresnel talalkozo utemvonalak (a megjelenitoben egy jel): " + ', '.join(meets))
    if not nrep and not L: return []
    head = f"  zaro ismetlojelek: {nrep}, kapuk: {sum(1 for m in ms if getattr(m, 'ending_start', None))}"
    return ["", "=== Ismetlojelek ===", head] + L + ([] if any(x.startswith('  !') for x in L) else ["  a parok rendben"])


def is_tempo_mark(text):
    """A new tempo written in the score (Allegro, Andante, Più lento, Tempo di Valse): it begins with a capital."""
    t = text.strip()
    if not t or not t[0].isupper() or re.search(r'D\.\s*[CS]\.|Fine|Coda', t):
        return False
    return bool(TEMPO_WORD.match(t)) and not re.match(r'(?i)tempo\s+(I\b|1\b|primo)', t)


def finale_texts(page, pi, systems, meta, texts):
    """The bold texts of a score made with Finale are plain text in the PDF: the tempo at the beginning of the piece,
    a new tempo later, and the titles of the sections (Thema, Var. 1)."""
    spans = []
    for b in page.get_text('dict')['blocks']:
        for ln in b.get('lines', []):
            for sp_ in ln['spans']:
                t = sp_['text'].strip()
                if 'Bold' in sp_['font'] and 'Ital' not in sp_['font'] and len(t) > 1 and not re.fullmatch(r'[\d. ]+', t):
                    spans.append((sp_['bbox'], t))
    groups = sorted({sy.group for sy in systems})
    for (x0, y0, x1, y1), t in sorted(spans, key=lambda s_: (s_[0][1], s_[0][0])):
        # the system below the text (of the first part, if there are several)
        below = [sy for sy in systems if sy.top > y0 and sy.top - y1 < 12 * sy.sp]
        if not below:
            continue
        sy = min(below, key=lambda sy: (sy.top, sy.part))
        si = groups.index(sy.group)
        first = pi == 0 and si == 0 and x0 < sy.x0 + 14 * sy.sp
        if first and not meta.get('tempo_text') and is_tempo_mark(t):
            meta['tempo_text'] = t
            meta['tempo_left'] = (sy.x0, sy.sp)
        else:
            sy.measure_at(x0).directions.append((x0, 0, 'words', t, 'above', round((sy.staves[0].top - y1) / sy.sp * 10), sy.sp, 'bold'))
        texts.append((pi + 1, si + 1, t))
    # the italic expression texts of a score made by Sibelius with the Opus fonts (leggiero, cresc., dim., rit.):
    # above or below the staff they stand at, at the measure where they begin
    from p2m import opus as _opus
    if _opus.is_opus_page(page):
        for bl in page.get_text('dict')['blocks']:
            for ln in bl.get('lines', []):
                for sp_ in ln['spans']:
                    t = re.sub(r'\s+', ' ', sp_['text']).strip()
                    if 'Ital' not in sp_['font'] or len(t) < 2 or _jump_sound(t) or re.fullmatch(r'[\d. ]+', t):
                        continue
                    x0, y0, x1, y1 = sp_['bbox']
                    cy = (y0 + y1) / 2
                    near = [sy for sy in systems if sy.top - 6 * sy.sp <= cy <= sy.bottom + 6 * sy.sp]
                    if not near:
                        continue                          # (the head of the page: "Piano Street Urtext")
                    sy = min(near, key=lambda sy: abs(cy - (sy.top + sy.bottom) / 2))
                    if pi == 0 and sy is systems[0] and cy < sy.top - 3.5 * sy.sp:
                        continue                          # (beside the title: "Piano Street Urtext")
                    ws = 1 if cy > sy.staves[1].top else 0
                    place = 'above' if cy < sy.staves[ws].top else 'below'
                    sy.measure_at(x0).directions.append((x0, ws, 'words', t, place,
                                                         round((sy.staves[ws].top - y1) / sy.sp * 10), sy.sp))
                    texts.append((pi + 1, groups.index(sy.group) + 1, t))
    # D.C. al Fine, Fine (italic): written at the end of their section, they belong to the measure where the text ends
    for bl in page.get_text('dict')['blocks']:
        for ln in bl.get('lines', []):
            for sp_ in ln['spans']:
                t = re.sub(r'\s+', ' ', sp_['text']).strip()
                if 'Ital' not in sp_['font'] or not _jump_sound(t):
                    continue
                x0, y0, x1, y1 = sp_['bbox']
                cy = (y0 + y1) / 2
                sy = min(systems, key=lambda sy: 0 if sy.top <= cy <= sy.bottom else min(abs(cy - sy.top), abs(cy - sy.bottom)))
                ws = 1 if cy > sy.staves[1].top else 0
                place = 'above' if cy < sy.staves[0].top else 'below'
                sy.measure_at(x1 - sy.sp).directions.append((x0, ws, 'words', t, place, round((sy.staves[ws].top - y1) / sy.sp * 10), sy.sp))
                texts.append((pi + 1, groups.index(sy.group) + 1, t))


def midi_tempo(md, t0, span):
    """The tempo of the MIDI file from t0 for span (both in quarters), in quarters per minute: the median of the
    tempo values weighted by their time (half of the time the music is slower, half of the time faster). The
    recordings are played freely, a new tempo stands at almost every beat: the median is the value the others
    gather around, and a slow beginning or the end of a phrase does not move it as it moves the average."""
    ev = sorted(md.tempos)
    if not ev or span <= 0:
        return None
    a, b = float(t0) * md.ppq, float(t0 + span) * md.ppq
    cur = [v for t, v in ev if t <= a]
    cur = cur[-1] if cur else ev[0][1]
    seg, last = [], a
    for t, v in ev:
        if a < t < b:
            seg.append((t - last, cur)); cur = v; last = t
    seg.append((b - last, cur))
    seg = sorted((d, v) for d, v in seg if d > 0)
    seg.sort(key=lambda x: x[1])
    half, acc = sum(d for d, _ in seg) / 2, 0.0
    for d, v in seg:
        acc += d
        if acc >= half:
            return v
    return None


def beat_unit(time):
    """The note of the metronome mark for a time signature: the note of its bottom number (an eighth in 6/8, a
    quarter in 3/4 and 4/4, a half in 2/2). Returns (name, dotted, its length in quarters)."""
    bottom = time[1] if time else 4
    return {2: ('half', False, 2.0), 8: ('eighth', False, 0.5), 16: ('16th', False, 0.25)}.get(bottom, ('quarter', False, 1.0))


def choose_beat_unit(meta, time, q, tempo_lines):
    """The note of a metronome mark read from the score: only its number is read, the note is not. The note used so
    far (a dotted quarter in compound time, otherwise a quarter) stays, unless in an x/8 time signature an eighth gives
    a tempo much nearer to the one of the MIDI file (q: quarters per minute), e.g. in 12/8 "Andante (♪=132)". Of the
    numbers read (see the tempo line OCR) the one nearest to the MIDI tempo is kept."""
    bottom, top = (time[1], time[0]) if time else (4, 4)
    # the first one is the note used so far: a dotted quarter in compound time (6/8, 9/8, 12/8), otherwise a quarter.
    # Only an eighth is tried besides: in other time signatures the MIDI tempo of an arrangement may differ from the
    # mark too much (Grande Valse Brillante: "(𝅗𝅥.≈92)", the MIDI file plays a quarter = 186, as if a half were meant)
    units = [('quarter', True, 1.5) if bottom == 8 and top % 3 == 0 else ('quarter', False, 1.0)]
    if bottom == 8: units.append(('eighth', False, 0.5))
    if not q:
        return
    off = lambda c: abs(math.log(c[0] * c[1][2] / q))
    cands = [(n, u) for n in meta['bpm_ocr'] for u in units]
    best = min(cands, key=off)
    first = cands[0]               # the number read with the note of the time signature
    if off(first) <= math.log(1.25) or off(best) >= off(first) - math.log(1.25):
        best = first
    n, (name, dot, _) = best
    meta['bpm'], meta['beat_unit'], meta['beat_dot'] = n, name, dot
    if best != first:
        unit = {'half': 'fel', 'quarter': 'negyed', 'eighth': 'nyolcad'}[name]
        tempo_lines.append(f"  a metronomjel hangjegye a MIDI tempojahoz (negyed = {q:.1f}) igazitva: "
                           f"{'pontozott ' if dot else ''}{unit} = {n}")


def set_tempos(meta, ms, md, stats, tempo_lines):
    """The tempo of the beginning of the piece and of the tempo marks in it. The tempo of the beginning is always
    written: the metronome mark of the score, otherwise the median of the first six measures of the MIDI file (see
    midi_tempo), for the note of the bottom number of the time signature. A new tempo mark gets the tempo of the MIDI file
    at its place; "a tempo" the tempo in force before it, "Tempo I" the tempo of the beginning."""
    order = stats.get('order') or []
    start = stats.get('start')
    if md is None or start is None or not order:
        return
    at, t = {}, start        # the first time a measure is played, in quarters
    times = []
    for k in order:
        at.setdefault(k, len(times)); times.append(t); t += ms[k].length

    def tempo_at(k, n=6):
        if k not in at:
            return None
        i = at[k]
        span = sum(ms[j].length for j in order[i:i + n])
        return midi_tempo(md, times[i], span)

    typical = None
    seg, evs = [], sorted(md.tempos)
    end = float(t) * md.ppq
    for (ta, va), (tb, _) in zip(evs, evs[1:] + [(end, 0)]):
        ta, tb = max(ta, float(start) * md.ppq), min(tb, end)
        if tb > ta: seg.append((tb - ta, va))
    if seg:
        seg.sort(key=lambda x: x[1]); half, acc = sum(d for d, _ in seg) / 2, 0
        for d, v in seg:
            acc += d
            if acc >= half:
                typical = v; break
    time0 = ms[order[0]].time if ms[order[0]].time else ms[0].time
    name, dot, quarters = beat_unit(time0)
    if meta.get('bpm') and meta.get('bpm_ocr'):
        choose_beat_unit(meta, time0, tempo_at(order[0]), tempo_lines)
    if meta.get('bpm'):
        base = meta['bpm'] * (1.5 if meta.get('beat_dot') else 1) * {'half': 2, 'eighth': 0.5, '16th': 0.25}.get(meta.get('beat_unit', 'quarter'), 1)
        tempo_lines.append(f"  kezdo tempo: {meta['bpm']} (a kottabol)")
    else:
        q = tempo_at(order[0])
        if q is None:
            return
        shown = max(1, round(q / quarters))
        meta['bpm'], meta['beat_unit'], meta['beat_dot'], meta['bpm_midi'] = shown, name, dot, True
        base = shown * quarters
        unit = {'half': 'fel', 'quarter': 'negyed', 'eighth': 'nyolcad', '16th': 'tizenhatod'}[name]
        tempo_lines.append(f"  kezdo tempo: {'pontozott ' if dot else ''}{unit} = {shown} (a MIDI-bol, az elso hat utem kozeperteke: negyed = {q:.1f}"
                           + (f"; a darab jellemzo tempoja: negyed = {typical:.0f}" if typical else '') + ")")
    first, cur = base, base
    for i, m in enumerate(ms):
        for j, d in sorted(enumerate(m.directions), key=lambda x: x[1][0]):
            if d[2] != 'words' or len(d) < 7:
                continue
            text, snd, style = d[3].strip(), None, (d[7] if len(d) > 7 else None)
            if re.match(r'(?i)a tempo\b', text):
                snd, why = cur, 'az elozo tempo'
            elif re.match(r'(?i)tempo\s+(I\b|1\b|primo)', text):
                snd, why = first, 'a kezdo tempo'; cur = first
            elif is_tempo_mark(text):
                q = tempo_at(i)
                if q is None:
                    continue
                snd, why = float(round(q)), 'a MIDI-bol'; cur = snd; style = 'bold'
            if snd is not None:
                m.directions[j] = tuple(d[:7]) + (style, snd)
                tempo_lines.append(f"  {i + 1}. utem, \"{text}\": negyed = {snd:g} ({why})")


def main():
    # on Windows, with redirected output or when started from another program, the code page lacks some accented letters (o, u):
    # do not stop when printing
    for st in (sys.stdout, sys.stderr):
        try:
            st.reconfigure(errors='replace')
        except Exception:
            pass
    ap = argparse.ArgumentParser(description=USAGE, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('pdf', nargs='+')
    ap.add_argument('-o', '--out', help='kimeneti mappa (alapertelmezes: a PDF mellett)')
    ap.add_argument('--title'); ap.add_argument('--composer'); ap.add_argument('--tempo')
    ap.add_argument('--bpm', type=int)
    ap.add_argument('--tempo-x', type=int, help='a kezdo tempojelzes default-x erteke tizedvonalkozben (alapertelmezes: a kottasor bal szele, '
                         'a PDF-bol szamolva)')
    ap.add_argument('--midi-out', help='ide irja a MIDI-ket (az elejukrol a kottahoz kepest plusz teljes utemeket levagva), eredeti nevvel')
    ap.add_argument('--title-from-pdf', action='store_true', help='a cimet a PDF-bol olvassa (OCR), ne a fajlnevbol')
    ap.add_argument('--json', help='a Yamaha kottaszinkron .json fajlok mappaja (alapertelmezes: a PDF mellett)')
    ap.add_argument('--no-json', action='store_true', help='a json-t ne hasznalja')
    ap.add_argument('--midi', help='MIDI fajl vagy mappa az ellenorzeshez (nev szerint parositja)')
    args = ap.parse_args()
    files = [f for p in args.pdf for f in (glob.glob(p) or [p])]
    if args.out: os.makedirs(args.out, exist_ok=True)
    for f in files:
        try:
            convert(f, args.out, args)
        except Exception as ex:
            import traceback
            print(f"{os.path.basename(f)}: HIBA - {type(ex).__name__}: {ex}")
            traceback.print_exc()


if __name__ == '__main__':
    main()
