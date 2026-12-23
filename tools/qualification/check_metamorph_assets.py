"""Compare a local native C3V1/CP01 export with the accepted I-tier baseline.
Run from anywhere in this checkout: python tools/qualification/check_metamorph_assets.py.
No save files, capture devices, Blender/OpenGL context, or non-stdlib packages needed.
This validates the file contract. It does not replace viewing the native gallery.
"""
import argparse
import hashlib
import math
from pathlib import Path
import struct
import subprocess

ROOT = Path(__file__).resolve().parents[2]


def decode(buf):
    if buf[:4] != b'C3V1':
        raise ValueError("missing native triangle header")
    i = 4
    figures = []
    for model in range(40):
        start = i
        ident, channels = struct.unpack_from('<II', buf, i)
        i += 8
        assert ident == model and 1 <= channels <= 10
        joints = set()
        for _ in range(channels):
            j, nv, nf, _, *pivot = struct.unpack_from('<4I3f', buf, i)
            i += 28
            assert j not in joints and all(map(math.isfinite, pivot))
            assert 0 < nv <= 4096 and 0 < nf <= 8192
            joints.add(j)
            for xyz in struct.iter_unpack('<3f', buf[i:i+12*nv]):
                assert all(map(math.isfinite, xyz))
            i += 12*nv
            for a, b, c, _, _ in struct.iter_unpack('<4HI', buf[i:i+12*nf]):
                assert max(a,b,c) < nv
            i += 12*nf
        figures.append((buf[start:i], joints))
    assert i == len(buf)
    return figures


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--baseline', default='a6606fc7')
    args = ap.parse_args()
    def base(file):
        return subprocess.check_output(['git','show',args.baseline+':'+file], cwd=ROOT)
    before = decode(base('res/depth.c3v'))
    resource = (ROOT/'res/depth.c3v').read_bytes()
    after = decode(resource)
    for i, ((old, old_joints), (new, new_joints)) in enumerate(zip(before, after)):
        assert old_joints == new_joints, (i, 'joint id set')
        assert (old == new) == (i < 10), (i, 'unexpected geometry change')
    prev = base('res/dossier.c3p')
    plate = (ROOT/'res/dossier.c3p').read_bytes()
    length = 128*128+256*3
    assert plate[:4] == prev[:4] == b'CP01'
    assert len(plate) == len(prev) == 4+40*length
    for i in range(40):
        s = slice(4+i*length, 4+(i+1)*length)
        assert (prev[s] == plate[s]) == (i < 10), (i, 'unexpected codex change')
    print('PASS 10 unchanged base meshes and plates; 30 revised meshes and plates; '
          '40 stable animation-channel sets. C3V SHA-256', hashlib.sha256(resource).hexdigest())


if __name__ == '__main__':
    main()
