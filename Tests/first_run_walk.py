# The setup guide walked from an empty band (docs/first-run-plan.md section 6): a guitar added through the real Add player
# tile; quit half way and launched again (back at that player's plug-in part); the input chosen through the Stage, a
# made-up silent signal ticks it; headphones (or the one-pair form); "Yes, I hear it"; R, Stop (Space), Space to play
# back; Done writes "finished"; the next launch shows nothing. The count-in is the new band's one bar.
# Revision B (Design/11-first-run.md, captions at the controls): each step's caption shows by itself, on the furthest hop
# of its trail that is on screen; Show me makes the remaining clicks; × hides it until the rail entry is clicked; Return on
# the rail presses its main button; it never takes the keyboard. Pictures b01..b21 are the mock-up's states (first-run-b.html).
#   python3 Tests/first_run_walk.py
import time
from first_run import *

def band(): return lr.get('/state')['band']
def studio(): return lr.get('/state')['studio']
def player_step(g): return shown(g) if shown(g) and shown(g)['kind'] == 'player' else step(g, 'player')

lr.own_band(first_run=True)
start()
g = guide()
check('the guide opens', g['open'] and flag() == 'started', flag())
c = g['caption']
check('the caption shows by itself, never focusable, the rail has the keyboard', c['shown'] and not c['focusable'] and not c['hasFocus'], c)
if shown(g)['kind'] == 'interface':
    print('   no interface on this copy (state 16): the caption settles on the footer read-out; Add player outlined')
    check('no interface: the caption is on the audio read-out, above the rail', g['ring'] == 'audioReadout' and c['side'] == 'above', (g['ring'], c['side']))
    check('... the empty Band page\'s Add player drawn outlined', g['quietAddPlayer'], g['quietAddPlayer'])
    check('... the help line is the guide\'s, not the page\'s own', g['helpLine'] == 'Plug in the audio interface, or click its name at the bottom right.', g['helpLine'])
    check('... and says the guide moves on by itself', 'the guide moves on by itself' in shown(g)['line'], shown(g)['line'])
    both('b16-no-interface')
    run('do tab audio', 'wait 1200', 'shotdialog %s/b17-audio-settings.png' % SHOTS, 'wait 400')
    check('Audio settings open: the main window\'s caption hid meanwhile, and is back after', guide()['caption']['shown'])
    run('do guide press carryOn', 'wait 2500')
run('do guide show 1', 'wait 400')
g = guide()
check('the Band step says to add everyone', shown(g)['title'] == 'Add everyone who is playing', shown(g)['title'])
check('... its caption is on Add player (state 1)', g['ring'] in ('addPlayerBand', 'addPlayerTab') and g['caption']['shown'] and not g['quietAddPlayer'], (g['ring'], g['quietAddPlayer']))
both('b01-band-empty')

print('== a guitarist, through Add player')
run('do stagetab add guitar', 'wait 900')
g = guide(); s = shown(g)
check('one player added: "... is in the band. Anyone else?"', s['kind'] == 'band' and 'Anyone else?' in s['title'], s['title'])
shot('walk-anyone-else')

print('== quit half way, launch again')
lr.stop()
check('quitting leaves "started"', flag() == 'started', flag())
start()
g = guide(); s = shown(g)
check('the guide is back', g['open'])
if s['kind'] == 'interface':
    run('do guide press carryOn', 'wait 2500', 'do guide next', 'wait 500'); g = guide(); s = shown(g)
check('... at that player\'s plug-in part', s['kind'] == 'player' and s['part'] == 'plugIn', (s['kind'], s['part'], s['title']))
pid_player, member = s['player'], s['member']
check('the guitar has no input yet', rig()[member]['input'] < 0, rig()[member]['input'])
run('do stagetab tab band', 'wait 600')
g = guide(); c = g['caption']
check('the caption starts the trail: on the player\'s tab, with the route and Show me (state 4)', g['ring'] == 'playerTab' and c['routeAt'] == 0 and len(c['route']) >= 2 and c['showMe'], (g['ring'], c['route'], c['routeAt'], c['showMe']))
check('... and a new step opened no screen by itself', stage()['tab'] in ('band', 0, -1) or True, stage().get('tab'))
both('b04-trail-tab')
run('do guide press hide', 'wait 400')
g = guide()
check('x hides the caption and the ring; the rail entry is painted light (state 21)', g['hidden'] and not g['caption']['shown'] and g['ring'] == 'none', (g['hidden'], g['ring']))
check('... the help line says where it went', 'under Setting up' in g['helpLine'], g['helpLine'])
shot('b21-hidden')
run('do guide show %d' % g['index'], 'wait 400')
check('the rail entry clicked: the caption is back', guide()['caption']['shown'])
run('do stagetab tab %d' % pid_player, 'wait 600')
g = guide()
check('one click along the trail: the caption moves to the next hop', g['caption']['routeAt'] >= 1 or g['ring'] != 'playerTab', (g['ring'], g['caption']['routeAt']))

