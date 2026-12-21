# Amp sound files (.nam) and cab files (.wav) MADE BY THIS SCRIPT, for the checks of Live Room's own amp
# (docs/nam-plan.md, phases 0 and 1). No amp or cab was captured and nothing is downloaded: the weights are random
# numbers and the "cab" is a burst of decaying noise. A model's cost depends on its shape and not on what it was
# trained on, so these cost what real ones of the same shape cost; they sound like nothing in particular.
#
#     python3 Tests/amp_models.py <folder>      # writes every shape and two cabs into <folder>
#
# The shapes are the published ones: A2 (one file holding Lite, 3 channels, and Full, 8 channels: a "slimmable
# container"), and the older A1 Standard, Lite, Feather and Nano. One more is of a kind the amp must refuse (a
# "ConvNet": it touches the heap while it plays).
import json, math, os, random, struct, sys

A2_KERNELS = [6] * 14 + [15, 15] + [6] * 7
A2_DILATIONS = [1, 3, 7, 17, 41, 101, 239, 1, 3, 7, 17, 41, 101, 239, 1, 13, 1, 3, 7, 17, 41, 101, 239]

# How much of the network's last layer reaches the output. Trained files have 0.01 or 0.02 here and weights that
# make a guitar's worth of sound with it; random weights make very little, so these files say more, to be heard
# clearly in the checks (about -30 dB for a tone at -14 dB). It changes nothing about what a model costs.
HEAD_SCALE = 0.3

def _weights(rng, count, spread):
    return [rng.gauss(0.0, spread) for _ in range(count)]

def a2_submodel(rng, channels, loudness=-20.0):
    """one A2 WaveNet (channels 3 = Lite, 8 = Full), in exactly the shape NeuralAmpModelerCore's fast path looks for"""
    film = lambda: {'active': False, 'shift': True, 'groups': 1}
    layer = {
        'input_size': 1, 'condition_size': 1, 'head': {'out_channels': 1, 'kernel_size': 16, 'bias': True},
        'channels': channels, 'kernel_sizes': A2_KERNELS, 'dilations': A2_DILATIONS,
        'activation': [{'type': 'LeakyReLU', 'negative_slope': 0.01} for _ in A2_KERNELS],
        'bottleneck': channels, 'head1x1': {'active': False, 'out_channels': 1, 'groups': 1},
        'layer1x1': {'active': True, 'groups': 1}, 'groups_input': 1, 'groups_input_mixin': 1,
        'conv_pre_film': film(), 'conv_post_film': film(), 'input_mixin_pre_film': film(), 'input_mixin_post_film': film(),
        'activation_pre_film': film(), 'activation_post_film': film(), 'layer1x1_post_film': film(), 'head1x1_post_film': film(),
        'gating_mode': ['none'] * len(A2_KERNELS), 'secondary_activation': [None] * len(A2_KERNELS), 'slimmable': None }
    c = channels
    count = c + sum(c * c * k + c for k in A2_KERNELS) + len(A2_KERNELS) * c + len(A2_KERNELS) * (c * c + c) + (16 * c + 1)
    w = _weights(rng, count, 0.9 / math.sqrt(6 * c)) + [HEAD_SCALE]   # (the last one is the head's scale)
    return { 'version': '0.7.0', 'metadata': {'loudness': loudness, 'gain': 0.5}, 'architecture': 'WaveNet',
             'config': {'layers': [layer], 'head': None, 'head_scale': HEAD_SCALE}, 'weights': w, 'sample_rate': 48000 }

def a2(seed=1, name='Made by a script', loudness=-20.0, gear_type='amp'):
    """an A2 amp sound: Lite below 0.5, Full from there (as the real files are laid out)"""
    rng = random.Random(seed)
    return { 'version': '0.7.0', 'architecture': 'SlimmableContainer',
             'config': {'submodels': [{'max_value': 0.5, 'model': a2_submodel(rng, 3, loudness)}, {'max_value': 1.0, 'model': a2_submodel(rng, 8, loudness)}]},
             'weights': [], 'sample_rate': 48000,
             'metadata': {'name': name, 'gear_type': gear_type, 'loudness': loudness, 'gain': 0.5, 'input_level_dbu': 12.0} }

