# How long the message thread is held when Live Room reads Superior Drummer's settings (Engine::syncDrumSettings), which it
# does when the plugin's window is closed and when its editor leaves the Stage (Source/PluginEditors.cpp). Measured from
# outside, in a test copy with a copy of the band's drummer, as the time of three requests that each run on the message
# thread and wait for it:
#   /drumstate of a player that does not exist: the request and the wait alone
#   /drumstate of the drummer: superior::read (the plugin's getStateInformation and its unpacking)
#   /drummap of the drummer: syncDrumSettings with nothing changed, and the description built from it
# So the middle figure less the first is the read, and the last less the first is an upper limit for syncDrumSettings.
#   python3 Tests/drum_sync_time.py [times]
# Silent test copy with its own data folder (Tests/lr.py); never the real app. Superior Drummer loads its kit: a few GB.
import statistics, sys, time, urllib.error
import lr

TIMES = int(sys.argv[1]) if len(sys.argv) > 1 else 20

def timed(path):
    t = []
    for _ in range(TIMES):
        t0 = time.perf_counter()
        try: lr.get(path, raw=True)
        except urllib.error.HTTPError: pass
        t.append((time.perf_counter() - t0) * 1000.0)
        time.sleep(0.05)
    return t

def line(name, t): print('%-52s middle %6.1f ms, least %6.1f, most %6.1f' % (name, statistics.median(t), min(t), max(t)))

if __name__ == '__main__':
    for _ in range(240):   # (another check's copy is waited for, never stopped; and its data folder is not touched meanwhile)
        if not lr.running_test_copies(): break
        time.sleep(5)
    lr.fresh_band()
    lr.start()
    try:
        time.sleep(3)
        hop = timed('/drumstate?id=99999')
        read = timed('/drumstate?id=%d' % lr.DRUMS)
        text = lr.get('/drumstate?id=%d' % lr.DRUMS, raw=True)
        sync = timed('/drummap?id=%d' % lr.DRUMS)
        print('Superior Drummer\'s settings text: %.0f KB; %d times each' % (len(text) / 1024.0, TIMES))
        line('the request alone (no such player)', hop)
        line('reading the plugin\'s settings (superior::read)', read)
        line('syncDrumSettings, nothing changed, and its description', sync)
        print('so: the read about %.1f ms, the sync at most about %.1f ms, of the message thread each time'
              % (statistics.median(read) - statistics.median(hop), statistics.median(sync) - statistics.median(hop)))

        # The audio thread meanwhile: the plugin is asked for its settings while it is playing nothing but still being
        # run. Late blocks and the slowest block over 60 syncs, against the same seconds with nothing asked.
        def counted(work):
            lr.studio('resetCounters', wait=0.3)
            x0 = lr.get('/state')['studio'].get('deviceXruns') or 0
            t0 = time.perf_counter(); work(); secs = time.perf_counter() - t0
            st = lr.get('/state')['studio']
            return secs, st.get('lateBlocks'), st.get('underruns'), (st.get('deviceXruns') or 0) - x0, st.get('slowestBlockMicros')
        def syncs():
            for _ in range(60):
                lr.get('/drummap?id=%d' % lr.DRUMS, raw=True); time.sleep(0.05)
        busy = counted(syncs)
        rest = counted(lambda: time.sleep(busy[0]))
        for name, c in (('60 syncs', busy), ('at rest ', rest)):
            print('audio, %s %4.1f s: %s late blocks, %s underruns, device xruns %s, slowest block %s us' % ((name,) + c))
        print('%s  reading the settings made no late block and no device xrun' % ('ok  ' if not busy[1] and not busy[3] else 'FAIL'))
    finally:
        lr.stop()
