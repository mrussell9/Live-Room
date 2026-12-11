# The band strip's rule (Design/03-stage.md P3), shared by the Stage tests: one row of markers under the room, in the
# order the players stand, each 168 to 240 wide, none overlapping; when they do not all fit, the strip scrolls and its
# edge buttons count the players out of sight. Rects are the stage dump's, in window points.

def overlap(a, b): return a['x'] < b['x'] + b['w'] and b['x'] < a['x'] + a['w'] and a['y'] < b['y'] + b['h'] and b['y'] < a['y'] + a['h']

def problems(d):
    """what is wrong with the strip in this dump (empty: nothing)"""
    ms = d['markers']
    s = d['strip']['rect']
    out = []
    if not ms:
        return [] if d.get('emptyCard') else ['no players, and the strip does not show No players yet']
    room = d['room']
    if s['y'] < room['y'] + room['h'] - 0.5:
        out.append('the strip overlaps the room (%s, %s)' % (s, room))
    if len({m['rect']['y'] for m in ms}) != 1:
        out.append('the markers are not one row (%s)' % sorted({m['rect']['y'] for m in ms}))
    if any(m['rect']['y'] < s['y'] or m['rect']['y'] + m['rect']['h'] > s['y'] + s['h'] + 0.5 for m in ms):
        out.append('a marker sticks out of the strip above or below')
    L = s['w'] - 16
    n = len(ms)
    w = max(168, min(240, (L - 8 * (n - 1)) // n))
    widths = sorted({m['rect']['w'] for m in ms})
    if widths != [w]:
        out.append('marker widths %s, want %d for %d in %d' % (widths, w, n, L))
    pairs = [(a['name'], b['name']) for i, a in enumerate(ms) for b in ms[i + 1:] if overlap(a['rect'], b['rect'])]
    if pairs:
        out.append('markers overlap %s' % pairs[:3])
    # wholly in sight: inside the strip and clear of any edge button that is shown (an entry under one counts as hidden)
    lo = s['x'] + (28 if d['strip']['hiddenLeft'] else 0)
    hi = s['x'] + s['w'] - (28 if d['strip']['hiddenRight'] else 0)
    seen = [m for m in ms if m['rect']['x'] >= lo - 0.5 and m['rect']['x'] + m['rect']['w'] <= hi + 0.5]
    hidden = d['strip']['hiddenLeft'] + d['strip']['hiddenRight']
    if len(seen) + hidden < n:
        out.append('%d markers in sight and %d counted at the edges, of %d' % (len(seen), hidden, n))
    if hidden == 0 and len(seen) != n:
        out.append('markers out of sight with no edge button counting them')
    shown = [m for m in ms if m.get('visible', True)]
    if len(shown) != len(seen) or any(m not in seen for m in shown):
        out.append('drawn entries %s are not the ones wholly in sight %s' % ([m['name'] for m in shown], [m['name'] for m in seen]))
    for side, count in (('leftRect', d['strip']['hiddenLeft']), ('rightRect', d['strip']['hiddenRight'])):
        if count and any(overlap(m['rect'], d['strip'][side]) for m in shown):
            out.append('the %s edge button covers part of an entry' % side[:-4])
    if 'inspector' in d and d.get('inspectorShown') and not d.get('screen', {}).get('open'):   # (over a player's screen the thin strip stands in for this one)
        r = d['inspector']['rect']
        if any(overlap(m['rect'], r) for m in seen):
            out.append('a marker in sight is under Player settings')
    return out
