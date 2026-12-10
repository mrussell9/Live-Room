#!/usr/bin/env python3
"""The live room's camera rules as a table: which way round a move goes, that it stays out of gear, kit and walls, that
the new subject stays in the middle of the picture, and the lens that keeps a rig whole at every shape of window
(Source/StageLivePath.h; docs/stage-photoreal-plan.md 9.4). No app and no engine: it builds Tests/stage_live_path.cpp
against that one header and runs it.

    python3 Tests/stage_live_path.py"""
import os, subprocess, sys

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(os.environ.get('TMPDIR', '/tmp'), 'liveroom-tests')
os.makedirs(OUT, exist_ok=True)
exe = os.path.join(OUT, 'stage_live_path')
built = subprocess.run(['clang++', '-std=c++20', '-O1', '-Wall', '-I', os.path.join(REPO, 'Source'), os.path.join(REPO, 'Tests', 'stage_live_path.cpp'), '-o', exe],
                       capture_output=True, text=True)
if built.returncode != 0:
    print(built.stderr)
    sys.exit('FAIL  the table did not build')
sys.exit(subprocess.run([exe]).returncode)
