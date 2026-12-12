"""Minimal SoundFont 2 reader: presets, their instruments, key ranges and sample names."""
import struct

class Sf2:
    def __init__(self, path):
        self.path = path
        self.info = {}
        pdta = {}
        with open(path, 'rb') as f:
            head = f.read(12)
            if len(head) == 12 and head[:4] == b'RIFF' and head[8:] == b'sfbk':
                end = 8 + struct.unpack('<I', head[4:8])[0]
                while f.tell() < end:
                    head = f.read(8)
                    if len(head) < 8:
                        break
                    cid, csize = struct.unpack('<4sI', head)
                    if cid == b'LIST':
                        kind = f.read(4)
                        if kind == b'sdta':            # the samples: skipped
                            f.seek(csize - 4, 1)
                        else:
                            self._read_list(f.read(csize - 4), kind, pdta)
                    else:
                        f.seek(csize, 1)
                    if csize & 1:
                        f.seek(1, 1)
            else:
                # not a whole file: the end of a SoundFont, with its preset tables (for a
                # file too large to be copied whole)
                f.seek(0)
                data = f.read()
                pos = data.rfind(b'pdta')
                if pos < 8 or data[pos - 8:pos - 4] != b'LIST':
                    raise ValueError('not a SoundFont 2 file, and not the end of one')
                csize = struct.unpack('<I', data[pos - 4:pos])[0]
                self._read_list(data[pos + 4:pos + csize], b'pdta', pdta)
        for needed in (b'phdr', b'pbag', b'pgen', b'inst', b'ibag', b'igen', b'shdr'):
            if needed not in pdta:
                raise ValueError('the preset tables of the SoundFont are not complete')
        def name(b):
            return b.split(b'\0')[0].decode('latin-1').strip()
        def recs(cid, fmt):
            n = struct.calcsize(fmt)
            d = pdta[cid]
            return [struct.unpack_from(fmt, d, i) for i in range(0, len(d) - n + 1, n)]
        phdr = recs(b'phdr', '<20sHHHIII')
        pbag = recs(b'pbag', '<HH')
        pgen = recs(b'pgen', '<HH')
        inst = recs(b'inst', '<20sH')
        ibag = recs(b'ibag', '<HH')
        igen = recs(b'igen', '<HH')
        shdr = recs(b'shdr', '<20sIIIIIBbHH')
        self.samples = [(name(s[0]), s[5]) for s in shdr]          # name, sample rate
        # instruments: list of zones (keylo, keyhi, vello, velhi, sample index)
        self.instruments = []
        for i in range(len(inst) - 1):
            zones = []
            glo = (0, 127, 0, 127)
            for b in range(inst[i][1], inst[i + 1][1]):
                klo, khi, vlo, vhi = glo
                sample = None
                for g in range(ibag[b][0], ibag[b + 1][0]):
                    op, amount = igen[g]
                    if op == 43: klo, khi = amount & 0xff, amount >> 8
                    elif op == 44: vlo, vhi = amount & 0xff, amount >> 8
                    elif op == 53: sample = amount
                if sample is None:
                    if b == inst[i][1]:
                        glo = (klo, khi, vlo, vhi)      # global zone
                else:
                    zones.append((klo, khi, vlo, vhi, sample))
            self.instruments.append((name(inst[i][0]), zones))
        self.presets = []
        for i in range(len(phdr) - 1):
            pname, program, bank, bagndx = phdr[i][:4]
            zones = []
            glo = (0, 127, 0, 127)
            for b in range(bagndx, phdr[i + 1][3]):
                klo, khi, vlo, vhi = glo
                instrument = None
                for g in range(pbag[b][0], pbag[b + 1][0]):
                    op, amount = pgen[g]
                    if op == 43: klo, khi = amount & 0xff, amount >> 8
                    elif op == 44: vlo, vhi = amount & 0xff, amount >> 8
                    elif op == 41: instrument = amount
                if instrument is None:
                    if b == bagndx:
                        glo = (klo, khi, vlo, vhi)
                else:
                    zones.append((klo, khi, vlo, vhi, instrument))
            self.presets.append({'name': name(pname), 'bank': bank, 'program': program, 'zones': zones})
        self.presets.sort(key=lambda p: (p['bank'], p['program']))

    def _read_list(self, data, kind, pdta):
        pos = 0
        while pos + 8 <= len(data):
            sid, ssize = struct.unpack('<4sI', data[pos:pos + 8])
            chunk = data[pos + 8:pos + 8 + ssize]
            pos += 8 + ssize + (ssize & 1)
            if kind == b'INFO':
                self.info[sid.decode('latin-1')] = chunk
            else:
                pdta[sid] = chunk

    def key_samples(self, preset):
        """key -> sorted list of sample names that sound on it (any velocity)."""
        keys = {}
        for klo, khi, _, _, ins in preset['zones']:
            for zlo, zhi, _, _, s in self.instruments[ins][1]:
                for k in range(max(klo, zlo), min(khi, zhi) + 1):
                    keys.setdefault(k, set()).add(self.samples[s][0])
        return {k: sorted(v) for k, v in keys.items()}
