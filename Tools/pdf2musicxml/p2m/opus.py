"""Reading the music symbols of a PDF made by Sibelius with the Opus fonts (as the Piano Street
scores): the symbols are characters of the fonts Opus, OpusSpecial and OpusText, so the character
code tells what the symbol is. The exact outline box of each character comes from the embedded
font (found by the glyph index, the fonts are embedded as Identity-H subsets)."""
import io
import logging
from .recognize import Glyph

# Opus: character code -> symbol name used by the recognizer
OPUS = {
    0xf0cf: 'head_black', 0xf0fa: 'head_half', 0xf077: 'head_whole',
    0xf026: 'clef_g', 0xf03f: 'clef_f', 0xf063: 'time_common', 0xf043: 'time_cut',
    0xf023: 'sharp', 0xf062: 'flat', 0xf06e: 'natural', 0xf0dc: 'dsharp', 0xf0ba: 'dflat',
    0xf0ce: 'rest_q', 0xf0e4: 'rest_8', 0xf0c5: 'rest_16', 0xf0a8: 'rest_32', 0xf0f4: 'rest_64',
    0xf0b7: 'rest_whole', 0xf0ee: 'rest_half',
    0xf02e: 'dot', 0xf06a: 'flag_up', 0xf04a: 'flag_down', 0xf072: 'flag_up2', 0xf04b: 'flag_down2',
    0xf03e: 'accent', 0xf055: 'fermata', 0xf075: 'fermata', 0xf05e: 'marcato', 0xf076: 'marcato',
    0xf0ae: 'stacciss', 0xf027: 'stacciss', 0xf02d: 'tenuto',
    0xf0a1: 'ped', 0xf02a: 'ped_up',
    0xf06d: 'mordent', 0xf04d: 'mordent_lower', 0xf0d9: 'trill', 0xf054: 'turn',
    0xf0b5: 'trill_line', 0xf07e: 'trill_line',
}
# OpusSpecial
SPECIAL = {
    0xf03c: 'paren_l', 0xf03e: 'paren_r', 0xf0aa: 'dot', 0xf0b3: 'mordent', 0xf0b4: 'mordent',
    0xf0d2: 'ottava', 0xf0d3: 'ottava_va', 0xf0de: 'grace_slash', 0xf0c0: 'tick', 0xf0d0: 'arc',
}
# signs only drawn along with others
DRAWN = ('trill_line', 'ottava_va', 'grace_slash', 'tick', 'arc')
# OpusText: dynamics letters, tuplet numbers
DYNAMICS = {'p': 'p', 'f': 'f', 'm': 'm', 's': 's', 'z': 'z', 'r': 'r'}


def is_opus_page(page):
    return any(f[3].split('+')[-1] in ('Opus', 'OpusSpecial') for f in page.get_fonts())


def _boxes(doc, page):
    """(font base name, glyph index) -> outline box in em units (x0, y0, x1, y1; y upwards)."""
    from fontTools.ttLib import TTFont
    from fontTools.pens.boundsPen import BoundsPen
    out = {}
    logging.getLogger('fontTools').setLevel(logging.ERROR)
    for f in page.get_fonts():
        base = f[3].split('+')[-1]
        if not base.startswith('Opus'):
            continue
        try:
            buf = doc.extract_font(f[0])[3]
            tt = TTFont(io.BytesIO(buf), fontNumber=0)
            upm = tt['head'].unitsPerEm
            gs = tt.getGlyphSet()
            for gid, gname in enumerate(tt.getGlyphOrder()):
                pen = BoundsPen(gs)
                gs[gname].draw(pen)
                if pen.bounds:
                    b = pen.bounds
                    out[(base, gid)] = (b[0] / upm, b[1] / upm, b[2] / upm, b[3] / upm)
        except Exception:
            continue
    return out


