#!/usr/bin/env python3
"""
Reads the default settings of the drum kits of the piano (Yamaha CSP-170) from the piano
itself: for every note of every drum kit its level, alternate group, pan, effect sends
and the kit and note its sound comes from (the "Drum Setup" of XG). The Data List of the
piano only says of these that they "depend on the note".

  python dobszint_kiolvaso.py --list                 the MIDI ports of the computer
  python dobszint_kiolvaso.py --proba [--port CSP]   does the piano answer? (some seconds)
  python dobszint_kiolvaso.py [--port CSP] [--out <file>] [--presets Source/Piano/Presets.cpp]
  python dobszint_kiolvaso.py --onteszt              the test of the script itself, without a piano

Needs the packages mido and python-rtmidi (pip install mido python-rtmidi), the piano on
USB, and its port free: ConPianist and Smart Pianist must not run (the piano allows one
USB connection). On the piano the reception and the transmission of system exclusive
messages must be on (they are by default).

How it works: it sends XG System On, then for every kit selects the kit on part 10 (a
program change sets the Drum Setup of the part to the defaults of the kit) and asks for
the Drum Setup of each note (13..91) with XG Dump Request messages; if the piano does not
answer those, with XG Parameter Request messages. It sends XG System On at the end, so
the piano is left with its defaults (not as it was before).

The drum kits are read from Presets.cpp of the program (nothing of them is stored here).
The result is data of the instrument: it is written beside the settings of the program
(%APPDATA%\\ConPianist\\DrumSetup.txt), and must not be put into the repository.
"""
import argparse
import datetime
import os
import queue
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

FIRST_NOTE, LAST_NOTE = 0x0D, 0x5B
DRUM_CHANNEL = 9                 # (channel 10, counted from 0)
XG_SYSTEM_ON = [0x43, 0x10, 0x4C, 0x00, 0x00, 0x7E, 0x00]
# The blocks of the Drum Setup of a note (address low, size): see "MIDI Parameter Change
# Table (DRUM SETUP)" of the Data List.
BLOCKS = [(0x00, 0x10), (0x20, 0x0E), (0x70, 0x04)]
# The parameters asked for one by one where the piano does not answer dump requests.
SINGLE = list(range(0x00, 0x10)) + list(range(0x70, 0x74))
NAMES = ['pitch coarse', 'pitch fine', 'level', 'alternate group', 'pan', 'reverb send',
         'chorus send', 'variation send', 'key assign', 'rcv note off', 'rcv note on',
         'cutoff', 'resonance', 'attack', 'decay 1', 'decay 2']


def dump_request(high, mid, low):
    return [0x43, 0x20, 0x4C, high, mid, low]


def parameter_request(high, mid, low):
    return [0x43, 0x30, 0x4C, high, mid, low]


def parse_bulk(data):
    """An XG bulk dump (the bytes between F0 and F7): (address, values), None: something else."""
    if len(data) < 9 or data[0] != 0x43 or (data[1] & 0xF0) != 0x00 or data[2] != 0x4C:
        return None
    count = (data[3] << 7) | data[4]
    if len(data) != 9 + count or sum(data[3:]) % 128 != 0:
        return None
    return tuple(data[5:8]), list(data[8:8 + count])


def parse_parameter(data):
    """An XG parameter change: (address, values), None: something else."""
    if len(data) < 7 or data[0] != 0x43 or (data[1] & 0xF0) != 0x10 or data[2] != 0x4C:
        return None
    return tuple(data[3:6]), list(data[6:])


def hexs(data):
    return ' '.join('%02X' % b for b in data)


class Piano:
    """The MIDI ports of the piano."""

    def __init__(self, out_name, in_name):
        import mido
        self.mido = mido
        self.received = queue.Queue()
        self.input = mido.open_input(in_name, callback=self.received.put)
        self.output = mido.open_output(out_name)

    def close(self):
        self.input.close()
        self.output.close()

    def sysex(self, data):
        self.output.send(self.mido.Message('sysex', data=data))

    def control(self, number, value):
        self.output.send(self.mido.Message('control_change', channel=DRUM_CHANNEL, control=number, value=value))

    def program(self, number):
        self.output.send(self.mido.Message('program_change', channel=DRUM_CHANNEL, program=number))

    def messages(self, seconds):
        """The system exclusive messages that arrive in the time given (each as a list of bytes)."""
        end = time.time() + seconds
        while True:
            left = end - time.time()
            if left <= 0:
                return
            try:
                message = self.received.get(timeout=left)
            except queue.Empty:
                return
            if message.type == 'sysex':
                yield list(message.data)


