#!/usr/bin/env python3
# What the live room's memory settles at in a session, with the engine alone (no app, no window, no sound): plan 9.6.
#
#   python3 Tests/stage_live_memory.py [--rest 120] [--size 2880 1428] [--views "<names>"] [--env NAME=VALUE ...] [--label words]
#
# Runs the look test (Tests/stage_live_shot.mm, built by Tests/stage_live_build.sh) in its session mode: load, ten moves
# through the views as the Stage makes them with a player in the band, two of them with tier 1 held and two with tier 2,
# then the rest; no picture is taken. Prints, for each stage, the footprint (as Activity Monitor counts it), what Metal
# says the process holds on the GPU, and the footprint by kind from vmmap. --env passes a switch to the engine
# (LIVEROOM_STAGE_LIVE_TRIM=1 and so on), so two runs can be put side by side.
#
# The engine alone has no window: the app adds its own (the layer's drawables, JUCE's window, the plugins). The figures
# here are for comparing one setting with another and for the engine's own part; the app's are taken by Tests/stage_live.py.
import os, re, subprocess, sys, tempfile

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
args = sys.argv[1:]
def option(name, count=1, default=None):
    if name in args:
        i = args.index(name); got = args[i + 1:i + 1 + count]; del args[i:i + 1 + count]
        return got[0] if count == 1 else got
    return default
rest = float(option('--rest', default='120'))
size = option('--size', 2, ['2880', '1428'])
views = option('--views')
label = option('--label', default='')
room = option('--room', default=os.path.join(REPO, 'build-art', 'live'))
extra = {}
while '--env' in args:
    k, _, v = option('--env').partition('='); extra[k] = v

binary = os.path.join(os.environ.get('TMPDIR', '/tmp'), 'liveroom-tests', 'stage_live_shot')
if not os.path.exists(binary): sys.exit('build the look test first: sh Tests/stage_live_build.sh')
folder = tempfile.mkdtemp(prefix='liveroom-session-')
env = dict(os.environ, STAGE_LIVE_SESSION='%s %g' % (folder, rest), STAGE_LIVE_KEEPOUT='-1.1 5.1 0 1.1 6.9 1.8', **extra)
if views: env['STAGE_LIVE_SESSION_VIEWS'] = views
out = subprocess.run([binary, room, os.path.join(REPO, 'art', 'stage', 'study.json'), 'home', size[0], size[1], '-'], env=env, capture_output=True, text=True)

unit = {'K': 1 / 1024, 'M': 1.0, 'G': 1024.0}
def kinds(file):
    found = {}
    try: text = open(file).read()
    except OSError: return found
    for line in text.splitlines():
        m = re.match(r'^([A-Za-z_][A-Za-z_ ().-]*?)\s+([\d.]+[KMG])\s+([\d.]+[KMG])\s+([\d.]+[KMG])\s+([\d.]+[KMG])', line)
        if m and not m.group(1).strip().startswith('TOTAL'):
            mb = lambda s: float(s[:-1]) * unit[s[-1]]
            dirty = mb(m.group(4)) + mb(m.group(5))
            if dirty >= 3.0: found[m.group(1).strip()] = round(dirty, 1)
    return found

print('session%s: %s x %s, %g s at rest%s' % (' (' + label + ')' if label else '', size[0], size[1], rest, ''.join(', %s=%s' % kv for kv in extra.items())))
for line in out.stdout.splitlines():
    m = re.match(r'stage (\S+): (.*)', line)
    if m:
        k = kinds(os.path.join(folder, m.group(1) + '.txt'))
        print('  %-22s %s' % (m.group(1), m.group(2)))
        print('  %-22s %s' % ('', ', '.join('%s %.0f' % (n, k[n]) for n in sorted(k, key=lambda n: -k[n])[:9])))
    elif line.startswith(('session:', 'note:', 'no view', 'did not start')): print('  ' + line)
if out.returncode != 0: print('  the look test ended with %d: %s' % (out.returncode, out.stderr.strip().splitlines()[-1:] or ''))
sys.exit(out.returncode)