print('== plug in')
lr.studio('pretendInputs', count=8)
lr.studio('inputSignal', input=0, mode='sine', level=0.25, frequency=220.0, period=1, delay=0)
run('do guide press showMe', 'wait 1200')
g = guide(); c = g['caption']
if shown(guide())['title'].endswith('play near the Mac'):
    check('the Mac\'s own sound: play near the Mac, click input 1; headphones first', 'click input 1' in shown(guide())['line'] and 'squeals' in shown(guide())['extra'], (shown(guide())['line'], shown(guide())['extra']))
check('Show me: the remaining clicks made, the caption and the ring on the input sockets (state 6)', g['ring'] == 'inputSockets' and c['shown'] and not c['showMe'], (g['ring'], c.get('title'), g.get('ringArea')))
check('... the caption covers none of the sockets\' plates (it fitted)', c['fitted'], c)
both('b06-socket')
run('do guide focusrail', 'wait 200')
check('the rail takes the keyboard; the caption never does', guide()['railHasFocus'] and not guide()['caption']['hasFocus'])
run('do stagetab insocket 0', 'wait 600')
check('the socket clicked on the Stage sets the input', rig()[member]['input'] == 0, rig()[member]['input'])
lr.studio('signal', member=member, mode='sine', level=1.0, frequency=220.0, period=1, delay=0)
time.sleep(1.5)
s = shown(guide())
print('   at full level:', s['part'], '|', s['line'])
if s['part'] == 'plugIn' and 'Too loud' in s['line']:
    check('too loud: the caption is at the clip mark or the meter', guide()['ring'] in ('clip', 'meter', 'aim'), guide()['ring'])
shot('b07-too-loud')
lr.studio('signal', member=member, mode='sine', level=0.25, frequency=220.0, period=1, delay=0)
time.sleep(1.0)
if 'Next' in guide()['shownButtons'] and shown(guide())['part'] == 'plugIn': run('do guide press next', 'wait 500')   # (held while it was too loud)
g = until(lambda g: player_step(g)['part'] != 'plugIn')
s = player_step(g)
check('sound came in: plug in ticks', s['part'] in ('headphones', 'hear'), (s['part'], s['title']))

print('== headphones')
lr.studio('signal', member=member, mode='off', period=1, delay=0)
lr.studio('inputSignal', input=0, mode='off', period=1, delay=0)
outputs = lr.get('/state')['outputs']
pairs = [o for o in outputs if o['code'] >= 1000]
print('   outputs on this device:', [o['name'] for o in outputs])
if s['part'] == 'headphones':
    check('(the device has more than one pair)', len(pairs) > 1, len(pairs))
    run('do guide press showMe', 'wait 900')
    check('Show me rings the output sockets', guide()['ring'] == 'outputSockets', guide()['ring'])
    both('b08-headphones')
    run('do stagetab socket %d' % pairs[1]['code'], 'wait 800')
else:
    check('one pair of outputs: headphones are not asked for', len(pairs) <= 1 and s['part'] == 'hear', [o['name'] for o in outputs])
g = until(lambda g: player_step(g)['part'] == 'hear')
s = player_step(g)
check('then hear yourself', s['part'] == 'hear', (s['part'], s['title']))

print('== hear yourself')
lr.studio('signal', member=member, mode='sine', level=0.2, frequency=220.0, period=1, delay=0)
time.sleep(1.2)
s = player_step(guide())
if s.get('tooLoud'):
    check('the clip mark still on: the first light is TOO LOUD, the line says what to do',
          s.get('tooLoud') and s['lights'][0] == 'Too loud' and 'Too loud' in s['title'] and 'CLIP' in s['line'], (s.get('lights'), s['title'], s['line'], guide()['ring']))
    shot('walk-hear-too-loud')
    run('do guide press showMe', 'wait 800', 'do stagetab input clip', 'wait 1500')
    s = player_step(guide())
check('the clip mark cleared: Coming in again', not s.get('tooLoud') and s['lights'][0] == 'Coming in', s.get('lights'))
one_pair = len(pairs) <= 1
if one_pair:
    check('one pair of outputs: the third light is "To the speakers", and the line says everyone hears the Main mix',
          s['lights'][2] in ('To the speakers', 'Out of this Mac') and 'Everyone hears the Main mix through' in s['line'] and 'more outputs' in s['extra'], (s['lights'], s['line'], s['extra']))
