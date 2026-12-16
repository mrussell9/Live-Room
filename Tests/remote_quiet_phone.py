# A phone that goes quiet or vanishes cannot hold the room's server or the app (docs/windows-port-plan.md, step W4:
# Remote.cpp's two socket calls, "never wait long on a quiet phone" and "we have no more to send"), and on Windows
# the address the phone panel shows is the PC's own on the room's network (platform::phoneAddresses).
#
# A silent test copy with its own data folder (Tests/lr.py), on 127.0.0.1 from 8751; never the real app, never 8750.
# The copy's server has 8 threads (Remote.h, pool), so each step sends more phones than that at once:
#
#  1. /state and the phone page / load, whole.
#  2. "We have no more to send": after a reply the copy says it has finished at once (the phone reads its end),
#     rather than waiting for the phone to hang up first.
#  3. Ten phones that connect and send nothing: another phone is answered within the request's own wait (2.5 s)
#     and the finish's wait for the phone to hang up (2 s), which a phone that never spoke also gets.
#  4. Ten phones that ask for the page and never read it (their receiving window made small): another phone is
#     answered within the patience (sendAll's 15 s, Remote.cpp: the connection is non-blocking once read from, so
#     that is the limit that ends such a reply on both systems), and the app's own thread (the test driver, on the
#     message thread) goes on answering meanwhile.
#  5. Ten phones that hang up hard (a reset) in the middle of the page: another phone is answered at once, and the
#     copy does not spin on the dead connections (its processor time is counted for three seconds after).
#  6. /state and / load whole again.
#  7. (Windows) The address shown: `--test-platform` reports the addresses Live Room would show and every address
#     it chose from, held against `ipconfig`; a picture of the phone panel (`--phones --screenshot`) is written for
#     a person to look at: this check does not read it.
#
#   python3 Tests/remote_quiet_phone.py
import os, re, shutil, socket, struct, subprocess, sys, threading, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lr

DRIVE = lr.WORK + '/drive-quiet-phone'
fails = []
def check(what, ok, detail=''):
    print(('ok    ' if ok else 'FAIL  ') + what + ((' | %s' % (detail,)) if detail != '' and not ok else '')); sys.stdout.flush()
    if not ok: fails.append(what)

def port(): return int(lr.BASE.rsplit(':', 1)[1])

def connect(small_window=False):
    s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    if small_window: s.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 1024)   # (before connecting: the window offered is then small)
    s.settimeout(30)
    s.connect(('127.0.0.1', port()))
    return s

def fetch(path):
    """a whole reply by hand: (seconds to the end of the body, body, seconds from the body's end to the copy's end of the connection)"""
    s = connect(); t0 = time.time()
    s.sendall(('GET %s HTTP/1.1\r\nHost: 127.0.0.1\r\n\r\n' % path).encode())
    data = b''
    while b'\r\n\r\n' not in data:
        got = s.recv(65536)
        if not got: break
        data += got
    head, _, body = data.partition(b'\r\n\r\n')
    m = re.search(rb'Content-Length: (\d+)', head)
    length = int(m.group(1)) if m else -1
    while len(body) < length:
        got = s.recv(65536)
        if not got: break
        body += got
    done = time.time()
    s.settimeout(5)
    try: tail = s.recv(1)
    except socket.timeout: tail = None
    ended = time.time() - done if tail == b'' else None
    s.close()
    return done - t0, body if len(body) == length else None, ended

def timed_state():
    t0 = time.time()
    try: lr.get('/state'); return time.time() - t0
    except Exception as e: return None

def run(*lines, timeout=60):
    done = DRIVE + '/done.txt'
    if os.path.exists(done): os.remove(done)
    open(DRIVE + '/run.tmp', 'w').write('\n'.join(lines) + '\n'); os.replace(DRIVE + '/run.tmp', DRIVE + '/run.txt')
    for _ in range(timeout * 20):
        time.sleep(0.05)
        if not os.path.exists(DRIVE + '/run.txt') and os.path.exists(done): return open(done).read().strip() == 'ok'
    return False

def cpu_seconds(pid):
    """the process's processor time so far (user and kernel), or None"""
    if lr.WIN:
        import ctypes
        from ctypes import wintypes
        k = ctypes.windll.kernel32
        h = k.OpenProcess(0x1000, False, pid)   # (PROCESS_QUERY_LIMITED_INFORMATION)
        if not h: return None
        c, e, kt, ut = (wintypes.FILETIME() for _ in range(4))
        ok = k.GetProcessTimes(h, ctypes.byref(c), ctypes.byref(e), ctypes.byref(kt), ctypes.byref(ut)); k.CloseHandle(h)
        if not ok: return None
        f = lambda t: ((t.dwHighDateTime << 32) | t.dwLowDateTime) / 1e7
        return f(kt) + f(ut)
    out = subprocess.run(['ps', '-o', 'time=', '-p', str(pid)], capture_output=True, text=True).stdout.strip()
    if not out: return None
    parts = [float(x) for x in re.split('[:-]', out)]
    total = 0.0
    for x in parts: total = total * 60 + x
    return total

def page_size():
    t, body, _ = fetch('/')
    return len(body) if body else 0

