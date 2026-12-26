# Writes made-up Logic Pro projects for Tests/import_logic.py: a ProjectData laid out as docs/logic-import.md says, its two
# plists, and short WAVs whose samples say where they are (sample n of a recording is n + 1 in 24 bits, times its sign), so
# that a clip's place in its recording can be read back to the sample. Nothing of anyone's own project is in here.
import io, os, plistlib, struct, zipfile

BAR1, ORIGIN, PPQ = 0x9600, 0x8700, 960
AUDIO, SEQUENCE = 0x24, 0x20

def chunk(tag, data, cls=0, obj=0, sub=0):
    header = bytearray(24); struct.pack_into('<H', header, 2, cls); struct.pack_into('<II', header, 6, obj, sub)
    return tag.encode()[::-1] + bytes(header) + struct.pack('<Q', len(data)) + bytes(data)

def text8(s): b = s.encode('utf-8'); return struct.pack('<H', len(b)) + b
def text16(s): b = s.encode('utf-16le'); return struct.pack('<H', len(b) // 2) + b

def split(tick):
    whole = int(tick); return whole, int(round((tick - whole) * 65536))

def event(kind, tick, track, ref=0xffffffff, sub=0, file=0):
    whole, part = split(tick)
    e = bytearray(80); e[0] = kind
    struct.pack_into('<HI', e, 2, part, whole); struct.pack_into('<H', e, 20, track)
    struct.pack_into('<I', e, 32, ref); struct.pack_into('<II', e, 40, sub, file)
    return bytes(e)

def note(tick): return bytes([0x90, 0, 0, 0]) + struct.pack('<I', tick) + bytes(8)
END = b'\xf1' + bytes(15)

class Project:
    """tracks: names, in order. Then file(), region(), folder(), notes(); data() is the ProjectData."""
    def __init__(self, tracks, tempos=((ORIGIN, 120.0),)):
        self.tracks, self.tempos = list(tracks), list(tempos)
        self.files, self.stretches, self.sequences, self.events = [], [], [], []
    def file(self, name): self.files.append(name); return len(self.files)
    def stretch(self, file, start, length, name):
        self.stretches.append((file, start, length, name)); return len(self.stretches)
    def region(self, track, tick, file, start, length, name):
        self.events.append(event(AUDIO, tick, track, sub=self.stretch(file, start, length, name), file=file))
    def notes(self, track, tick, name='Notes'):
        self.sequences.append((100 + len(self.sequences), name, 960, [(0, 0)], [note(ORIGIN), note(ORIGIN + 480)]))
        self.events.append(event(SEQUENCE, tick, track, ref=self.sequences[-1][0]))
    def folder(self, track, tick, length, name, takes):
        """takes: [heard, [(tick within the folder, file, start, length, name)]] for each take track; the times count from ORIGIN"""
        inside = [event(AUDIO, ORIGIN + t, n + 1, sub=self.stretch(f, s, l, called), file=f)
                  for n, (_, regions) in enumerate(takes) for t, f, s, l, called in regions]
        self.sequences.append((100 + len(self.sequences), name, length, [(0 if heard else 8, 0) for heard, _ in takes], inside))
        self.events.append(event(SEQUENCE, tick, track, ref=self.sequences[-1][0]))
    def sequence(self, cls, obj, name, length, tracks, events):
        whole, part = split(length); n = name.encode('utf-8')
        body = bytes(16) + text8(name) + b'\0' * (len(n) & 1) + bytes(58) + struct.pack('<HI', part, whole) + bytes(20)
        out = chunk('MSeq', body, cls, obj)
        for flags, channel in tracks:
            t = bytearray(57); t[3] = flags; struct.pack_into('<I', t, 8, channel); out += chunk('Trak', t, cls, obj)
        return out + chunk('EvSq', b''.join(events) + END, cls, obj)
    def data(self):
        out = bytes.fromhex('2347c0ab') + bytes(20) + chunk('Song', b'made up')
        for i, name in enumerate(self.tracks): out += chunk('Envi', bytes(158) + text8(name) + bytes(7), 1, 1000 + i)
        for i, name in enumerate(self.files): out += chunk('AuFl', bytes(8) + text16(name) + bytes(5), 1, i + 1)
        for i, (f, start, length, name) in enumerate(self.stretches):
            d = bytearray(66); struct.pack_into('<Q', d, 6, start); struct.pack_into('<I', d, 22, length)
            out += chunk('AuRg', bytes(d) + text8(name) + bytes(3), 1, f, i + 1)
        tempo = b''.join(b'\x60' + bytes(3) + struct.pack('<I', int(t)) + bytes(8) + struct.pack('<I', round(bpm * 10000)) + bytes(12)
                         for t, bpm in self.tempos)
        out += self.sequence(3, 0, 'Tempo', 0, [], [tempo])
        for obj, name, length, tracks, events in self.sequences: out += self.sequence(0x17, obj, name, length, tracks, events)
        return out + self.sequence(0x17, 4, 'Arrange', 960 * 400, [(0, 1000 + i) for i in range(len(self.tracks))], self.events)

def wav(frames, rate=48000, channels=1, first=1, pad=True, extra=b''):
    """24-bit; sample n is first + n (the right side minus that). pad=False: an odd-sized data chunk with no byte after it."""
    data = bytearray()
    for n in range(frames):
        v = (first + n) % 8000000
        data += v.to_bytes(3, 'little', signed=True)
        if channels == 2: data += (-v).to_bytes(3, 'little', signed=True)
    fmt = struct.pack('<HHIIHH', 1, channels, rate, rate * channels * 3, channels * 3, 24)
    body = b'WAVE' + b'fmt ' + struct.pack('<I', len(fmt)) + fmt + b'data' + struct.pack('<I', len(data)) + bytes(data)
    if len(data) & 1 and pad: body += b'\0'
    body += extra
    return b'RIFF' + struct.pack('<I', len(body)) + body

def members(name, data, wavs, meta, variants=None, number='000', binary=False):
    """{path: bytes} of <name>.logicx"""
    root = name + '.logicx'; form = plistlib.FMT_BINARY if binary else plistlib.FMT_XML
    all = {root + '/Resources/ProjectInformation.plist': plistlib.dumps({'VariantNames': variants or {'0': name}}, fmt=form),
           '%s/Alternatives/%s/MetaData.plist' % (root, number): plistlib.dumps(meta, fmt=form),
           '%s/Alternatives/%s/ProjectData' % (root, number): data}
    for file, content in wavs.items(): all['%s/Media/Audio Files/%s' % (root, file)] = content
    return all

def zipped(path, files, stored=False):
    with zipfile.ZipFile(path, 'w', zipfile.ZIP_STORED if stored else zipfile.ZIP_DEFLATED) as z:
        for name, content in files.items(): z.writestr(name, content)
    return path

def on_disk(folder, files):
    for name, content in files.items():
        p = os.path.join(folder, name); os.makedirs(os.path.dirname(p), exist_ok=True)
        with open(p, 'wb') as f: f.write(content)
