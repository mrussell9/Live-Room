# Neural Amp Modeler, built in: a file's weights are counted before anything is built from it
# (docs/nam-plan.md 10, "Count the weights before building"; Source/Amp.cpp, checkWeights and loadNamWith).
#
# NeuralAmpModelerCore v0.6.2 reads a model's weights one after another and looks where they end only afterwards,
# if at all: of a file that holds fewer than its settings call for it read past the end (seen under the address
# sanitizer), and an LSTM took any number too many. The amp now counts what every model in a file needs, and every
# model inside one, and refuses the file as unreadable unless it holds exactly that; and a kind it does not play
# ("ConvNet", which Core reads the same way) is refused before it is built, not after.
#
#   - a file of every kind that plays live is still read, at the full size and at the smaller one: A2 (a
#     container of two sizes), A1, LSTM, Linear, chains, containers of other kinds, models inside models three deep,
#     a WaveNet with a conditioner, one that holds its own sizes, and WaveNets set every way a layer array can be
#     (groups, depthwise, gated, blended, a bottleneck, FiLM, layer1x1 off, head1x1, a head after the last array);
#     and Core's own example files, if third_party/ has them
#   - each of those with ONE model in it cut short by one weight, by half, to none, and given one too many, for
#     every model in it that has weights: refused in the sentence for a damaged file, and what the engine said is
#     OUR count (what it needs, what it holds), so it was refused before Core read a weight. ("Linear" is refused
#     in Core's words: that kind Core counts itself.)
#   - sizes that are none (zero, negative, far too large, groups of zero) or that do not fit each other (more
#     channels taken than are fed, a dilation below 1): refused by the count
#   - a "ConvNet" cut short, alone and inside a chain: refused as its kind, which it only is if it was never built
#   - the copy does not crash: it reads every file and writes its report
#
# The app's own check is run once (`--test-amp` with LIVEROOM_AMP_WEIGHTS: Source/AmpTest.cpp, weightFiles), with no
# audio device, no window, no band and no sound. The files are made here and by Tests/amp_models.py: random
# numbers, nothing downloaded, nothing captured. Nothing of the band's is read (the data folder is this test's own).
#
# What this cannot show is a read past the end that happens not to crash: those were seen with the address
# sanitizer in a program of its own against Core, with these same files, when this was built (2026-12-21). Here
# the proof is the engine's own words: a file refused by the count was never handed to Core.
#
#   python3 Tests/amp_weights.py
import copy, glob, json, os, random, shutil, subprocess, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import amp_models

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
EXAMPLES = REPO + '/third_party/NeuralAmpModelerCore/example_models'
DAMAGED = 'This file is not an amp sound Live Room can read: it may be damaged. Get the file again, or choose another.'
KIND = 'This kind of amp sound cannot be played live. Choose a newer version of it if there is one, or another sound.'
NO_SIZE = 'unreadable: weights: a size in the settings is not one that can be'
fails = []
def check(what, ok, detail=''):
    print(('  ok    ' if ok else '  FAIL  ') + what + ((' | ' + str(detail)) if detail != '' else '')); sys.stdout.flush()
    if not ok: fails.append(what)

