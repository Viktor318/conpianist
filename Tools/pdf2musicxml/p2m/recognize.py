"""Recognizing score elements from the vector shapes.

Steps per page:
  1. staff lines -> staves -> systems (two staves = piano)
  2. barlines -> measures
  3. identifying glyphs by the catalog (shape signature)
  4. notehead + stem + beam/flag + dot -> note/chord with duration
  5. rests, key signature, time signature, accidentals, fingering, dynamics
  6. voices and onsets within the measure
"""
import json
import os
from dataclasses import dataclass, field
from fractions import Fraction as F

from .extract import visible_shapes

CATALOG = json.load(open(os.path.join(os.path.dirname(__file__), 'catalog.json'), encoding='utf-8'))

DYN = ('pp', 'p', 'mp', 'mf', 'f', 'ff', 'ppp', 'sf')
DIGITS = {'d1': 1, 'd2': 2, 'd3': 3, 'd4': 4, 'd5': 5, 'd6': 6, 'd8': 8, 'd9': 9}


# ----------------------------------------------------------------- data model
@dataclass
class Glyph:
    name: str
    x0: float
    y0: float
    x1: float
    y1: float
    ops: str = ''
    used: bool = False
    src: object = None

    @property
    def w(self): return self.x1 - self.x0
    @property
    def h(self): return self.y1 - self.y0
    @property
    def cx(self): return (self.x0 + self.x1) / 2
    @property
    def cy(self): return (self.y0 + self.y1) / 2


@dataclass
class Staff:
    ys: list            # y coordinates of the 5 lines from top to bottom
    x0: float
    x1: float

    @property
    def sp(self): return (self.ys[4] - self.ys[0]) / 4
    @property
    def top(self): return self.ys[0]
    @property
    def bottom(self): return self.ys[4]

    def pos(self, y):
        """Step in half staff spaces from the bottom line (0 = bottom line, 8 = top line)."""
        return round((self.ys[4] - y) / (self.sp / 2))

    def dist(self, y):
        return 0 if self.top <= y <= self.bottom else min(abs(y - self.top), abs(y - self.bottom))


@dataclass
class Head:
    g: Glyph
    kind: str           # black / half / whole
    staff: int          # 0 = upper, 1 = lower
    pos: int
    accidental: str = None
    fingering: object = None    # a number, or a tuple of numbers (fingers one after the other: "3 2")
    fing_place: str = None
    dots: int = 0
    paren: bool = False
    grace: bool = False
    tie_start: bool = False
    tie_stop: bool = False


@dataclass
class Event:
    """Chord or rest."""
    x: float
    staff: int
    heads: list = field(default_factory=list)     # empty = rest
    rest: str = None
    dur: F = None
    stem: str = None    # up / down / None
    beams: int = 0
    dots: int = 0
    y: float = 0.0
    voice: int = 1
    onset: F = None
    beam_tags: dict = field(default_factory=dict)
    beam_ids: tuple = ()
    whole_measure: bool = False
    staccato: bool = False
    accent: bool = False
    fermata: bool = False
    grace: bool = False
    ornament: str = ''
    arpeggio: bool = False
    marcato: bool = False
    stacciss: bool = False
    tenuto: bool = False
    tuplet_start: bool = False
    tuplet_stop: bool = False
    tuplet: tuple = None
    slur_start: list = field(default_factory=list)
    slur_stop: list = field(default_factory=list)
    slur_place: dict = field(default_factory=dict)   # slur number -> 'above' / 'below' (side in the PDF)


@dataclass
class Measure:
    x0: float
    x1: float
    events: list = field(default_factory=list)
    clefs: dict = field(default_factory=dict)       # staff -> 'G'/'F' (at the start of the measure)
    key: int = None
    time: tuple = None                              # (beats, beat_type, symbol)
    directions: list = field(default_factory=list)  # (x, staff, type, value)
    left_bar: str = None
    right_bar: str = None
    length: F = None
    new_system: bool = False
    new_page: bool = False
    warnings: list = field(default_factory=list)
    volta: object = None


# --------------------------------------------------------- glyph identification
def _contours(shape):
    """Splitting a compound path into connected contours."""
    out, cur, last = [], [], None
    for it in shape.items:
        if it[0] in ('re', 'qu'):
            r = it[1] if it[0] == 're' else it[1].rect
            if cur: out.append(cur); cur = []
            out.append([('r', [(r.x0, r.y0), (r.x1, r.y1)])]); last = None
            continue
        pts = [(p.x, p.y) for p in it[1:]]
        if last is not None and (abs(pts[0][0] - last[0]) > 0.02 or abs(pts[0][1] - last[1]) > 0.02):
            out.append(cur); cur = []
        cur.append((it[0], pts)); last = pts[-1]
    if cur: out.append(cur)
    return out


def _bbox(conts):
    xs = [p[0] for c in conts for _, pts in c for p in pts]
    ys = [p[1] for c in conts for _, pts in c for p in pts]
    return min(xs), min(ys), max(xs), max(ys)


def _fix_six(g, conts):
    if g.name == 'd9' and len(conts) > 1:
        hole = min((_bbox([c]) for c in conts), key=lambda b: (b[2] - b[0]) * (b[3] - b[1]))
        if (hole[1] + hole[3]) / 2 > g.cy:
            g.name = 'd6'
    return g


def glyphs_from_shapes(shapes):
    """Filled shapes -> glyphs. Illustrator sometimes merges several symbols into one compound
    path, so identification is also tried contour by contour."""
    glyphs = []
    for s in shapes:
        if s.kind == 's':
            continue
        if s.name:          # (a page stored as an image: the symbol is already named, see raster.py)
            glyphs.append(Glyph(s.name, s.x0, s.y0, s.x1, s.y1, s.ops, src=s)); continue
        if s.ops in CATALOG:
            glyphs.append(_fix_six(Glyph(CATALOG[s.ops], s.x0, s.y0, s.x1, s.y1, s.ops, src=s), _contours(s) if CATALOG[s.ops] == 'd9' else [])); continue
        conts = _contours(s)
        if len(conts) == 1:
            glyphs.append(Glyph('?', s.x0, s.y0, s.x1, s.y1, s.ops, src=s)); continue
        i = 0
        while i < len(conts):
            for k in range(min(6, len(conts) - i), 0, -1):
                ops = ''.join(o for c in conts[i:i + k] for o, _ in c)
                if ops not in CATALOG:
                    continue
                if k > 1:   # symbol with several contours: the further contours are holes in the first
                    b = _bbox(conts[i:i + 1])
                    inner = all(b[0] - .1 <= (bb[0] + bb[2]) / 2 <= b[2] + .1 and
                                b[1] - .1 <= (bb[1] + bb[3]) / 2 <= b[3] + .1
                                for bb in (_bbox([c]) for c in conts[i + 1:i + k]))
                    if not inner:
                        continue
                glyphs.append(_fix_six(Glyph(CATALOG[ops], *_bbox(conts[i:i + k]), ops, src=s), conts[i:i + k])); i += k; break
            else:
                ops = ''.join(o for o, _ in conts[i])
                glyphs.append(Glyph('?', *_bbox(conts[i:i + 1]), ops, src=s)); i += 1
    return glyphs


TW, TH = 12, 16


def raster(page, g):
    """The bounding rectangle of the glyph as a TW x TH grey image (list of 0..255)."""
    import pymupdf
    r = pymupdf.Rect(g.x0, g.y0, g.x1, g.y1)
    if r.width < 0.5 or r.height < 0.5:
        return None
    pm = page.get_pixmap(clip=r, matrix=pymupdf.Matrix(TW * 2 / r.width, TH * 2 / r.height), colorspace=pymupdf.csGRAY)
    w, h, buf = pm.width, pm.height, pm.samples
    if w < 2 or h < 2:
        return None
    return [255 - buf[min(h - 1, int((j + 0.5) * h / TH)) * pm.stride + min(w - 1, int((i + 0.5) * w / TW))]
            for j in range(TH) for i in range(TW)]


TPL_NAMES = ('dyn_p', 'dyn_pp', 'dyn_ppp', 'dyn_mp', 'dyn_mf', 'dyn_f', 'dyn_ff', 'dyn_sf', 'ped', 'ped_up', 'fermata',
             'trill', 'clef_g', 'clef_f', 'rest_q', 'rest_8', 'rest_16', 'sharp', 'flat', 'natural', 'arpeggio')
_TPL = None


def raster_n(page, g, n=20):
    import pymupdf
    r = pymupdf.Rect(g.x0, g.y0, g.x1, g.y1)
    if r.width < 0.5 or r.height < 0.5:
        return None
    pm = page.get_pixmap(clip=r, matrix=pymupdf.Matrix(n * 3 / r.width, n * 3 / r.height), colorspace=pymupdf.csGRAY)
    w, h, buf = pm.width, pm.height, pm.samples
    if w < 3 or h < 3:
        return None
    out = []
    for j in range(n):
        for i in range(n):
            ys = range(int(j * h / n), max(int(j * h / n) + 1, int((j + 1) * h / n)))
            xs = range(int(i * w / n), max(int(i * w / n) + 1, int((i + 1) * w / n)))
            v = sum(255 - buf[y * pm.stride + x] for y in ys for x in xs) / (len(ys) * len(xs))
            out.append(v)
    return out


def match_templates(page, glyphs, sp, log):
    """Variants of known symbols drawn differently (other size, other contours), by image similarity."""
    global _TPL
    if _TPL is None:
        fn = os.path.join(os.path.dirname(__file__), 'templates.json')
        _TPL = json.load(open(fn)) if os.path.exists(fn) else {}
    if not _TPL:
        return
    import math
    for g in glyphs:
        if g.name != '?' or not (0.45 * sp < g.h < 9 * sp) or g.w > 6 * sp or g.w < 0.25 * sp:
            continue
        # part of a text? (neighbour of the same height right next to it)
        if any(o is not g and o.name in ('?',) and abs(o.y1 - g.y1) < 0.35 * sp and o.h > 0.5 * g.h and
               -0.2 * sp < max(o.x0 - g.x1, g.x0 - o.x1) < 0.35 * sp for o in glyphs):
            continue
        asp = g.w / g.h
        cands = [(n, t) for n, t in _TPL.items() if abs(math.log(asp / t['asp'])) < 0.22 and 0.6 < (g.h / sp) / t['hsp'] < 1.6]
        if not cands:
            continue
        v = raster_n(page, g)
        if v is None:
            continue
        sc = sorted((sum(abs(a - b) for a, b in zip(v, t['img'])) / len(v), n) for n, t in cands)
        if sc[0][0] < 40 and (len(sc) == 1 or sc[1][0] - sc[0][0] > 6):
            g.name = sc[0][1]; g.raster = True


def match_digits(page, glyphs, sp, log):
    tpl = CATALOG.get('_templates')
    if not tpl:
        return
    for g in glyphs:
        if g.name != '?' or not (0.55 * sp < g.w < 1.05 * sp and 1.05 * sp < g.h < 1.45 * sp):
            continue
        # unknown symbol as horizontal neighbour = part of a text (e.g. tempo number), not fingering
        if any(o is not g and o.name in ('?', 'parens', 'paren_l', 'paren_r', 'metro_q') and abs(o.cy - g.cy) < 0.6 * sp and
               -0.2 * sp < max(o.x0 - g.x1, g.x0 - o.x1) < 1.0 * sp for o in glyphs):
            continue
        v = raster(page, g)
        if v is None:
            continue
        sc = sorted((sum(abs(a - b) for a, b in zip(v, t)) / len(v), n) for n, t in tpl.items())
        if sc[0][0] < 38 and sc[1][0] - sc[0][0] > 8:
            g.name = sc[0][1]; g.raster = True


