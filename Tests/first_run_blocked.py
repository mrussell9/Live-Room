# The setup guide's blocked forms (docs/first-run-plan.md section 6): a band whose only instrument has no input (step 6 says
# why, in notChosen's words; R makes no take; the step does not tick); every instrument on standby; the audio device gone
# (testLoseDevice: step 1 goes back to not done, and comes back); macOS refusing the microphone, or not yet asked
# (LIVEROOM_TEST_MICROPHONE). Made-up band, silent test copy.
#   python3 Tests/first_run_blocked.py
import time
from first_run import *

BAND = lr.EMPTY.replace('anyPlugin="0"/>', '''anyPlugin="0">
  <Member id="1" type="1" name="Sam" model="0" amp="0" ampX="-1.0" toneKingColour="3" ampSide="0" owner="0" active="0"
          x="0.5" y="0.6" input="-1" uid="made-up-sam"/>
</LiveRoom>''')
def studio(): return lr.get('/state')['studio']

print('== an instrument with no input')
lr.own_band(session=BAND)
start()
check('(a band from before: no guide at launch)', not guide()['open'])
run('do stagetab command Set up the band...', 'wait 900')
g = guide()
sam = step(g, 'player')['player']
i = [x['kind'] for x in g['steps']].index('record')
run('do guide show %d' % i, 'wait 600')
s = shown(guide())
check('step 6 says why, in notChosen\'s words', s['title'] == 'Nothing can be recorded yet' and 'no input chosen' in s['line'] and 'Sam' in s['line'], (s['title'], s['line']))
check('... with a Fix button', 'Fix' in guide()['shownButtons'], guide()['shownButtons'])
g = guide()
check('... its caption at the fix sign beside Record take, the trail ending there', g['caption']['shown'] and g['ring'] in ('fixSign', 'recordTake'), (g['ring'], g['caption'].get('rect')))
shot('blocked-record-no-input')
run('do stagetab windowkey r', 'wait 2500')
st = studio()
check('R leaves a message saying why', 'input' in (st.get('message') or '').lower(), st.get('message'))
check('R makes no take', st['bandTakeCount'] == 0 and lr.get('/state')['band']['recordingBand'] is False, st['bandTakeCount'])
s = step(guide(), 'record')
check('the step does not tick', s['state'] != 'done', s['state'])
both('blocked-record-after-r')
run('do guide press fix', 'wait 900')
check('Fix goes to the INPUT panel', stage()['panel'] == 'input', stage()['panel'])

print('== every instrument on standby')
run('do stagetab standby %d' % sam, 'wait 600')
pairs = [o for o in lr.get('/state')['outputs'] if o['code'] >= 1000]
if step(guide(), 'player')['part'] == 'headphones':
    run('do stagetab tab %d' % sam, 'do stagetab section output', 'wait 300', 'do stagetab socket %d' % pairs[1]['code'], 'wait 500')
run('do guide heard %d' % sam, 'wait 600')
g = guide()
run('do guide show %d' % [x['kind'] for x in g['steps']].index('record'), 'wait 600')
s = shown(guide())
check('step 6 is blocked and says standby', s['state'] == 'blocked' and 'standby' in s['line'], (s['state'], s['line']))
shot('blocked-record-standby')

print('== the audio device gone')
run('do guide show 0', 'wait 500')
s = shown(guide())
if s['state'] == 'blocked' and 'carry' in ' '.join(guide()['shownButtons']).lower(): run('do guide press carryOn', 'wait 1500', 'do guide show 0', 'wait 500')
before = shown(guide())
print('   before:', before['state'], '|', before['title'])
check('step 1 is not blocked to begin with', before['state'] in ('done', 'notNeeded'), before['state'])
lr.cmd(a='deviceLost')
g = until(lambda g: g['steps'][0]['state'] == 'blocked', 4.0)
s = g['steps'][0]
check('step 1 goes back to not done', s['state'] == 'blocked' and 'connected' in s['title'], (s['state'], s['title'], s['line']))
shot('blocked-device-gone')
g = until(lambda g: g['steps'][0]['state'] == before['state'], 20.0)
check('... and is as before once the device is back', g['steps'][0]['state'] == before['state'], (g['steps'][0]['state'], g['steps'][0]['title']))
lr.stop()

for word, title in (('refused', 'The Mac is not letting Live Room hear the inputs'), ('notAsked', 'The Mac will ask about the microphone')):
    print('== the microphone: ' + word)
    lr.own_band(first_run=True)
    start(microphone=word)
    g = guide(); s = shown(g)
    check('Interface is blocked: ' + title, g['open'] and s['kind'] == 'interface' and s['state'] == 'blocked' and s['title'] == title, (s['kind'], s['state'], s['title']))
    check('... with Open Microphone settings', 'Open Microphone settings' in g['shownButtons'], g['shownButtons'])
    check('... its caption stands on the rail entry (its fix is in macOS)', g['caption']['shown'] and g['ring'] == 'railEntry', (g['ring'], g['caption'].get('side')))
    if word == 'refused':
        check('... and says to quit and open again (G10 not established)', 'quit Live Room and open it again' in s['line'], s['line'])
        both('blocked-microphone-refused')
    else:
        shot('blocked-microphone-notAsked')
    lr.stop()
done()