def good_files():
    """name -> model: every kind that plays live, each as a file that holds exactly what its settings call for"""
    m = amp_models
    good = {
        'a2': m.a2(seed=1), 'a1_nano': m.a1('nano', seed=3), 'a1_feather': m.a1('feather', seed=4),
        'lstm_1x16': m.lstm(seed=11), 'lstm_2x8': m.lstm(seed=12, layers=2, hidden=8),
        'linear_32': m.linear(seed=14), 'linear_bias': m.linear(seed=15, taps=64, bias=True),
        'chain_a1_a1': m.sequential([m.a1('nano', seed=17), m.a1('nano', seed=18)]),
        'chain_lstm_a2': m.sequential([m.lstm(seed=19, hidden=8), m.a2_submodel(random.Random(20), 3)]),
        'chain_linear_lstm': m.sequential([m.linear(seed=21, taps=16), m.lstm(seed=22, hidden=8)]),
        'sizes_mixed': m.container([(0.5, m.lstm(seed=23, hidden=8)), (1.0, m.a1('nano', seed=24))]),
    }
    good.update(m.wavenet_shapes())
    # three deep: a container whose sizes are chains, one of them ending in a WaveNet with a conditioner
    good['sizes_of_chains'] = m.container([(0.5, m.sequential([m.linear(seed=25, taps=16), m.lstm(seed=26, hidden=8)])),
                                           (1.0, m.sequential([m.a1('nano', seed=27), copy.deepcopy(good['wn_conditioned'])]))])
    for path in sorted(glob.glob(EXAMPLES + '/*.nam')):   # (Core's own, MIT: not there on a machine without third_party/)
        with open(path, encoding='utf-8') as f: good['core_' + os.path.basename(path)[:-4].lower()] = json.load(f)
    return good

def models_in(model, where=()):
    """every model in a file that has weights of its own to read, itself included: (the way to it, the model)"""
    kind, config = model['architecture'], model['config']
    if kind == 'Sequential':
        for i, link in enumerate(config['models']): yield from models_in(link, where + ('link%d' % (i + 1),))
    elif kind == 'SlimmableContainer':
        for i, size in enumerate(config['submodels']): yield from models_in(size['model'], where + ('size%d' % (i + 1),))
    else:
        yield where, model
        if kind == 'WaveNet' and config.get('condition_dsp'): yield from models_in(config['condition_dsp'], where + ('conditioner',))