class FakePiano:
    """Answers as an XG instrument would (for --onteszt): dump or parameter requests."""

    def __init__(self, answers='dump'):
        self.answers = answers
        self.kit = (127, 0, 0)
        self.bank = [0, 0]
        self.pending = []
        self.sent = 0

    def close(self):
        pass

    def value(self, note, low):
        return (self.kit[2] * 7 + note * 3 + low) % 128

    def sysex(self, data):
        self.sent += 1
        if data[:3] == [0x43, 0x20, 0x4C] and self.answers == 'dump':
            high, mid, low = data[3:6]
            if high == 0x01:
                body = [ord(c) for c in 'CSP-170       '] + [0, 0]
            elif high == 0x30 and low in dict(BLOCKS):
                size = dict(BLOCKS)[low]
                body = [self.value(mid, low + i) for i in range(size)]
            else:
                return
            packet = [len(body) >> 7, len(body) & 0x7F, high, mid, low] + body
            self.pending.append([0x43, 0x00, 0x4C] + packet + [(-sum(packet)) % 128])
        elif data[:3] == [0x43, 0x30, 0x4C] and self.answers == 'parameter' and data[3] == 0x30:
            self.pending.append([0x43, 0x10, 0x4C] + data[3:6] + [self.value(data[4], data[5])])
        # (a message of the piano's own protocol in between, which is not an answer)
        if self.sent % 50 == 0:
            self.pending.append([0x43, 0x73, 0x01, 0x52, 0x25, 0x26, 0x00])

    def control(self, number, value):
        self.bank[0 if number == 0 else 1] = value

    def program(self, number):
        self.kit = (self.bank[0], self.bank[1], number)

    def messages(self, seconds):
        pending, self.pending = self.pending, []
        for message in pending:
            yield message


def ask(piano, request, parse, address, timeout):
    """Sends the request and waits for the answer with the address; None: no answer."""
    piano.sysex(request)
    for data in piano.messages(timeout):
        parsed = parse(data)
        if parsed is not None and parsed[0] == address:
            return parsed[1]
    return None


def read_note(piano, mode, note, timeout, unanswered):
    """The Drum Setup of a note: {address low: value}; empty: no answer.
    unanswered: the addresses the piano did not answer for a note of this kit; they are
    not asked again (each would take the whole timeout), and the ones found are added."""
    values = {}
    if mode == 'dump':
        for low, size in BLOCKS:
            if low in unanswered:
                continue
            got = ask(piano, dump_request(0x30, note, low), parse_bulk, (0x30, note, low), timeout)
            if got is None:
                if low == 0x00:
                    return {}
                unanswered.add(low)  # (an instrument may not have the other blocks)
                continue
            for i, value in enumerate(got[:size]):
                values[low + i] = value
    else:
        for low in SINGLE:
            if low in unanswered:
                continue
            got = ask(piano, parameter_request(0x30, note, low), parse_parameter, (0x30, note, low), timeout)
            if got is None:
                if low == 0x00:
                    return {}
                unanswered.add(low)
                continue
            values[low] = got[0]
    return values


def read_model(piano, timeout):
    """The name of the model (System Information); empty: no answer."""
    got = ask(piano, dump_request(0x01, 0x00, 0x00), parse_bulk, (0x01, 0x00, 0x00), timeout)
    return ''.join(chr(b) for b in got or [] if 32 <= b < 127).strip()


def select_kit(piano, msb, lsb, program):
    piano.control(0, msb)
    piano.control(32, lsb)
    piano.program(program)


def probe(piano, wait):
    """Asks for a few things and prints everything that arrives. Returns the mode that works."""
    piano.sysex(XG_SYSTEM_ON)
    list(piano.messages(wait * 0.5))
    tests = [
        ('System Information, dump request', dump_request(0x01, 0x00, 0x00), parse_bulk, None),
        ('Drum Setup, 36-os hang, dump request', dump_request(0x30, 36, 0x00), parse_bulk, 'dump'),
        ('Drum Setup, 36-os hang hangereje, parameter request', parameter_request(0x30, 36, 0x02), parse_parameter, 'parameter'),
    ]
    works = None
    for title, request, parse, mode in tests:
        print('\n%s\n  küldve:  F0 %s F7' % (title, hexs(request)))
        piano.sysex(request)
        answered = False
        for data in piano.messages(wait):
            parsed = parse(data)
            if parsed is not None and list(parsed[0]) == request[3:6]:
                answered = True
                print('  VÁLASZ:  F0 %s F7' % hexs(data))
                if request[3] == 0x01:
                    print('           modell: "%s"' % ''.join(chr(b) for b in parsed[1] if 32 <= b < 127).strip())
                elif mode == 'dump':
                    print('           ' + ', '.join('%s %d' % (n, v) for n, v in zip(NAMES, parsed[1])))
                else:
                    print('           level %d' % parsed[1][0])
            else:
                print('  egyéb:   F0 %s F7' % hexs(data))
        if not answered:
            print('  nincs válasz')
        elif mode is not None and works is None:
            works = mode
    piano.sysex(XG_SYSTEM_ON)
    return works


