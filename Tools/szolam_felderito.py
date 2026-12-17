#!/usr/bin/env python3
"""
Finds out whether the keyboard parts of the piano (Yamaha CSP-170: Main, Layer, Left) can
be reached with the part messages of XG (Multi Part: F0 43 10 4C 08 nn pp vv F7), and
which part number (nn) belongs to which of them. The One Touch Settings of the program
could set the chorus, the EQ, the brightness and more of a keyboard part with these
messages; the piano takes Control Change 93 only for the three parts together.

  python szolam_felderito.py --list           the MIDI ports of the computer
  python szolam_felderito.py                  the parts that answer, with what they hold
  python szolam_felderito.py --figyel         what changes in them when you change something
  python szolam_felderito.py --effekt         the types of the effects (reverb, chorus, Variation, Insertion)
  python szolam_felderito.py --kuld NN PP V   sets parameter PP (hex) of part NN (hex) to V
  python szolam_felderito.py --onteszt        the test of the script itself, without a piano

How to use it: the script needs the MIDI port of the piano (USB), so ConPianist may run
only in network mode meanwhile ("Csak hálózat" in its connection settings), or Smart
Pianist over Wi-Fi. With --figyel: change one thing of one keyboard part in the program
(its voice, its volume), press Enter, and the script shows which part numbers changed and
in what. Then --kuld sets a value of that part (e.g. its chorus send: PP = 12): the script
reads the value back, and you hear on the keys whether the piano took it.

--effekt tells what the send of a part goes to: the chorus unit of the piano can hold a
delay as well, and then the chorus send of a part sounds as a delay. With --figyel the
effects are watched too. The piano has two MIDI outputs and one input: --port chooses where
the questions go, --in-port where the answers come from (the keyboard parts answer on the
second port: --port CSP-170-2 --in-port CSP-170-1).

All commands but --kuld only ask the piano (XG Dump Request and Parameter Request); only
--kuld changes something on it, the one value you give (the old one is shown: send it
again to set it back). Needs the packages mido and python-rtmidi.

The names of the voices are read from Presets.cpp of the program. The script writes no file.
"""
import argparse
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from dobszint_kiolvaso import Piano, ask, dump_request, find_port, hexs, parameter_request, parse_bulk, parse_parameter

NUM_PARTS = 0x40  # (16 parts for each of the four ports of XG)
# The parameters of a part ("MIDI Parameter Change Table (MULTI PART)" of the Data List):
# the address, the name; the first block is asked for as a whole (00..28).
FIELDS = {0x01: 'bank msb', 0x02: 'bank lsb', 0x03: 'program', 0x04: 'rcv channel', 0x05: 'mono/poly', 0x07: 'part mode',
          0x08: 'note shift', 0x0B: 'volume', 0x0C: 'velocity depth', 0x0D: 'velocity offset', 0x0E: 'pan', 0x11: 'dry level',
          0x12: 'chorus send', 0x13: 'reverb send', 0x14: 'variation send', 0x15: 'vibrato rate', 0x16: 'vibrato depth',
          0x17: 'vibrato delay', 0x18: 'cutoff', 0x19: 'resonance', 0x1A: 'attack', 0x1B: 'decay', 0x1C: 'release',
          0x67: 'portamento switch', 0x68: 'portamento time', 0x72: 'EQ bass gain', 0x73: 'EQ treble gain',
          0x76: 'EQ bass frequency', 0x77: 'EQ treble frequency'}
BLOCKS = [0x00, 0x30, 0x70]  # (the starts of the blocks of a part)

# The effects ("MIDI Parameter Change Table (EFFECT 1)" of the Data List, address 02 01 xx):
# the units of the system effects, the start of their block (its first two bytes are the type).
EFFECT_UNITS = [('zengető', 0x00), ('kórus', 0x20), ('Variation', 0x40)]
EFFECT_FIELDS = {0x0C: 'zengető: visszatérő szint', 0x2C: 'kórus: visszatérő szint', 0x2E: 'kórus: küldés a zengetőre',
                 0x56: 'Variation: visszatérő szint', 0x58: 'Variation: küldés a zengetőre', 0x59: 'Variation: küldés a kórusra',
                 0x5A: 'Variation: bekötés (0 szólamra, 1 rendszer)', 0x5B: 'Variation: szólam (127: nincs)'}
