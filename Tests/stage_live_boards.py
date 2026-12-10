#!/usr/bin/env python3
# The pedalboards close up, with the engine alone (no app, no window, no sound): plan 9.5.
#
#   python3 Tests/stage_live_boards.py [--out <folder>] [--size 1440 900] [--light "<watts r g b right up back reach cone size>"]
#                                      [--only <pedal node> ...] [--zoom]
#
# Puts every exported board in the room (the Tone King board where placements.json has it, the others on stand-in spots
# of the floor, since no place of the band carries them yet), works out each chosen pedal's close-up camera from
# boards.json (its camera in the board's frame, turned and moved as the board is placed), and writes what the engine
# draws from it as <out>/<pedal>_engine.png. Prints the middle of the plate and of its neighbours in linear light, so
# that the close-up's lamp can be settled by figures as well as by eye. Needs the look test (sh Tests/stage_live_build.sh).
import json, math, os, subprocess, sys, tempfile

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ROOM = os.path.join(REPO, 'build-art', 'live')
args = sys.argv[1:]
def option(name, count=1, default=None):
    if name in args:
        i = args.index(name); got = args[i + 1:i + 1 + count]; del args[i:i + 1 + count]
        return got[0] if count == 1 else got
    return default
out = option('--out', default=os.path.join(REPO, 'build-art', 'live-test', 'boards'))
size = option('--size', 2, ['1440', '900'])
light = option('--light')
only = []
while '--only' in args: only.append(option('--only'))
os.makedirs(out, exist_ok=True)

placements = json.load(open(os.path.join(ROOM, 'placements.json')))
boards = json.load(open(os.path.join(ROOM, 'boards.json')))['boards']
# where each board stands: the export's own place, or a stand-in spot (x, y, yaw in degrees) on the open floor
STAND_IN = {'boards/nolly_board.glb': (2.08, 3.24, 118.8), 'boards/dg_board_b7k.glb': (1.3, 2.0, 160.0), 'boards/dg_board_vdu.glb': (-0.4, 1.6, -170.0)}
where = {}
models = []
for name in sorted(f for f in os.listdir(ROOM) if f.endswith('.glb')):
    p = placements.get(name[:-4])
    if p: models.append({'file': name, 'at': p['position'], 'yaw': p['yawDeg']}); where[name] = (p['position'][0], p['position'][1], p['yawDeg'])
    else: models.append(name)
for b in boards:
    if b['board'] in where: continue
    if not os.path.exists(os.path.join(ROOM, b['board'])): print('missing: ' + b['board']); continue
    x, y, yaw = STAND_IN[b['board']]
    models.append({'file': b['board'], 'at': [x, y, 0.0], 'yaw': yaw}); where[b['board']] = (x, y, yaw)
manifest = os.path.join(tempfile.mkdtemp(prefix='liveroom-boards-'), 'live.json')
json.dump({'models': models}, open(manifest, 'w'))

def world(board, p):
    x, y, yaw = where[board]; c, s = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
    return (x + p[0] * c - p[1] * s, y + p[0] * s + p[1] * c, p[2])

binary = os.path.join(os.environ.get('TMPDIR', '/tmp'), 'liveroom-tests', 'stage_live_shot')
failed = 0
for b in boards:
    if b['board'] not in where: continue
    for pedal in b['pedals']:
        tag = pedal['node'] + ('' if b['board'].count('dg_board') == 0 else '@' + b['board'].split('_')[-1][:-4])
        if only and pedal['node'] not in only and tag not in only: continue
        cam = pedal['closeUp']
        at, to = world(b['board'], cam['position']), world(b['board'], cam['target'])
        env = dict(os.environ, LIVEROOM_STAGE_LIVE_MANIFEST=manifest,
                   STAGE_LIVE_POSE='%f %f %f %f %f %f %f 1' % (at + to + (cam['lensMm'],)))
        if light: env['STAGE_LIVE_CLOSELIGHT'] = light
        png = os.path.join(out, tag.replace('@', '_') + '_engine.png')
        got = subprocess.run([binary, ROOM, os.path.join(REPO, 'art', 'stage', 'study.json'), 'home', size[0], size[1], png], env=env, capture_output=True, text=True)
        ok = got.returncode == 0 and os.path.exists(png)
        missing = [l for l in (got.stdout + got.stderr).splitlines() if 'could not be read' in l or 'no part called' in l]
        print('%s  %-28s %s%s' % ('ok  ' if ok else 'FAIL', tag, png, ''.join('\n        ' + m for m in missing[:6])))
        failed += 0 if ok else 1
sys.exit(1 if failed else 0)
