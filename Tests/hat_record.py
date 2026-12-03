#!/usr/bin/env python3
# Records what the kit's hi-hat sends and draws it, to answer questions such as "does the pedal report its
# position all the time, or only with a hit?". It only listens: Live Room keeps receiving the same messages.
#
#   python3 Tests/hat_record.py                  record until Ctrl-C (or 120 s), then open the picture
#   python3 Tests/hat_record.py 30               record for 30 seconds
#   python3 Tests/hat_record.py --analyse FILE   draw a recording made earlier (a .log from this or midi_listen)
#   options: --cc 4 (the pedal's controller)   --channel 7 (only this MIDI channel; default: all)   --no-open
#
# While recording, the terminal shows the pedal as a bar and each hit as it arrives. The recording (.log) and
# the picture (.html) are kept in Tests/recordings/, named by date and time.
#
# A good first test, without hitting anything: move the pedal slowly from fully up to fully down over about three
# seconds, and back, three times. Then play closed, half-open and open hits, and a few foot chicks.
import os, re, subprocess, sys, time, json, signal, datetime

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, 'recordings')
LINE = re.compile(r'\s*([\d.]+)\s+(.*?)\s+ch(\d+)\s+(.*)')
NEAR = 0.005          # a pedal message this close to a hit counts as "sent with the hit"


def parse(lines, cc, channel):
    """-> (pedal [(t, value)], hits [(t, note, velocity)], others {description: count}, device names)"""
    pedal, hits, others, devices = [], [], {}, set()
    for line in lines:
        m = LINE.match(line)
        if not m:
            continue
        t, device, ch, what = float(m.group(1)), m.group(2), int(m.group(3)), m.group(4).strip()
        if channel and ch != channel:
            continue
        devices.add(device)
        c = re.match(r'controller (\d+) value (\d+)', what)
        n = re.match(r'note on\s+(\d+) vel (\d+)', what)
        if c and int(c.group(1)) == cc:
            pedal.append((t, int(c.group(2))))
        elif n:
            hits.append((t, int(n.group(1)), int(n.group(2))))
        elif not what.startswith('note off'):
            key = re.sub(r'value \d+', 'value …', what)
            others[key] = others.get(key, 0) + 1
    return pedal, hits, others, sorted(devices)


def analyse(pedal, hits):
    hit_times = [h[0] for h in hits]
    def near_hit(t):
        return any(abs(t - h) <= NEAR for h in hit_times)
    alone = [p for p in pedal if not near_hit(p[0])]
    gaps = [b[0] - a[0] for a, b in zip(alone, alone[1:])]
    # a "sweep" is a run of pedal messages on their own, each less than 100 ms after the last
    sweeps, run = [], []
    for p in alone:
        if run and p[0] - run[-1][0] > 0.1:
            if len(run) >= 5: sweeps.append(run)
            run = []
        run.append(p)
    if len(run) >= 5: sweeps.append(run)
    rate = max((len(s) - 1) / (s[-1][0] - s[0][0]) for s in sweeps if s[-1][0] > s[0][0]) if sweeps else 0
    values = sorted(set(v for _, v in pedal))
    if not pedal:
        verdict = 'No pedal messages were recorded at all.'
    elif not alone:
        verdict = ('Every pedal message came with a hit: in this recording the pedal never reported its position '
                   'on its own. (If the pedal was never moved without hitting, this proves nothing: do the slow sweep.)')
    elif sweeps:
        verdict = ('The pedal reports its position while it moves: %d runs of messages with no hit near them, '
                   'up to about %d a second.' % (len(sweeps), round(rate)))
    else:
        verdict = ('A few pedal messages (%d) came without a hit, but never as a steady run: it reports now and '
                   'then, not continuously.' % len(alone))
    return dict(messages=len(pedal), withHit=len(pedal) - len(alone), alone=len(alone), sweeps=len(sweeps),
                rate=round(rate, 1), lowest=min(values) if values else None, highest=max(values) if values else None,
                distinct=len(values), hits=len(hits), shortestGapMs=round(min(gaps) * 1000, 1) if gaps else None,
                verdict=verdict)


