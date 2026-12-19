#!/usr/bin/env python3
"""Builds a single-page browser preview that runs the real src/c/face.c (compiled to WebAssembly, then to JS).
Needs clang with the wasm32 target, wasm2js (binaryen) and Pillow.
  python3 tools/preview/build.py --pictures DIR_OF_260x260_PNGS --out preview.html
The pictures are only used for the greyscale backdrop experiment; the coloured window comes from resources/data."""
import argparse, base64, glob, io, json, os, re, subprocess, tempfile
from PIL import Image, ImageOps
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.join(HERE, '..', '..')
ap = argparse.ArgumentParser(); ap.add_argument('--pictures', required=True); ap.add_argument('--out', required=True)
args = ap.parse_args()
tmp = tempfile.mkdtemp()
subprocess.check_call(['clang', '--target=wasm32', '-O2', '-ffreestanding', '-fno-builtin', '-nostdlib', '-I' + HERE,
    '-I' + os.path.join(ROOT, 'src', 'c'), '-Wl,--no-entry', '-Wl,--export=render', '-Wl,--export=art_ptr', '-Wl,--export-memory',
    '-Wl,--allow-undefined', os.path.join(HERE, 'web.c'), os.path.join(ROOT, 'src', 'c', 'face.c'), '-o', tmp + '/f.wasm'])
subprocess.check_call(['wasm2js', '-O2', tmp + '/f.wasm', '-o', tmp + '/f.js'])
code = re.sub(r'^import .*\n', '', open(tmp + '/f.js').read(), flags=re.M).replace('export var ', 'var ')
files = sorted(glob.glob(os.path.join(args.pictures, '[0-9][0-9]_*.png')))
names = [os.path.basename(f)[3:-4].replace('_', ' ') for f in files]
art = [base64.b64encode(open(os.path.join(ROOT, 'resources', 'data', 'art%02d.bin' % i), 'rb').read()).decode() for i in range(len(files))]
def grey(path):   # the whole picture as 32 grey levels: only brightness is needed for the backdrop
    b = io.BytesIO(); ImageOps.grayscale(Image.open(path).convert('RGB')).point(lambda v: v // 8 * 8).save(b, 'PNG', optimize=True)
    return 'data:image/png;base64,' + base64.b64encode(b.getvalue()).decode()
greys = [grey(f) for f in files]
page = open(os.path.join(HERE, 'page.html')).read()
page = page.replace('/*CODE*/', code).replace('/*ART*/', json.dumps(art)).replace('/*GREY*/', json.dumps(greys)).replace('/*NAMES*/', json.dumps(names))
open(args.out, 'w').write(page)
print('%d pictures, %.1f MB' % (len(files), len(page) / 1e6))
