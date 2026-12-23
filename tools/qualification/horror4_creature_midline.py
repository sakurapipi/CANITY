"""Check bind-space structural landmarks, not runtime gait or subjective horror."""
import math
from pathlib import Path
import struct
import sys
from check_metamorph_assets import decode

def axis_report(buf):
    figures = decode(buf)
    counts = []
    lateral_head = []
    shoulder_grade = []
    for model, (figure, joints) in enumerate(figures):
        channels = {}
        i = 8
        faces = 0
        for _ in joints:
            channel, nv, nf, _, *p = struct.unpack_from('<4I3f', figure, i)
            i += 28 + 12*(nv + nf)
            channels[channel] = p
            faces += nf
        if model % 10 < 7 and model >= 10:
            head, root = channels[1], channels[0]
            left, right = channels[6], channels[7]
            lateral_head.append(abs(head[1]-root[1]))
            shoulder_grade.append(abs(math.degrees(math.atan2(left[2]-right[2],abs(left[1]-right[1])))))
        counts.append(faces)
    return max(lateral_head), max(shoulder_grade), sum(counts), sum(counts[10:])

if __name__ == '__main__':
    project=Path(__file__).resolve().parents[2]
    if len(sys.argv)==2:
        import subprocess
        buf=subprocess.check_output(['git','show',sys.argv[1]+':res/depth.c3v'],cwd=project)
    else:
        buf=(project/'res'/'depth.c3v').read_bytes()
    side, roll, tri, advanced = axis_report(buf)
    print('max advanced humanoid head-joint shift: %.4f units; shoulder roll: %.2f deg; total %d triangles (%d II-IV)' % (side,roll,tri,advanced))
    if len(sys.argv)==1:
        assert side < .0001 and roll < .01, 'structural midline must stay straight in bind pose'
