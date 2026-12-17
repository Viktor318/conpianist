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
  python szolam_felderito.py --kuld NN PP V   sets parameter PP (hex) of part NN (hex) to V
  python szolam_felderito.py --onteszt        the test of the script itself, without a piano

How to use it: the script needs the MIDI port of the piano (USB), so ConPianist may run
only in network mode meanwhile ("Csak hálózat" in its connection settings), or Smart
Pianist over Wi-Fi. With --figyel: change one thing of one keyboard part in the program
(its voice, its volume), press Enter, and the script shows which part numbers changed and
in what. Then --kuld sets a value of that part (e.g. its chorus send: PP = 12): the script
reads the value back, and you hear on the keys whether the piano took it.

The first two commands only ask the piano (XG Dump Request and Parameter Request); only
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
        self.pending = []

    def close(self):
        pass

    def sysex(self, data):
        if data[:4] == [0x43, 0x20, 0x4C, 0x08] and data[4] in self.parts and data[5] in self.parts[data[4]]:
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
    print('\n%s' % ('Minden rendben.' if not failed else '%d hiba.' % len(failed)))
    return 1 if failed else 0


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    ap = argparse.ArgumentParser(description='A zongora billentyűs szólamainak (Fő, Réteg, Bal) felderítése az XG szólamüzeneteihez.')
    ap.add_argument('--list', action='store_true', help='a gép MIDI-portjainak felsorolása')
    ap.add_argument('--figyel', action='store_true', help='mi változik a részekben, amikor változtatsz valamit')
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
                    print('Visszaállítás: python szolam_felderito.py --kuld %02X %02X %d' % (part, address, old))
            return 0
        print('A részek lekérdezése (00..3F)...')
        parts = read_parts(piano, args.ido)
        if not parts:
            print('A zongora egyik részre sem válaszol (XG Dump Request, 08 nn 00).')
            return 1
        print('\n'.join(table(parts, voices)))
        print('%d rész válaszol. (csat.: a rész MIDI-csatornája 0-tól, 127: nincs; mód: 0 dallam, más: dob)' % len(parts))
        while args.figyel:
            answer = input('\nVáltoztass meg valamit a zongorán (például a Fő szólam hangszínét vagy hangerejét), '
                           'majd Enter; kilépés: q + Enter: ')
            if answer.strip().lower().startswith('q'):
                break
            after = read_parts(piano, args.ido)
            diff = differences(parts, after, voices)
            print('\n'.join(diff) if diff else '  Egyik részben sem változott semmi.')
            parts = after
        return 0
    finally:
        piano.close()


if __name__ == '__main__':
    sys.exit(main())