A1_SHAPES = {   # (channels of the first and second layer array)
    'standard': (16, 8, [1, 2, 4, 8, 16, 32, 64, 128, 256, 512], [1, 2, 4, 8, 16, 32, 64, 128, 256, 512]),
    'lite':     (12, 6, [1, 2, 4, 8, 16, 32, 64], [128, 256, 512, 1, 2, 4, 8, 16, 32, 64, 128, 256, 512]),
    'feather':  (8, 4,  [1, 2, 4, 8, 16, 32, 64], [128, 256, 512, 1, 2, 4, 8, 16, 32, 64, 128, 256, 512]),
    'nano':     (4, 2,  [1, 2, 4, 8, 16, 32, 64], [128, 256, 512, 1, 2, 4, 8, 16, 32, 64, 128, 256, 512]),
}
HEAVY = (48, 24, A1_SHAPES['standard'][2], A1_SHAPES['standard'][3])   # (no published shape: about nine times A1 Standard's work)

def a1(shape='standard', seed=1, name='Made by a script', loudness=-20.0, sample_rate=48000, spread=0.6):
    """an A1 WaveNet amp sound (the kind shared before 2026): two layer arrays, Tanh. spread: how large the random
    weights are (an absurd one makes a model whose output is not numbers at all: the "wild" one)"""
    first, second, d1, d2 = HEAVY if shape == 'heavy' else A1_SHAPES[shape]
    rng = random.Random(seed)
    def array(inputs, channels, head, dilations, head_bias):
        cfg = {'input_size': inputs, 'condition_size': 1, 'head_size': head, 'channels': channels, 'kernel_size': 3,
               'dilations': dilations, 'activation': 'Tanh', 'gated': False, 'head_bias': head_bias}
        count = inputs * channels + len(dilations) * ((channels * channels * 3 + channels) + channels + (channels * channels + channels)) + channels * head + (head if head_bias else 0)
        return cfg, count
    c1, n1 = array(1, first, second, d1, False)
    c2, n2 = array(first, second, 1, d2, True)
    w = _weights(rng, n1, spread / math.sqrt(3 * first)) + _weights(rng, n2, spread / math.sqrt(3 * second)) + [HEAD_SCALE]
    return { 'version': '0.5.4', 'architecture': 'WaveNet', 'config': {'layers': [c1, c2], 'head': None, 'head_scale': HEAD_SCALE},
             'weights': w, 'sample_rate': sample_rate,
             'metadata': {'name': name, 'gear_type': 'amp', 'loudness': loudness, 'gain': 0.5} }

def convnet(seed=1, name='Made by a script', channels=16, dilations=(1, 2, 4, 8, 16, 32, 64, 128, 256)):
    """the oldest kind of amp sound, a "ConvNet". NeuralAmpModelerCore still reads it, but its processing makes about
    twenty heap calls in every block (read and measured, v0.6.2), so the amp refuses the kind: docs/realtime-rules.md 3.4"""
    rng = random.Random(seed)
    count, inputs = 0, 1
    for _ in dilations:
        count += channels * inputs * 2 + 4 * channels + 1   # (a convolution of two taps, then batch norm: mean, variance, weight, bias, eps)
        inputs = channels
    count += channels + 1                                    # (the head)
    return { 'version': '0.5.4', 'architecture': 'ConvNet',
             'config': {'channels': channels, 'dilations': list(dilations), 'batchnorm': True, 'activation': 'Tanh'},
             'weights': [abs(rng.gauss(0.3, 0.1)) + 0.05 for _ in range(count)], 'sample_rate': 48000,
             'metadata': {'name': name, 'gear_type': 'amp', 'loudness': -20.0, 'gain': 0.5} }

