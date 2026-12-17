# What the Stage's tests share about the player tabs (Design/10-player-tabs.md; Source/StageTabs.cpp, StageTabs::test):
# reading a "stagetab dump" and going to a player's page. `run` is the test's own (it drives the copy's drive folder).
# (Took the place of Tests/sidebar.py, the old Stage's gear sidebar helpers, in docs/stage-tabs-plan.md c1.)
import json, os

def dump(run, drive):
    f = drive + '/tabs.json'
    if os.path.exists(f): os.remove(f)
    run('do stagetab dump ' + f)
    return json.load(open(f))

def open_on(d, player, page=None):
    """the tab of that player is open (on that page, if one is given)"""
    return d['tab'] == player and (page is None or d['section'] == page)

def go(run, player, page='input', wait=400):
    """that player's tab (0 or 'main': the Main mix), on that page"""
    run('do stagetab tab %s' % ('main' if player in (0, 'main') else player), 'wait %d' % wait)
    run('do stagetab section ' + page, 'wait %d' % wait)

def chips(d): return {c['id']: c for c in d['instruments']}