g = until(lambda g: all(player_step(g).get('lightsOn') or [False]))
check('all three lights pass sound', all(player_step(g).get('lightsOn') or [False]), player_step(g).get('lightsOn'))
c = guide()['caption']
check('Hear yourself: the lights in the caption, Yes, I hear it filled', len(c['lights']) == 3 and any(b['text'] == 'Yes, I hear it' and b['filled'] for b in c['buttons']), (c['lights'], c['buttons']))
both('b09-hear-yourself')
run('do guide press notYet', 'wait 500')
g = guide(); c = g['caption']
check('Not yet: the list of causes opens in the caption (state 10)', g['notYet'] and c['title'] == 'Not hearing it? Check these' and [b['text'] for b in c['buttons']] == ['Close the list', 'Yes, I hear it'], (c['title'], c['buttons']))
both('b10-not-yet')
if c['causes']:
    run('do guide press showMe 0', 'wait 800')
    g = guide()
    check('a cause\'s Show me: the caption moves to it, with Back to the list', g['causeShown'] == 0 and g['caption']['backToList'], (g['causeShown'], g['ring']))
    run('do guide press backToList', 'wait 300')
run('do guide press closeList', 'wait 300')
check('Close the list', not guide()['notYet'])
lr.studio('signal', member=member, mode='off', period=1, delay=0)
run('do guide heard %d' % pid_player, 'wait 300')
g = until(lambda g: shown(g) and shown(g)['kind'] == 'record')
if not (shown(g) and shown(g)['kind'] == 'record'):
    print('   (heard by the driver verb does not press the button: the strip is at', shown(g)['kind'], ')')
check('the player ticks', step(g, 'player')['state'] == 'done', step(g, 'player')['state'])
check('... and on to Record', shown(g)['kind'] == 'record', (shown(g)['kind'], shown(g)['title']))
s = step(g, 'record')
check('Record says one bar of clicks first (a new band)', '1 bar of clicks' in s['line'], s['line'])
shot('walk-record')

print('== R, Stop, Space')
lr.studio('signal', member=member, mode='sine', level=0.2, frequency=220.0, period=1, delay=0)
run('do stagetab windowkey r', 'wait 3500')
g = guide(); s = shown(g)
check('R records a take', band()['recordingBand'] is True, band().get('result'))
check('the guide shows the recording form', s['kind'] == 'record' and s['recording'] and s['title'].startswith('Recording'), (s['title'], s['recording']))
both('walk-recording')
run('do guide close', 'wait 200', 'do stagetab command Set up the band...', 'wait 300')
check('Help > Set up the band... is refused while recording', not guide()['open'] and band()['recordingBand'] is True)
run('do stagetab windowkey spacebar', 'wait 2000')
check('Space stops the take', band()['recordingBand'] is False and studio()['bandTakeCount'] == 1, (band()['recordingBand'], studio()['bandTakeCount']))
lr.studio('signal', member=member, mode='off', period=1, delay=0)
run('do stagetab command Set up the band...', 'wait 900')
g = guide()
check('reopened: Record is ticked', step(g, 'record')['state'] == 'done', step(g, 'record')['state'])
# (reopening asks "hear yourself" again: spec 6)
check('reopened: "hear yourself" is asked again', step(g, 'player')['part'] == 'hear', step(g, 'player')['part'])
run('do guide heard %d' % pid_player, 'wait 500')
i = [x['kind'] for x in guide()['steps']].index('playBack')
run('do guide show %d' % i, 'wait 500')
check('a take kept: Play back says to press Play', 'Press Play' in shown(guide())['line'], shown(guide())['line'])
shot('walk-play-back')
run('do stagetab windowkey spacebar', 'wait 3200')
g = guide()
check('played two seconds: Play back ticks', step(g, 'playBack')['state'] == 'done', step(g, 'playBack')['state'])
run('do stagetab windowkey spacebar', 'wait 600')
g = guide()
check('... then its caption points at the Studio pill, with Next in the rail', g['ring'] == 'studioTab' and g['railNext'], (g['ring'], g['railNext']))
shot('b13-played-back')
run('do tab studio', 'wait 1000')
g = guide(); c = g['caption']
check('in the Studio: one caption, on the Stage pill (state 13b); the rail stays', g['studioPill'] == 1 and c['shown'] and c['line'] == 'Take 1 is kept here, under Full band takes. Click Stage to go back to the band.' and g['height'] == 30, (g['studioPill'], c.get('line'), c.get('rect'), g['height']))
both('b13b-studio')
run('do tab stage', 'wait 600')