NUM_INSERTIONS = 8  # (the most Insertion effects asked for: 03 nn 00; the asking stops at the first that does not answer)
INSERTION_PART = 0x0C  # (the part an Insertion effect is on)
# The families of the effect types by the first byte of the type (the XG effect type list).
EFFECT_FAMILIES = {0x00: 'nincs effekt', 0x01: 'Hall', 0x02: 'Room', 0x03: 'Stage', 0x04: 'Plate', 0x05: 'Delay L,C,R',
                   0x06: 'Delay L,R', 0x07: 'Echo', 0x08: 'Cross Delay', 0x09: 'Early Reflection', 0x0A: 'Gate Reverb',
                   0x0B: 'Reverse Gate', 0x10: 'White Room', 0x11: 'Tunnel', 0x12: 'Canyon', 0x13: 'Basement', 0x14: 'Karaoke',
                   0x15: 'Tempo Delay', 0x16: 'Tempo Echo', 0x17: 'Tempo Cross Delay', 0x40: 'átengedés (Thru)', 0x41: 'Chorus',
                   0x42: 'Celeste', 0x43: 'Flanger', 0x44: 'Symphonic', 0x45: 'Rotary Speaker', 0x46: 'Tremolo',
                   0x47: 'Auto Pan', 0x48: 'Phaser', 0x49: 'Distortion', 0x4A: 'Overdrive', 0x4B: 'Amp Simulator',
                   0x4C: '3 Band EQ', 0x4D: '2 Band EQ', 0x4E: 'Auto Wah', 0x50: 'Pitch Change', 0x57: 'Ensemble Detune'}
DELAY_FAMILIES = (0x05, 0x06, 0x07, 0x08, 0x15, 0x16, 0x17)


def read_part(piano, part, timeout):
    """What a part holds: {address: value}; empty: the piano does not answer for it."""
    values = {}
    for low in BLOCKS:
        got = ask(piano, dump_request(0x08, part, low), parse_bulk, (0x08, part, low), timeout)
        if got is None:
            if low == 0x00:
                return {}
            continue
        for i, value in enumerate(got):
            values[low + i] = value
    return values


def read_parts(piano, timeout, parts=range(NUM_PARTS)):
    result = {}
    for part in parts:
        values = read_part(piano, part, timeout)
        if values:
            result[part] = values
    return result


def voice_name(voices, values):
    if not all(a in values for a in (1, 2, 3)):
        return ''
    voice = voices.get((values[1] << 16) | (values[2] << 8) | values[3])
    return voice.title if voice is not None else ''


def table(parts, voices):
    lines = ['  nn  hangszín (bank:bank:program)                csat. mód  hangerő tér  kórus zeng. var.  fény. rez. felf. elh.']
    for part in sorted(parts):
        v = parts[part]
        cell = lambda a: '%3d' % v[a] if a in v else '  -'
        voice = '%s:%s:%s %s' % (cell(1).strip(), cell(2).strip(), cell(3).strip(), voice_name(voices, v))
        lines.append('  %02X  %-44s %s  %s   %s   %s   %s  %s  %s    %s  %s  %s  %s' % (
            part, voice[:44], cell(4), cell(7), cell(0x0B), cell(0x0E), cell(0x12), cell(0x13), cell(0x14),
            cell(0x18), cell(0x19), cell(0x1A), cell(0x1C)))
    return lines


def differences(before, after, voices):
    """The lines that tell what changed between two readings."""
    lines = []
    for part in sorted(set(before) | set(after)):
        old, new = before.get(part, {}), after.get(part, {})
        if not old or not new:
            lines.append('  %02X  %s' % (part, 'most válaszol, előbb nem' if new else 'már nem válaszol'))
            continue
        changed = [a for a in sorted(set(old) | set(new)) if old.get(a) != new.get(a)]
        if not changed:
            continue
        texts = ['%s (%02X): %s -> %s' % (FIELDS.get(a, '?'), a, old.get(a, '-'), new.get(a, '-')) for a in changed]
        name = voice_name(voices, new)
        lines.append('  %02X  %s%s' % (part, '; '.join(texts), '   [%s]' % name if name else ''))
    return lines


def effect_name(msb, lsb):
    return '%02X%02X %s' % (msb, lsb, EFFECT_FAMILIES.get(msb, '(a típus neve nincs a szkript listájában)'))


