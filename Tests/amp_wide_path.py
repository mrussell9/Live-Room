# Neural Amp Modeler, built in: amp sounds are read from a folder whose name has letters beyond ASCII
# (docs/windows-port-plan.md 2.2, the row `Amp.cpp:271`; step W3).
#
# On Windows a path handed to the standard library as narrow text is read in the PC's own code page, so a data
# folder under a user name with an accent, or with letters that page does not have at all, loaded none of its amp
# sounds: Core was given a path it could not find. The amp now hands Core the path in Windows' wide letters
# (Amp.cpp, loadNam). On a Mac the path is UTF-8 either way and this passes as it always would have.
#
# The app's own measurement is run once (`--test-amp` with LIVEROOM_AMP_MEASURE: Source/AmpTest.cpp, measureFiles),
# with no audio device, no window, no band and no sound, on a library folder and on files that both stand under
# such a name: each file is read where the player has it, copied into the library under its fingerprint and read
# again from there, as a player adding a sound does it.
#
# The files are made here by Tests/amp_models.py: random numbers, nothing downloaded, nothing captured. Nothing of
# the band's is read (the data folder is this test's own and empty).
#
#   python3 Tests/amp_wide_path.py
import json, os, shutil, subprocess, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr, amp_models

# (an accent Western Europe's code page has, a letter it has not, and two no Western page has: on a PC set to
#  another page the same name still holds letters that page cannot say)
NAME = 'Zoë Müller Łódź 音楽'
FOLDER = lr.WORK + '/amp-wide-path'
fails = []
def check(what, ok, detail=''):
    print(('  ok    ' if ok else '  FAIL  ') + what + ((' | ' + str(detail)) if detail != '' else '')); sys.stdout.flush()
    if not ok: fails.append(what)

def main():
    shutil.rmtree(FOLDER, ignore_errors=True)
    folder = FOLDER + '/' + NAME
    made, data, report = folder + '/made', folder + '/data', folder + '/report.json'
    os.makedirs(made); os.makedirs(data)
    files = [amp_models.write_nam(made + '/a2.nam', amp_models.a2(seed=1, name='Wide A2')),
             amp_models.write_nam(made + '/a1_nano.nam', amp_models.a1('nano', seed=3, name='Wide A1 nano')),
             amp_models.write_nam(made + '/lstm_1x16.nam', amp_models.lstm(seed=11))]
    env = dict(os.environ, LIVEROOM_STUDIO_SILENT='1', LIVEROOM_TEST_STAND_IN='1', LIVEROOM_TEST_NO_MIDI='1', LIVEROOM_DATA_DIR=data,
               LIVEROOM_AMP_MEASURE='|'.join(files))
    env.pop('LIVEROOM_STUDIO_TEST', None); env.pop('LIVEROOM_AMP_MEASURE_ALONE', None)
    assert os.path.exists(lr.APP), 'build it first: cmake --build build-drums'
    lr.refuse_if_another_copy()
    p = subprocess.Popen([lr.APP, '--test-amp', folder, report], env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace')
    try: out = p.communicate(timeout=300)[0]
    except subprocess.TimeoutExpired:
        p.kill(); raise
    check('the copy ran and wrote its report under a folder named with letters beyond ASCII', 'AMP done' in out and os.path.exists(report), out.strip()[-400:])
    if not os.path.exists(report): return
    r = json.load(open(report, encoding='utf-8'))
    got = {f['file']: f for f in r['files']}
    for path in files:
        name = os.path.basename(path); f = got.get(name, {})
        check('%s is read where it stands and added' % name, f.get('added') is True and not f.get('error'), f.get('error', 'not in the report'))
        check('%s is read again from the library and measured' % name, f.get('ok') is True and f.get('timed', 0) > 0, f.get('timed'))
    kept = [n for n in os.listdir(folder + '/library') if n.endswith('.nam')] if os.path.isdir(folder + '/library') else []
    check('the library under that name holds the three sounds, each under its fingerprint', len(kept) == 3 and all(len(n) == 64 + 4 for n in kept), kept)

main()
print('\n%s' % ('ALL PASS' if not fails else 'FAILED: %d\n  ' % len(fails) + '\n  '.join(fails)))
sys.exit(1 if fails else 0)
