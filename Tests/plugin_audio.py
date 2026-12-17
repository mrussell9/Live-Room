# Opening and closing a plugin in Live Room's window never stops the band's audio (Design/03-stage.md revision S). A silent
# test copy of the band with its own data folder (Tests/lr.py). First nothing is opened (the control), then every player's real
# plugin is opened and closed several times; all the while the system's own log is asked whether it stopped the copy's audio.
# A Mac that is asleep with its maintenance running lists its speakers but does not run them: the control then loses the audio
# too, and the run says that it can tell nothing (exit 2). Wake the Mac and run it again.
#   python3 Tests/plugin_audio.py
import os, shutil, subprocess, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

DRIVE, ROUNDS, CONTROL = lr.WORK + '/drive-pluginaudio', 5, 30
def run(*lines, timeout=90):
    done = DRIVE + '/done.txt'
    if os.path.exists(done): os.remove(done)
    open(DRIVE + '/run.tmp', 'w').write('\n'.join(lines) + '\n'); os.replace(DRIVE + '/run.tmp', DRIVE + '/run.txt')
    for _ in range(timeout * 10):
        time.sleep(0.1)
        if not os.path.exists(DRIVE + '/run.txt') and os.path.exists(done):
            text = open(done).read().strip()
            if text != 'ok': raise Exception('driver: ' + text)
            return
    raise Exception('the driver did not finish: %r' % (lines,))
def clock(): return time.strftime('%Y-%m-%d %H:%M:%S')
def stops(pid, since, until):
    time.sleep(2)
    text = subprocess.run(['/usr/bin/log', 'show', '--start', since, '--end', until, '--style', 'compact', '--predicate',
                           'processID == %d AND eventMessage CONTAINS "ending the transport"' % pid], capture_output=True, text=True).stdout
    return [l.split()[1] for l in text.splitlines() if 'ending the transport' in l]
def rigs(): return [r for m in lr.get('/state')['members'] for r in m['rig'] if r['live'] and r.get('plugin')]

lr.plugin_band()   # (every player on a real plugin: Superior Drummer, Tone King, Darkglass)
shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
os.environ.pop('LIVEROOM_PLUGIN_PLACEHOLDER', None)
lr.start(wait_for_kit=False); time.sleep(3)
try:
    pid = int(subprocess.run("ps -axo pid,command | grep 'build-drums.*MacOS/Live Room' | grep -v grep", shell=True, capture_output=True, text=True).stdout.split()[0])
    for _ in range(180):
        if all(not r.get('loading') for r in rigs()): break
        time.sleep(0.5)
    run('do tab stage', 'size 1440 900', 'wait 1500')
    a = clock(); time.sleep(CONTROL); b = clock()
    control = stops(pid, a, b)
    print('nothing opened, %d s: the audio stopped %d times %s' % (CONTROL, len(control), control)); sys.stdout.flush()
    a = clock(); opened = 0; t0 = time.time()
    for _ in range(ROUNDS):
        for r in rigs():
            run('do stagetab activate %d' % r['id'], 'wait 1500', 'do stagetab section input', 'wait 700'); opened += 1
    b = clock(); during = stops(pid, a, b)
    print('%d openings of %s, %d s: the audio stopped %d times %s' % (opened, [r['plugin'] for r in rigs()], time.time() - t0, len(during), during))
finally:
    lr.stop()
if control: print('it says nothing: the audio stopped with nothing opened, so the Mac is not running its speakers'); sys.exit(2)
print('FAIL' if during else 'ok'); sys.exit(1 if during else 0)