def read_effects(piano, timeout):
    """The effects of the piano: {(high, mid, address): value}; empty: no answer. High 02:
    the system effects, 03: the Insertion effects (mid: which one)."""
    values = {}
    for _, low in EFFECT_UNITS:
        got = ask(piano, dump_request(0x02, 0x01, low), parse_bulk, (0x02, 0x01, low), timeout)
        if got is None:  # (no block: the type alone, as a parameter)
            got = ask(piano, parameter_request(0x02, 0x01, low), parse_parameter, (0x02, 0x01, low), timeout)
        for i, value in enumerate(got or []):
            values[(0x02, 0x01, low + i)] = value
    if values and (0x02, 0x01, 0x5A) not in values:
        got = ask(piano, parameter_request(0x02, 0x01, 0x5A), parse_parameter, (0x02, 0x01, 0x5A), timeout)
        if got:
            values[(0x02, 0x01, 0x5A)] = got[0]
    for number in range(NUM_INSERTIONS):
        got = ask(piano, dump_request(0x03, number, 0x00), parse_bulk, (0x03, number, 0x00), timeout)
        if got is None:
            got = ask(piano, parameter_request(0x03, number, 0x00), parse_parameter, (0x03, number, 0x00), timeout)
            part = ask(piano, parameter_request(0x03, number, INSERTION_PART), parse_parameter, (0x03, number, INSERTION_PART), timeout)
            if got and part:
                values[(0x03, number, INSERTION_PART)] = part[0]
        if got is None:  # (the piano has no more Insertion effects: do not wait for the rest)
            break
        for i, value in enumerate(got or []):
            values[(0x03, number, i)] = value
    return values


def effect_lines(effects):
    """The lines that tell the types of the effects."""
    lines = []
    for name, low in EFFECT_UNITS:
        if (0x02, 0x01, low) in effects and (0x02, 0x01, low + 1) in effects:
            msb, lsb = effects[(0x02, 0x01, low)], effects[(0x02, 0x01, low + 1)]
            text = '  %-10s %s' % (name, effect_name(msb, lsb))
            if low == 0x40 and (0x02, 0x01, 0x5A) in effects:
                text += '   (bekötés: %s)' % ('rendszereffekt' if effects[(0x02, 0x01, 0x5A)] else 'egy szólamra kötve')
            if low == 0x20 and msb in DELAY_FAMILIES:
                text += '   <- a kórus egységén most késleltetés van: a szólamok kórusküldése késleltetésként szól'
            lines.append(text)
        else:
            lines.append('  %-10s nincs válasz' % name)
    for number in range(NUM_INSERTIONS):
        if (0x03, number, 0) in effects and (0x03, number, 1) in effects:
            part = effects.get((0x03, number, INSERTION_PART))
            where = '' if part is None else ('   (nincs szólamon)' if part >= 0x40 else '   (a %02X részen)' % part)
            lines.append('  Insertion %d %s%s' % (number + 1, effect_name(effects[(0x03, number, 0)], effects[(0x03, number, 1)]), where))
    return lines


def effect_differences(before, after):
    """The lines that tell what changed in the effects between two readings."""
    lines = []
    for key in sorted(set(before) | set(after)):
        if before.get(key) == after.get(key):
            continue
        high, mid, address = key
        if high == 0x02:
            unit = [name for name, low in EFFECT_UNITS if low <= address < low + 0x20]
            what = EFFECT_FIELDS.get(address) or '%s: %s' % (unit[0] if unit else '?', 'típus' if address & 0x1F < 2 else 'paraméter')
        else:
            what = 'Insertion %d: %s' % (mid + 1, 'típus' if address < 2 else ('szólam' if address == INSERTION_PART else 'paraméter'))
        lines.append('  effekt  %s (%02X %02X %02X): %s -> %s' % (what, high, mid, address, before.get(key, '-'), after.get(key, '-')))
    return lines


def send_value(piano, part, address, value, timeout):
    """Sets a parameter of a part: (the value before, the value read back); None: no answer."""
    request = parameter_request(0x08, part, address)
    old = ask(piano, request, parse_parameter, (0x08, part, address), timeout)
    piano.sysex([0x43, 0x10, 0x4C, 0x08, part, address, value])
    list(piano.messages(0.2))
    new = ask(piano, request, parse_parameter, (0x08, part, address), timeout)
    return (old[0] if old else None), (new[0] if new else None)


