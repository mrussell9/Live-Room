# What the Stage's tests share about a player's gear (Design/03-stage.md revision T; Source/GearSidebar.h): reading the
# sidebar out of a "stagetab dump", and adding a player as a person would. `run` is the test's own.
def shown(d): return d['screen']['view'] == 'gear'
def open_on(d, who): return d['selected'] != 0 and shown(d) and d['screen']['gear']['shown'] == d['selected'] and (who is None or who == d['selected'])
def closed(d): return d['selected'] == 0 and not d['screen']['open']
def items(d): return {i['key']: i for i in d['screen']['gear']['items']}
def keys(d): return [i['key'] for i in d['screen']['gear']['items']]
KINDS = {0: 'Electric', 1: 'Acoustic', 2: 'Bass', 3: 'Drums', 4: 'Keys', 5: 'Vocals'}

def add(run, kind, name, finish=True, place=''):
    """Add player, what they play, their name; then Finish later. Nothing else is chosen for them."""
    run('do stagetab select none', 'wait 600', 'do stagetab adding ' + place, 'wait 700', 'do stagetab screen gear press kind ' + kind, 'wait 700', 'do stagetab screen gear name ' + name, 'wait 300')
    if finish: run('do stagetab screen gear press finish', 'wait 700')