PAGE = r'''<!doctype html><meta charset="utf-8"><title>Hi-hat recording __NAME__</title>
<style>
 body{margin:0;background:#12151b;color:#dfe5ee;font:15px -apple-system,system-ui,sans-serif}
 header{padding:18px 22px 6px} h1{font-size:19px;margin:0 0 6px} .verdict{font-size:16px;color:#fff;max-width:900px;line-height:1.4}
 .facts{display:flex;flex-wrap:wrap;gap:10px;padding:10px 22px} .fact{background:#1b2029;border-radius:10px;padding:8px 12px}
 .fact b{display:block;font-size:19px;color:#fff} .fact span{color:#8d98a8;font-size:12px}
 #wrap{padding:0 22px} canvas{width:100%;height:440px;background:#0c0e12;border-radius:12px;display:block;cursor:grab}
 .key{padding:10px 22px;color:#8d98a8;display:flex;flex-wrap:wrap;gap:16px;font-size:13px} .key i{display:inline-block;width:11px;height:11px;border-radius:50%;margin-right:6px;vertical-align:-1px}
 #tip{padding:2px 22px 0;height:20px;color:#fff;font-size:13px} table{border-collapse:collapse;margin:8px 22px 30px;font-size:13px} td,th{padding:3px 12px 3px 0;text-align:left;color:#b9c2cf} th{color:#8d98a8;font-weight:500}
</style>
<header><h1>Hi-hat recording · __NAME__</h1><div class="verdict" id="verdict"></div></header>
<div class="facts" id="facts"></div>
<div id="tip">Scroll to zoom, drag to move, double-click for everything.</div>
<div id="wrap"><canvas id="c"></canvas></div>
<div class="key"><span><i style="background:#39a9ea"></i>pedal message with no hit near it</span><span><i style="background:#f2b84b"></i>pedal message sent with a hit</span>
<span><i style="background:#5fd38d"></i>hit (height = how hard); the number is the note</span><span>Top of the picture = pedal value 127 (closed on most kits), bottom = 0</span></div>
<table id="notes"></table>
<script>
const D = __DATA__;
document.getElementById('verdict').textContent = D.stats.verdict;
const F = [['messages','pedal messages'],['alone','on their own'],['withHit','with a hit'],['sweeps','steady runs'],['rate','fastest, per second'],['lowest','lowest value'],['highest','highest value'],['distinct','different values'],['hits','hits'],['seconds','seconds recorded']];
document.getElementById('facts').innerHTML = F.map(([k,l]) => `<div class="fact"><b>${D.stats[k] ?? '–'}</b><span>${l}</span></div>`).join('');
const hitTimes = D.hits.map(h => h[0]);
const withHit = t => { let lo=0, hi=hitTimes.length; while (lo<hi){const m=(lo+hi)>>1; hitTimes[m]<t-0.005?lo=m+1:hi=m;} return lo<hitTimes.length && hitTimes[lo]<=t+0.005; };
const c = document.getElementById('c'), g = c.getContext('2d');
const all = [D.start, Math.max(D.end, D.start + 1)]; let view = all.slice();
function draw(){
  const r = devicePixelRatio || 1, W = c.clientWidth, H = c.clientHeight; c.width = W*r; c.height = H*r; g.setTransform(r,0,0,r,0,0);
  const L = 44, B = 26, T = 10, x = t => L + (t-view[0])/(view[1]-view[0])*(W-L-8), y = v => T + (1-v/127)*(H-T-B);
  g.clearRect(0,0,W,H); g.font = '11px -apple-system,sans-serif'; g.textBaseline = 'middle';
  for (const v of [0,32,64,96,127]){ g.strokeStyle='#1f2530'; g.beginPath(); g.moveTo(L,y(v)); g.lineTo(W-8,y(v)); g.stroke(); g.fillStyle='#8d98a8'; g.textAlign='right'; g.fillText(v, L-8, y(v)); }
  const span = view[1]-view[0], step = [0.01,0.02,0.05,0.1,0.2,0.5,1,2,5,10,30,60].find(s => span/s <= 12) || 120;
  g.textAlign='center'; for (let t = Math.ceil(view[0]/step)*step; t <= view[1]; t += step){ g.fillStyle='#8d98a8'; g.fillText((step<1?t.toFixed(2):t.toFixed(0))+' s', x(t), H-12); g.strokeStyle='#181c24'; g.beginPath(); g.moveTo(x(t),T); g.lineTo(x(t),H-B); g.stroke(); }
  g.save(); g.beginPath(); g.rect(L,0,W-L-8,H); g.clip();
  for (const [t,n,v] of D.hits){ if (t<view[0]||t>view[1]) continue; g.strokeStyle='#5fd38d'; g.lineWidth=2; g.beginPath(); g.moveTo(x(t),H-B); g.lineTo(x(t),y(v)); g.stroke(); g.fillStyle='#5fd38d'; g.fillText(n, x(t), Math.max(T+8, y(v)-9)); }
  g.strokeStyle='#2b5e80'; g.lineWidth=1.5; g.beginPath(); let first=true;      // the pedal as a staircase: it holds a value until the next message
  for (let i=0;i<D.pedal.length;i++){ const [t,v]=D.pedal[i]; if(first){g.moveTo(x(t),y(v)); first=false;} else { g.lineTo(x(t),y(D.pedal[i-1][1])); g.lineTo(x(t),y(v)); } }
  if (D.pedal.length) g.lineTo(x(view[1]), y(D.pedal[D.pedal.length-1][1])); g.stroke();
  for (const [t,v] of D.pedal){ if (t<view[0]||t>view[1]) continue; g.fillStyle = withHit(t) ? '#f2b84b' : '#39a9ea'; g.beginPath(); g.arc(x(t),y(v),3.5,0,7); g.fill(); }
  g.restore(); c._x = x; c._inv = px => view[0] + (px-L)/(W-L-8)*(view[1]-view[0]);
}
c.onwheel = e => { e.preventDefault(); const t = c._inv(e.offsetX), k = e.deltaY > 0 ? 1.25 : 0.8; view = [t-(t-view[0])*k, t+(view[1]-t)*k]; if (view[1]-view[0] > all[1]-all[0]) view = all.slice(); draw(); };
let drag = null; c.onmousedown = e => drag = [e.offsetX, view.slice()]; onmouseup = () => drag = null;
c.onmousemove = e => { if (drag){ const d = (drag[0]-e.offsetX)/(c.clientWidth-52)*(drag[1][1]-drag[1][0]); view = [drag[1][0]+d, drag[1][1]+d]; draw(); }
  const t = c._inv(e.offsetX); let best=null; for (const p of D.pedal) if (!best || Math.abs(p[0]-t) < Math.abs(best[0]-t)) best = p;
  if (best) document.getElementById('tip').textContent = `at ${t.toFixed(3)} s · nearest pedal message: value ${best[1]} at ${best[0].toFixed(3)} s` + (withHit(best[0]) ? ' (with a hit)' : ' (on its own)'); };
c.ondblclick = () => { view = all.slice(); draw(); }; onresize = draw; draw();
const by = {}; for (const [t,n,v] of D.hits){ (by[n] = by[n] || []).push([t,v]); }
const at = t => { let v = null; for (const p of D.pedal){ if (p[0] > t + 0.0005) break; v = p[1]; } return v; };
document.getElementById('notes').innerHTML = '<tr><th>Note</th><th>Hits</th><th>How hard</th><th>Pedal value when hit</th></tr>' + Object.keys(by).sort((a,b)=>a-b).map(n => { const h = by[n], vs = h.map(x=>x[1]), ps = h.map(x=>at(x[0])).filter(x=>x!==null);
  return `<tr><td>${n}</td><td>${h.length}</td><td>${Math.min(...vs)}–${Math.max(...vs)}</td><td>${ps.length ? Math.min(...ps)+'–'+Math.max(...ps) : '–'}</td></tr>`; }).join('')
  + Object.entries(D.others).map(([k,n]) => `<tr><td colspan="3">also received: ${k}</td><td>${n} times</td></tr>`).join('');
</script>
'''