class FakePiano:
    """Answers for some parts as an XG instrument would (for --onteszt). Part 22 keeps its
    values whatever is sent to it."""

    def __init__(self):
        self.parts = {}
        for part, program in ((0x00, 0), (0x01, 48), (0x20, 4), (0x21, 49), (0x22, 32)):
            block = [0] * 0x29
            block[1], block[2], block[3], block[4], block[0x0B], block[0x0E], block[0x12], block[0x13] = 0, 0, program, part & 15, 100, 64, 0, 40
            self.parts[part] = {0x00: block, 0x70: [0, 0, 64, 64, 0, 0, 12, 54]}
        # (the reverb and the Variation answer with a block, the chorus only as a parameter;
        # Insertion 1 with a block, Insertion 2 as parameters, the others not at all)
        self.blocks = {(0x02, 0x01, 0x00): [0x01, 0x00] + [0] * 19, (0x02, 0x01, 0x40): [0x05, 0x00] + [0] * 24 + [1, 127],
                       (0x03, 0x00, 0x00): [0x49, 0x00] + [0] * 10 + [0x01]}
        self.parameters = {(0x02, 0x01, 0x20): [0x42, 0x11], (0x03, 0x01, 0x00): [0x45, 0x00], (0x03, 0x01, 0x0C): [0x7F]}
        self.pending = []

    def close(self):
        pass

    def sysex(self, data):
        if data[:3] == [0x43, 0x20, 0x4C] and tuple(data[3:6]) in self.blocks:
            body = self.blocks[tuple(data[3:6])]
            packet = [len(body) >> 7, len(body) & 0x7F] + data[3:6] + body
            self.pending.append([0x43, 0x00, 0x4C] + packet + [(-sum(packet)) % 128])
        elif data[:3] == [0x43, 0x30, 0x4C] and tuple(data[3:6]) in self.parameters:
            self.pending.append([0x43, 0x10, 0x4C] + data[3:6] + self.parameters[tuple(data[3:6])])
        elif data[:4] == [0x43, 0x20, 0x4C, 0x08] and data[4] in self.parts and data[5] in self.parts[data[4]]:
            body = self.parts[data[4]][data[5]]
            packet = [len(body) >> 7, len(body) & 0x7F, 0x08, data[4], data[5]] + body
            self.pending.append([0x43, 0x00, 0x4C] + packet + [(-sum(packet)) % 128])
        elif data[:4] == [0x43, 0x30, 0x4C, 0x08] and data[4] in self.parts:
            value = self.get(data[4], data[5])
            if value is not None:
                self.pending.append([0x43, 0x10, 0x4C, 0x08, data[4], data[5], value])
        elif data[:4] == [0x43, 0x10, 0x4C, 0x08] and data[4] in self.parts and data[4] != 0x22:
            self.set(data[4], data[5], data[6])

    def find(self, part, address):
        for low, block in self.parts[part].items():
            if low <= address < low + len(block):
                return block, address - low
        return None, 0

    def get(self, part, address):
        block, index = self.find(part, address)
        return block[index] if block is not None else None

    def set(self, part, address, value):
        block, index = self.find(part, address)
        if block is not None:
            block[index] = value

    def messages(self, seconds):
        pending, self.pending = self.pending, []
        for message in pending:
            yield message