# ------------------------------------------------------------ page analysis
def _lines_from_fills(shapes):
    """Thin axis-aligned filled rectangles as stroked lines (staff lines, ledger lines, stems, barlines)."""
    from .extract import Shape
    out = []
    for s in shapes:
        if s.kind == 'f' and s.ops and set(s.ops) <= {'l', 'r'} and len(s.ops) <= 5:
            if s.h < 1.2 and s.w > 4 * s.h:
                out.append(Shape('s', 'l', s.x0, s.cy, s.x1, s.cy, s.h, items=s.items)); continue
            if s.w < 3.0 and s.h > 4 * s.w and s.h > 4:
                out.append(Shape('s', 'l', s.cx, s.y0, s.cx, s.y1, s.w, items=s.items)); continue
        out.append(s)
    return out


def find_staves(shapes):
    raw = [s for s in shapes if s.kind == 's' and s.ops == 'l' and s.h < 0.05 and s.w > 40 and s.width < 0.7]
    # line pieces at the same height (e.g. a Coda set apart at the end of the line) joined into one line
    raw.sort(key=lambda s: (round(s.y0, 1), s.x0))
    lines = []
    for s in raw:
        if lines and abs(lines[-1].y0 - s.y0) < 0.05:
            L = lines[-1]
            if s.x0 - L.x1 < 60:
                L.x1 = max(L.x1, s.x1); L.parts.append(s); continue
        s.parts = [s]
        lines.append(s)
    lines = [l for l in lines if l.x1 - l.x0 > 150]
    lines.sort(key=lambda s: s.y0)
    staves, i = [], 0
    while i + 4 < len(lines):
        grp = lines[i:i + 5]
        gaps = [grp[j + 1].y0 - grp[j].y0 for j in range(4)]
        if max(gaps) - min(gaps) < 0.15 * gaps[0] and 3 < gaps[0] < 9 and \
                max(abs(g.x0 - grp[0].x0) for g in grp) < 1:
            staves.append(Staff([g.y0 for g in grp], grp[0].x0, grp[0].x1))
            for g in grp:
                for part in g.parts: part.used = True
            i += 5
        else:
            i += 1
    return staves


class System:
    def __init__(self, upper, lower):
        self.staves = [upper, lower]
        self.sp = upper.sp
        self.x0, self.x1 = upper.x0, upper.x1
        self.top, self.bottom = upper.top, lower.bottom
        self.measures = []

    def staff_of(self, y):
        d0, d1 = self.staves[0].dist(y), self.staves[1].dist(y)
        return 0 if d0 <= d1 else 1


