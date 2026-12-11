#!/usr/bin/env python3
"""Writes ../rig-screen.html: an interactive mockup of Design/03-stage.md revision S. The room is a still picture; a click on a
player slides in their real plugin. Run: python3 build_rig_screen.py   (macOS: the pictures are cut with sips)

The page is rig_screen.css and rig_screen.js (beside this file). The plugins' own pictures are cut out of plugin-host's test
pictures (build-art/handoff/plugin-embed/) into build-art/rig-plugins/. THEY SHOW MAKERS' NAMES AND MUST STAY OUT OF GIT:
build-art is ignored. Without them the page draws a plain box with the plugin's name."""
import os, subprocess

HERE = os.path.dirname(os.path.abspath(__file__))
MOCK = os.path.join(HERE, '..')
REPO = os.path.abspath(os.path.join(MOCK, '..', '..'))
FROM, TO = os.path.join(REPO, 'build-art/handoff/plugin-embed'), os.path.join(REPO, 'build-art/rig-plugins')
# where each plugin stands in its picture, in points (the trial's log); the pictures are two pixels a point
SEEN = {'toneking': (136, 104, 868, 663), 'nolly': (136, 104, 868, 663), 'darkglass': (136, 104, 868, 663), 'sd3': (80, 104, 980, 663), 'mantra': (18, 104, 1103, 663)}

if os.path.isdir(FROM):
    os.makedirs(TO, exist_ok=True)
    for name, (x, y, w, h) in SEEN.items():
        src = os.path.join(FROM, name + '-1440x900.png')
        if os.path.exists(src):
            subprocess.run(['sips', '-c', str(h * 2), str(w * 2), '--cropOffset', str(y * 2), str(x * 2), src, '--out', os.path.join(TO, name + '.png')], check=True, stdout=subprocess.DEVNULL)

read = lambda *p: open(os.path.join(*p), encoding='utf-8').read()
stage = read(MOCK, 'stage.html')
icons = stage[stage.index('<svg width="0" height="0"'):stage.index('</defs></svg>') + 13]          # the shared icons, as build_stage_views.py takes them
page = ('<!DOCTYPE html>\n<html lang="en"><head><meta charset="utf-8"><title>Live Room: a player\'s real plugin in the Stage</title><link rel="stylesheet" href="tokens.css">\n<style>\n' + read(HERE, 'rig_screen.css') +
        '</style></head>\n<body class="lr">' + icons + '\n<div id="app"></div>\n<script>\n' + read(HERE, 'rig_screen.js') + '</script>\n</body></html>\n')
with open(os.path.join(MOCK, 'rig-screen.html'), 'w', encoding='utf-8') as f:
    f.write(page)
print('rig-screen.html: %d kB; plugin pictures: %s' % (len(page) // 1024, ', '.join(sorted(os.listdir(TO))) if os.path.isdir(TO) else 'none, boxes instead'))
