# Helpers for the checks of liveroom-media, the helper program that imports a song and separates it into parts
# (docs/stem-split-plan.md appendix A 4.1 and 5; Source/Media/Media.h). These checks start NO test copy of Live Room,
# open no audio device and make no sound: they run the helper as a command-line program on made-up sound, in a folder
# of their own under the tests' work folder, and stop it by its own process id. The band's data folder is never read
# (lr's guard is in force here too).
import hashlib, json, os, shutil, signal, subprocess, sys, threading, time
import lr

HELPER = os.environ.get('LIVEROOM_MEDIA') or lr.REPO + '/build-drums/LiveRoomMedia_artefacts/Release/liveroom-media'
WORK = lr.WORK + '/media'
PASS_DBFS = -120.0
LEAVES = {'leadVocals': 'Lead vocals', 'backingVocals': 'Backing vocals', 'bass': 'Bass', 'guitar': 'Guitar', 'keys': 'Keys', 'other': 'Other',
          'kick': 'Kick', 'snare': 'Snare', 'toms': 'Toms', 'hihat': 'Hi-hat', 'ride': 'Ride', 'crash': 'Crash', 'drumRoom': 'Drum room'}
_failed = []

def need_helper():
    """The helper is built only where MLX was found (CMakeLists.txt, LIVEROOM_MLX_DIR): without it these checks are skipped."""
    if not os.path.exists(HELPER):
        print('SKIPPED: no liveroom-media at %s (configure with -DLIVEROOM_MLX_DIR=<folder of MLX> and build, or set LIVEROOM_MEDIA).' % HELPER)
        sys.exit(lr.SKIPPED)
    os.makedirs(WORK, exist_ok=True)

def need_models():
    """The folder of a real model pack (pack.json and its weights, made by tools/stem-models/make_pack.py), or the check is skipped."""
    pack = os.environ.get('LIVEROOM_TEST_MODELS', '')
    if not os.path.exists(os.path.join(pack, 'pack.json')):
        print('SKIPPED: this check runs the real models. Set LIVEROOM_TEST_MODELS to a pack folder (tools/stem-models/make_pack.py makes one). Not run.')
        sys.exit(lr.SKIPPED)
    return pack

def check(ok, words):
    print(('ok    ' if ok else 'FAIL  ') + words)
    if not ok: _failed.append(words)
    return ok

def done():
    """Ends the check: removes its folder, says the outcome, exits 0 or 1."""
    if not os.environ.get('LIVEROOM_TEST_KEEP'): shutil.rmtree(lr.WORK, ignore_errors=True)
    print('PASS' if not _failed else 'FAILED: %d\n  ' % len(_failed) + '\n  '.join(_failed))
    sys.exit(1 if _failed else 0)

#---------------------------------------------------------------------------------------------------------------------
_ref = None
def ref(*args):
    """Tests/split_ref.cpp (built once a run): the arithmetic of these checks, and the made-up sound. Returns its JSON."""
    global _ref
    if _ref is None:
        os.makedirs(WORK, exist_ok=True)
        _ref = WORK + '/split_ref'
        subprocess.run(['clang++', '-std=c++17', '-O2', '-o', _ref, lr.REPO + '/Tests/split_ref.cpp'], check=True)
    out = subprocess.run([_ref] + [str(a) for a in args], stdout=subprocess.PIPE, check=True).stdout
    return json.loads(out)

def make(path, kind, rate=44100, channels=2, frames=44100, fmt='float32', seed=1):
    ref('make', path, rate, channels, frames, kind, fmt, seed)
    return path

def next_prime(n):
    while any(n % d == 0 for d in range(2, int(n ** 0.5) + 1)): n += 1
    return n

def sha(path):
    h = hashlib.sha256()
    with open(path, 'rb') as f:
        for block in iter(lambda: f.read(1 << 20), b''): h.update(block)
    return h.hexdigest()