lr.own_band()
shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE)
os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
pid = lr.start(wait_for_kit=False)
held = []
try:
    # 1. both load
    t, body, ended = fetch('/state')
    check('/state loads whole (%.2f s)' % t, body is not None and body.strip().startswith(b'{'))
    t, page, ended_page = fetch('/')
    check('the phone page / loads whole (%d bytes, %.2f s)' % (len(page or b''), t), page is not None and b'<html' in page[:2000].lower())

    # 2. "we have no more to send": the copy's end comes with the reply, not after its two seconds' wait
    check('the copy ends its side straight after the reply (%s s after /state, %s s after /)' % (
          'never' if ended is None else '%.3f' % ended, 'never' if ended_page is None else '%.3f' % ended_page),
          ended is not None and ended < 0.5 and ended_page is not None and ended_page < 0.5)

    # 3. ten phones that say nothing
    held = [connect() for _ in range(10)]
    time.sleep(0.2)
    t = timed_state()
    check('with 10 silent phones another is answered within the request\'s wait and the finish\'s (%s s; 2.5 s and 2 s)' % ('no answer' if t is None else '%.2f' % t),
          t is not None and t < 5.5)
    for s in held: s.close()
    held = []
    time.sleep(3)

    # 4. ten phones that ask for the page and never read
    for _ in range(10):
        s = connect(small_window=True)
        s.sendall(b'GET / HTTP/1.1\r\nHost: 127.0.0.1\r\n\r\n')
        held.append(s)
    time.sleep(0.5)
    cpu0 = cpu_seconds(pid)
    answered = {}
    threading.Thread(target=lambda: answered.setdefault('t', timed_state()), daemon=True).start()
    t0 = time.time()
    driver = run('wait 10', timeout=10)
    check('the app\'s own thread answers while the server is held (%.2f s)' % (time.time() - t0), driver and time.time() - t0 < 3.0)
    while 't' not in answered and time.time() - t0 < 40: time.sleep(0.1)
    t = answered.get('t')
    cpu1 = cpu_seconds(pid)
    check('with 10 phones that never read, another is answered within the patience (%s s; sendAll\'s 15 s, plus the finish\'s 2 s)'
          % ('no answer' if t is None else '%.2f' % t), t is not None and t < 20.0)
    if cpu0 is not None and cpu1 is not None:
        busy = (cpu1 - cpu0) / max(0.1, time.time() - t0)
        check('the copy does not spin while it waits on them (%.0f %% of one core)' % (100 * busy), busy < 0.5)
    for s in held: s.close()
    held = []
    time.sleep(3)

    # 5. ten phones that hang up hard in the middle of the page
    for _ in range(10):
        s = connect(small_window=True)
        s.sendall(b'GET / HTTP/1.1\r\nHost: 127.0.0.1\r\n\r\n')
        s.recv(1024)
        held.append(s)
    time.sleep(0.3)
    for s in held:
        s.setsockopt(socket.SOL_SOCKET, socket.SO_LINGER, struct.pack('ii', 1, 0))   # (closed with a reset, as a phone that vanishes mid-reply)
        s.close()
    held = []
    c0, w0 = cpu_seconds(pid), time.time()
    t = timed_state()
    check('after 10 phones vanish mid-page another is answered at once (%s s)' % ('no answer' if t is None else '%.2f' % t),
          t is not None and t < 3.0)
    time.sleep(3)
    c1 = cpu_seconds(pid)
    if c0 is not None and c1 is not None:
        busy = (c1 - c0) / (time.time() - w0)
        check('the copy does not spin on the dead connections (%.0f %% of one core)' % (100 * busy), busy < 0.5)
    check('the copy is still running', lr._procs[pid].poll() is None if pid in lr._procs else True)

    # 6. all is as it was
    t, body, ended = fetch('/state')
    check('/state loads whole again', body is not None and body.strip().startswith(b'{'))
    t, again, ended = fetch('/')
    check('the phone page loads whole again', again is not None and again == page)
finally:
    for s in held:
        try: s.close()
        except Exception: pass
    lr.stop()

# 7. the address shown (Windows)
if lr.WIN:
    import platform_seam
    _, said, report = platform_seam.ask()
    shown = report.get('phoneAddresses', '').split()
    print('every address, as the copy chose among them:')
    for line in report.get('everyAddress', '').splitlines(): print('    ' + line)
    print('the panel would show: %s' % (('http://%s:<port>' % shown[0]) if shown else '(none: "Connect this computer to Wi-Fi")'))
    ipconfig = subprocess.run(['ipconfig'], capture_output=True, text=True).stdout
    with_gateway = set()
    for block in re.split(r'\r?\n(?=\S)', ipconfig):
        ip = re.search(r'IPv4 Address[ .]*: ([\d.]+)', block)
        gw = re.search(r'Default Gateway[ .]*: ([\d.]+)', block)
        if ip and gw: with_gateway.add(ip.group(1))
    print('ipconfig\'s IPv4 addresses with a default gateway: %s' % (' '.join(sorted(with_gateway)) or '(none)'))
    check('the address shown is not this computer only or made up', not shown or not (shown[0].startswith('127.') or shown[0].startswith('169.254.')))
    real = [l.split()[0] for l in report.get('everyAddress', '').splitlines() if 'taken' in l]
    check('every address offered is one the copy did not pass over', all(a in real for a in shown), shown)
    if with_gateway:
        lan = [a for a in with_gateway if a.startswith(('192.168.', '10.')) or re.match(r'172\.(1[6-9]|2\d|3[01])\.', a)]
        if lan: check('the address shown is a private one ipconfig gives a way out (%s)' % ' '.join(lan), bool(shown) and shown[0] in lan, shown)
    picture = os.path.abspath(lr.WORK + '/phone-panel.png')
    if os.path.exists(picture): os.remove(picture)
    lr.once(['--phones', '--screenshot', picture, '--delay', '4000'], timeout=60)
    check('a picture of the phone panel is written (look at it: %s)' % picture, os.path.exists(picture))

left = lr.running_test_copies()
check('no test copy left running', not left, left)
print('\n%s' % ('FAILED: ' + '; '.join(fails) if fails else 'all passed'))
sys.exit(1 if fails else 0)