def analyse_page(page, log, jbars=None):
    shapes = visible_shapes(page)
    # a page stored as one bitmap image (a scanned or rasterized score): the lines and symbols are located in
    # the image, the rest works as for a vector page (needs numpy and opencv-python)
    image_page = any(i['width'] * i['height'] > 4e6 for i in page.get_image_info())
    if image_page:
        from . import raster as _ras
        shapes = shapes + _ras.image_shapes(page, os.path.join(os.environ['P2M_DEBUG'], f'page{page.number + 1}.png') if os.environ.get('P2M_DEBUG') else None)
    staves = find_staves(shapes)
    if not staves and not image_page:
        # a PDF whose lines are drawn as thin filled rectangles (Bonus Songs: Autumn): they become stroked lines
        shapes = _lines_from_fills(shapes)
        staves = find_staves(shapes)
    if len(staves) % 2:
        log(f"  ! paratlan szamu kottasor ({len(staves)}), az utolsot kihagyom")
    # systems: the vertical line along the left edge joins the staves (4 staves for piano duets),
    # within it the staff pairs are separate parts
    vlines = [x for x in shapes if x.kind == 's' and x.ops == 'l' and x.w < 0.05]
    groups, i = [], 0
    while i < len(staves):
        st = staves[i]
        span = [v for v in vlines if abs(v.x0 - st.x0) < 1.5 and abs(v.y0 - st.top) < 1.0]
        y1 = max((v.y1 for v in span), default=None)
        n = sum(1 for t in staves[i:] if y1 is not None and t.bottom <= y1 + 1.0) if y1 is not None else 0
        if n < 2 or n % 2:
            n = 2
        groups.append(staves[i:i + n]); i += n
    systems = []
    for gi, grp in enumerate(groups):
        for k in range(0, len(grp) - 1, 2):
            sy = System(grp[k], grp[k + 1]); sy.group = gi; sy.part = k // 2; sy.group_top = grp[0].top
            systems.append(sy)
    if jbars:
        W, H = page.rect.width, page.rect.height
        for sy in systems:
            sy.jbars = [dict(b, x0=b['x'] * W, x1=(b['x'] + b['w']) * W) for b in jbars
                        if b['y'] * H < sy.bottom - sy.sp and (b['y'] + b['h']) * H > sy.top + sy.sp]
    glyphs = glyphs_from_shapes(shapes)
    from . import finale as _fin
    from . import opus as _opus
    if _fin.is_finale_page(page):
        # a PDF made by Finale: the symbols are characters of the music font, not outlines
        glyphs = [g for g in glyphs if g.name == '?'] + _fin.glyphs(page, log)
        for sy in systems: sy.finale = True
    elif _opus.is_opus_page(page):
        # a PDF made by Sibelius with the Opus fonts (Piano Street): the same, with the Opus characters;
        # its beams are closed four-sided shapes (as the three-line ones of Finale)
        glyphs = [g for g in glyphs if g.name == '?'] + _opus.glyphs(page, log)
        for sy in systems: sy.finale = True; sy.opus = True
        # its slurs and ties are filled curves with the same curve stroked around them (or a stroked curve
        # alone): one curve each
        filled = [s for s in shapes if s.kind == 'f' and s.ops in ('cc', 'clcl', 'clc')]
        # the dashed line of an 8va is drawn dash by dash: one dashed line
        from .extract import Shape
        dashes = sorted([s for s in shapes if s.kind == 's' and s.ops == 'l' and s.h < 0.05 and 1 < s.w < 4],
                        key=lambda s: (round(s.y0, 1), s.x0))
        chain = []
        for d in dashes + [None]:
            if d is not None and chain and abs(d.y0 - chain[-1].y0) < 0.2 and 0 < d.x0 - chain[-1].x1 < 4:
                chain.append(d)
                continue
            # (at the start of a system an 8va line that goes on is "(8)" with a few dashes, even one: then a
            # shorter chain is an 8va line too)
            cont = chain and any(g.name == 'ottava' and 0 <= chain[0].x0 - g.x1 < 8 and abs(g.cy - chain[0].y0) < 6
                                 for g in glyphs) and any(g.name == 'paren_r' and 0 <= chain[0].x0 - g.x1 < 4 for g in glyphs)
            if len(chain) >= 4 or cont:
                for c in chain:
                    c.used = True
                line = Shape('s', 'l', chain[0].x0, chain[0].y0, chain[-1].x1, chain[0].y1, chain[0].width,
                             chain[0].items, dashed=True)
                line.ott_cont = bool(cont) and len(chain) < 4
                shapes.append(line)
            chain = [d] if d is not None else []
        for s in shapes:
            if s.kind == 'f' and s.ops == 'llll':
                s.ops = 'lll'
            elif s.kind == 's' and s.ops == 'c' and staves and s.w > 0.9 * staves[0].sp:
                if any(abs(f.x0 - s.x0) < 1 and abs(f.x1 - s.x1) < 1 and f.y0 - 1.5 < s.cy < f.y1 + 1.5 for f in filled):
                    s.used = True
                else:
                    s.kind, s.ops = 'f', 'cc'
    elif staves:
        for sy in systems: sy.image = image_page
        match_digits(page, glyphs, staves[0].sp, log)
        match_templates(page, glyphs, staves[0].sp, log)
    strokes = [s for s in shapes if s.kind == 's' and not s.used and not (s.w > 300 and s.h > 300)]
    fills = [s for s in shapes if s.kind != 's' and not (s.w > 300 and s.h > 300)]
    glyphs = [g for g in glyphs if not (g.w > 300 and g.h > 300)]
    peds = [g for g in glyphs if g.name in ('ped', 'ped_up')]
    if systems and getattr(systems[0], 'finale', False):
        # (scores made by Finale: their systems stand close to each other)
        # A stem belongs to the system of its notehead, a beam to the system of its stems: with notes far
        # below or above the staves their middle may be nearer to the neighbouring system.
        sp0 = systems[0].sp
        def sdist(y): return min(min(st.dist(y) for st in sy.staves) for sy in systems)
        vst = [s for s in strokes if s.ops == 'l' and s.w < 0.05 and s.h > 1.5 * sp0 and s.width < 0.75]
        for s in vst:
            s.zy = s.y0 if sdist(s.y0) <= sdist(s.y1) else s.y1
        for f in fills:
            if f.ops == 'lll' and f.w > 0.8 * sp0:
                zs = [s.zy for s in vst if f.x0 - 0.25 * sp0 <= s.x0 <= f.x1 + 0.25 * sp0 and
                      s.y0 - 0.3 * sp0 <= _beam_y(f, s.x0) <= s.y1 + 0.3 * sp0 and
                      min(abs(s.y0 - _beam_y(f, s.x0)), abs(s.y1 - _beam_y(f, s.x0))) < 2.5 * sp0]
                if zs:
                    f.zy = sorted(zs)[len(zs) // 2]
        # The dashed line of an 8va stands between two systems, often nearer to the upper one: with the "8va"
        # sign at its beginning it raises the notes below it, so it belongs to the system below (with its sign
        # and its closing hook).
        for s in strokes:
            if not (s.dashed and s.ops == 'l' and s.h < 0.05 and (s.w > 2 * sp0 or getattr(s, 'ott_cont', False))):
                continue
            sign = [g for g in glyphs if g.name == 'ottava' and s.x0 - 5 * sp0 <= g.cx <= s.x0 + sp0 and abs(g.cy - s.y0) < 2.2 * sp0]
            below = [sy for sy in systems if sy.top > s.y0]
            if not sign or not below:
                continue
            zy = min(sy.top for sy in below) - sp0
            s.zy = zy
            for g in glyphs:
                if s.x0 - 5 * sp0 <= g.cx <= s.x0 + sp0 and abs(g.cy - s.y0) < 2.2 * sp0 and g.name in ('ottava', 'paren_l', 'paren_r'):
                    g.zy = zy
            for t in strokes:
                if t is not s and t.ops == 'l' and t.w < 0.05 and abs(t.x0 - s.x1) < 0.6 * sp0 and min(abs(t.y0 - s.y0), abs(t.y1 - s.y0)) < 0.3 * sp0:
                    t.zy = zy
    for k, sy in enumerate(systems):
        lo = systems[k - 1].bottom if k else 0
        hi = systems[k + 1].top if k + 1 < len(systems) else page.rect.height
        ya = sy.top - min(0.62 * (sy.top - lo), 12 * sy.sp) if k else sy.top - 9 * sy.sp
        yb = sy.bottom + min(0.38 * (hi - sy.bottom), 9 * sy.sp)
        zone = lambda o: ya <= getattr(o, 'zy', o.cy) <= yb
        vzone = lambda o: zone(o) or (o.ops == 'l' and o.w < 0.05 and o.y0 < sy.top + 0.6 and o.y1 > sy.bottom - 0.6)
        # pedal marks always belong to the staves above them, however far below they were pushed by low notes
        # (with the small pieces next to them, e.g. the dot of "Ped.")
        # (not a notehead: a low note just above a pedal mark stays with its staff)
        gzone = lambda o: sy.bottom < o.cy < hi if not str(getattr(o, 'name', '')).startswith('head') and any(
            p.x0 - sy.sp <= o.cx <= p.x1 + sy.sp and p.y0 - sy.sp <= o.cy <= p.y1 + sy.sp for p in peds) else zone(o)
        # (a segno above the first system may stand higher, below the tempo line: Sicilienne)
        jzone = lambda o: gzone(o) or (k == 0 and o.name in ('segno', 'coda') and sy.top - 14 * sy.sp <= o.cy < sy.top)
        _analyse_system(sy, [g for g in glyphs if jzone(g)], [s for s in strokes if vzone(s)],
                        [s for s in fills if gzone(s)], log)
    return systems, glyphs, shapes


def _analyse_system(sy, glyphs, strokes, fills, log):
    sp = sy.sp
    finale_page = getattr(sy, 'finale', False)
    S = sy.staves
    # (a page stored as an image) the texts are already read: nothing else may take them
    read_texts = [g for g in glyphs if g.name == 'text']
    for g in read_texts: g.used = True
    # the dot after the number of a volta ("1.", "2.") is not a staccato dot of the note below it
    for g in glyphs:
        if g.name in DIGITS and g.cy < S[0].top and g.h >= 1.5 * sp:
            for d in glyphs:
                if d.name == 'dot' and 0 < d.cx - g.x1 < sp and abs(d.y1 - g.y1) < 0.4 * sp: d.used = True
    # --- barlines: vertical lines spanning both staves
    bars = [s for s in strokes if s.ops == 'l' and s.w < 0.05 and
            s.y0 < sy.top + 0.6 and s.y1 > sy.bottom - 0.6 and s.y0 > sy.top - 30 * sp and s.h < 70 * sp]
    for s in strokes:   # marking the barline pieces of each staff
        if s.ops == 'l' and s.w < 0.05 and s.width > 0.7 and any(
                abs(s.y0 - st.top) < 0.6 and abs(s.y1 - st.bottom) < 0.6 for st in S):
            s.used = True
    for b in bars: b.used = True
    bars.sort(key=lambda s: s.x0)
    groups = []
    for b in bars:
        if groups and b.x0 - groups[-1][-1].x0 < 1.6 * sp:
            groups[-1].append(b)
        else:
            groups.append([b])
    rdots = [g for g in glyphs if g.name == 'dot' and (g.w > 0.42 * sp or finale_page) and
             any(abs(g.cy - (st.ys[1] + st.ys[2]) / 2) < 0.2 * sp or abs(g.cy - (st.ys[2] + st.ys[3]) / 2) < 0.2 * sp
                 for st in S)]
    # small repeat dots (the Bonus Songs: as small as the dot of a note) count only as a pair, one above the other
    # in the two middle spaces of a staff
    sdots = [g for g in glyphs if g.name == 'dot' and g not in rdots]
    for st in S:
        up = [g for g in sdots if abs(g.cy - (st.ys[1] + st.ys[2]) / 2) < 0.2 * sp]
        low = [g for g in sdots if abs(g.cy - (st.ys[2] + st.ys[3]) / 2) < 0.2 * sp]
        for g in up:
            for o in low:
                if abs(g.cx - o.cx) < 0.1 * sp:
                    rdots += [d for d in (g, o) if d not in rdots]
    binfo = []
    for grp in groups:
        x = sum(b.x0 for b in grp) / len(grp)
        thick = [b for b in grp if b.width > 1.8]
        kind = 'regular'
        if thick and len(grp) > 1:
            left = [d for d in rdots if 0 < grp[0].x0 - d.cx < 1.8 * sp]
            right = [d for d in rdots if 0 < d.cx - grp[-1].x0 < 1.8 * sp]
            for d in left + right: d.used = True
            if left and right: kind = 'repeat-both'
            elif left: kind = 'repeat-end'
            elif right: kind = 'repeat-start'
            else: kind = 'final' if thick[0].x0 >= grp[0].x0 + 0.1 else 'heavy-light'
        elif len(grp) > 1:
            kind = 'double'
        binfo.append((grp[0].x0, grp[-1].x0, kind))
    if not binfo or binfo[0][0] - sy.x0 > 1.0 * sp:
        binfo.insert(0, (sy.x0, sy.x0, 'regular'))
    jb = sorted(getattr(sy, 'jbars', None) or [], key=lambda b: b['x0'])
    if jb:
        # measure boundaries from the json file (Yamaha score sync); the barline style from the PDF
        def kind_at(x):
            c = [g for g in binfo if g[0] - 1.6 * sp <= x <= g[1] + 1.6 * sp]
            return min(c, key=lambda g: min(abs(g[0] - x), abs(g[1] - x)))[2] if c else 'regular'
        real = []
        for k, b in enumerate(jb):
            if b['len'] <= 0:
                continue
            x0 = b['x0']
            if k > 0 and jb[k - 1]['len'] <= 0 and (k - 1 == 0 or jb[k - 2]['len'] > 0):
                x0 = jb[k - 1]['x0']           # the preceding zero-length part (clef/key signature) belongs to this measure
            m = Measure(x0, b['x1'])
            m.opus = getattr(sy, 'opus', False)
            m.jlen, m.jid = b['len'], b.get('idx', b['id'])
            if b.get('timeSignatureTop') and b.get('timeSignatureBottom'):
                m.jtime = (b['timeSignatureTop'], b['timeSignatureBottom'])
            lk, rk = kind_at(b['x0']), kind_at(b['x1'])
            if lk in ('repeat-start', 'repeat-both'): m.left_bar = 'repeat-start'
            if rk in ('repeat-end', 'repeat-both'): m.right_bar = 'repeat-end'
            elif rk in ('final', 'double'): m.right_bar = rk
            real.append(m)
        if real and jb[-1]['len'] <= 0:
            real[-1].x1 = jb[-1]['x1']
            rk = kind_at(jb[-1]['x1'])
            if rk in ('repeat-end', 'repeat-both') and real[-1].right_bar is None: real[-1].right_bar = 'repeat-end'
            elif rk in ('final', 'double') and real[-1].right_bar is None: real[-1].right_bar = rk
        sy.measures.extend(real)
    else:
        for a, b in zip(binfo, binfo[1:]):
            # (a start-repeat barline after the clef and key at the beginning of a system: the space before
            #  it is no measure - Sibelius)
            if getattr(sy, 'opus', False) and a is binfo[0] and b[2] in ('repeat-start', 'repeat-both') and not any(
                    g.name.startswith('head') and a[1] < g.cx < b[0] for g in glyphs):
                continue
            m = Measure(a[1], b[0])
            m.opus = getattr(sy, 'opus', False)
            if a[2] in ('repeat-start', 'repeat-both'): m.left_bar = 'repeat-start'
            if b[2] in ('repeat-end', 'repeat-both'): m.right_bar = 'repeat-end'
            elif b[2] in ('final', 'double'): m.right_bar = b[2]
            sy.measures.append(m)
    if not sy.measures:
        return
    sy.measures[0].new_system = True

    def measure_at(x):
        for m in sy.measures:
            if m.x0 - 0.3 * sp <= x < m.x1 - 0.1 * sp:
                return m
        return sy.measures[-1] if x >= sy.measures[-1].x0 else sy.measures[0]

    def near(v, ref, tol): return abs(v - ref) <= tol

    # --- noteheads
    heads = []
    for g in glyphs:
        if g.name in ('head_black', 'head_half', 'head_whole') and 0.9 * sp < g.h < 1.4 * sp:
            st = sy.staff_of(g.cy)
            heads.append(Head(g, g.name[5:], st, S[st].pos(g.cy))); g.used = True
        elif g.name == 'head_black' and 0.55 * sp < g.h <= 0.9 * sp and 0.6 * sp < g.w < 1.15 * sp:
            st = sy.staff_of(g.cy)
            if S[st].dist(g.cy) < 4.5 * sp:
                heads.append(Head(g, 'black', st, S[st].pos(g.cy), grace=True)); g.used = True
    # --- stems: thin vertical lines
    stems = [s for s in strokes if s.ops == 'l' and s.w < 0.05 and not s.used and s.width < 0.75 and s.h > 1.5 * sp]
    beams = [s for s in fills if (s.ops == 'lll' and s.w > 0.8 * sp) or
             (s.ops == 'r' and s.w > 1.6 * sp and 0.3 * sp < s.h < 0.62 * sp) or
             (s.ops == 'r' and s.w > 0.8 * sp and 0.3 * sp < s.h < 0.62 * sp and any(
                 s.x0 - 0.3 * sp <= t.x0 <= s.x1 + 0.3 * sp and t.y0 - 0.3 * sp <= s.cy <= t.y1 + 0.3 * sp for t in stems))]
    flags = [g for g in glyphs if g.name in ('flag_up', 'flag_down', 'flag_up2', 'flag_down2')]
    events = []
    by_stem = {}
    zeros = []
    twins = []      # (scores made by Finale) two heads printed on each other: one note of two voices
    for h in heads:
        if h.kind == 'whole' or h.grace:
            continue
        best = None
        # the stem of the twin of this head is not its stem
        twin = next((o for o in heads if o is not h and finale_page and getattr(o, 'stem_i', None) is not None and
                     o.staff == h.staff and o.pos == h.pos and abs(o.g.x0 - h.g.x0) < 0.15 * sp), None)
        for i, s in enumerate(stems):
            if twin is not None and i == twin.stem_i:
                continue
            if not (s.y0 - 0.6 * sp <= h.g.cy <= s.y1 + 0.6 * sp):
                continue
            d = min(abs(s.x0 - h.g.x0), abs(s.x0 - h.g.x1))
            if finale_page and d < 0.22 * sp:
                # A head at the end of a stem: a stem going up stands at the right edge of the head, a stem going
                # down at its left edge. Two voices in unison share one line (the head of the upper voice on the
                # left with its stem up, the head of the lower voice on the right with its stem down), and the
                # nearer stem is not always the right one.
                if abs(h.g.cy - s.y1) < 0.3 * sp and abs(s.x0 - h.g.x1) > abs(s.x0 - h.g.x0):
                    d += 0.15 * sp
                elif abs(h.g.cy - s.y0) < 0.3 * sp and abs(s.x0 - h.g.x0) > abs(s.x0 - h.g.x1):
                    d += 0.15 * sp
            if d < (0.37 if finale_page else 0.22) * sp and (best is None or d < best[0]):
                best = (d, i)
        if best is None and h.kind == 'black' and -2 * sp < h.g.x0 - sy.x0 < 2.5 * sp and h.g.y1 < sy.staves[0].top \
                and h.g.h > 1.2 * h.g.w:
            # the 0 of the measure number above the beginning of the system ("40", "100"): it looks like a note head,
            # but it is higher than wide
            h.g.used = True; zeros.append(h)
            continue
        if best is None:
            ev = Event(h.g.x0, h.staff, [h]); events.append(ev)
            sy.measures[0].warnings.append(f"szar nelkuli fej x={h.g.x0:.0f}")
        else:
            by_stem.setdefault(best[1], []).append(h); h.stem_i = best[1]
            if twin is not None: twins.append((twin, h))
    heads = [h for h in heads if not any(h is c for c in zeros)]
    for i, hs in by_stem.items():
        s = stems[i]; s.used = True
        hs.sort(key=lambda h: h.g.cy)
        # (Sibelius: a high note of a left-hand chord on ledger lines between the staves may stand nearer to the
        #  upper staff; it belongs to the staff of the other notes of its chord)
        if getattr(sy, 'opus', False) and len({h.staff for h in hs}) > 1:
            sts = [h.staff for h in hs]
            maj = max(set(sts), key=sts.count) if sts.count(0) != sts.count(1) else \
                min((0, 1), key=lambda st: max(S[st].dist(h.g.cy) for h in hs))
            if maj is not None:
                for h in hs:
                    if h.staff != maj and S[maj].dist(h.g.cy) < 5 * sp:
                        h.staff, h.pos = maj, S[maj].pos(h.g.cy)
        up = (hs[0].g.cy - s.y0) > (s.y1 - hs[-1].g.cy)
        tip = s.y0 if up else s.y1
        # the column x of the chord: left edge of the heads on the "normal" side of the stem
        col = s.x0 - hs[0].g.w if up else s.x0
        ev = Event(col, hs[0].staff if up else hs[-1].staff, hs, stem='up' if up else 'down')
        ids = []
        for bi, b in enumerate(beams):
            if b.x0 - 0.25 * sp <= s.x0 <= b.x1 + 0.25 * sp and b.y0 - 0.3 * sp <= tip <= b.y1 + 0.3 * sp + (0 if b.ops == 'r' else 0):
                ids.append(bi)
            elif b.x0 - 0.25 * sp <= s.x0 <= b.x1 + 0.25 * sp and s.y0 - 0.2 * sp <= _beam_y(b, s.x0) <= s.y1 + 0.2 * sp \
                    and abs(_beam_y(b, s.x0) - tip) < 2.2 * sp:
                ids.append(bi)
        ev.beam_ids = tuple(ids); ev.beams = len(ids)
        if not ids:
            for f in flags:
                if abs(f.x0 - s.x0) < 0.3 * sp and (abs(f.y0 - tip) < 0.6 * sp or abs(f.y1 - tip) < 0.6 * sp):
                    ev.beams = 2 if f.name.endswith('2') else 1; f.used = True      # (a double flag: a sixteenth)
        ev.y = tip
        events.append(ev)
    # (Sibelius) A stem that only touches the beam of the other staff, where the staves are close to each other: it ends in the
    # nearest beam of a group beamed from the other side, short of the next one (a note of the group itself reaches
    # the beam farthest from its head). The note is not in that group (Classic21 Prelude m4-5: the quarter notes of
    # the left hand under the sixteenths of the right hand became eighths).
    for ev in events if getattr(sy, 'opus', False) else ():
        if not ev.heads or not ev.beam_ids:
            continue
        mates = [o for o in events if o is not ev and set(o.beam_ids) & set(ev.beam_ids)]
        if not mates or any(o.staff == ev.staff or o.stem == ev.stem for o in mates):
            continue
        x = stems[ev.heads[0].stem_i].x0
        sgn = -1 if ev.stem == 'up' else 1
        if any(bi not in ev.beam_ids and b.x0 - 0.25 * sp <= x <= b.x1 + 0.25 * sp and
               0 < sgn * (_beam_y(b, x) - ev.y) < 1.2 * sp for bi, b in enumerate(beams)):
            ev.beam_ids, ev.beams = (), 0
    # (Sibelius: a note on ledger lines between the staves, nearer to the other staff, belongs to the staff of
    #  the notes beamed with it - Invention 13, m19: the high F of the left hand under the beam of the right hand)
    if getattr(sy, 'opus', False):
        for ev in events:
            if not ev.heads or not ev.beam_ids or not all(S[0].bottom < h.g.cy < S[1].top for h in ev.heads):
                continue
            mates = [o for o in events if o is not ev and set(o.beam_ids) & set(ev.beam_ids)]
            # (not a note just under or over its own staff, far from the other one - Classic28 Impromptu op.90-2
            #  m81: the C4 of the right hand at the end of a run beamed from the left hand; in the other staff it
            #  would stand on more than three ledger lines)
            if mates and all(o.staff != ev.staff for o in mates) and \
                    all(-7 <= S[mates[0].staff].pos(h.g.cy) <= 15 for h in ev.heads):
                ev.staff = mates[0].staff
                for h in ev.heads:
                    h.staff, h.pos = ev.staff, S[ev.staff].pos(h.g.cy)
    # --- grace notes: small heads with a short stem (with or without a slash)
    gst = [s_ for s_ in strokes if s_.ops == 'l' and s_.w < 0.05 and not s_.used and s_.width < 0.75 and 0.9 * sp < s_.h < 4 * sp]
    gby = {}
    for h in [h for h in heads if h.grace]:
        best = None
        for i, s_ in enumerate(gst):
            if not (s_.y0 - 0.5 * sp <= h.g.cy <= s_.y1 + 0.5 * sp): continue
            d = min(abs(s_.x0 - h.g.x0), abs(s_.x0 - h.g.x1))
            if d < 0.25 * sp and (best is None or d < best[0]): best = (d, i)
        gby.setdefault(best[1] if best else ('n', id(h)), []).append(h)
    for key, hs in gby.items():
        hs.sort(key=lambda h: h.g.cy)
        ev = Event(min(h.g.x0 for h in hs), hs[0].staff, hs, grace=True)
        if not isinstance(key, tuple):
            s_ = gst[key]; s_.used = True
            up = (hs[0].g.cy - s_.y0) > (s_.y1 - hs[-1].g.cy)
            ev.stem = 'up' if up else 'down'; ev.y = s_.y0 if up else s_.y1
            ev.beams = 1
            for bi, b in enumerate(beams):
                if b.x0 - 0.25 * sp <= s_.x0 <= b.x1 + 0.25 * sp and abs(_beam_y(b, s_.x0) - ev.y) < 0.8 * sp:
                    ev.beams = max(ev.beams, 2 if any(o is not b and abs(o.x0 - b.x0) < 2 * sp and abs(o.cy - b.cy) < 1.2 * sp for o in beams) else 1)
            for f in flags:
                if abs(f.x0 - s_.x0) < 0.4 * sp and min(abs(f.y0 - ev.y), abs(f.y1 - ev.y)) < 0.8 * sp: f.used = True
            for t in strokes:      # slash
                if t.ops == 'l' and not t.used and 0.3 * sp < t.w < 2.5 * sp and 0.3 * sp < t.h < 2.5 * sp and \
                        abs(t.cx - s_.x0) < 1.5 * sp and s_.y0 - sp < t.cy < s_.y1 + sp:
                    t.used = True
        events.append(ev)
    for b in beams: b.used = True
    # whole notes: those in the same column form one chord
    wh = sorted([h for h in heads if h.kind == 'whole'], key=lambda h: (h.staff, h.g.x0))
    for h in wh:
        for ev in events:
            if ev.heads and ev.heads[0].kind == 'whole' and ev.staff == h.staff and abs(ev.x - h.g.x0) < 0.8 * sp:
                ev.heads.append(h); break
        else:
            events.append(Event(h.g.x0, h.staff, [h]))
    # --- dots (augmentation dot / staccato)
    for g in glyphs:
        if g.name != 'dot' or g.used or g.w > 0.6 * sp:
            continue
        for ev in events:
            if not ev.heads: continue
            xr = max(h.g.x1 for h in ev.heads)
            hit = [h for h in ev.heads if abs(g.cy - h.g.cy) < 0.65 * sp and
                   (0.05 * sp < g.cx - h.g.x1 < 1.5 * sp or 0.05 * sp < g.cx - xr < 1.5 * sp)]
            if hit:
                min(hit, key=lambda h: abs(g.cy - h.g.cy)).dots = 1; g.used = True; break
    # the dot of a note of two voices belongs to the longer one (the one without a beam or a flag)
    owner_d = {id(h): ev for ev in events for h in ev.heads}
    for a_, b_ in twins:
        ea, eb = owner_d.get(id(a_)), owner_d.get(id(b_))
        if ea is None or eb is None or a_.dots == b_.dots:
            continue
        dotted, plain = (a_, b_) if a_.dots else (b_, a_)
        if owner_d[id(dotted)].beams > 0 and owner_d[id(plain)].beams == 0:
            plain.dots, dotted.dots = dotted.dots, 0
    for ev in events:
        ev.dots = max((h.dots for h in ev.heads), default=0)
    for g in glyphs:
        if g.name == 'dot' and not g.used and g.w <= 0.6 * sp:
            for ev in events:
                hs = ev.heads
                if any(abs(g.cx - h.g.cx) < 0.45 * sp and 0.5 * sp < abs(g.cy - h.g.cy) < 2 * sp for h in hs) or (
                        hs and ev.stem and abs(g.cx - hs[0].g.cx) < 0.9 * sp and abs(g.cy - ev.y) < 1.4 * sp):
                    ev.staccato = True; g.used = True; break
    # --- rests
    for g in glyphs:
        if g.name in ('rest_q', 'rest_8', 'rest_16', 'rest_32', 'rest_half', 'rest_whole'):
            st = sy.staff_of(g.cy)
            ev = Event(g.x0, st, rest={'rest_q': 'quarter', 'rest_8': 'eighth', 'rest_16': '16th', 'rest_32': '32nd',
                                       'rest_half': 'half', 'rest_whole': 'whole'}[g.name], y=g.cy)
            ev.ybox = (g.y0, g.y1)
            for d in glyphs:
                if d.name == 'dot' and not d.used and 0 < d.cx - g.x1 < 1.2 * sp and abs(d.cy - g.cy) < 1.2 * sp:
                    # (not the staccato dot above or below the next note)
                    if finale_page and any(abs(d.cx - h.g.cx) < 0.45 * sp for h in heads):
                        continue
                    ev.dots = 1; d.used = True
            events.append(ev); g.used = True
    for s in fills:
        if s.ops == 'r' and 0.9 * sp < s.w < 1.6 * sp and 0.35 * sp < s.h < 0.7 * sp and not s.used:
            st = sy.staff_of(s.cy)
            if S[st].dist(s.cy) > 0: continue
            line_above = min(S[st].ys, key=lambda y: abs(y - s.y0))
            kind = 'whole' if abs(line_above - s.y0) < 0.15 * sp else 'half'
            events.append(Event(s.x0, st, rest=kind, y=s.cy)); s.used = True
    # (Sibelius) a rest between the staves belongs to the staff of the note right after it (Classic21 Prelude m1
    # and m18: the sixteenth rest of the middle voice of the left hand, above the lower staff, and the dotted
    # eighth after it; the notes of the other hand begin later)
    if getattr(sy, 'opus', False) and len(S) > 1:
        for ev in events:
            # (the whole rest between the staves: not a rest reaching into the lower staff - Valse op.64-2 m13: the
            #  quarter rest at the top of the lower staff, over the dotted half note of the left hand)
            y0, y1 = getattr(ev, 'ybox', (ev.y, ev.y))
            if not ev.rest or not (S[0].bottom < y0 and y1 < S[1].top):
                continue
            near = [(round((o.x - ev.x) / (0.5 * sp)), abs(h.g.cy - ev.y), h.staff) for o in events
                    if o.heads and not o.grace and 0.3 * sp < o.x - ev.x < 4 * sp for h in o.heads]
            if near:
                ev.staff = min(near)[2]
    # --- durations
    base = {'whole': F(4), 'half': F(2), 'quarter': F(1), 'eighth': F(1, 2), '16th': F(1, 4), '32nd': F(1, 8)}
    for ev in events:
        if ev.rest:
            d = base[ev.rest]
        else:
            k = ev.heads[0].kind
            d = F(4) if k == 'whole' else F(2) if k == 'half' else F(1, 2 ** ev.beams)
        if ev.dots: d = d * F(3, 2)
        if ev.grace: d = F(0)
        ev.dur = d
    # --- beam groups (beam begin/continue/end)
    groups = {}
    for ev in events:
        if ev.beam_ids:
            main = max(ev.beam_ids, key=lambda bi: beams[bi].w)
            groups.setdefault(main, []).append(ev)
    for grp in groups.values():
        grp.sort(key=lambda e: e.x)
        n = len(grp)
        for i, ev in enumerate(grp):
            for lvl in range(1, ev.beams + 1):
                prev = i > 0 and grp[i - 1].beams >= lvl
                nxt = i < n - 1 and grp[i + 1].beams >= lvl
                ev.beam_tags[lvl] = ('continue' if prev and nxt else 'begin' if nxt else 'end' if prev
                                     else ('backward hook' if i == n - 1 or (i > 0 and grp[i - 1].dots) else 'forward hook'))
    # --- clefs, time signature, accidentals
    for g in glyphs:
        if g.name in ('clef_g', 'clef_f'):
            m = measure_at(g.cx); st = sy.staff_of(g.cy)
            if g.x0 - m.x0 < 3 * sp:
                m.clefs[st] = g.name[-1].upper()
            else:
                m.directions.append((g.x0, st, 'clef', g.name[-1].upper()))
            g.used = True
    tdig = sorted([g for g in glyphs if g.name in DIGITS and 1.7 * sp < g.h < 2.4 * sp and
                   S[sy.staff_of(g.cy)].dist(g.cy) == 0 and sy.staff_of(g.cy) == 0], key=lambda g: g.cy)
    if len(tdig) >= 2:
        m = measure_at(tdig[0].cx)
        # (a number of two digits side by side, as the 12 of 12/8: the digits of one row make one number)
        top = sorted([g for g in tdig if abs(g.cy - tdig[0].cy) < 0.5 * sp and abs(g.cx - tdig[0].cx) < 2 * sp],
                     key=lambda g: g.cx)
        low = sorted([g for g in tdig if g not in top and abs(g.cx - top[0].cx) < 3 * sp], key=lambda g: g.cy)
        low = sorted([g for g in low if abs(g.cy - low[0].cy) < 0.5 * sp], key=lambda g: g.cx) if low else []
        if low:
            num = lambda gs: int(''.join(str(DIGITS[g.name]) for g in gs))
            m.time = (num(top), num(low), None)
    for g in glyphs:
        if g.name in DIGITS and 1.7 * sp < g.h < 2.4 * sp and S[sy.staff_of(g.cy)].dist(g.cy) == 0:
            g.used = True
        if g.name == 'time_common':
            measure_at(g.cx).time = (4, 4, 'common'); g.used = True
    accs = [g for g in glyphs if g.name in ('sharp', 'flat', 'natural', 'dsharp', 'dflat')]
    for m in sy.measures:
        runs_ = {}
        for st in (0, 1):
            cl = [g for g in glyphs if g.name in ('clef_g', 'clef_f') and sy.staff_of(g.cy) == st and 0 <= g.x0 - m.x0 < 3 * sp]
            x = cl[0].x1 if cl else m.x0
            run = []
            for g in sorted([g for g in accs if sy.staff_of(g.cy) == st and m.x0 <= g.cx < m.x1], key=lambda g: g.x0):
                ay = g.cy if g.name != 'flat' else g.y1 - 0.5 * sp
                note_right = any(h.staff == st and -0.3 * sp < h.g.x0 - g.x1 < 1.5 * sp and abs(h.g.cy - ay) < 0.3 * sp for h in heads)
                # (a key signature is of sharps or of flats, after the naturals cancelling the old one: a flat after
                #  sharps is an accidental of the first chord - Classic28 Impromptu op.90-2 m165, the A flat of a
                #  chord with four accidentals right after the key signature of two sharps)
                kinds = {r.name for r in run if r.name != 'natural'}
                mixed = (kinds and g.name not in kinds) or (g.name == 'natural' and kinds)
                if g.x0 - x < 1.6 * sp and not note_right and not mixed:
                    run.append(g); x = g.x1
                else:
                    break
            if getattr(sy, 'finale', False) or getattr(sy, 'image', False):
                runs_[st] = run
            elif run:
                for g in run: g.used = True
                if st == 0:
                    real = [g for g in run if g.name != 'natural']
                    m.key = (len(real) if real[0].name == 'sharp' else -len(real)) if real else 0
        # (scores made by Finale, and pages stored as images) a key signature stands in both staves; the accidentals of a chord right after
        # the barline do not
        if runs_ and runs_[0] and len(runs_[0]) == len(runs_[1]):
            for g in runs_[0] + runs_[1]: g.used = True
            real = [g for g in runs_[0] if g.name != 'natural']
            m.key = (len(real) if real[0].name == 'sharp' else -len(real)) if real else 0
    for g in sorted(accs, key=lambda g: -g.x0):
        if g.used: continue
        st = sy.staff_of(g.cy)
        # the "body" of the symbol: the middle of the sharp/natural, the lower bowl of the flat
        ay = g.cy if g.name not in ('flat', 'dflat') else g.y1 - 0.5 * sp
        if getattr(g, 'oy', None) is not None:
            ay = g.oy                       # (a character of a music font: its base line is the line of its note)
        # (a head between the staves may belong to the farther staff: its accidental stands next to it all the same)
        # (the accidentals of a chord stand in columns: one farther from its head by the ones between them -
        #  Classic28 Impromptu op.90-2 m165, four accidentals before a chord)
        # (only the accidentals of the same chord count: not a key signature changing in the measure before it -
        #  Pathetique 2nd mov. m42)
        def reach(h):
            if not getattr(sy, 'opus', False):
                return 3.2 * sp     # (checked only on scores made by Sibelius)
            between = [o for o in accs if o is not g and g.x1 <= o.x0 and o.x1 <= h.g.x0 + 0.3 * sp and
                       abs(o.cy - g.cy) < 4 * sp and sy.staff_of(o.cy) == st and
                       getattr(o, 'head', None) is not None and abs(o.head.g.x0 - h.g.x0) < 1.5 * sp]
            return 3.2 * sp + 1.6 * sp * len({round(o.x0 / (0.5 * sp)) for o in between})
        cand = [h for h in heads if (h.staff == st or S[0].bottom < h.g.cy < S[1].top) and
                -0.3 * sp < h.g.x0 - g.x1 < reach(h) and abs(h.g.cy - ay) < 0.3 * sp and h.accidental is None]
        if cand:
            h = min(cand, key=lambda h: h.g.x0)
            h.accidental = g.name; g.used = True; g.head = h
    for g in accs:
        if not g.used:
            m = measure_at(g.cx)
            xs = [e.x for e in events if m.x0 <= e.x < m.x1]
            if g.x1 < min(xs or [m.x1]) or (m is sy.measures[-1] and g.x0 > max(xs or [m.x0]) + 2 * sp): g.used = True
    # --- (Sibelius) a turn between two notes, above the upper staff or below the lower one, with no note under
    # it: a delayed turn, after the note before it in that staff (Invention 9, m16; Invention 11, m10); its
    # fingering stands over it (see below)
    delayed = []
    if getattr(sy, 'opus', False):
        for g in glyphs:
            if g.name != 'turn' or g.used:
                continue
            st = 0 if g.cy < S[0].top else 1 if g.cy > S[1].bottom else None
            if st is None:
                continue
            row = [e for e in events if e.heads and not e.grace and e.staff == st]
            if any(abs(e.x + 0.6 * sp - g.cx) < 0.9 * sp for e in row):
                continue
            before = [e for e in row if e.x + 0.6 * sp < g.cx and g.cx - e.x < 6 * sp]
            after = [e for e in row if e.x + 0.6 * sp > g.cx]
            if not before or not after:
                continue
            e = max(before, key=lambda e: e.x)
            e.delayed_turn = True; g.used = True    # (the note may have an ornament of its own too)
            delayed.append((g, e, st))
    # --- fingering: small digits
    owner_f = {id(h): ev for ev in events for h in ev.heads}
    fd = [g for g in glyphs if g.name in DIGITS and not g.used and 0.9 * sp < g.h < 1.5 * sp]
    # (Sibelius) digits side by side, close together ("3 2" over a mordent, "1 32"): the fingers of one
    # note one after the other (a change of fingers, an ornament) - one group, put on one note
    fd.sort(key=lambda g: (round(g.cy / (0.5 * sp)), g.x0))
    grouped = []
    for g in fd:
        last = grouped[-1] if grouped else None
        if last is not None and getattr(sy, 'opus', False) and abs(last[-1].cy - g.cy) < 0.3 * sp and \
                0 <= g.x0 - last[-1].x1 < 0.75 * sp:
            last.append(g)
        else:
            grouped.append([g])
    fd = []
    for grp in grouped:
        if len(grp) == 1:
            fd.append(grp[0])
            continue
        unit = Glyph('fing_group', min(g.x0 for g in grp), min(g.y0 for g in grp), max(g.x1 for g in grp),
                     max(g.y1 for g in grp))
        unit.digits = grp
        fd.append(unit)
    fd.sort(key=lambda g: (round(g.cx / (0.7 * sp)), g.cy))
    cols = []
    for g in fd:
        for c in cols:
            if abs(c[-1].cx - g.cx) < 0.6 * sp and 0 < g.y0 - c[-1].y1 < 0.9 * sp:
                c.append(g); break
        else:
            cols.append([g])
    for c in cols:
        cx = sum(g.cx for g in c) / len(c); cy = (c[0].y0 + c[-1].y1) / 2
        cand = [h for h in heads if abs(h.g.cx - cx) < 1.3 * sp] or [h for h in heads if abs(h.g.cx - cx) < 2.8 * sp and abs(h.g.cy - cy) < 6 * sp]
        # (the fingering over a delayed turn: of the note of the turn)
        turn = next((t for t in delayed if abs(t[0].cx - cx) < 1.0 * sp and
                     (0 < t[0].cy - cy < 3 * sp if t[2] == 0 else 0 < cy - t[0].cy < 3 * sp)), None)
        if turn is not None and not any(abs(h.g.cx - cx) < 0.9 * sp for h in cand):
            hs = sorted(turn[1].heads, key=lambda h: h.g.cy)
            h = hs[0] if turn[2] == 0 else hs[-1]
            digits = getattr(c[0], 'digits', None) if len(c) == 1 else None
            h.fingering = tuple(DIGITS[d.name] for d in digits) if digits else DIGITS[c[0].name] if len(c) == 1 else \
                tuple(DIGITS[g.name] for g in c)
            for g in c:
                g.used = True
                for d in getattr(g, 'digits', ()):
                    d.used = True
            h.fing_place = 'above' if turn[2] == 0 else 'below'
            continue
        if not cand:
            sy.measures[0].warnings.append(f"ujjrend-szam parositatlan x={cx:.0f} y={cy:.0f}"); continue
        if cy < S[0].top: st = 0
        elif cy > S[1].bottom: st = 1
        else: st = min(cand, key=lambda h: abs(h.g.cy - cy)).staff
        col = sorted([h for h in cand if h.staff == st], key=lambda h: h.g.cy)
        if not col:
            col = sorted(cand, key=lambda h: h.g.cy)
        dxmin = min(abs(h.g.cx - cx) for h in col)
        col = [h for h in col if abs(h.g.cx - cx) < dxmin + 0.75 * sp]
        evs_ = {id(owner_f[id(h)]) for h in col if id(h) in owner_f}
        col = sorted([h for h in heads if h.staff == col[0].staff and (h in col or id(owner_f.get(id(h))) in evs_)], key=lambda h: h.g.cy)
        above = cy < col[0].g.cy if len(col) == 1 else abs(cy - col[0].g.cy) < abs(cy - col[-1].g.cy)
        tgt = col[:len(c)] if above else col[-len(c):]
        for g, h in zip(c if above else c[-len(tgt):], tgt):
            digits = getattr(g, 'digits', None)
            if digits:
                h.fingering = tuple(DIGITS[d.name] for d in digits)
                for d in digits:
                    d.used = True
            else:
                h.fingering = DIGITS[g.name]
            g.used = True
            h.fing_place = 'above' if cy < h.g.cy else 'below'
    # --- dynamics and text marks
    for g in glyphs:
        if g.name.startswith('dyn_'):
            measure_at(g.x0).directions.append((g.x0, 0, 'dynamics', g.name[4:])); g.used = True
        elif g.name.startswith('txt_'):
            above = g.cy < S[0].top
            ws = 1 if g.cy > S[1].top else 0
            measure_at(g.x0).directions.append((g.x0, ws, 'words', {'cresc': 'cresc.', 'dim': 'dim.', 'rit': 'rit.'}[g.name[4:]],
                                                'above' if above else 'below',
                                                round((S[ws].top - g.y1) / sp * 10), sp))
            g.used = True
        elif g.name in ('ped', 'ped_up'):
            measure_at(g.x0).directions.append((g.x0, 1, 'pedal', 'start' if g.name == 'ped' else 'stop')); g.used = True
        elif g.name in ('coda', 'segno'):
            # (a segno drawn over a barline marks the measure beginning there)
            m_ = measure_at(g.x0 + (3 * sp if g.name == 'segno' else 0))
            m_.directions.append((max(g.x0, m_.x0) if g.name == 'segno' else g.x0, 0, g.name, '')); g.used = True
        elif g.name in ('accent', 'fermata', 'stacciss') or (g.ops == 'llllllll' and 1.1 * sp < g.w < 1.7 * sp and abs(g.w - g.h) < 0.3 * sp):
            if g.name == '?': g.name = 'marcato'
            cand = [e for e in events if e.heads or g.name == 'fermata']
            if cand:
                val = True
                if g.name == 'fermata':
                    val = 'upright'
                    ch = getattr(g, 'char', None)
                    if ch is not None:
                        # (a character of a music font tells the direction: U above the note, u below it)
                        if ch in ('u', '\uf075'): val = 'inverted'
                    else:
                        try:
                            cs = _contours(g.src) if g.src is not None else []
                            boxes = [b for b in (_bbox([c]) for c in cs) if g.x0 - .5 <= b[0] and b[2] <= g.x1 + .5 and g.y0 - .5 <= b[1] and b[3] <= g.y1 + .5]
                            dot = min(boxes, key=lambda b: (b[2] - b[0]) * (b[3] - b[1])) if len(boxes) > 1 else None
                            if dot is not None and (dot[1] + dot[3]) / 2 < g.cy: val = 'inverted'
                        except Exception:
                            pass
                    # a fermata stands outside its chord: an upright one above every head, an inverted one below
                    # them (the fermata between the staves belongs to the lower staff, though the stem end of the
                    # chord above it may be nearer)
                    out = [e for e in cand if not e.heads or (g.cy > max(h.g.cy for h in e.heads) if val == 'inverted'
                                                              else g.cy < min(h.g.cy for h in e.heads))]
                    cand = out or cand
                e = min(cand, key=lambda e: abs(e.x + 0.6 * sp - g.cx) + 0.25 * min([abs(h.g.cy - g.cy) for h in e.heads] + [abs(e.y - g.cy)]))
                setattr(e, g.name, val); g.used = True

    # --- ornaments (trill, mordent, turn): on the nearest note of the system
    for g in glyphs:
        if g.name in ('trill', 'mordent', 'mordent_lower', 'turn') and not g.used:
            cand = [e for e in events if e.heads and not e.grace and abs(e.x + 0.6 * sp - g.cx) < 1.5 * sp]
            if cand:
                e = min(cand, key=lambda e: abs(e.x + 0.6 * sp - g.cx) + 0.25 * min([abs(h.g.cy - g.cy) for h in e.heads] + [abs(e.y - g.cy)]))
                e.ornament = g.name; g.used = True

    # --- tenuto: short horizontal line above/below the head
    for s_ in fills:
        if s_.ops == 'r' and 0.8 * sp < s_.w < 1.6 * sp and s_.h < 0.22 * sp and not s_.used:
            cand = [e for e in events if e.heads and abs(e.x + 0.6 * sp - s_.cx) < 0.8 * sp and
                    min([abs(h.g.cy - s_.cy) for h in e.heads] + [abs(e.y - s_.cy)]) < 2.2 * sp]
            if cand:
                min(cand, key=lambda e: abs(e.x + 0.6 * sp - s_.cx)).tenuto = True; s_.used = True
    # --- arpeggio
    for g in glyphs:
        if g.name == 'arpeggio':
            for ev in events:
                if ev.heads and 0 < ev.x - g.x1 < 2.2 * sp and any(g.y0 - sp < h.g.cy < g.y1 + sp for h in ev.heads):
                    ev.arpeggio = True; g.used = True
    arp = [g for g in glyphs if g.name == 'arpeggio' and g.used]
    for g in glyphs:
        if g.name == 'arpeggio' and not g.used and any(abs(a.x0 - g.x0) < 0.5 * sp for a in arp): g.used = True
    # --- tuplets: duplet (2 notes instead of 3), triplet (3 notes instead of 2)
    for g in glyphs:
        if g.name in ('tuplet2', 'tuplet3', 'tuplet4', 'tuplet5', 'tuplet6', 'tuplet8'):
            n = int(g.name[-1])
            # (6: two triplets under one number; 4 notes instead of 3, 5 instead of 4, 8 instead of 6)
            ratio = {2: (2, 3), 4: (4, 3), 5: (5, 4), 8: (8, 6)}.get(n, (3, 2))
            # the measure number above the beginning of the system ("12", "26") is no tuplet
            # (the beginning may be read too far to the right: Classic28, digits in the middle of the system)
            if -2 * sp < g.x0 - sy.x0 < 3 * sp and g.y1 < sy.staves[0].top: continue
            hooks = [s_ for s_ in strokes if s_.ops == 'll' and not s_.used and abs(s_.cy - g.cy) < 1.5 * sp and abs(s_.cx - g.cx) < 7 * sp
                     and s_.w < 5 * sp]
            # (the notes under a larger number spread wider; their number stands nearer to them than to the
            #  other staff)
            reach = 8 * sp if n in (2, 3, 6) else 14 * sp
            cand = [e for e in events if (e.heads or e.rest) and abs(e.x + 0.6 * sp - g.cx) < reach and e.tuplet is None]
            if not cand:
                continue
            def vd(e):
                ys = [h.g.cy for h in e.heads] + ([e.y] if e.stem or e.rest else [])
                return min(abs(y - g.cy) for y in ys)
            near = min(cand, key=lambda e: abs(e.x + 0.6 * sp - g.cx) + 0.6 * vd(e))
            same = [e for e in cand if e.staff == near.staff and (e.stem == near.stem or e.rest or near.rest)]
            grp = [e for e in same if near.beam_ids and set(e.beam_ids) & set(near.beam_ids)]
            if n not in (2, 3, 6) and len(grp) != n:
                # (a larger number over notes without a beam: the n notes one after the other in a staff, centred
                #  under or over it, whose stem ends are the nearest to it)
                best = None
                for st_ in (0, 1):
                    row = sorted([e for e in cand if e.staff == st_ and not e.grace], key=lambda e: e.x)
                    for k in range(len(row) - n + 1):
                        run = row[k:k + n]
                        mid = (run[0].x + run[-1].x) / 2 + 0.6 * sp
                        c = abs(mid - g.cx) + sum(vd(e) for e in run) / n
                        if best is None or c < best[0]:
                            best = (c, run)
                if best:
                    grp = best[1]
            if len(grp) != n:
                grp = sorted(same, key=lambda e: abs(e.x + 0.6 * sp - g.cx))[:n]
            grp.sort(key=lambda e: e.x)
            for e in grp:
                e.dur = e.dur * F(ratio[1], ratio[0]); e.tuplet = ratio
            grp[0].tuplet_start = True; grp[-1].tuplet_stop = True
            for s_ in hooks: s_.used = True
            g.used = True
    # --- slurs and ties (lens-shaped filled curves)
    owner = {id(h): ev for ev in events for h in ev.heads}
    first_x = min([e.x for e in events] or [sy.x0]); last_x = max([e.x for e in events] or [sy.x1])
    sy.curves = []
    seen_curves = set()
    for s_ in fills:
        # (Sibelius: a slur over a whole line can be higher - Valse op.64-2 m126, m177: 9.2 spaces)
        too_high = 14 * sp if getattr(sy, 'opus', False) and s_.w > 30 * sp else 9 * sp
        if s_.ops not in ('cc', 'clcl', 'clc') or s_.h > too_high or s_.w < 0.9 * sp or (s_.w < 1.5 * s_.h and s_.h > 5 * sp) or s_.used:
            continue
        pts = [(p.x, p.y) for it in s_.items for p in (it[1], it[-1])]
        L = min(pts); R = max(pts)
        # (the same curve drawn twice: once)
        key = (round(L[0]), round(L[1]), round(R[0]), round(R[1]), s_.cy < (L[1] + R[1]) / 2)
        if key in seen_curves:
            s_.used = True
            continue
        seen_curves.add(key)

        def pick(tip, left, far=False):
            best = None
            for h in heads:
                if far:
                    # (Sibelius: the end of a slur under a beamed group, below the last note, whose head is high
                    #  in the staff - Classic28 Impromptu op.90-2 m87: the slur under the low notes of the left
                    #  hand, ending at the last note of the group)
                    if abs(h.g.cx - tip[0]) < 1.0 * sp and abs(h.g.cy - tip[1]) < 5 * sp and \
                            (best is None or abs(h.g.cy - tip[1]) < best[0]):
                        best = (abs(h.g.cy - tip[1]), h)
                    continue
                dx = h.g.cx - tip[0]
                # (a curve after a dotted note begins after the dot - Classic28 Impromptu op.90-2 m165: the ties
                #  of a dotted half chord)
                dots = max(h.dots, owner[id(h)].dots or 0) if left else 0
                if abs(dx) > (1.9 + 1.3 * dots) * sp or (left and dx > 1.0 * sp) or (not left and dx < -1.0 * sp):
                    continue
                dy = min(abs(h.g.cy - tip[1]), abs(owner[id(h)].y - tip[1]) if owner[id(h)].stem else 1e9)
                if dy > 2.6 * sp:
                    continue
                c = abs(dx) + 0.5 * abs(h.g.cy - tip[1]) + 0.3 * dy
                if best is None or c < best[0]:
                    best = (c, h)
            return best[1] if best else None
        a, b = pick(L, True), pick(R, False)
        if getattr(sy, 'opus', False) and a is not None and b is None and not (R[0] > last_x + 0.5 * sp):
            b = pick(R, False, far=True)
        # a short curve between two heads of the same pitch, at their height, is the tie of these two notes: of
        # the ties of a chord, one under the other, each one finds its own notes (the nearest head alone may
        # be another note of the chord, and the tie became a slur)
        paired = False
        if getattr(sy, 'image', False) and R[0] - L[0] < 8 * sp:
            def at(tip, left):
                # (the tie begins and ends at its heads: between the middle of the head and a little beyond its edge)
                return [h for h in heads if abs(h.g.cy - tip[1]) < 1.1 * sp and
                        (h.g.cx - 0.3 * sp <= tip[0] <= h.g.x1 + 0.6 * sp if left else h.g.x0 - 0.6 * sp <= tip[0] <= h.g.cx + 0.3 * sp)]
            pairs = [(abs(ha.g.cx - L[0]) + abs(hb.g.cx - R[0]) + abs(ha.g.cy - L[1]) + abs(hb.g.cy - R[1]), id(ha), ha, hb)
                     for ha in at(L, True) for hb in at(R, False)
                     if ha is not hb and ha.staff == hb.staff and ha.pos == hb.pos and owner[id(ha)] is not owner[id(hb)] and hb.g.cx > ha.g.cx + sp]
            if pairs:
                _, _, a, b = min(pairs, key=lambda q: q[:2])
                paired = True
        # (Sibelius: a level short curve is a tie: if the head found at one end has another pitch, but a head of
        #  the pitch of the other end stands in the same place, it is that one - Valse op.64-2 m160: the G# held
        #  under the E of the upper voice)
        if getattr(sy, 'opus', False) and a is not None and b is not None and R[0] - L[0] < 10 * sp and \
                abs(L[1] - R[1]) < 0.3 * sp and (a.staff, a.pos) != (b.staff, b.pos):
            twin = [h for h in heads if h.staff == b.staff and h.pos == b.pos and abs(h.g.cx - a.g.cx) < 1.5 * sp and h is not b]
            if twin:
                a = twin[0]
            else:
                twin = [h for h in heads if h.staff == a.staff and h.pos == a.pos and abs(h.g.cx - b.g.cx) < 1.5 * sp and h is not a]
                if twin: b = twin[0]
        if a is not None and b is not None and a is b:
            # stub of a curve crossing the system break: it is on one side of the head
            if R[0] <= a.g.cx + 0.3 * sp and L[0] < a.g.x0: a = None
            elif L[0] >= a.g.cx - 0.3 * sp and R[0] > a.g.x1: b = None
            else: continue
        # (Sibelius: the rest of a slur from the line before begins right at the first note, or a little before it -
        #  Valse op.64-2 m50, m61)
        if a is None and not (L[0] < first_x - (0 if getattr(sy, 'opus', False) else 0.5 * sp)):
            sy.measures[0].warnings.append(f"iv kezdete parositatlan x={L[0]:.0f} y={L[1]:.0f}"); continue
        if b is None and not (R[0] > last_x + 0.5 * sp):
            sy.measures[0].warnings.append(f"iv vege parositatlan x={R[0]:.0f} y={R[1]:.0f}"); continue
        s_.used = True
        # (Sibelius: a tie starts and ends above or below the middle of its heads, as a slur does - a short
        #  curve between two notes of the same pitch is their tie, see link_curves)
        if getattr(sy, 'opus', False) and R[0] - L[0] < 10 * sp:
            paired = True
        # the curve bulges upwards if its middle is above its ends
        over = s_.cy < (L[1] + R[1]) / 2
        sy.curves.append({'a': a, 'b': b, 'ea': owner.get(id(a)), 'eb': owner.get(id(b)), 'y': s_.cy, 'L': L, 'R': R,
                          'over': over, 'paired': paired})
    # --- volta (1st / 2nd ending): horizontal line above the upper staff + large number
    vd = [g for g in glyphs if g.name in DIGITS and not g.used and g.cy < S[0].top and
          (1.5 * sp <= g.h < 2.3 * sp or getattr(g, 'volta', False))]
    segs = [s_ for s_ in strokes if not s_.used and not s_.dashed and s_.w > 3 * sp and s_.y0 < S[0].top - 1.2 * sp and
            ((s_.ops == 'l' and s_.h < 0.05) or (s_.ops in ('ll', 'lll') and s_.h < 4 * sp and _has_vertical(s_)))]
    if os.environ.get('P2M_TRACE') == 'volta':
        print('VOLTA sp', round(sp, 2), 'top', round(S[0].top), [(g.name, round(g.x0), round(g.cy), round(g.h / sp, 2), g.used) for g in glyphs if g.name in DIGITS and g.cy < S[0].top],
              [(round(s_.x0), round(s_.x1), round(s_.y0)) for s_ in segs], [(round(m.x0), round(m.x1)) for m in sy.measures])
    for s_ in segs:
        num = [g for g in vd if s_.x0 - sp < g.x0 < s_.x0 + 4 * sp and 0 < g.cy - s_.y0 < 3 * sp]
        n = DIGITS[num[0].name] if num else 'cont'
        for g in num:
            g.used = True
            for d in glyphs:
                if d.name == 'dot' and 0 < d.cx - g.x1 < sp and abs(d.y1 - g.y1) < 0.4 * sp: d.used = True
        for m in sy.measures:
            ov = min(m.x1, s_.x1) - max(m.x0, s_.x0)
            if ov > 0.5 * (m.x1 - m.x0):
                # (a numbered bracket takes the measure from a longer line that ran over it: the lines of two
                # brackets next to each other may be read as one)
                m.volta = n if (n != 'cont' and m.volta in (None, 'cont') and not any(mm.volta == n for mm in sy.measures)) else (m.volta or 'cont')
        s_.used = True
    for s_ in strokes:   # the vertical hook of the volta
        if s_.ops == 'l' and s_.w < 0.05 and not s_.used and s_.y1 < S[0].top + 0.5 * sp and any(abs(s_.y0 - v.y0) < sp for v in segs):
            s_.used = True
    # --- 8va / 8vb dashed line: the notes of its staff sound an octave higher/lower
    for s_ in strokes:
        if not (s_.dashed and s_.ops == 'l' and s_.h < 0.05 and (s_.w > 2 * sp or getattr(s_, 'ott_cont', False))) or s_.used:
            continue
        st = 0 if abs(s_.y0 - S[0].top) < abs(s_.y0 - S[1].bottom) and s_.y0 < S[1].top else 1
        if s_.y0 < S[st].top:
            sh = 1
        elif s_.y0 > S[st].bottom:
            sh = -1
        else:
            continue
        x_from = s_.x0 - 5 * sp
        start = s_.x0 - 0.8 * sp
        for g in glyphs:      # the "(8va)" text at the start of the line: valid from here
            if x_from <= g.cx <= s_.x0 + sp and abs(g.cy - s_.y0) < 2.2 * sp and (not g.used or g.name in DIGITS or g.name == 'parens'):
                g.used = True
                start = min(start, g.x0 - 0.6 * sp)
        for t in strokes:     # closing hook
            if t is not s_ and t.ops == 'l' and t.w < 0.05 and abs(t.x0 - s_.x1) < 0.6 * sp and min(abs(t.y0 - s_.y0), abs(t.y1 - s_.y0)) < 0.3 * sp:
                t.used = True
        for h in heads:
            if h.staff == st and start <= h.g.cx <= s_.x1 + 0.5 * sp:
                h.ott = sh; h.ott_line = True
        s_.used = True
    # --- crescendo / decrescendo hairpin: two lines meeting at one point
    hp = [s_ for s_ in strokes if s_.ops == 'l' and not s_.used and s_.w > 2 * sp and 0.02 < s_.h < 1.3 * sp]
    hp.sort(key=lambda s_: (round(s_.x0), s_.y0))
    for s_ in strokes:
        if s_.ops == 'll' and not s_.used and s_.w > 2 * sp and s_.h < 2 * sp and not _has_vertical(s_):
            pts = [(p.x, p.y) for it in s_.items for p in it[1:]]
            vertex = pts[1]
            kind = 'crescendo' if abs(vertex[0] - s_.x0) < abs(vertex[0] - s_.x1) else 'diminuendo'
            # (Opus scores: 1 = the hairpin stands below the lower staff, 0 = between the staves)
            lane = 1 if getattr(sy, 'opus', False) and s_.cy > S[1].bottom else 0
            measure_at(s_.x0).directions.append((s_.x0, lane, 'wedge', kind))
            measure_at(s_.x1 - 0.5 * sp).directions.append((s_.x1, lane, 'wedge', 'stop'))
            s_.used = True
    done = set()
    for i, a in enumerate(hp):
        if i in done: continue
        for j in range(i + 1, len(hp)):
            b = hp[j]
            if j in done or abs(a.x0 - b.x0) > 0.5 * sp or abs(a.x1 - b.x1) > 0.5 * sp or abs(a.cy - b.cy) > 1.5 * sp:
                continue
            pa = [(p.x, p.y) for p in a.items[0][1:]]; pb = [(p.x, p.y) for p in b.items[0][1:]]
            la, ra = min(pa), max(pa); lb, rb = min(pb), max(pb)
            kind = 'crescendo' if abs(la[1] - lb[1]) < abs(ra[1] - rb[1]) else 'diminuendo'
            # lines that do not meet: the piece of a hairpin broken at the end of the system (joined in join_wedges)
            opened = ('open',) if min(abs(la[1] - lb[1]), abs(ra[1] - rb[1])) > 0.15 * sp else ()
            lane = 1 if getattr(sy, 'opus', False) and min(a.cy, b.cy) > S[1].bottom else 0
            measure_at(a.x0).directions.append((a.x0, lane, 'wedge', kind) + opened)
            measure_at(a.x1 - 0.5 * sp).directions.append((a.x1, lane, 'wedge', 'stop') + opened)
            a.used = b.used = True; done |= {i, j}; break
    # --- assigning events to measures
    for ev in events:
        measure_at(ev.x + 0.3 * sp).events.append(ev)
    for m in sy.measures:
        m.events.sort(key=lambda e: (e.staff, e.x))
    # at the start of a system the part between the clef/key signature and a repeat sign (or other barline) is not a measure of its own
    if not jb and len(sy.measures) > 1 and not sy.measures[0].events and sy.measures[0].x1 - sy.measures[0].x0 < 9 * sp:
        m0, m1 = sy.measures[0], sy.measures[1]
        for st, c in m0.clefs.items(): m1.clefs.setdefault(st, c)
        if m1.key is None: m1.key = m0.key
        if m1.time is None: m1.time = m0.time
        m1.directions = m0.directions + m1.directions
        m1.warnings = m0.warnings + m1.warnings
        if m0.volta is not None and m1.volta is None: m1.volta = m0.volta
        m1.new_system = True
        m1.x0 = m0.x0
        sy.measures.pop(0)
    sy.measure_at = measure_at
    absorb = [g for g in glyphs if g.used and (g.name in ('ped', 'ped_up', 'coda', 'segno') or g.name.startswith(('dyn_', 'txt_')))]
    for g in glyphs:
        if not g.used and any(u.x0 - 1 <= g.cx <= u.x1 + 2.5 and u.y0 - 1 <= g.cy <= u.y1 + 1.5 for u in absorb):
            g.used = True
    for g in glyphs:   # accidental in parentheses: the parentheses belong to the symbol
        if g.name in ('paren_l', 'paren_r') and any(a.used and abs(a.cy - g.cy) < sp and abs(a.cx - g.cx) < 1.5 * sp for a in accs):
            g.used = True
    rest_ = sorted([g for g in glyphs if not g.used and not (g.src is not None and g.src.used) and g.h < 3.2 * sp
                    and not (g.ops == 'clc' and g.h > 6 * sp)], key=lambda g: g.x0)
    clusters = []
    for g in rest_:
        for c in clusters:
            if g.x0 - c['x1'] < 1.5 * sp and g.x1 > c['x0'] - 0.5 * sp and g.y0 < c['y1'] + 0.2 * sp and g.y1 > c['y0'] - 0.2 * sp:
                c['g'].append(g); c['x1'] = max(c['x1'], g.x1); c['y0'] = min(c['y0'], g.y0); c['y1'] = max(c['y1'], g.y1); break
        else:
            clusters.append({'x0': g.x0, 'x1': g.x1, 'y0': g.y0, 'y1': g.y1, 'g': [g]})
    sy.text_clusters = [c for c in clusters if len(c['g']) >= 3 and c['x1'] - c['x0'] > 1.5 * sp]
    sy.text_clusters += [{'x0': g.x0, 'x1': g.x1, 'y0': g.y0, 'y1': g.y1, 'g': [g], 'text': g.src.text} for g in read_texts]
    for s_ in strokes:   # ledger lines
        if s_.ops == 'l' and s_.h < 0.05 and s_.w < 3.2 * sp and not s_.used and any(
                abs(h.g.cx - s_.cx) < 1.6 * sp and abs(h.g.cy - s_.y0) < 4.5 * sp for h in heads) or any(
                e.rest in ('whole', 'half') and abs(e.x - s_.x0) < 1.2 * sp for e in events):
            s_.used = True
    sy.unused_strokes = [s_ for s_ in strokes if not s_.used and sy.x0 - 2 * sp <= s_.cx <= sy.x1 + sp]
    for g in glyphs:   # braces
        if g.ops == 'clc' and g.h > 6 * sp: g.used = True
    sy.unknown = [g for g in glyphs if not g.used and not (g.src is not None and g.src.used)]


def _has_vertical(s):
    return any(abs(it[1].x - it[2].x) < 0.1 and abs(it[1].y - it[2].y) > 1 for it in s.items if it[0] == 'l')


def _beam_y(b, x):
    if b.ops == 'r':
        return b.cy
    pts = [(p.x, p.y) for it in b.items for p in it[1:]]
    left = [p for p in pts if abs(p[0] - b.x0) < 0.3]
    right = [p for p in pts if abs(p[0] - b.x1) < 0.3]
    if not left or not right:
        return b.cy
    yl = sum(p[1] for p in left) / len(left); yr = sum(p[1] for p in right) / len(right)
    t = min(1, max(0, (x - b.x0) / max(b.w, 1e-6)))
    return yl + (yr - yl) * t


# ------------------------------------------------- voices, time within the measure
def _cadenza(m, length):
    """(Sibelius) A run of small notes filling a staff of the measure alone (a cadenza, Valse 64-1): they are
    notes of the measure, not grace notes - shared out evenly over it, as triplets where they need it (9
    notes in a 3/4 measure: eighth triplets), small as in the PDF, under one beam."""
    for st in (0, 1):
        normal = [e for e in m.events if e.staff == st and not e.grace and (e.heads or e.rest)]
        cue = sorted([e for e in m.events if e.staff == st and e.grace and e.heads], key=lambda e: e.x)
        if normal or len(cue) < 4:
            continue
        d = length / len(cue)
        base = F(1)
        while base > d:
            base /= 2
        r = base / d if base < d else F(1)
        if base < d:
            base *= 2
            r = base / d
        if r != 1 and (r.numerator > 9 or r.denominator > 8):
            continue
        group = r.numerator if r != 1 else len(cue)
        for k, e in enumerate(cue):
            e.grace = False
            e.cue = True
            e.dur = d
            e.beams = max(1, {F(1, 2): 1, F(1, 4): 2, F(1, 8): 3}.get(base, 1))
            e.beam_tags = {lvl: 'begin' if k == 0 else 'end' if k == len(cue) - 1 else 'continue'
                           for lvl in range(1, e.beams + 1)}
            if r != 1:
                e.tuplet = (r.numerator, r.denominator)
                e.tuplet_start = k % group == 0
                e.tuplet_stop = k % group == group - 1


def _cross_staff(m, length):
    """(Sibelius) A beam running from one staff into the other (Invention 12, m16-17: a run of sixteenths going
    up from the lower staff into the upper one): the notes of the other staff under the beam belong to the voice
    of the staff they fill up to the measure. Their heads stay in their own staff (written with its staff
    number, as in the PDF); only the voice changes."""
    def tot(st):
        return sum(e.dur for e in m.events if e.staff == st and not e.grace)
    for a, b in ((0, 1), (1, 0)):
        short = length - tot(a)
        if short <= 0:
            continue
        ids_a = {i for e in m.events if e.staff == a and not e.grace for i in e.beam_ids}
        moved = [e for e in m.events if e.staff == b and not e.grace and e.heads and set(e.beam_ids) & ids_a]
        # (the run goes on in the other staff with more beamed groups, its stems in the same direction - Classic21
        #  Prelude m33: the sixteenths of the right hand down into the lower staff, two beamed groups)
        if moved and sum(e.dur for e in moved) < short:
            stem = moved[0].stem
            groups = {}
            for e in m.events:
                if e.staff == b and not e.grace and e.heads and e.beam_ids and e not in moved:
                    groups.setdefault(max(e.beam_ids), []).append(e)
            ext = list(moved)
            for g in sorted(groups.values(), key=lambda g: min(e.x for e in g)):
                if min(e.x for e in g) < max(e.x for e in ext) or any(e.stem != stem for e in g):
                    continue
                if sum(e.dur for e in ext + g) > short:
                    break
                ext += g
                if sum(e.dur for e in ext) == short:
                    moved = ext
                    break
        rest_ok = False
        if moved and sum(e.dur for e in moved) == short:
            # (the staff left has two voices: the one with the stems of the run fills the measure with the rests)
            rem = [e for e in m.events if e.staff == b and not e.grace and e not in moved]
            rest_ok = sum((e.dur for e in rem if (e.heads and e.stem == moved[0].stem) or e.rest), F(0)) == length
        if moved and sum(e.dur for e in moved) == short and (tot(b) - short == length or rest_ok):
            for e in moved:
                e.staff = a


def solve_measure(m, length, sp, is_first):
    """Splitting into voices and onsets. length: the measure length in quarters."""
    if getattr(m, 'opus', False):
        _cadenza(m, length)
        _cross_staff(m, length)
    voices = []     # (staff, [events])
    # notes with their onsets already known (pdf2musicxml.aligned_triplets: a run of triplets among the notes of
    # another voice with its stems in the same direction) are a voice of their own
    fixed = [e for e in m.events if getattr(e, 'fixed_onset', None) is not None and not e.grace]
    for st in (0, 1):
        fv = sorted([e for e in fixed if e.staff == st], key=lambda e: e.x)
        if fv:
            for e in fv:
                e.onset = e.fixed_onset
            voices.append((st, fv))
    for st in (0, 1):
        evs = sorted([e for e in m.events if e.staff == st and not e.grace and e not in fixed], key=lambda e: e.x)
        if not evs:
            continue
        for e in evs:
            if e.rest == 'whole' and len(evs) == 1:
                e.dur = length; e.whole_measure = True
        tot = sum(e.dur for e in evs)
        ups = [e for e in evs if e.stem == 'up']; downs = [e for e in evs if e.stem == 'down']
        cols = {round(e.x / (0.5 * sp)) for e in evs}
        overlap = len(cols) < len(evs) and any(
            abs(a.x - b.x) < 0.6 * sp for a in ups for b in downs)
        if tot == length and not overlap:
            voices.append((st, evs)); continue
        if not overlap and tot < length:
            if not is_first:
                m.warnings.append(f"{'felso' if st == 0 else 'also'} sor rovidebb az utemnel: {float(tot)} (vart: {float(length)})")
            voices.append((st, evs)); continue
        free = [e for e in evs if e.stem is None]
        v1, v2 = list(ups), list(downs)
        best = None
        for mask in range(1 << min(len(free), 10)):
            a = v1 + [e for i, e in enumerate(free) if mask >> i & 1]
            b = v2 + [e for i, e in enumerate(free) if not mask >> i & 1]
            sa, sb = sum(e.dur for e in a), sum(e.dur for e in b)
            # the rest is in the vertical band of its own voice
            cost = (sa != length) + (sb != length) + (sa > length) * 5 + (sb > length) * 5
            ya = [e.heads[0].g.cy for e in v1] or [0]; yb = [e.heads[-1].g.cy for e in v2] or [1e9]
            for e in free:
                in_a = e in a
                if e.rest and in_a and e.y > sum(yb) / len(yb): cost += 0.4
                if e.rest and not in_a and e.y < sum(ya) / len(ya): cost += 0.4
            if best is None or cost < best[0]:
                best = (cost, a, b)
        a, b = sorted(best[1], key=lambda e: e.x), sorted(best[2], key=lambda e: e.x)
        if a: voices.append((st, a))
        if b: voices.append((st, b))
    # time map from the complete voices
    xmap = []
    for st, evs in voices:
        if sum(e.dur for e in evs) == length:
            t = F(0)
            for e in evs:
                e.onset = t; xmap.append((e.x, t, e)); t += e.dur
    for st, evs in voices:
        if evs[0].onset is not None:
            continue
        t = F(0)
        for e in evs:
            hit = [o for x, o, _ in xmap if abs(x - e.x) < 0.9 * sp]
            if not hit and e.heads:
                # a head pushed to the right of the chord of the other voice (a second or a third apart) sounds with the chord
                # (measured between the heads too: Classic28 Impromptu op.90-2 m27, the head of an eighth with its
                #  stem down pushed to the right of the head of a half note with its stem up, a unison)
                hit = [o for x, o, c in xmap if o >= t and c.staff == e.staff and
                       ((0 < e.x - x < 1.7 * sp and any(abs(h.pos - k.pos) <= 2 for h in e.heads for k in c.heads)) or
                        any(abs(h.pos - k.pos) <= 2 and 0 < h.g.x0 - k.g.x0 < 1.7 * sp for h in e.heads for k in c.heads))]
            if hit and min(hit) >= t:
                t = min(h for h in hit if h >= t)
            q = getattr(e, 'midi_onset', None)       # (the time of the note in the MIDI file, see midi_timing)
            if q is not None and q >= t - F(1, 40):
                t = q.limit_denominator(48) if q > t + F(1, 40) else t
            e.onset = t; xmap.append((e.x, t, e)); t += e.dur
        if t > length:
            m.warnings.append(f"szolam tullog az utemen ({float(t)} > {float(length)})")
    # (Sibelius) a third voice in a staff: the notes of a voice running over the measure take their times from
    # the columns of the other voices, and the ones sounding together go into voices of their own (Valse 64-2:
    # a held note with two quarters under it, all with their stems down)
    if getattr(m, 'opus', False):
        split = []
        for st, evs in voices:
            over = max([e.onset + e.dur for e in evs if e.onset is not None] or [F(0)]) > length
            times = [next((o for x, o, c in xmap if c not in evs and abs(x - e.x) < 0.9 * sp), None) for e in evs]
            if not over or any(tm is None for tm in times[1:]):
                split.append((st, evs))
                continue
            for e, tm in zip(evs, times):
                e.onset = tm if tm is not None else F(0)
            subs = []
            for e in sorted(evs, key=lambda e: (e.onset, e.x)):
                for sv in subs:
                    if sv[-1].onset + sv[-1].dur <= e.onset:
                        sv.append(e)
                        break
                else:
                    subs.append([e])
            split += [(st, sv) for sv in subs]
            if all(sv[-1].onset + sv[-1].dur <= length for sv in subs):
                m.warnings = [w for w in m.warnings if 'tullog' not in w]
        voices = split
    # grace notes: before the next note, into its voice
    for g in sorted([e for e in m.events if e.grace], key=lambda e: e.x):
        cand = [(evs, i) for st, evs in voices if st == g.staff for i, e in enumerate(evs) if not e.grace and e.heads and e.x > g.x - 0.2 * sp]
        if not cand:
            cand = [(evs, len(evs) - 1) for st, evs in voices if st == g.staff and evs]
        if not cand:
            m.warnings.append(f"eloke parositatlan x={g.x:.0f}"); continue
        evs, i = min(cand, key=lambda c: abs(c[0][c[1]].x - g.x))
        g.onset = evs[i].onset
        evs.insert(i, g)
    full = any(sum(e.dur for e in evs) == length for _, evs in voices)
    end = max([e.onset + e.dur for _, evs in voices for e in evs] or [F(0)])
    m.length = length
    if voices and not full:
        if end < length and is_first:
            m.length = end; m.implicit = True
        else:
            m.warnings.append(f"utemhossz elter: {float(end)} (vart: {float(length)})")
    # voice numbers: upper staff 1-2, lower staff 5-6
    cnt = {0: 0, 1: 0}
    m.voices = []
    for st, evs in voices:
        cnt[st] += 1
        vn = (1 if st == 0 else 5) + cnt[st] - 1
        for e in evs: e.voice = vn
        m.voices.append((st, vn, evs))