#---------------------------------------------------------------------------------------------------------------------
def fir_pack(folder, karaoke='vocals', chunks=None, stages=('vocals', 'lead', 'parts', 'kit'), sleep_ms=0, version='1'):
    """A pack of the test engine (no model file): what stands where the models stand in the checks of place and length."""
    os.makedirs(folder, exist_ok=True)
    chunks = chunks or {}
    pack = {'pack': 1, 'id': 'test-fir', 'name': 'Test engine', 'version': version, 'engine': 'test-fir', 'rate': 44100, 'overlap': 0.25,
            'karaokeInput': karaoke, 'files': [],
            'stages': [dict({'stage': s, 'sleepMs': sleep_ms}, **({'chunk': chunks[s]} if s in chunks else {})) for s in stages]}
    with open(folder + '/pack.json', 'w') as f: json.dump(pack, f)
    return folder

SMALL = {'vocals': 8192, 'lead': 10007, 'parts': 6000, 'kit': 4096}   # (chunks of a fifth of a second: many joins in a short sound)

class Job:
    """One job folder as the app would write it: <dir>/media/.jobs/<id>/job.json."""
    def __init__(self, name, what='import+split', source=None, rate=48000, pack=None, folder=None, **more):
        self.dir = folder or WORK + '/' + name.replace(' ', '_')
        self.media = self.dir + '/media'
        self.folder = self.media + '/.jobs/1'
        self.name = name
        os.makedirs(self.folder, exist_ok=True)
        self.job = dict({'job': 1, 'what': what, 'name': name, 'media': self.media, 'rate': rate}, **more)
        if source is not None: self.job['source'] = source
        if pack is not None: self.job['pack'] = pack
        self.write()
    def write(self):
        with open(self.folder + '/job.json', 'w') as f: json.dump(self.job, f)
    def original(self): return '%s/%s.wav' % (self.media, self.name)
    def prefix(self): return '%s/%s' % (self.media, self.name)
    def part(self, stem): return '%s/%s - %s.wav' % (self.media, self.name, LEAVES[stem])
    def parts(self): return [self.part(s) for s in LEAVES]
    def manifest(self):
        with open('%s/%s.split.json' % (self.media, self.name)) as f: return json.load(f)
    def left_in_media(self):
        """Every file in the media folder and the folders of its jobs, by name."""
        found = []
        for base, _, files in os.walk(self.media):
            found += [os.path.relpath(os.path.join(base, n), self.media) for n in files]
        return sorted(found)
    def run(self, fresh=False, on_line=None, timeout=3600, close_stdin_at=None):
        """Runs the helper on the job. on_line(line, proc, say) is called for every line it prints: say('cancel') writes
        to its stdin, proc.kill() is the kill by process id. Returns (lines, exit status)."""
        args = [HELPER, 'run', self.folder] + (['--fresh'] if fresh else [])
        proc = subprocess.Popen(args, stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        watchdog = threading.Timer(timeout, proc.kill); watchdog.start()
        def say(word):
            try: proc.stdin.write((word + '\n').encode()); proc.stdin.flush()
            except (BrokenPipeError, ValueError): pass
        lines = []
        try:
            for raw in proc.stdout:
                try: line = json.loads(raw)
                except ValueError: line = {'notJson': raw.decode('utf-8', 'replace')}
                lines.append(line)
                if close_stdin_at and close_stdin_at(line):
                    try: proc.stdin.close()
                    except OSError: pass
                if on_line: on_line(line, proc, say)
            status = proc.wait()
        finally:
            watchdog.cancel()
            for pipe in (proc.stdin, proc.stdout):
                try: pipe.close()
                except OSError: pass
        self.stderr = proc.stderr.read().decode('utf-8', 'replace'); proc.stderr.close()
        return lines, status

def last(lines): return lines[-1] if lines else {}
def result_ok(lines, status): return status == 0 and last(lines).get('result') == 'ok'
def error_of(lines, status): return last(lines).get('error') if status == 1 else 'exit %s: %s' % (status, last(lines))

def null_of(job):
    """The parts added up minus the Original (the plan's null test)."""
    return ref('null', job.original(), *job.parts())

def afconvert(source, target, *args):
    return subprocess.run(['afconvert'] + list(args) + [source, target], stdout=subprocess.PIPE, stderr=subprocess.PIPE).returncode == 0
