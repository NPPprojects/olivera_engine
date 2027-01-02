#!/usr/bin/env python3
"""Puts the two hands of the Journey page into one file, which only that page loads.

  tools/pack_hands.py ~/Software/website/src/engine/hands.js

The models are shortened to 4 decimals and gzipped, the textures become JPGs (needs ffmpeg), each in strips of 256 rows from
the top down: unpacking a whole one takes longer than a frame. The page unpacks all of it into the engine's file system, where the scene
looks for the models and then for name.0.jpg, name.1.jpg and so on."""
import base64, gzip, pathlib, re, struct, subprocess, sys, tempfile

root = pathlib.Path(__file__).resolve().parent.parent / 'resources'
out = pathlib.Path(sys.argv[1]).expanduser()
files = {}
for path in sorted((root / 'objects/Site').glob('duneMagus.obj')) + sorted((root / 'objects/Site').glob('duneSmith.obj')) + [root / 'objects/Site/duneHands.txt']:
    text = re.sub(r'(-?\d+\.\d{4})\d+', r'\1', path.read_text())
    files[f'/resources/objects/Site/{path.name}'] = gzip.compress(text.encode(), 9, mtime=0)
with tempfile.TemporaryDirectory() as folder:
    for path in sorted((root / 'textures/Site').glob('dune*.png')):
        height = struct.unpack('>I', path.read_bytes()[20:24])[0]
        assert height % 256 == 0, f'{path.name} is {height} high, and only whole strips of 256 rows get packed'
        for number in range(height // 256):
            jpg = pathlib.Path(folder) / f'{path.stem}.{number}.jpg'
            subprocess.run(['ffmpeg', '-y', '-loglevel', 'error', '-i', path, '-vf', f'crop=iw:256:0:{number * 256}', '-pix_fmt', 'yuvj444p', '-q:v', '4' if 'Normal' in path.name else '5', jpg], check=True)
            files[f'/resources/textures/Site/{jpg.name}'] = jpg.read_bytes()
lines = [f'  {name!r}: {base64.b64encode(data).decode()!r},' for name, data in files.items()]
out.write_text('// The two hands of the Journey page. Written by tools/pack_hands.py in the engine\'s repo. Models are gzipped, textures are JPGs.\nconst HANDS = {\n' + '\n'.join(lines) + '\n};\n')
for name, data in files.items():
    print(f'{len(data) / 1024:8.0f} kB  {name}')
print(f'{out.stat().st_size / 1e6:.1f} MB  {out}')
