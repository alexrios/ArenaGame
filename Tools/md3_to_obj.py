"""MD3 (frame 0) -> OBJ converter, dependency-free.

Usage: python md3_to_obj.py <in.md3> <out.obj>
Emits one OBJ group per MD3 surface, with UVs and normals.
Also prints the shader (texture path) referenced by each surface.
Scale: 1 qu = 3.125 uu is baked into the OBJ (ArenaGame convention).
Axes: raw Quake coords; UE's OBJ Interchange import maps (x,y,z) ->
(x,-y,z) which is exactly the Quake->UE handedness mirror (verified
empirically with an axis probe on UE 5.8).

Parsing lives in md3_lib.py (full multi-frame/tag/animation.cfg/.skin
parser, shared with the character and map staging scripts); this module
keeps its original frame-0-only OBJ writer interface.
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from md3_lib import QU_TO_UU, read_md3_frame0 as read_md3


def write_obj(surfaces, out_path):
    mtl_path = out_path.rsplit('.', 1)[0] + '.mtl'
    with open(mtl_path, 'w') as f:
        for s in surfaces:
            f.write(f'newmtl {s["name"]}\nKd 0.8 0.8 0.8\n')
    with open(out_path, 'w') as f:
        f.write('# converted from MD3 (frame 0)\n')
        f.write(f'mtllib {os.path.basename(mtl_path)}\n')
        base = 1
        for s in surfaces:
            f.write(f'g {s["name"]}\nusemtl {s["name"]}\n')
            for v in s['verts']:
                f.write(f'v {v[0]*QU_TO_UU:.4f} {v[1]*QU_TO_UU:.4f} {v[2]*QU_TO_UU:.4f}\n')
            for uv in s['st']:
                f.write(f'vt {uv[0]:.6f} {1.0 - uv[1]:.6f}\n')
            for n in s['normals']:
                f.write(f'vn {n[0]:.4f} {n[1]:.4f} {n[2]:.4f}\n')
            for t in s['tris']:
                a, b, c = (t[0] + base, t[1] + base, t[2] + base)
                # MD3 winding is CW in a right-handed Z-up system; keep order,
                # OBJ import handedness handled in UE import settings.
                f.write(f'f {a}/{a}/{a} {c}/{c}/{c} {b}/{b}/{b}\n')
            base += len(s['verts'])

if __name__ == '__main__':
    src, dst = sys.argv[1], sys.argv[2]
    surfs = read_md3(src)
    write_obj(surfs, dst)
    for s in surfs:
        print(f'{s["name"]}: {len(s["verts"])} verts, {len(s["tris"])} tris, shaders={s["shaders"]}')
