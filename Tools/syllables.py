"""Split a sung English word into syllables (for lyrics under the notes)."""
import re
import cmudict
import pyphen

_cmu = cmudict.dict()
_hy2 = pyphen.Pyphen(lang='en_US')
_hy = pyphen.Pyphen(lang='en_US', left=1, right=1)
V = 'aeiouy'


def count(word):
    w = re.sub(r"[^a-z']", '', word.lower())
    if not w:
        return 1
    p = _cmu.get(w) or _cmu.get(w.replace("'", ''))
    if p:
        return max(1, sum(ph[-1].isdigit() for ph in p[0]))
    return max(1, len(_groups(w)))


def _groups(w, silent_e=True):
    """Vowel groups (start, end) of a lower-case word; a silent final e is no group."""
    g = [(m.start(), m.end()) for m in re.finditer(r'[aeiou]+|(?<=[^aeiou])y', w)]
    if silent_e and len(g) > 1 and w.endswith('e') and g[-1] == (len(w) - 1, len(w)) and not re.search(r'[^aeiou]le$', w):
        g.pop()
    if len(g) > 1 and re.search(r'[^aeiou]es$|[^aeiou]ed$', w) and g[-1][0] == len(w) - 2 and not re.search(r'[td]ed$|[sxz]es$|[cs]hes$|ges$|ces$', w):
        g.pop()
    return g


ONSETS = ('bl', 'br', 'cl', 'cr', 'dr', 'fl', 'fr', 'gl', 'gr', 'pl', 'pr', 'tr', 'tw', 'th', 'sh', 'ch', 'wh', 'ph')


def _heur_points(w, silent_e=True):
    lw = w.lower()
    g = _groups(lw, silent_e)
    pts = []
    for (s1, e1), (s2, e2) in zip(g, g[1:]):
        cons = lw[e1:s2]
        if len(cons) == 0:
            pts.append(e1)                        # vowel meets vowel: hi-a
        elif len(cons) == 1:
            pts.append(e1)                        # V-CV
        elif cons in ('ck', 'ng', 'x'):
            pts.append(s2)                        # sing-ing, pick-ing
        elif cons[:2] in ('ng', 'ck'):
            pts.append(e1 + 2)                    # king-dom
        elif cons in ONSETS:
            pts.append(e1)                        # a-fraid, a-gree
        elif len(cons) >= 3:
            pts.append(s2 - 2 if cons[-2:] in ONSETS else s2 - 1)   # Christ-mas, ham-ster
        else:
            pts.append(e1 + 1)                    # VC-CV
    return pts


def _ok(w, pts):
    parts = [w[a:b] for a, b in zip([0] + pts, pts + [len(w)])]
    return all(re.search('[aeiouyAEIOUY]', p) for p in parts) and parts[-1].lower() not in ('re', 'res', 'red')


def split(word, pieces):
    """The word in `pieces` parts (fewer if it can't be split so)."""
    if pieces <= 1:
        return [word]
    m = re.match(r"^([^A-Za-z]*)(.*?)([^A-Za-z']*)$", word)
    pre, core, post = m.groups()
    if len(core) < 2:
        return [word]
    cands = []
    lc = core.lower()
    dict_pts = set()
    for hy in (_hy, _hy2):
        hp = [i for i, ch in enumerate(hy.inserted(core)) if ch == '-']
        dict_pts |= {p - k for k, p in enumerate(hp)}
    halves = [i for i in range(3, len(core) - 2) if lc[:i] in _cmu and lc[i:] in _cmu and "'" not in lc]
    halves = [i for i in halves if i in dict_pts] or [i for i in halves if min(i, len(core) - i) >= 4 and lc[i] not in V]
    if halves:                                         # a compound of two words: fare-well, some-bo-dy
        i = max(halves, key=lambda i: (min(i, len(core) - i), i))
        lp = max(1, pieces - count(lc[i:]))
        left = split(core[:i], lp)
        right = split(core[i:], min(count(lc[i:]), max(1, pieces - len(left))))
        pts, pos = [], 0
        for part in (left + right)[:-1]:
            pos += len(part)
            pts.append(pos)
        if _ok(core, pts):                             # (the parts of a compound win)
            parts = [core[a:b] for a, b in zip([0] + pts, pts + [len(core)])]
            parts[0] = pre + parts[0]
            parts[-1] += post
            return parts
    for hy in (_hy, _hy2):
        hp = [i for i, ch in enumerate(hy.inserted(core)) if ch == '-']
        cands.append([p - k for k, p in enumerate(hp) if 0 < p - k < len(core)])
    cands.append(_heur_points(core))
    cands.append(_heur_points(core, silent_e=False))
    cands = [c for c in cands if all(not re.match(r"[^aeiouy]*'", core[p:].lower())
                                     and not (core[p - 1] == "'" and core[p:].lower() in ('ve', 'll', 're', 's', 't', 'd', 'm'))
                                     for p in c)]
    for pts in cands:
        if len(pts) == pieces - 1 and _ok(core, pts):
            break
    else:
        pts = None
        for c in cands:                           # more points than needed: keep the first ones,
            if len(c) >= pieces - 1 and _ok(core, c[:pieces - 1]):   # the rest stay with the last note
                pts = c[:pieces - 1]
                break
        if pts is None:
            return [word]
    parts = [core[a:b] for a, b in zip([0] + pts, pts + [len(core)])]
    parts[0] = pre + parts[0]
    parts[-1] += post
    return parts
