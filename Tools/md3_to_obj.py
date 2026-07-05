"""MD3 (frame 0) -> OBJ converter, dependency-free.

Usage: python md3_to_obj.py <in.md3> <out.obj>
Emits one OBJ group per MD3 surface, with UVs and normals.
Also prints the shader (texture path) referenced by each surface.
Scale: 1 qu = 3.125 uu is baked into the OBJ (ArenaGame convention).
Axes: raw Quake coords; UE's OBJ Interchange import maps (x,y,z) ->
(x,-y,z) which is exactly the Quake->UE handedness mirror (verified
empirically with an axis probe on UE 5.8).
"""
import struct, sys, math

QU_TO_UU = 3.125

def read_md3(path):
    d = open(path, 'rb').read()
    ident, version = struct.unpack_from('<4si', d, 0)
    assert ident == b'IDP3', f'not an MD3: {path}'
    (name,) = struct.unpack_from('<64s', d, 8)
    flags, num_frames, num_tags, num_surfaces = struct.unpack_from('<4i', d, 72)
    ofs_frames, ofs_tags, ofs_surfaces, ofs_eof = struct.unpack_from('<4i', d, 92)
    surfaces = []
    off = ofs_surfaces
    for _ in range(num_surfaces):
        s_ident, s_name = struct.unpack_from('<4s64s', d, off)
        (s_flags, s_frames, s_shaders, s_verts, s_tris,
         o_tris, o_shaders, o_st, o_xyz, o_end) = struct.unpack_from('<10i', d, off + 68)
        shaders = []
        for i in range(s_shaders):
            (sh_name, sh_idx) = struct.unpack_from('<64si', d, off + o_shaders + i * 68)
            shaders.append(sh_name.split(b'\0')[0].decode('latin1'))
        tris = [struct.unpack_from('<3i', d, off + o_tris + i * 12) for i in range(s_tris)]
        st = [struct.unpack_from('<2f', d, off + o_st + i * 8) for i in range(s_verts)]
        verts, normals = [], []
        for i in range(s_verts):  # frame 0 only
            x, y, z, n = struct.unpack_from('<3hH', d, off + o_xyz + i * 8)
            verts.append((x / 64.0, y / 64.0, z / 64.0))
            lat = ((n >> 8) & 0xFF) * (2 * math.pi) / 255.0
            lng = (n & 0xFF) * (2 * math.pi) / 255.0
            normals.append((math.cos(lat) * math.sin(lng),
                            math.sin(lat) * math.sin(lng),
                            math.cos(lng)))
        surfaces.append({
            'name': s_name.split(b'\0')[0].decode('latin1'),
            'shaders': shaders, 'tris': tris, 'st': st,
            'verts': verts, 'normals': normals,
        })
        off += o_end
    return surfaces

def write_obj(surfaces, out_path):
    import os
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