def glyphs(page, log=None):
    """The music symbols of the page as glyphs with their names; unknown characters are counted."""
    doc = page.parent
    boxes = _boxes(doc, page)
    out, unknown, dyn = [], {}, []
    for t in page.get_texttrace():
        base = t['font'].split('+')[-1]
        size = t['size']
        if not base.startswith('Opus'):
            # the number of a volta (1st / 2nd ending): "1." or "2." in a text font
            txt = ''.join(chr(c[0]) for c in t['chars']).strip()
            if len(txt) == 2 and txt[0] in '123456789' and txt[1] == '.':
                c0 = next(c for c in t['chars'] if chr(c[0]) == txt[0])
                g = Glyph('d' + txt[0], c0[3][0], c0[2][1] - 0.72 * size, c0[3][2], c0[2][1], 'font')
                g.volta = True
                out.append(g)
            # fingering: small bold digits
            elif 'Bold' in base and size < 11:
                for u, gid, origin, bbox in t['chars']:
                    if chr(u) in '12345':
                        out.append(Glyph('d' + chr(u), bbox[0], origin[1] - 0.68 * size, bbox[2], origin[1], 'font'))
            continue
        for u, gid, origin, bbox in t['chars']:
            if chr(u).isspace():
                continue
            b = boxes.get((base, gid))
            if b is None:
                x0, y0, x1, y1 = bbox
            else:
                x0, x1 = origin[0] + b[0] * size, origin[0] + b[2] * size
                y0, y1 = origin[1] - b[3] * size, origin[1] - b[1] * size
            if base == 'OpusText':
                ch = chr(u)
                if ch in '0123456789':
                    out.append(Glyph('tuplet' + ch, x0, y0, x1, y1, 'font'))
                elif ch in DYNAMICS:
                    dyn.append((x0, y0, x1, y1, ch, origin[1]))
                else:
                    unknown['text:' + ch] = unknown.get('text:' + ch, 0) + 1
                continue
            if base == 'Opus' and 0xf030 <= u <= 0xf039:
                # (large: the digits of the time signature; small: the number of a group of notes)
                name = ('d' if size >= 15 else 'tuplet') + chr(u - 0xf000)
            else:
                name = (OPUS if base == 'Opus' else SPECIAL).get(u)
            if name is None:
                key = '%s:%04X' % (base, u)
                unknown[key] = unknown.get(key, 0) + 1
                name = '?'
            g = Glyph(name, x0, y0, x1, y1, 'font')
            g.char = chr(u)
            g.size = size
            g.oy = origin[1]                      # (an accidental stands on the line or space of its note)
            # (parts of signs written otherwise: the wavy line of a trill, "va" of 8va, the slash of a
            #  grace note - nothing else may take them, e.g. as a text)
            if name in DRAWN:
                g.used = True
            if name.startswith('head') and size < 17:
                g.grace = True
            out.append(g)
    # a number of two digits (the 24 notes of a cadenza, Valse 64-1): one sign, not used for the notes
    tn = sorted([g for g in out if g.name.startswith('tuplet')], key=lambda g: g.x0)
    for a, b in zip(tn, tn[1:]):
        if abs(a.y1 - b.y1) < 2 and 0 <= b.x0 - a.x1 < 2:
            a.name = b.name = 'tuplet_long'
            a.used = b.used = True
    # the "8" of OpusSpecial is the sign of an 8va with "va" right after it, or in parentheses "(8)" at the start
    # of a system where the 8va line goes on; alone it is the number of a group of eight notes (Valse 64-2)
    vas = [g for g in out if g.name == 'ottava_va']
    parens = [g for g in out if g.name in ('paren_l', 'paren_r')]
    for g in out:
        if g.name == 'ottava' and not any(-1 <= v.x0 - g.x1 < 6 and abs(v.cy - g.cy) < 8 for v in vas) and \
                not any(abs(p.cy - g.cy) < 3 and -3 < (g.x0 - p.x1 if p.name == 'paren_l' else p.x0 - g.x1) < 3
                        for p in parens):
            g.name = 'tuplet8'
    # dynamics: neighbouring letters make one mark (p + p = pp, m + f = mf); they stand on one base line (the top
    # of the f is higher than that of the m - Valse op.64-2 m65: only the f of the mf was read)
    dyn.sort(key=lambda d: (round(d[5] / 3), d[0]))
    i = 0
    while i < len(dyn):
        grp = [dyn[i]]
        i += 1
        while i < len(dyn) and abs(dyn[i][5] - grp[-1][5]) < 2 and dyn[i][0] - grp[-1][2] < 3:
            grp.append(dyn[i])
            i += 1
        txt = ''.join(d[4] for d in grp)
        name = 'dyn_' + txt if txt in ('p', 'pp', 'ppp', 'mp', 'mf', 'f', 'ff', 'fff', 'sf', 'sfz', 'fp', 'rf', 'rfz') else '?'
        out.append(Glyph(name, min(d[0] for d in grp), min(d[1] for d in grp),
                         max(d[2] for d in grp), max(d[3] for d in grp), 'font'))
    if log and unknown:
        log('  ! ismeretlen karakterek: ' + ', '.join('%s x%d' % (k, v) for k, v in sorted(unknown.items())))
    return out