def self_test(presets_cpp):
    from terkep_javaslat import load_voices
    failed = []

    def check(what, ok):
        print('%s  %s' % ('ok  ' if ok else 'HIBA', what))
        if not ok:
            failed.append(what)

    voices = load_voices(presets_cpp)
    piano = FakePiano()
    parts = read_parts(piano, 0.01)
    check('a válaszoló részek megtalálva: %s' % ' '.join('%02X' % p for p in sorted(parts)), sorted(parts) == [0x00, 0x01, 0x20, 0x21, 0x22])
    check('a rész értékei a helyükön (hangerő, zengetés, hangszínszabályzó)', parts[0x21][0x0B] == 100 and parts[0x21][0x13] == 40 and
          parts[0x21][0x03] == 49 and parts[0x21][0x72] == 64 and 0x30 not in parts[0x21])
    lines = table(parts, voices)
    check('a táblázat a részeket sorolja fel (%d sor)' % (len(lines) - 1), len(lines) == 6 and lines[3].strip().startswith('20'))
    piano.set(0x21, 0x03, 0)
    piano.set(0x21, 0x0B, 90)
    after = read_parts(piano, 0.01)
    diff = differences(parts, after, voices)
    check('a változás megjelenik: %s' % (diff[0].strip() if diff else '-'), len(diff) == 1 and diff[0].strip().startswith('21') and
          'program (03): 49 -> 0' in diff[0] and 'volume (0B): 100 -> 90' in diff[0])
    check('változás nélkül nincs eltérés', differences(after, read_parts(piano, 0.01), voices) == [])
    old, new = send_value(piano, 0x20, 0x12, 55, 0.01)
    check('küldés: a rész elfogadja (%s -> %s)' % (old, new), old == 0 and new == 55)
    old, new = send_value(piano, 0x22, 0x12, 55, 0.01)
    check('küldés: az a rész, amelyik nem fogadja el, a régi értéket adja vissza (%s -> %s)' % (old, new), old == 0 and new == 0)
    old, new = send_value(piano, 0x05, 0x12, 55, 0.01)
    check('küldés: nem válaszoló részre nincs visszaolvasott érték', old is None and new is None)
    effects = read_effects(piano, 0.01)
    lines = effect_lines(effects)
    check('az effektek típusai: %s' % '; '.join(' '.join(l.split()[:3]) for l in lines[:3]),
          lines[0].split()[1:3] == ['0100', 'Hall'] and lines[1].split()[1:3] == ['4211', 'Celeste'] and lines[2].split()[1:3] == ['0500', 'Delay'])
    check('a Variation bekötése kiolvasva', 'rendszereffekt' in lines[2])
    check('az Insertion effektek: csak a válaszolók, a szólamukkal (%d sor)' % (len(lines) - 3),
          len(lines) == 5 and 'Insertion 1 4900 Distortion' in lines[3] and '(a 01 részen)' in lines[3] and
          'Insertion 2 4500 Rotary Speaker' in lines[4] and '(nincs szólamon)' in lines[4])
    check('a kórus egységén lévő kórus nem kap figyelmeztetést', '<-' not in lines[1])
    piano.parameters[(0x02, 0x01, 0x20)] = [0x05, 0x00]
    piano.blocks[(0x03, 0x00, 0x00)][0x0C] = 0x02
    changed = read_effects(piano, 0.01)
    check('késleltetés a kórus egységén: figyelmeztetés', '<-' in effect_lines(changed)[1] and 'Delay' in effect_lines(changed)[1])
    diff = effect_differences(effects, changed)
    check('az effektek változása megjelenik: %s' % ' | '.join(l.strip() for l in diff),
          len(diff) == 3 and 'kórus: típus (02 01 20): 66 -> 5' in diff[0] and 'Insertion 1: szólam (03 00 0C): 1 -> 2' in diff[2])
    check('változás nélkül nincs eltérés az effektekben', effect_differences(changed, read_effects(piano, 0.01)) == [])
    piano.blocks, piano.parameters = {}, {}
    check('ha a zongora az effektekre nem válaszol', read_effects(piano, 0.01) == {} and
          all('nincs válasz' in l for l in effect_lines({})) and len(effect_lines({})) == 3)
    check('a visszaállító parancs a portokat is tartalmazza', restore_command(0x01, 0x12, 5, 'CSP-170-2', 'CSP-170-1') ==
          'python szolam_felderito.py --port CSP-170-2 --in-port CSP-170-1 --kuld 01 12 5' and
          restore_command(0x01, 0x12, 5, 'CSP', None) == 'python szolam_felderito.py --kuld 01 12 5')
    print('\n%s' % ('Minden rendben.' if not failed else '%d hiba.' % len(failed)))
    return 1 if failed else 0


