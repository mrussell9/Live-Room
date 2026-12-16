# A test copy opens nothing to the network (the owner, 2026-12-15): the only socket it owns is its HTTP listener on
# 127.0.0.1 (from 8751), and connections to it from this computer. No room finder (UDP 8749 on every interface), no
# room announcement (UDP broadcast, Bonjour), nothing bound to 0.0.0.0, :: or a network address. Remote.cpp: the
# constructor and Remote::announce, both on LIVEROOM_DATA_DIR, the condition that already picks 127.0.0.1.
# The real app (no LIVEROOM_DATA_DIR) is not touched by this check and keeps its phone support.
# A silent test copy with its own data folder (Tests/lr.py); never the real app. Works on the Mac (lsof) and on
# Windows (netstat).
#   python3 Tests/test_copy_offline.py                    the check
#   python3 Tests/test_copy_offline.py --stage <file.png> also a picture of the Stage tab, taken while the copy runs
import os, re, shutil, subprocess, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

DRIVE = lr.WORK + '/drive-offline'
fails = []
def check(what, ok, detail=''):
    print(('ok    ' if ok else 'FAIL  ') + what + ((' | %s' % (detail,)) if detail != '' and not ok else '')); sys.stdout.flush()
    if not ok: fails.append(what)

def run(*lines, timeout=30):
    done = DRIVE + '/done.txt'
    if os.path.exists(done): os.remove(done)
    open(DRIVE + '/run.tmp', 'w').write('\n'.join(lines) + '\n'); os.replace(DRIVE + '/run.tmp', DRIVE + '/run.txt')
    for _ in range(timeout * 10):
        time.sleep(0.1)
        if not os.path.exists(DRIVE + '/run.txt') and os.path.exists(done): return open(done).read().strip() == 'ok'
    raise Exception('the driver did not finish: %r' % (lines,))

def sockets(pid):
    """every socket the process owns, as (protocol, local, remote, state); remote and state '' where there are none"""
    found = []
    if lr.WIN:
        out = subprocess.run(['netstat', '-ano'], capture_output=True, text=True).stdout   # (TCP, UDP, IPv4 and IPv6)
        for line in out.splitlines():
            f = line.split()
            if len(f) >= 4 and f[0] in ('TCP', 'UDP') and f[-1] == str(pid):
                if f[0] == 'TCP': found.append(('TCP', f[1], f[2], f[3]))
                else: found.append(('UDP', f[1], f[2], ''))
        return found
    out = subprocess.run(['lsof', '-nP', '-a', '-p', str(pid), '-i', '-F', 'PnT'], capture_output=True, text=True).stdout
    entry = None
    for line in out.splitlines():
        if line.startswith('P'):
            entry = [line[1:], '', '', '']; found.append(entry)
        elif line.startswith('n') and entry is not None:
            local, _, remote = line[1:].partition('->'); entry[1], entry[2] = local, remote
        elif line.startswith('TST=') and entry is not None:
            entry[3] = line[4:]
    return [tuple(e) for e in found]

def loopback(address): return address.startswith('127.0.0.1:')

def allowed(s):
    proto, local, remote, state = s
    if proto != 'TCP' or not loopback(local): return False
    if state.upper() in ('LISTENING', 'LISTEN'): return True
    return loopback(remote)   # (a connection from this computer to the listener: the check's own GET)

shot = sys.argv[sys.argv.index('--stage') + 1] if '--stage' in sys.argv else None
lr.own_band()
shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
pid = lr.start(wait_for_kit=False)
try:
    lr.get('/state')
    time.sleep(4)   # (the room announcement went out every 1.5 s: long enough for any socket of it to be open)
    found = sockets(pid)
    print('sockets of process %d:' % pid)
    for s in found: print('    %-4s %-24s %-24s %s' % s)
    check('the copy listens on 127.0.0.1', any(s[0] == 'TCP' and loopback(s[1]) and s[3].upper() in ('LISTENING', 'LISTEN') for s in found), found)
    check('no other socket (no UDP, nothing on 0.0.0.0, :: or a network address)', all(allowed(s) for s in found),
          [s for s in found if not allowed(s)])
    check('no UDP socket at all (room finder on 8749, announcement)', not any(s[0].startswith('UDP') for s in found))
    if shot:
        check('the Stage picture is taken', run('do tab stage', 'wait 1500', 'shot ' + os.path.abspath(shot)) and os.path.exists(shot))
finally:
    lr.stop()
left = lr.running_test_copies()
check('no test copy left running', not left, left)
print('\n%s' % ('FAILED: ' + '; '.join(fails) if fails else 'all passed'))
sys.exit(1 if fails else 0)