def lstm(seed=1, layers=1, hidden=16):
    """an "LSTM" amp sound (some shared files are this kind)"""
    rng = random.Random(seed)
    count, inputs = 0, 1
    for _ in range(layers):
        count += 4 * hidden * (inputs + hidden) + 4 * hidden + 2 * hidden   # (weights, biases, the starting state)
        inputs = hidden
    count += hidden + 1                                                      # (the head)
    return { 'version': '0.5.4', 'architecture': 'LSTM', 'config': {'input_size': 1, 'hidden_size': hidden, 'num_layers': layers},
             'weights': _weights(rng, count, 0.2), 'sample_rate': 48000, 'metadata': {'name': 'Script LSTM', 'loudness': -20.0} }

def linear(seed=1, taps=32, bias=False):
    """a "Linear" amp sound: one impulse response (Core plays a long one another way than a short one)"""
    rng = random.Random(seed)
    return { 'version': '0.5.4', 'architecture': 'Linear', 'config': {'receptive_field': taps, 'bias': bias},
             'weights': _weights(rng, taps + (1 if bias else 0), 0.05), 'sample_rate': 48000, 'metadata': {'name': 'Script Linear'} }

def sequential(models, name='Script chain'):
    """a "Sequential" amp sound: models one after another"""
    return { 'version': '0.7.0', 'architecture': 'Sequential', 'config': {'models': models}, 'weights': [], 'sample_rate': 48000, 'metadata': {'name': name} }