def restore_command(part, address, old, port, in_port):
    """The command that sets the value back, with the ports the user gave."""
    ports = ('--port %s ' % port if port != 'CSP' else '') + ('--in-port %s ' % in_port if in_port else '')
    return 'python szolam_felderito.py %s--kuld %02X %02X %d' % (ports, part, address, old)


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    ap = argparse.ArgumentParser(description='A zongora billentyűs szólamainak (Fő, Réteg, Bal) felderítése az XG szólamüzeneteihez.')
    ap.add_argument('--list', action='store_true', help='a gép MIDI-portjainak felsorolása')
    ap.add_argument('--figyel', action='store_true', help='mi változik a részekben és az effektekben, amikor változtatsz valamit')
    ap.add_argument('--effekt', action='store_true', help='az effektek típusa: zengető, kórus, Variation, Insertion')
    ap.add_argument('--kuld', nargs=3, metavar=('NN', 'PP', 'V'), help='az NN rész (hexa) PP paraméterének (hexa) beállítása V-re (0..127)')
    ap.add_argument('--onteszt', action='store_true', help='a szkript saját próbája, zongora nélkül')
    ap.add_argument('--port', default='CSP', help='a kimeneti MIDI-port nevének részlete (alapérték: CSP)')
    ap.add_argument('--in-port', default=None, help='a bemeneti MIDI-port nevének részlete (alapérték: mint a --port)')
    ap.add_argument('--ido', type=float, default=0.25, help='várakozás egy válaszra, másodperc (alapérték: 0.25)')
    ap.add_argument('--presets', default=os.path.join(here, '..', 'Source', 'Piano', 'Presets.cpp'))
    args = ap.parse_args()

    if args.onteszt:
        return self_test(args.presets)
    try:
        import mido
        outputs, inputs = mido.get_output_names(), mido.get_input_names()
    except Exception as error:  # (the package or its MIDI backend is missing)
        print('A MIDI nem érhető el: %s\nTelepítés: pip install mido python-rtmidi' % error)
        return 2
    if args.list:
        print('Kimenetek:\n  ' + '\n  '.join(outputs or ['(nincs)']))
        print('Bemenetek:\n  ' + '\n  '.join(inputs or ['(nincs)']))
        return 0
    out_name, in_name = find_port(outputs, args.port), find_port(inputs, args.in_port or args.port)
    if out_name is None or in_name is None:
        print('Nincs "%s" nevű MIDI-port (kimenet: %s, bemenet: %s). A portok: --list' % (args.port, out_name, in_name))
        return 2
    print('Kimenet: %s\nBemenet: %s' % (out_name, in_name))
    try:
        piano = Piano(out_name, in_name)
    except Exception as error:
        print('A port nem nyitható meg (a ConPianist USB-n fut? Tedd „Csak hálózat” módba): %s' % error)
        return 2
    try:
        from terkep_javaslat import load_voices
        voices = load_voices(args.presets)
        if args.kuld:
            part, address, value = int(args.kuld[0], 16), int(args.kuld[1], 16), int(args.kuld[2])
            if not (0 <= part < NUM_PARTS and 0 <= address < 128 and 0 <= value < 128):
                print('NN: 00..3F (hexa), PP: 00..7F (hexa), V: 0..127')
                return 2
            old, new = send_value(piano, part, address, value, args.ido)
            print('%02X rész, %s (%02X): előtte %s, a küldés után %s' % (part, FIELDS.get(address, '?'), address,
                  old if old is not None else 'nincs válasz', new if new is not None else 'nincs válasz'))
            if new is None:
                print('A zongora erre a részre vagy paraméterre nem válaszol.')
            elif new != value:
                print('A zongora nem vette át az értéket.')
            else:
                print('A zongora eltárolta. Hogy a hangon is hallatszik-e, azt a billentyűkön lehet kipróbálni.')
                if old is not None and old != value:
                    print('Visszaállítás: %s' % restore_command(part, address, old, args.port, args.in_port))
            return 0
        if args.effekt and not args.figyel:
            effects = read_effects(piano, args.ido)
            print('Az effektek típusa:\n' + '\n'.join(effect_lines(effects)))
            if not effects:
                print('A zongora az effektekre nem válaszol ezen a porton (XG Dump Request, 02 01 xx).')
            return 0
        print('A részek lekérdezése (00..3F)...')
        parts = read_parts(piano, args.ido)
        if not parts:
            print('A zongora egyik részre sem válaszol (XG Dump Request, 08 nn 00).')
            return 1
        print('\n'.join(table(parts, voices)))
        print('%d rész válaszol. (csat.: a rész MIDI-csatornája 0-tól, 127: nincs; mód: 0 dallam, más: dob)' % len(parts))
        effects = {}
        if args.figyel:
            effects = read_effects(piano, args.ido)
            print('Az effektek típusa:\n' + '\n'.join(effect_lines(effects)))
        while args.figyel:
            answer = input('\nVáltoztass meg valamit a zongorán (például a Fő szólam hangszínét vagy hangerejét), '
                           'majd Enter; kilépés: q + Enter: ')
            if answer.strip().lower().startswith('q'):
                break
            after = read_parts(piano, args.ido)
            effects_after = read_effects(piano, args.ido)
            diff = differences(parts, after, voices) + effect_differences(effects, effects_after)
            print('\n'.join(diff) if diff else '  Sem a részekben, sem az effektekben nem változott semmi.')
            if effect_differences(effects, effects_after):
                print('Az effektek típusa most:\n' + '\n'.join(effect_lines(effects_after)))
            parts, effects = after, effects_after
        return 0
    finally:
        piano.close()


if __name__ == '__main__':
    sys.exit(main())