def load_kits(presets_cpp):
    """The drum and SFX kits of the piano (bank MSB 127 and 126), from Presets.cpp."""
    from terkep_javaslat import load_voices
    kits = [v for v in load_voices(presets_cpp).values() if v.msb in (126, 127)]
    return sorted(kits, key=lambda v: (-v.msb, v.lsb, v.program))


def read_all(piano, mode, kits, out, timeout, model=''):
    piano.sysex(XG_SYSTEM_ON)
    list(piano.messages(0.3))
    model = model or read_model(piano, timeout)
    out.write('# A zongora dobkészleteinek alapértékei (XG Drum Setup), a zongorából kiolvasva.\n')
    out.write('# %s; %s; mód: %s\n' % (datetime.datetime.now().strftime('%Y-%m-%d %H:%M'), model or 'ismeretlen modell', mode))
    out.write('# Yamaha-eredetű adat: nem kerülhet a repóba.\n')
    out.write('# Egy sor: hang = %s ; EQ (20..2D) ; forrás (bank MSB:bank LSB:program:hang)\n' % ' '.join(n.replace(' ', '-') for n in NAMES))
    out.write('# "-": a zongora nem küldte el.\n')
    total = 0
    for index, kit in enumerate(kits):
        select_kit(piano, kit.msb, kit.lsb, kit.program)
        list(piano.messages(0.15))  # (time for the piano to set the kit up)
        out.write('\n[kit %s %s]\n' % (kit.key, kit.title))
        answered = missing = 0
        unanswered = set()
        for note in range(FIRST_NOTE, LAST_NOTE + 1):
            values = read_note(piano, mode, note, timeout, unanswered)
            if not values:
                missing += 1
                if answered == 0 and missing >= 5:
                    break  # (the piano does not answer for this kit)
                continue
            answered += 1
            cell = lambda low: str(values[low]) if low in values else '-'
            source = ':'.join(cell(low) for low in range(0x70, 0x74))
            out.write('%d = %s ; %s ; %s\n' % (note, ' '.join(cell(low) for low in range(0x10)),
                                               ' '.join(cell(low) for low in range(0x20, 0x2E)), source))
        if answered == 0:
            out.write('# nincs válasz\n')
        total += answered
        print('%2d/%d  %-11s %-22s %d hang%s' % (index + 1, len(kits), kit.key, kit.title, answered,
                                              '' if answered else '  (nincs válasz)'))
        out.flush()
    piano.sysex(XG_SYSTEM_ON)
    return total


def find_port(names, wanted):
    matches = [n for n in names if wanted.lower() in n.lower()]
    return sorted(matches)[0] if matches else None