# WaveNets in the shapes the published ones do not use (docs/nam-plan.md 10, Tests/amp_weights.py): grouped and
# depthwise convolutions, gated and blended layers, a bottleneck, FiLM, layer1x1 off, head1x1, a head of several
# taps, a head after the last array, a conditioner, sizes of its own. Random numbers, as everything here.
def _conv_weights(inputs, outputs, taps, bias, groups=1):
    return (inputs // groups) * (outputs // groups) * groups * taps + (outputs if bias else 0)

def wavenet_weights(config):
    """how many weights a WaveNet's settings call for, in the order NeuralAmpModelerCore v0.6.2 reads them: for each
    layer array the way in, each layer (its convolution, the conditioning's way in, layer1x1, head1x1, then its FiLMs),
    and the way out; then the head after the last array if there is one; then the head's scale"""
    count = 0
    for a in config['layers']:
        c, cond = a['channels'], a['condition_size']
        b = a.get('bottleneck', c)
        taps = a['kernel_sizes'] if 'kernel_sizes' in a else [a['kernel_size']] * len(a['dilations'])
        gates = a.get('gating_mode', 'gated' if a.get('gated') else 'none')
        gates = gates if isinstance(gates, list) else [gates] * len(a['dilations'])
        layer1x1, head1x1 = a.get('layer1x1', {'active': True, 'groups': 1}), a.get('head1x1', {'active': False})
        out = a['head'] if a.get('head') else {'out_channels': a['head_size'], 'kernel_size': 1, 'bias': a['head_bias']}
        def film(key, size):
            f = a.get(key)
            if not f or not f.get('active', True): return 0
            return _conv_weights(cond, (2 if f.get('shift', True) else 1) * size, 1, True, f.get('groups', 1))
        count += _conv_weights(a['input_size'], c, 1, False)
        for k, gate in zip(taps, gates):
            wide = b if gate == 'none' else 2 * b
            count += _conv_weights(c, wide, k, True, a.get('groups_input', 1)) + _conv_weights(cond, wide, 1, False, a.get('groups_input_mixin', 1))
            if layer1x1['active']: count += _conv_weights(b, c, 1, True, layer1x1['groups'])
            if head1x1['active']: count += _conv_weights(b, head1x1['out_channels'], 1, True, head1x1['groups'])
            count += film('conv_pre_film', c) + film('conv_post_film', wide) + film('input_mixin_pre_film', cond)
            count += film('input_mixin_post_film', wide) + film('activation_pre_film', wide) + film('activation_post_film', b)
            if layer1x1['active']: count += film('layer1x1_post_film', c)
            if head1x1['active']: count += film('head1x1_post_film', head1x1['out_channels'])
        count += _conv_weights(head1x1['out_channels'] if head1x1['active'] else b, out['out_channels'], out['kernel_size'], out['bias'])
    if config.get('head'):
        inputs, sizes = config['layers'][-1].get('head_size', (config['layers'][-1].get('head') or {}).get('out_channels')), config['head']['kernel_sizes']
        for i, k in enumerate(sizes):
            outputs = config['head']['out_channels'] if i + 1 == len(sizes) else config['head']['channels']
            count += _conv_weights(inputs, outputs, k, True); inputs = outputs
    return count + 1

def wavenet_of(layers, seed=1, head=None, condition_dsp=None, name='Script WaveNet', spread=0.25):
    """a WaveNet with the layer arrays given as they stand in a file, and as many random weights as they call for"""
    config = {'layers': layers, 'head': head, 'head_scale': HEAD_SCALE}
    if condition_dsp is not None: config['condition_dsp'] = condition_dsp
    w = _weights(random.Random(seed), wavenet_weights(config) - 1, spread) + [HEAD_SCALE]
    return { 'version': '0.7.0', 'architecture': 'WaveNet', 'config': config, 'weights': w, 'sample_rate': 48000,
             'metadata': {'name': name, 'gear_type': 'amp', 'loudness': -20.0, 'gain': 0.5} }

def _film(active=True, shift=True, groups=1): return {'active': active, 'shift': shift, 'groups': groups}

def wavenet_shapes():
    """one WaveNet for each thing a layer array can be set to, each small enough to cost next to nothing"""
    shapes = {}
    # groups that are not the channels (two blocks side by side), groups that are (depthwise: one weight a channel
    # and tap), a tap count of its own for every layer, a way out of four taps with a bias
    shapes['wn_groups'] = wavenet_of([
        {'input_size': 1, 'condition_size': 1, 'channels': 4, 'bottleneck': 4, 'kernel_sizes': [3, 2, 5], 'dilations': [1, 2, 4], 'activation': 'Tanh',
         'gating_mode': 'none', 'groups_input': 2, 'groups_input_mixin': 1, 'layer1x1': {'active': True, 'groups': 2}, 'head': {'out_channels': 6, 'kernel_size': 4, 'bias': True}},
        {'input_size': 4, 'condition_size': 1, 'channels': 6, 'bottleneck': 6, 'kernel_size': 3, 'dilations': [1, 3], 'activation': 'ReLU',
         'gating_mode': 'none', 'groups_input': 6, 'groups_input_mixin': 1, 'layer1x1': {'active': True, 'groups': 6}, 'head': {'out_channels': 1, 'kernel_size': 1, 'bias': False}}],
        seed=101, name='Script grouped')
    # gated, blended and plain layers in one array, a bottleneck narrower than the channels, every FiLM there is
    # (some with a shift, some without)
    shapes['wn_gates_films'] = wavenet_of([
        {'input_size': 1, 'condition_size': 1, 'channels': 4, 'bottleneck': 2, 'kernel_size': 3, 'dilations': [1, 2, 4], 'activation': {'type': 'SiLU'},
         'gating_mode': ['gated', 'blended', 'none'], 'secondary_activation': ['Sigmoid', 'Hardswish', None], 'head_size': 1, 'head_bias': True,
         'layer1x1': {'active': True, 'groups': 1}, 'head1x1': {'active': True, 'out_channels': 3, 'groups': 1},
         'conv_pre_film': _film(), 'conv_post_film': _film(shift=False), 'input_mixin_pre_film': _film(), 'input_mixin_post_film': _film(shift=False),
         'activation_pre_film': _film(), 'activation_post_film': _film(shift=False), 'layer1x1_post_film': _film(), 'head1x1_post_film': _film(shift=False)}],
        seed=102, name='Script gates and FiLMs', spread=0.15)
    # layer1x1 off (the bottleneck is then the channels), head1x1 in groups, FiLMs named and switched off, and a
    # head of three convolutions after the last array
    shapes['wn_heads'] = wavenet_of([
        {'input_size': 1, 'condition_size': 1, 'channels': 4, 'bottleneck': 4, 'kernel_size': 2, 'dilations': [1, 2], 'activation': 'Tanh',
         'gating_mode': 'none', 'head_size': 3, 'head_bias': False, 'layer1x1': {'active': False, 'groups': 1}, 'head1x1': {'active': True, 'out_channels': 6, 'groups': 2},
         'conv_pre_film': _film(False), 'layer1x1_post_film': False, 'head1x1_post_film': _film()}],
        seed=103, head={'channels': 5, 'out_channels': 1, 'kernel_sizes': [3, 1, 2], 'activation': 'Tanh'}, name='Script heads')
    # a conditioner (a model inside the model, with weights of its own) that gives two channels, so that the
    # conditioning's way in and the FiLMs can be grouped
    conditioner = wavenet_of([{'input_size': 1, 'condition_size': 1, 'head_size': 2, 'channels': 3, 'kernel_size': 3, 'dilations': [1, 2], 'activation': 'Tanh', 'gated': False, 'head_bias': True}],
                             seed=104, name='Script conditioner')
    shapes['wn_conditioned'] = wavenet_of([
        {'input_size': 1, 'condition_size': 2, 'channels': 4, 'bottleneck': 4, 'kernel_size': 3, 'dilations': [1, 2], 'activation': 'Tanh',
         'gating_mode': 'none', 'head_size': 1, 'head_bias': True, 'groups_input_mixin': 2, 'layer1x1': {'active': True, 'groups': 1},
         'conv_pre_film': _film(groups=2), 'activation_post_film': _film(shift=False, groups=2), 'input_mixin_pre_film': _film(groups=2)}],
        seed=105, condition_dsp=conditioner, name='Script conditioned')
    # one that holds its own sizes (cut down to fewer channels when the amps play at their smaller size): two
    # arrays, a bottleneck, head1x1, FiLMs, and the same with a conditioner
    def sizes(conditioner=None, seed=106):
        cond = 1 if conditioner is None else 2
        return wavenet_of([
            {'input_size': 1, 'condition_size': cond, 'channels': 6, 'bottleneck': 3, 'kernel_size': 3, 'dilations': [1, 2, 4], 'activation': 'Tanh', 'gated': False,
             'head_size': 4, 'head_bias': False, 'head1x1': {'active': True, 'out_channels': 2, 'groups': 1}, 'conv_pre_film': _film(), 'activation_post_film': _film(shift=False),
             'slimmable': {'method': 'slice_channels_uniform', 'kwargs': {'allowed_channels': [2, 4, 6]}}},
            {'input_size': 6, 'condition_size': cond, 'channels': 4, 'kernel_size': 3, 'dilations': [1, 2], 'activation': 'Tanh', 'gated': False,
             'head_size': 1, 'head_bias': True, 'slimmable': {'method': 'slice_channels_uniform', 'kwargs': {'allowed_channels': [2, 4]}}}],
            seed=seed, condition_dsp=conditioner, name='Script own sizes')
    shapes['wn_sizes'] = sizes()
    shapes['wn_sizes_conditioned'] = sizes(conditioner, seed=107)
    return shapes

def container(sizes, name='Script sizes'):
    """a "SlimmableContainer" of any models: [(up to which setting, model), ...], the last up to 1.0"""
    return { 'version': '0.7.0', 'architecture': 'SlimmableContainer', 'config': {'submodels': [{'max_value': v, 'model': m} for v, m in sizes]},
             'weights': [], 'sample_rate': 48000, 'metadata': {'name': name, 'gear_type': 'amp', 'loudness': -20.0} }

def write_nam(path, model):
    with open(path, 'w') as f: json.dump(model, f)
    return path

def write_cab(path, seed=1, samples=2048, sample_rate=48000, channels=1):
    """a made-up cab: one click and a tail of decaying noise, 24-bit. Not any real speaker."""
    rng = random.Random(seed)
    one = [1.0 if i == 0 else rng.uniform(-1, 1) * 0.35 * math.exp(-i / (samples / 9.0)) for i in range(samples)]
    peak = max(abs(x) for x in one); one = [x / peak * 0.7 for x in one]
    data = bytearray()
    for x in one:
        v = max(-8388607, min(8388607, int(round(x * 8388607))))
        for _ in range(channels): data += struct.pack('<i', v)[:3]
    with open(path, 'wb') as f:
        f.write(b'RIFF' + struct.pack('<I', 36 + len(data)) + b'WAVE' + b'fmt ' + struct.pack('<IHHIIHH', 16, 1, channels, sample_rate, sample_rate * channels * 3, channels * 3, 24))
        f.write(b'data' + struct.pack('<I', len(data)) + bytes(data))
    return path

def write_all(folder):
    os.makedirs(folder, exist_ok=True)
    made = {}
    made['a2'] = write_nam(folder + '/a2.nam', a2(seed=1, name='Script A2 one'))
    made['a2b'] = write_nam(folder + '/a2b.nam', a2(seed=2, name='Script A2 two', loudness=-14.0))
    for shape in A1_SHAPES:
        made['a1_' + shape] = write_nam(folder + '/a1_%s.nam' % shape, a1(shape, seed=3, name='Script A1 ' + shape))
    made['a1_44k'] = write_nam(folder + '/a1_44k.nam', a1('nano', seed=4, name='Script 44.1 kHz', sample_rate=44100))
    # for the engine's checks (Tests/amp_engine.py): one that says it was captured with its speaker, one far too heavy
    # to play live, one whose output is not numbers, and files that are not what their names say
    made['speaker'] = write_nam(folder + '/speaker.nam', a2(seed=5, name='Script with speaker', gear_type='amp_cab'))
    made['heavy'] = write_nam(folder + '/heavy.nam', a1('heavy', seed=6, name='Script heavy'))
    made['wild'] = write_nam(folder + '/wild.nam', a1('nano', seed=7, name='Script wild', spread=1.0e30))
    # a kind of amp sound whose processing touches the heap, and the same kind hidden inside a chain of two models
    made['convnet'] = write_nam(folder + '/convnet.nam', convnet(seed=8, name='Script ConvNet'))
    made['convnet_inside'] = write_nam(folder + '/convnet_inside.nam',
                                       sequential([a1('nano', seed=9), convnet(seed=10, channels=4, dilations=(1, 2, 4))], 'Script ConvNet inside'))
    for name in ('junk.nam', 'junk.wav', 'notes.txt'):
        with open(folder + '/' + name, 'w') as f: f.write('This is not an amp sound and not a cab.\n')
        made[name.replace('.', '_')] = folder + '/' + name
    made['cab'] = write_cab(folder + '/cab.wav', seed=1)
    made['cab2'] = write_cab(folder + '/cab2.wav', seed=2, samples=4096)
    made['cab_long'] = write_cab(folder + '/cab_long.wav', seed=3, samples=24000)
    return made

def write_kinds(folder):
    """one or more of every kind of amp sound NeuralAmpModelerCore reads, for Tests/amp_heap.py"""
    os.makedirs(folder, exist_ok=True)
    kinds = {
        'a2': a2(seed=1), 'a1_standard': a1('standard', seed=3), 'a1_nano': a1('nano', seed=3), 'a1_heavy': a1('heavy', seed=6),
        'lstm_1x16': lstm(seed=11), 'lstm_2x24': lstm(seed=12, layers=2, hidden=24), 'lstm_1x64': lstm(seed=13, hidden=64),
        'linear_32': linear(seed=14), 'linear_4096': linear(seed=15, taps=4096, bias=True), 'linear_20000': linear(seed=16, taps=20000),
        'chain_a1_a1': sequential([a1('nano', seed=17), a1('feather', seed=18)]),
        'chain_lstm_a2': sequential([lstm(seed=19, hidden=8), a2_submodel(random.Random(20), 3)]),
        'convnet': convnet(seed=8), 'convnet_plain': convnet(seed=21, channels=8, dilations=(1, 2, 4, 8)),
    }
    return {name: write_nam(folder + '/' + name + '.nam', model) for name, model in kinds.items()}

# Pedals (docs/nam-plan.md 5d): files for the checks of the amp's board, MADE HERE as everything above. No pedal was
# captured and nothing is downloaded; the owner has not given a real pedal file yet. A pedal's file is an ordinary
# .nam file (what makes it a pedal is where the player puts it), so these are the shapes above, said to be pedals.
def as_pedal(model, name, gear_type='pedal'):
    model = dict(model); meta = dict(model.get('metadata', {})); meta['name'] = name
    if gear_type is None: meta.pop('gear_type', None)
    else: meta['gear_type'] = gear_type
    model['metadata'] = meta
    return model

def one_tap(weight=1.0, bias=None, channels=1):
    """a "Linear" file of one weight: what comes out is what went in, times the weight (1: a pedal that changes
    nothing, to measure our own knobs around it; -1: one that turns the signal upside down, as many real pedals do),
    plus a constant if given (an offset, which the amp takes out). It says nothing about its loudness, so it is
    played as it is. channels 2: a stereo file, which the amp refuses."""
    config = {'receptive_field': 1, 'bias': bias is not None}
    if channels != 1: config['in_channels'] = config['out_channels'] = channels
    return { 'version': '0.5.4', 'architecture': 'Linear', 'config': config, 'weights': [weight] + ([bias] if bias is not None else []),
             'sample_rate': 48000, 'metadata': {} }

PEDAL_KINDS = ('a1', 'a2', 'lstm', 'linear', 'chain')   # (every kind that plays live, three files of each: a board holds three)

def write_pedals(folder):
    os.makedirs(folder, exist_ok=True)
    pedals = {
        'unity': as_pedal(one_tap(1.0), 'Script unity'), 'flip': as_pedal(one_tap(-1.0), 'Script flip'),
        'offset': as_pedal(one_tap(1.0, bias=0.2), 'Script offset'), 'stereo': as_pedal(one_tap(1.0, channels=2), 'Script stereo'),
        'drive_a': as_pedal(a1('nano', seed=31), 'Script drive one'), 'drive_b': as_pedal(a1('nano', seed=32), 'Script drive two'),
        'late': as_pedal(a1('nano', seed=33), 'Script late'), 'two_sizes': as_pedal(a2(seed=34), 'Script two sizes'),
        # one weight near the largest number a sample can be: what comes out is a number, and our own Tone and Level
        # after it make of it something that is not (docs/nam-plan.md 5d 15: the last look after the board)
        'huge': as_pedal(one_tap(3.0e38), 'Script huge'),
        'measured': as_pedal(a1('nano', seed=35), 'Script measured'),   # (added and deleted over and over, to see what it costs each time)
    }
    for n in (1, 2, 3):
        pedals['a1_%d' % n] = as_pedal(a1(('nano', 'feather', 'nano')[n - 1], seed=40 + n), 'Script A1 pedal %d' % n)
        pedals['a2_%d' % n] = as_pedal(a2(seed=50 + n), 'Script A2 pedal %d' % n)
        pedals['lstm_%d' % n] = as_pedal(lstm(seed=60 + n, hidden=(8, 12, 16)[n - 1]), 'Script LSTM pedal %d' % n)
        pedals['linear_%d' % n] = as_pedal(linear(seed=70 + n, taps=(32, 1024, 4096)[n - 1]), 'Script Linear pedal %d' % n)
        pedals['chain_%d' % n] = as_pedal(sequential([linear(seed=80 + n, taps=16), a1('nano', seed=90 + n)]), 'Script chain pedal %d' % n)
    return {name: write_nam(folder + '/' + name + '.nam', model) for name, model in pedals.items()}

if __name__ == '__main__':
    if len(sys.argv) != 2: sys.exit(__doc__ or 'python3 Tests/amp_models.py <folder>')
    for name, path in write_all(sys.argv[1]).items(): print(name, path, os.path.getsize(path))
    for name, path in write_pedals(sys.argv[1] + '/pedals').items(): print('pedal', name, path, os.path.getsize(path))
