#!/usr/bin/env python3
"""Builds a model pack for liveroom-media (docs/stem-split-plan.md appendix A 4.3; Source/Media/Pack.cpp) from the
converted weights of the stem-split trial: the four .safetensors files that the trial's scripts/mlx_convert.py wrote
(kim, karaoke, sw, drumsep). A developer's tool: it is run by hand, it downloads nothing, and neither it nor Live Room
passes weights on. The pack goes into a data folder (<data>/Models/<pack id>/), never into the repository or the app.

    python3 tools/stem-models/make_pack.py --from <trial>/out/mlx --to <data>/Models/personal-1
        [--karaoke-input song|vocals]   what the lead-vocal model is given (default vocals: on a real song, R U Mine,
                                        feeding it the whole song left the guitar in Backing vocals, about -38 dB
                                        between phrases against -60 to -77 dB fed the vocals; owner, 2026-12-22)
        [--link]                        link the weights instead of copying them (2.3 GB), for a pack on the same disk
        [--sums <trial>/SHA256SUMS.txt] also note the SHA-256 of each download the weights were converted from
        [--id personal-1] [--version 1]

pack.json says, for every file: its size and SHA-256 (the helper checks both before it loads the file), what it is,
where it came from and its licence as its author states it (section 8 of the plan); and the chain: which file runs
at which stage, on how long a chunk. Python 3 with nothing installed.
"""
import argparse, hashlib, json, os, shutil, struct, sys

# stage, file, what it is, where from, licence (the plan's section 8), the trial's download it was converted from, chunk
MODELS = [
    ('vocals', 'kim.safetensors', 'Kim Mel-Band RoFormer (vocals)', 'huggingface.co/KimberleyJSN/melbandroformer',
     'MIT', 'kim/MelBandRoformer.ckpt', 352800),
    ('lead', 'karaoke.safetensors', 'becruily + frazer BS-RoFormer karaoke', 'huggingface.co/becruily/bs-roformer-karaoke',
     'Non-commercial (the author\'s word)', 'karaoke/model.ckpt', 352800),
    ('parts', 'sw.safetensors', 'BS-RoFormer SW, 6 parts', 'huggingface.co/elicwhite/bs-roformer-sw-6stem-onnx',
     'Unclear (tagged MIT by the converter; no grant from the original author)', 'sw/bs_roformer_sw_6stem_fp32.onnx', 176400),
    ('kit', 'drumsep.safetensors', 'MDX23C DrumSep, 6 parts', 'huggingface.co/noblebarkrr/mvsepless_resources (a mirror; the original is gone)',
     'Unclear', 'drumsep/model.ckpt', 0),   # (0: the chunk the file itself names)
]
NEEDS = {'vocals': ['vocals'], 'lead': ['lead'], 'parts': ['drums', 'bass'], 'kit': ['kick', 'snare']}

def facts_of(path):
    """What mlx_convert.py wrote into the file's heading: the model's kind and sizes."""
    with open(path, 'rb') as f:
        (length,) = struct.unpack('<Q', f.read(8))
        if length > 100 << 20: sys.exit('%s is not a safetensors file' % path)
        heading = json.loads(f.read(length))
    meta = heading.get('__metadata__') or {}
    if 'facts' not in meta: sys.exit('%s has no "facts" in its heading: it was not written by the trial\'s mlx_convert.py' % path)
    return json.loads(meta['facts'])

def sha256(path):
    h = hashlib.sha256()
    with open(path, 'rb') as f:
        for block in iter(lambda: f.read(1 << 22), b''): h.update(block)
    return h.hexdigest()

def main():
    ap = argparse.ArgumentParser(description='Build a liveroom-media model pack from the trial\'s converted weights.')
    ap.add_argument('--from', dest='source', required=True, help='the folder that holds kim, karaoke, sw and drumsep .safetensors')
    ap.add_argument('--to', required=True, help='the pack folder to make: <data>/Models/<pack id>')
    ap.add_argument('--karaoke-input', choices=['song', 'vocals'], default='vocals')
    ap.add_argument('--link', action='store_true')
    ap.add_argument('--sums')
    ap.add_argument('--id', default='personal-1')
    ap.add_argument('--version', default='1')
    ap.add_argument('--name', default='Best quality (personal use)')
    args = ap.parse_args()
    here = os.path.dirname(os.path.abspath(__file__))
    repo = os.path.dirname(os.path.dirname(here))
    to = os.path.abspath(args.to)
    if to == repo or to.startswith(repo + os.sep): sys.exit('The pack may not be made inside the repository: weights never go there.')
    sums = {}
    if args.sums:
        for line in open(args.sums):
            parts = line.split()
            if len(parts) == 2: sums[parts[1]] = parts[0]
    os.makedirs(to, exist_ok=True)
    files, stages = [], []
    for stage, name, what, source, licence, download, chunk in MODELS:
        path = os.path.join(args.source, name)
        if not os.path.exists(path): sys.exit('%s is not in %s' % (name, args.source))
        facts = facts_of(path)
        missing = [s for s in NEEDS[stage] if s not in facts.get('stems', [])]
        if missing: sys.exit('%s gives %s: the %s stage needs %s' % (name, facts.get('stems'), stage, ', '.join(missing)))
        target = os.path.join(to, name)
        if os.path.lexists(target): os.remove(target)
        if args.link: os.symlink(os.path.abspath(path), target)
        else: shutil.copyfile(path, target)
        print('%-22s %s' % (name, 'reading its SHA-256 ...'), flush=True)
        entry = {'file': name, 'size': os.path.getsize(path), 'sha256': sha256(path), 'name': what, 'source': source, 'licence': licence,
                 'gives': facts.get('stems')}
        if download in sums: entry['convertedFrom'] = {'file': os.path.basename(download), 'sha256': sums[download]}
        files.append(entry)
        stages.append({'stage': stage, 'file': name, 'chunk': chunk or facts['chunk'], 'fft': facts['n_fft'], 'hop': facts['hop'],
                       'bandBatch': 16, 'cacheMB': 256, 'sleepMs': 0})
    pack = {'pack': 1, 'id': args.id, 'name': args.name, 'version': args.version, 'engine': 'mlx', 'rate': 44100, 'overlap': 0.25,
            'karaokeInput': args.karaoke_input, 'files': files, 'stages': stages}
    with open(os.path.join(to, 'pack.json'), 'w') as f: json.dump(pack, f, indent=1); f.write('\n')
    total = sum(e['size'] for e in files)
    print('%s: %d files, %.2f GB, the lead-vocal model hears the %s' % (os.path.join(to, 'pack.json'), len(files), total / 1e9, args.karaoke_input))
    for e in files: print('  %-22s %6.0f MB  %s' % (e['file'], e['size'] / 1e6, e['licence']))

if __name__ == '__main__':
    main()