def self_test(presets_cpp):
    import io
    failed = []

    def check(what, ok):
        print('%s  %s' % ('ok  ' if ok else 'HIBA', what))
        if not ok:
            failed.append(what)

    body = [1, 2, 3]
    packet = [0, 3, 0x30, 36, 0] + body
    good = [0x43, 0x00, 0x4C] + packet + [(-sum(packet)) % 128]
    check('bulk dump feldolgozása', parse_bulk(good) == ((0x30, 36, 0), body))
    check('hibás ellenőrzőösszeg elutasítva', parse_bulk(good[:-1] + [(good[-1] + 1) % 128]) is None)
    check('csonka üzenet elutasítva', parse_bulk(good[:-2]) is None)
    check('paraméterváltás feldolgozása', parse_parameter([0x43, 0x10, 0x4C, 0x30, 36, 2, 100]) == ((0x30, 36, 2), [100]))
    check('a zongora saját üzenete nem válasz', parse_bulk([0x43, 0x73, 0x01, 0x52, 0x25, 0x26, 0x00]) is None and
          parse_parameter([0x43, 0x73, 0x01, 0x52, 0x25, 0x26, 0x00]) is None)
    kits = load_kits(presets_cpp)
    check('dobkészletek a Presets.cpp-ből: %d' % len(kits), len(kits) >= 20 and all(k.msb in (126, 127) for k in kits))
    for answers in ('dump', 'parameter'):
        fake = FakePiano(answers)
        check('próba, a zongora %s kérésre válaszol' % answers, probe(fake, 0.01) == answers)
        fake = FakePiano(answers)
        out = io.StringIO()
        total = read_all(fake, answers, kits[:3], out, 0.01)
        check('%s mód: a modell neve a fejlécben' % answers, ('CSP-170' in out.getvalue().splitlines()[1]) == (answers == 'dump'))
        lines = [l for l in out.getvalue().splitlines() if l and l[0].isdigit()]
        notes = LAST_NOTE - FIRST_NOTE + 1
        check('%s mód: 3 készlet, %d hang' % (answers, total), total == 3 * notes and len(lines) == 3 * notes)
        kit = kits[2]
        expected = '36 = ' + ' '.join(str((kit.program * 7 + 36 * 3 + low) % 128) for low in range(0x10))
        last = [l for l in lines if l.startswith('36 = ')][2]
        check('%s mód: a 36-os hang értékei a helyükön' % answers, last.startswith(expected + ' ;'))
        source = last.split(';')[2].strip()
        check('%s mód: a forrás négy értéke' % answers, source == ':'.join(str((kit.program * 7 + 36 * 3 + low) % 128) for low in range(0x70, 0x74)))
    silent = FakePiano('none')
    check('néma zongora: a próba nem talál módot', probe(silent, 0.01) is None)
    out = io.StringIO()
    check('néma zongora: nincs adat, a készlet 5 hang után feladva',
          read_all(silent, 'dump', kits[:2], out, 0.01) == 0 and out.getvalue().count('# nincs válasz') == 2 and silent.sent < 40)
    partial = FakePiano('dump')
    partial_sysex = partial.sysex
    partial.sysex = lambda data: None if data[:4] == [0x43, 0x20, 0x4C, 0x30] and data[5] == 0x20 else partial_sysex(data)
    asked = []
    partial_ask = partial.sysex
    partial.sysex = lambda data: (asked.append(data), partial_ask(data))[1]
    out = io.StringIO()
    total = read_all(partial, 'dump', kits[:2], out, 0.01)
    eq_requests = sum(1 for d in asked if d[:4] == [0x43, 0x20, 0x4C, 0x30] and d[5] == 0x20)
    check('nem válaszoló adatcsoport: készletenként egyszer kérve (%d kérés), a többi adat megvan' % eq_requests,
          eq_requests == 2 and total == 2 * (LAST_NOTE - FIRST_NOTE + 1) and ' ; - - ' in out.getvalue())
    print('\n%s' % ('Minden rendben.' if not failed else '%d hiba.' % len(failed)))
    return 1 if failed else 0


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    ap = argparse.ArgumentParser(description='A zongora dobkészleteinek alapértékei (XG Drum Setup) kiolvasása a zongorából.')
    ap.add_argument('--list', action='store_true', help='a gép MIDI-portjainak felsorolása')
    ap.add_argument('--proba', action='store_true', help='csak próba: válaszol-e a zongora')
    ap.add_argument('--onteszt', action='store_true', help='a szkript saját próbája, zongora nélkül')
    ap.add_argument('--port', default='CSP', help='a kimeneti MIDI-port nevének részlete (alapérték: CSP)')
    ap.add_argument('--in-port', default=None, help='a bemeneti MIDI-port nevének részlete (alapérték: mint a --port)')
    ap.add_argument('--mod', choices=['auto', 'dump', 'parameter'], default='auto', help='a kérés fajtája (alapérték: a próba dönti el)')
    ap.add_argument('--ido', type=float, default=0.3, help='várakozás egy válaszra, másodperc (alapérték: 0.3)')
    ap.add_argument('--presets', default=os.path.join(here, '..', 'Source', 'Piano', 'Presets.cpp'))
    ap.add_argument('--out', default=os.path.join(os.environ.get('APPDATA', here), 'ConPianist', 'DrumSetup.txt'))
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
        print('A port nem nyitható meg (fut a ConPianist vagy a Smart Pianist?): %s' % error)
        return 2
    try:
        if args.proba or args.mod == 'auto':
            mode = probe(piano, 1.0)
            print('\nEredmény: ' + ('a zongora %s kérésre válaszol.' % mode if mode else
                                    'a zongora nem válaszol a Drum Setup kéréseire.'))
            if args.proba or mode is None:
                return 0 if mode else 1
        else:
            mode = args.mod
        kits = load_kits(args.presets)
        os.makedirs(os.path.dirname(os.path.abspath(args.out)), exist_ok=True)
        with open(args.out, 'w', encoding='utf-8') as out:
            total = read_all(piano, mode, kits, out, args.ido)
        print('\n%d hang adata %d készletből: %s' % (total, len(kits), args.out))
        return 0
    finally:
        piano.close()


if __name__ == '__main__':
    sys.exit(main())