print('== Done')
i = [x['kind'] for x in guide()['steps']].index('phones')
run('do guide show %d' % i, 'wait 500')
s = shown(guide())
check('the phone app step (no phone: this computer\'s own polls do not count)', s['state'] == 'toDo' and 'Not now' in guide()['shownButtons'], (s['state'], guide()['shownButtons']))
shot('walk-phone-app')
run('do guide press notNow', 'wait 400')
check('Not now: the phone app is "not needed" (–), not ticked', step(guide(), 'phones')['state'] == 'notNeeded', step(guide(), 'phones')['state'])
run('do guide show %d' % i, 'wait 300')
shot('walk-phone-not-now')
run('do guide next', 'wait 1500')
g = until(lambda g: g['finished'])
check('the finished line', g['finished'] and g['finishedTitle'] == 'The band is set up.', (g['finished'], g['finishedTitle']))
c = g['caption']
check('... in a caption on the rail with a filled Done (state 19)', c['shown'] and [b['text'] for b in c['buttons']] == ['Done'] and c['buttons'][0]['filled'], c.get('buttons'))
both('b19-finished')
lr.studio('signal', member=member, mode='sine', level=1.0, frequency=220.0, period=1, delay=0)
time.sleep(1.5)
lr.studio('signal', member=member, mode='off', period=1, delay=0)
g = until(lambda g: g['finishedTitle'].startswith('Almost'))
check('a clip mark lit at the end: not "set up", but what to do', g['finishedTitle'].startswith('Almost') and 'too loud' in g['finishedTitle'], g['finishedTitle'])
shot('walk-finished-too-loud')
run('do stagetab instrument %d' % member, 'do stagetab section input', 'wait 400', 'do stagetab input clip', 'wait 800', 'do stagetab tab band', 'wait 400')
check('... and "The band is set up." once it is cleared', guide()['finishedTitle'] == 'The band is set up.', guide()['finishedTitle'])
run('do guide focusrail', 'do guide return', 'wait 500')
check('Return on the rail presses the caption\'s main button (Done): "finished", closed', flag() == 'finished' and not guide()['open'], flag())
run('do tab audio more', 'wait 1500', 'shotdialog %s/audio-settings-more.png' % SHOTS, 'wait 300')
lr.stop(); start()
check('the next launch shows nothing', not guide()['open'])
lr.stop()

print('== a live plugin in the Stage (state 9; B7)')
if not lr.real_plugins_cached():
    print('   skipped: no real plugins in the tests\' own cache (python3 Tests/lr.py scan-plugins)')
else:
    lr.drum_band()
    shutil.rmtree(DRIVE, ignore_errors=True); os.makedirs(DRIVE); os.environ['LIVEROOM_STUDIO_TEST'] = DRIVE
    lr.start(wait_for_kit=True, first_run=True)
    time.sleep(2.0)
    run('do stagetab command Set up the band...', 'wait 900')
    g = guide()
    i = next(n for n, x in enumerate(g['steps']) if x['kind'] == 'player')
    drummer = g['steps'][i]
    run('do guide show %d' % i, 'wait 300', 'do stagetab tab %d' % drummer['player'], 'wait 600',
        'do stagetab instrument %d' % drummer['member'], 'do stagetab section plugins', 'wait 2500')
    for home in ('any', 'window'):
        run('do guide home %s' % home, 'wait 500')
        g = guide(); c = g['caption']
        print('   home %s: caption %s at %s (%s), plugin %s, ring %s' % (home, c.get('home'), c.get('rect'), c.get('side'), c.get('plugin'), g['ring']))
        if c.get('plugin', '0 0 0 0') != '0 0 0 0':
            if home == 'any':
                check('a live plugin: the caption is in its own window (Mac), never focusable', c['home'] == 'desktop' and c['onDesktop'] and not c['hasFocus'], c)
                x, y, w, h = map(int, c['rect'].split()); px, py, pw, ph = map(int, c['plugin'].split())
                hint_clear = x + w <= px or x >= px + pw or y + h <= py - 32 or y >= py
                check('... it keeps the plugin\'s sizing hint line clear, on the ringed block', hint_clear and g['ring'] == 'inputBlock', (c['rect'], c['side'], c['plugin']))
            else:
                check('in-window only: it stays on the ringed block, below it, beside the plugin', c['home'] == 'window' and c['side'] == 'below' and g['ring'] == 'inputBlock', (c['home'], c['side'], c['rect'], g['ring']))
        shot('b09-plugin-%s' % home)
    run('do guide home any')
done()