def damaged_files(name, model):
    """the file with one model's weights cut or added to, for each model in it: (file name, model, what the engine must
    say: all of it, or how it begins if that ends in a space)"""
    for where, _ in models_in(model):
        for how in ('less1', 'half', 'none', 'more1'):
            whole = copy.deepcopy(model)
            inner = next(m for w, m in models_in(whole) if w == where)
            w = inner['weights']; needs = len(w)
            inner['weights'] = {'less1': w[:-1], 'half': w[:len(w) // 2], 'none': [], 'more1': w + [0.0]}[how]
            if len(inner['weights']) == needs: continue   # (half of one weight is none: made already)
            says = 'unreadable: ' if inner['architecture'] == 'Linear' else 'unreadable: weights: needs %d, holds %d' % (needs, len(inner['weights']))
            yield '%s.%s.%s' % (name, '_'.join(where) or 'itself', how), whole, says

def no_sizes():
    """settings with a size that is none, or that does not fit another: (file name, model, what the engine must say, as
    above)"""
    def changed(model, **settings):
        model = copy.deepcopy(model)
        target = model['config']['layers'][0] if model['architecture'] == 'WaveNet' else model['config']
        target.update(settings)
        return model
    a1, lstm = amp_models.a1('nano', seed=31), amp_models.lstm(seed=32, hidden=8)
    yield 'nosize.a1_channels_0', changed(a1, channels=0), NO_SIZE
    yield 'nosize.a1_channels_negative', changed(a1, channels=-4), NO_SIZE
    yield 'nosize.a1_channels_huge', changed(a1, channels=1 << 20), NO_SIZE
    yield 'nosize.a1_taps_0', changed(a1, kernel_size=0), NO_SIZE
    yield 'nosize.a1_taps_negative', changed(a1, kernel_size=-3), NO_SIZE
    yield 'nosize.a1_groups_0', changed(a1, groups_input=0), NO_SIZE
    yield 'nosize.a1_groups_uneven', changed(a1, groups_input=3), NO_SIZE
    yield 'nosize.lstm_hidden_0', changed(lstm, hidden_size=0), NO_SIZE
    yield 'nosize.lstm_hidden_negative', changed(lstm, hidden_size=-8), NO_SIZE
    yield 'nosize.lstm_hidden_huge', changed(lstm, hidden_size=1 << 30), NO_SIZE
    yield 'nosize.lstm_layers_negative', changed(lstm, num_layers=-1), NO_SIZE
    yield 'nosize.lstm_layers_huge', changed(lstm, num_layers=(1 << 31) - 1), NO_SIZE
    # sizes that do not fit each other, each with exactly the weights its settings call for: Core read or wrote past
    # its own buffers with these while it played (seen under the address sanitizer)
    def counted(model):
        n = amp_models.wavenet_weights(model['config']); model['weights'] = (model['weights'] + [0.01] * n)[:n]
        return model
    yield 'nosize.a1_dilation_0', changed(a1, dilations=[0] + a1['config']['layers'][0]['dilations'][1:]), NO_SIZE
    yield 'nosize.a1_dilation_negative', changed(a1, dilations=[-4] + a1['config']['layers'][0]['dilations'][1:]), NO_SIZE
    grouped = copy.deepcopy(amp_models.wavenet_shapes()['wn_groups']); grouped['config']['layers'][0]['head']['head_dilation'] = -2
    yield 'nosize.way_out_dilation_negative', grouped, NO_SIZE
    fed = copy.deepcopy(a1); fed['config']['layers'][1]['input_size'] = 9   # (the array before it gives 4)
    yield 'nosize.a1_takes_more_than_fed', counted(fed), NO_SIZE
    yield 'nosize.a1_conditioning_more_than_there_is', counted(changed(a1, condition_size=2)), NO_SIZE
    two = amp_models.linear(seed=33, taps=4); two['config'].update(in_channels=1, out_channels=2); two['weights'] = two['weights'] * 2
    yield 'nosize.chain_lstm_more_channels_than_places', amp_models.sequential([two, changed(lstm, in_channels=2)]), NO_SIZE
    # (one that holds its own sizes, with a FiLM in groups: cut down, Core walks its weights as if there were no groups)
    sizes = copy.deepcopy(amp_models.wavenet_shapes()['wn_sizes_conditioned'])
    sizes['config']['layers'][0]['conv_pre_film']['groups'] = 2
    sizes['weights'] = sizes['weights'][:amp_models.wavenet_weights(sizes['config'])]
    yield 'nosize.sizes_film_groups', sizes, NO_SIZE

def refused_kinds():
    """a "ConvNet" that holds too few weights, alone and inside a chain: (file name, model)"""
    short = amp_models.convnet(seed=41, channels=4, dilations=(1, 2, 4)); short['weights'] = short['weights'][:-1]
    yield 'kind.convnet_less1', short
    yield 'kind.chain_convnet_less1', amp_models.sequential([amp_models.a1('nano', seed=42), copy.deepcopy(short)])

def write_all(folder):
    """every file of this check into `folder`: {file name: ('good' | 'damaged' | 'nosize' | 'kind', what the engine must say)}"""
    os.makedirs(folder, exist_ok=True)
    expected = {}
    def write(name, model, what, says=''):
        amp_models.write_nam(folder + '/' + name + '.nam', model); expected[name + '.nam'] = (what, says)
    for name, model in good_files().items():
        write(name, model, 'good')
        for bad, damaged, says in damaged_files(name, model): write(bad, damaged, 'damaged', says)
    for name, model, says in no_sizes(): write(name, model, 'nosize', says)
    for name, model in refused_kinds(): write(name, model, 'kind', 'kind: ConvNet')
    return expected

def main():
    import lr
    folder = lr.WORK + '/amp-weights'
    shutil.rmtree(folder, ignore_errors=True)
    data, report = folder + '/data', folder + '/report.json'
    os.makedirs(data)
    expected = write_all(folder + '/made')
    count = lambda what: sum(1 for w, _ in expected.values() if w == what)
    print('  %d files made: %d good, %d with a model cut short or given one too many, %d with a size that is none or does not fit, %d of a kind that is refused'
          % (len(expected), count('good'), count('damaged'), count('nosize'), count('kind')))
    check('Core\'s own example files are among the good ones', any(n.startswith('core_') for n in expected), 'third_party/NeuralAmpModelerCore/example_models is not there')
    env = dict(os.environ, LIVEROOM_STUDIO_SILENT='1', LIVEROOM_TEST_STAND_IN='1', LIVEROOM_TEST_NO_MIDI='1', LIVEROOM_DATA_DIR=data, LIVEROOM_AMP_WEIGHTS='1')
    for name in ('LIVEROOM_STUDIO_TEST', 'LIVEROOM_AMP_MEASURE', 'LIVEROOM_AMP_MEASURE_ALONE', 'LIVEROOM_AMP_POWER'): env.pop(name, None)
    assert os.path.exists(lr.APP), 'build it first: cmake --build build-drums'
    lr.refuse_if_another_copy()
    p = subprocess.Popen([lr.APP, '--test-amp', folder, report], env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace')
    try: out = p.communicate(timeout=900)[0]
    except subprocess.TimeoutExpired:
        p.kill(); raise
    check('the copy read every file without crashing and wrote its report', p.returncode == 0 and 'AMP done' in out and os.path.exists(report), 'exit %s: %s' % (p.returncode, out.strip()[-400:]))
    if not os.path.exists(report): return
    with open(report, encoding='utf-8') as f: got = {r['file']: r for r in json.load(f)['files']}
    check('every file is in the report', set(got) == set(expected), sorted(set(expected) ^ set(got))[:6])
    wrong = {'damaged': [], 'nosize': [], 'kind': []}
    for name, (what, says) in sorted(expected.items()):
        r = got.get(name)
        if r is None: continue
        if what == 'good':
            check('%-44s is read, at the full size and at the smaller' % name, r['added'] is True and r['smaller'] is True,
                  '' if r['added'] and r['smaller'] else 'added %s, smaller %s: %s | %s' % (r['added'], r['smaller'], r['error'], r['detail']))
        else:
            sentence = KIND if what == 'kind' else DAMAGED
            said = r['detail'].startswith(says) if says.endswith(' ') else r['detail'] == says
            if not (r['added'] is False and r['smaller'] is False and r['error'] == sentence and said):
                wrong[what].append('%s: added %s, smaller %s, "%s", engine "%s" (expected "%s")' % (name, r['added'], r['smaller'], r['error'], r['detail'], says))
    check('%d files with a model cut short by one weight, by half, to none, or given one too many: every one refused as damaged, by the count' % count('damaged'),
          not wrong['damaged'], '; '.join(wrong['damaged'][:4]))
    check('%d files with a size that is none or does not fit another: every one refused as damaged, by the count' % count('nosize'), not wrong['nosize'], '; '.join(wrong['nosize'][:4]))
    check('%d files of a kind that is not played, cut short: refused as that kind (never built)' % count('kind'), not wrong['kind'], '; '.join(wrong['kind'][:4]))
    kept = [n for n in os.listdir(folder + '/library') if n.endswith('.nam')] if os.path.isdir(folder + '/library') else []
    # (the library keeps a file under its contents' name, so two good files that are the same file are kept once:
    #  Core's my_model.nam and wavenet_a1_standard.nam are one file)
    import hashlib
    distinct = len({hashlib.sha256(open(folder + '/made/' + n, 'rb').read()).hexdigest() for n, (w, _) in expected.items() if w == 'good'})
    check('only the good files were copied into the library, each once', len(kept) == distinct, '%d kept, %d different good files' % (len(kept), distinct))

if __name__ == '__main__':
    main()
    print('\n%s' % ('ALL PASS' if not fails else 'FAILED: %d\n  ' % len(fails) + '\n  '.join(fails)))
    sys.exit(1 if fails else 0)