def write_page(log_path, cc, channel, open_it):
    with open(log_path) as f:
        pedal, hits, others, devices = parse(f.readlines(), cc, channel)
    stats = analyse(pedal, hits)
    times = [p[0] for p in pedal] + [h[0] for h in hits]
    start, end = (min(times), max(times)) if times else (0, 1)
    stats['seconds'] = round(end - start, 1)
    name = os.path.splitext(os.path.basename(log_path))[0]
    data = dict(pedal=pedal, hits=hits, others=others, stats=stats, start=start - 0.2, end=end + 0.2)
    html = os.path.splitext(log_path)[0] + '.html'
    with open(html, 'w') as f:
        f.write(PAGE.replace('__NAME__', name).replace('__DATA__', json.dumps(data)))
    print('\n' + stats['verdict'])
    print('pedal messages %d (on their own %d, with a hit %d) · values %s to %s · hits %d · from %s'
          % (stats['messages'], stats['alone'], stats['withHit'], stats['lowest'], stats['highest'], stats['hits'],
             ', '.join(devices) or 'no device'))
    print('recording: %s\npicture:   %s' % (log_path, html))
    if open_it:
        subprocess.run(['open', html])
    return stats


def record(seconds, cc, channel):
    os.makedirs(OUT, exist_ok=True)
    tool = os.path.join(OUT, '.midi_listen')
    source = os.path.join(HERE, 'midi_listen.swift')
    if not os.path.exists(tool) or os.path.getmtime(tool) < os.path.getmtime(source):
        print('building the listener (once)…')
        subprocess.run(['swiftc', '-O', source, '-o', tool], check=True)
    log_path = os.path.join(OUT, 'hat-' + datetime.datetime.now().strftime('%Y-%m-%d-%H%M%S') + '.log')
    print('Listening for %d s. Ctrl-C to finish early.\n' % seconds)
    listener = subprocess.Popen([tool, str(seconds)], stdout=subprocess.PIPE, text=True, bufsize=1)
    value, count = None, 0
    try:
        with open(log_path, 'w') as log:
            for line in listener.stdout:
                log.write(line); log.flush()
                if line.startswith('listening to'):
                    print(line.strip()); continue
                m = LINE.match(line)
                if not m or (channel and int(m.group(3)) != channel):
                    continue
                what = m.group(4)
                c = re.match(r'controller (\d+) value (\d+)', what)
                n = re.match(r'note on\s+(\d+) vel (\d+)', what)
                if c and int(c.group(1)) == cc:
                    value, count = int(c.group(2)), count + 1
                    bar = '█' * (value * 40 // 127)
                    sys.stdout.write('\rpedal %3d |%-40s| %d messages ' % (value, bar, count)); sys.stdout.flush()
                elif n:
                    sys.stdout.write('\r%-70s\n' % ('  hit: note %s, how hard %s, pedal at %s' % (n.group(1), n.group(2), value)))
    except KeyboardInterrupt:
        pass
    finally:
        listener.send_signal(signal.SIGTERM)
        listener.wait()
    return log_path


def main():
    args = sys.argv[1:]
    def option(name, default):
        if name in args:
            i = args.index(name); v = args[i + 1]; del args[i:i + 2]; return v
        return default
    cc, channel = int(option('--cc', 4)), int(option('--channel', 0))
    open_it = '--no-open' not in args
    if not open_it: args.remove('--no-open')
    earlier = option('--analyse', None)
    log_path = earlier or record(int(args[0]) if args else 120, cc, channel)
    write_page(log_path, cc, channel, open_it)


if __name__ == '__main__':
    main()
