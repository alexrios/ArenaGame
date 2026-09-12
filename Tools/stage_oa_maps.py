"""Stage Q3 BSP maps for UE import: World.glb (UV0 diffuse + UV1 lightmap
atlas + COLOR_0 vertex light), Collision.glb (brush windings), Sky.glb,
Lightmap.tga (atlas), and a resolved-entities manifest.

Usage: python Tools/stage_oa_maps.py <mapname> [<mapname>...] | all
(mapname = bsp filename without extension, e.g. aggressor; "all" stages
every .bsp under Saved/OpenArena/assets/maps/)

Then run Tools/ImportOAMaps.py inside UnrealEditor-Cmd.
"""
import glob
import json
import math
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from q3bsp import read_bsp
from q3shader import (load_shader_scripts, classify_face, resolve_diffuse,
                       CONTENTS_SOLID, CONTENTS_PLAYERCLIP, CONTENTS_LAVA, CONTENTS_SLIME, CONTENTS_WATER)

QU_TO_UU = 3.125
ASSETS = os.path.join(HERE, '..', 'Saved', 'OpenArena', 'assets')
STAGING = os.path.join(HERE, '..', 'Saved', 'OpenArena', 'staging_maps')

CONTENTS_TRIGGER = 0x40000000

# Face render classification -> material bucket (liquid folds into
# translucent for rendering; hurt-volume placement uses brush contents
# directly, independent of this - see stage_map()'s brush pass).
RENDER_BUCKET = {
    'opaque': 'Opaque', 'masked': 'Masked', 'translucent': 'Translucent',
    'additive': 'Additive', 'liquid': 'Translucent', 'sky': 'Sky', 'excluded': None,
}


# ---------------------------------------------------------------- geometry --

def triangulate_meshface(face, verts, meshverts):
    """Face types 1 (polygon) and 3 (mesh): both already give triangles via
    meshverts, just with different shader-time semantics - identical here."""
    fverts = verts[face['first_vert']:face['first_vert'] + face['num_verts']]
    tris = []
    for i in range(0, face['num_meshverts'], 3):
        a, b, c = (meshverts[face['first_meshvert'] + i + k] for k in range(3))
        tris.append((a, b, c))
    return fverts, tris


def _bernstein_quadratic(t):
    return ((1.0 - t) ** 2, 2.0 * t * (1.0 - t), t ** 2)


def _eval_attr3x3(ctrl, bu, bv):
    n = len(ctrl[0][0])
    out = [0.0] * n
    for i in range(3):
        for j in range(3):
            w = bu[i] * bv[j]
            p = ctrl[i][j]
            for k in range(n):
                out[k] += w * p[k]
    return tuple(out)


def tessellate_patch(face, verts, level=4):
    """Face type 2: WxH control-point grid -> (W-1)/2 x (H-1)/2 biquadratic
    Bezier sub-patches, each tessellated to (level+1)^2 vertices. Adjacent
    sub-patches aren't welded (shared control points -> identical boundary
    curve sampling -> no visible cracks, matching Q3's own approach)."""
    w, h = face['patch_size']
    grid = verts[face['first_vert']:face['first_vert'] + w * h]
    num_px, num_py = (w - 1) // 2, (h - 1) // 2
    out_verts = []
    out_tris = []
    steps = level
    for py in range(num_py):
        for px in range(num_px):
            ctrl_pos = [[None] * 3 for _ in range(3)]
            ctrl_uv = [[None] * 3 for _ in range(3)]
            ctrl_lm = [[None] * 3 for _ in range(3)]
            ctrl_nrm = [[None] * 3 for _ in range(3)]
            ctrl_col = [[None] * 3 for _ in range(3)]
            for r in range(3):
                for c in range(3):
                    v = grid[(py * 2 + r) * w + (px * 2 + c)]
                    ctrl_pos[r][c] = v['pos']
                    ctrl_uv[r][c] = v['uv']
                    ctrl_lm[r][c] = v['lm_uv']
                    ctrl_nrm[r][c] = v['normal']
                    ctrl_col[r][c] = tuple(ch / 255.0 for ch in v['color'])
            base = len(out_verts)
            for iv in range(steps + 1):
                bv = _bernstein_quadratic(iv / steps)
                for iu in range(steps + 1):
                    bu = _bernstein_quadratic(iu / steps)
                    pos = _eval_attr3x3(ctrl_pos, bu, bv)
                    nrm = _eval_attr3x3(ctrl_nrm, bu, bv)
                    nlen = math.sqrt(sum(c * c for c in nrm)) or 1.0
                    col = _eval_attr3x3(ctrl_col, bu, bv)
                    out_verts.append({
                        'pos': pos, 'uv': _eval_attr3x3(ctrl_uv, bu, bv),
                        'lm_uv': _eval_attr3x3(ctrl_lm, bu, bv),
                        'normal': tuple(c / nlen for c in nrm),
                        'color': tuple(int(max(0.0, min(1.0, ch)) * 255.0) for ch in col),
                    })
            stride = steps + 1
            for r in range(steps):
                for c in range(steps):
                    i0 = base + r * stride + c
                    i1, i2, i3 = i0 + 1, i0 + stride, i0 + stride + 1
                    out_tris.append((i0, i2, i1))
                    out_tris.append((i1, i2, i3))
    return out_verts, out_tris


# --------------------------------------------------------------- collision --

def _dot(a, b):
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]


def _sub(a, b):
    return (a[0] - b[0], a[1] - b[1], a[2] - b[2])


def _cross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def _normalize(v):
    l = math.sqrt(_dot(v, v))
    return tuple(c / l for c in v) if l > 1e-8 else v


def _base_winding_for_plane(normal, dist, size=65536.0):
    nx, ny, nz = normal
    vup = (0.0, 0.0, 1.0) if abs(nz) < 0.9 else (1.0, 0.0, 0.0)
    right = _normalize(_cross(vup, normal))
    up = _normalize(_cross(normal, right))
    org = tuple(normal[i] * dist for i in range(3))
    r = tuple(c * size for c in right)
    u = tuple(c * size for c in up)
    # Order matters: this must be CCW when viewed from the side the plane's
    # outward normal points at (standard front-face convention), or every brush
    # face collision triangle comes out with an inverted face normal - harmless
    # for basic Chaos trimesh blocking, but it makes Recast misclassify floor
    # triangles' walkable-normal direction and silently swiss-cheese the navmesh
    # on imported maps (confirmed: oa_bases3 CTF bots stuck/never capture).
    return [
        tuple(org[i] - r[i] + u[i] for i in range(3)),
        tuple(org[i] - r[i] - u[i] for i in range(3)),
        tuple(org[i] + r[i] - u[i] for i in range(3)),
        tuple(org[i] + r[i] + u[i] for i in range(3)),
    ]


def _clip_winding(winding, normal, dist, epsilon=0.01):
    """Keeps the part of `winding` behind the plane (inside the brush, since
    brush plane normals point outward by convention)."""
    dists = [_dot(p, normal) - dist for p in winding]
    if all(d <= epsilon for d in dists):
        return winding
    if all(d >= -epsilon for d in dists):
        return None
    n = len(winding)
    new_points = []
    for i in range(n):
        p1, d1 = winding[i], dists[i]
        if d1 <= epsilon:
            new_points.append(p1)
        p2, d2 = winding[(i + 1) % n], dists[(i + 1) % n]
        if (d1 > epsilon) != (d2 > epsilon):
            t = d1 / (d1 - d2)
            new_points.append(tuple(p1[k] + t * (p2[k] - p1[k]) for k in range(3)))
    return new_points if len(new_points) >= 3 else None


def _winding_normal_matches_plane(winding, normal):
    """Sanity check: a correctly-wound face's vertices, taken in order, must
    have a triangle-fan normal that agrees with the plane's own outward
    normal - exactly the invariant an inverted-winding bug violates (shipped
    silently once: commit 9c57750, oa_bases3 CTF bots stuck/never capture)."""
    if len(winding) < 3:
        return True
    e1 = tuple(winding[1][i] - winding[0][i] for i in range(3))
    e2 = tuple(winding[2][i] - winding[0][i] for i in range(3))
    return _dot(_cross(e1, e2), normal) > 0.0


MIN_TRIANGLE_AREA_QU2 = 0.01  # quake units^2 - see _triangle_area callers below


def _triangle_area(a, b, c):
    """Area of triangle a,b,c via half the cross-product magnitude - used to
    drop near-zero-area slivers _clip_winding can produce (a brush plane
    nearly tangent to another), which are a source of NaN/garbage face
    normals for Chaos collision and Recast navmesh generation."""
    e1 = tuple(b[i] - a[i] for i in range(3))
    e2 = tuple(c[i] - a[i] for i in range(3))
    cx, cy, cz = _cross(e1, e2)
    return 0.5 * math.sqrt(cx * cx + cy * cy + cz * cz)


def brush_windings(brush, brushsides, planes):
    """One convex winding per brush side that survives clipping against
    every other side - the brush's exact solid collision hull. Returns
    (windings, mismatch_count): mismatch_count counts accepted windings whose
    vertex order disagrees with their plane's outward normal - should always
    be 0. A nonzero count means a future edit to _clip_winding/
    _base_winding_for_plane (or a partial revert) reintroduced the exact
    inverted-collision bug class fixed in 9c57750, and this catches it at
    staging time instead of only via a full bot-navigation playtest."""
    windings = []
    mismatches = 0
    side_range = range(brush['first_side'], brush['first_side'] + brush['num_sides'])
    side_planes = [planes[brushsides[s]['plane_num']] for s in side_range]
    for i, plane in enumerate(side_planes):
        w = _base_winding_for_plane(plane['normal'], plane['dist'])
        for j, other in enumerate(side_planes):
            if i == j or w is None:
                continue
            w = _clip_winding(w, other['normal'], other['dist'])
        if w:
            if not _winding_normal_matches_plane(w, plane['normal']):
                mismatches += 1
            windings.append(w)
    return windings, mismatches


# --------------------------------------------------------------------- TGA --

def write_tga(path, width, height, pixels_rgb):
    """Uncompressed 24-bit true-color TGA, top-down. pixels_rgb: flat list/
    bytes of (r,g,b) tuples, row-major, top row first."""
    header = struct.pack('<BBBHHBHHHHBB', 0, 0, 2, 0, 0, 0, 0, 0, width, height, 24, 0x20)
    with open(path, 'wb') as f:
        f.write(header)
        buf = bytearray(width * height * 3)
        for i, (r, g, b) in enumerate(pixels_rgb):
            buf[i * 3 + 0] = b
            buf[i * 3 + 1] = g
            buf[i * 3 + 2] = r
        f.write(bytes(buf))


# --------------------------------------------------------------------- GLB --

COMPONENT_FLOAT = 5126
COMPONENT_USHORT = 5123
COMPONENT_UBYTE_NORM = 5121
TARGET_ARRAY_BUFFER = 34962
TARGET_ELEMENT_ARRAY_BUFFER = 34963


class GlbBuilder:
    def __init__(self):
        self.bin = bytearray()
        self.accessors = []
        self.buffer_views = []

    def _pad(self):
        while len(self.bin) % 4 != 0:
            self.bin.append(0)

    def _add(self, packed_bytes, component_type, acc_type, count, target=None, minmax=None, normalized=False):
        self._pad()
        offset = len(self.bin)
        self.bin.extend(packed_bytes)
        bv = {'buffer': 0, 'byteOffset': offset, 'byteLength': len(packed_bytes)}
        if target is not None:
            bv['target'] = target
        bv_idx = len(self.buffer_views)
        self.buffer_views.append(bv)
        acc = {'bufferView': bv_idx, 'componentType': component_type, 'count': count, 'type': acc_type}
        if normalized:
            acc['normalized'] = True
        if minmax:
            acc['min'], acc['max'] = minmax
        idx = len(self.accessors)
        self.accessors.append(acc)
        return idx

    def add_vec3f(self, vecs, target=None, with_bounds=False):
        packed = b''.join(struct.pack('<3f', *v) for v in vecs)
        minmax = None
        if with_bounds and vecs:
            minmax = ([min(v[i] for v in vecs) for i in range(3)],
                      [max(v[i] for v in vecs) for i in range(3)])
        return self._add(packed, COMPONENT_FLOAT, 'VEC3', len(vecs), target, minmax)

    def add_vec2f(self, vecs, target=None):
        packed = b''.join(struct.pack('<2f', *v) for v in vecs)
        return self._add(packed, COMPONENT_FLOAT, 'VEC2', len(vecs), target)

    def add_color_ubyte(self, colors, target=None):
        packed = b''.join(struct.pack('<4B', *c) for c in colors)
        return self._add(packed, COMPONENT_UBYTE_NORM, 'VEC4', len(colors), target, normalized=True)

    def add_indices(self, tris):
        flat = [i for t in tris for i in t]
        use_uint32 = any(i > 0xFFFF for i in flat)
        if use_uint32:
            packed = b''.join(struct.pack('<I', i) for i in flat)
            return self._add(packed, 5125, 'SCALAR', len(flat), TARGET_ELEMENT_ARRAY_BUFFER)
        packed = b''.join(struct.pack('<H', i) for i in flat)
        return self._add(packed, COMPONENT_USHORT, 'SCALAR', len(flat), TARGET_ELEMENT_ARRAY_BUFFER)

    def write_glb(self, out_path, mesh_name, primitives, materials=None):
        gltf = {
            'asset': {'version': '2.0', 'generator': 'ArenaGame stage_oa_maps.py'},
            'scene': 0, 'scenes': [{'nodes': [0]}],
            'nodes': [{'name': mesh_name, 'mesh': 0}],
            'meshes': [{'name': mesh_name, 'primitives': primitives}],
            'accessors': self.accessors, 'bufferViews': self.buffer_views,
            'buffers': [{'byteLength': len(self.bin)}],
        }
        if materials:
            gltf['materials'] = materials
        json_bytes = json.dumps(gltf).encode('utf-8')
        while len(json_bytes) % 4 != 0:
            json_bytes += b' '
        bin_bytes = bytes(self.bin)
        while len(bin_bytes) % 4 != 0:
            bin_bytes += b'\x00'

        with open(out_path, 'wb') as f:
            total_len = 12 + 8 + len(json_bytes) + 8 + len(bin_bytes)
            f.write(struct.pack('<III', 0x46546C67, 2, total_len))
            f.write(struct.pack('<II', len(json_bytes), 0x4E4F534A))
            f.write(json_bytes)
            f.write(struct.pack('<II', len(bin_bytes), 0x004E4942))
            f.write(bin_bytes)


def quake_to_gltf_pos(v):
    """For World/Collision.glb MESH VERTICES only - these get converted to UE
    space by Interchange on import (axis convention verified by the M0 map
    probe), same rotation as character parts in md3_to_gltf.py. UNLIKE the
    skeletal-mesh character pipeline, Interchange's STATIC mesh import path
    treats glTF position units as meters and auto-scales by 100 into UE's
    centimeter units - confirmed empirically (B1 spike: imported mesh bounds
    came out exactly 100x the expected map bounds). Since QU_TO_UU already
    bakes the final desired UE-unit (cm) scale into these values, divide by
    100 here so Interchange's automatic x100 lands back on the correct scale."""
    x, y, z = v
    scale = QU_TO_UU / 100.0
    return (x * scale, z * scale, -y * scale)


def quake_to_gltf_dir(v):
    x, y, z = v
    return (x, z, -y)


def quake_to_ue_direct(v):
    """For entity origins and map bounds, which ImportOAMaps.py spawns
    directly as actors - bypassing Interchange entirely, so they need the
    SAME already-verified Quake->UE mirror every other OA asset uses
    (md3_lib.tag_to_ue: (x,-y,z) - UE's OBJ importer negates Y), not the
    glTF-specific rotation above."""
    x, y, z = v
    return (x * QU_TO_UU, -y * QU_TO_UU, z * QU_TO_UU)


# ------------------------------------------------------------------ staging --

def _gather_render_faces(bsp, model):
    """Yields (face, verts_list, tris_list) for renderable (non-billboard)
    faces of one BSP model (worldspawn or a brush-entity submodel)."""
    for i in range(model['first_face'], model['first_face'] + model['num_faces']):
        face = bsp['faces'][i]
        if face['type'] in (1, 3):
            fverts, tris = triangulate_meshface(face, bsp['verts'], bsp['meshverts'])
            yield face, fverts, tris
        elif face['type'] == 2:
            fverts, tris = tessellate_patch(face, bsp['verts'])
            yield face, fverts, tris
        # type 4 (billboard) skipped - decorative point sprites, not needed for a first pass.


def build_lightmap_atlas(bsp, out_path, gutter=2):
    lightmaps = bsp['lightmaps']
    n = len(lightmaps)
    if n == 0:
        # 4x4 white block only (every face uses lm_index<0 -> white block + vertex color).
        write_tga(out_path, 4, 4, [(255, 255, 255)] * 16)
        return {'cols': 0, 'rows': 0, 'cell': 128 + gutter * 2, 'atlas_w': 4, 'atlas_h': 4,
                'white_block': (0, 0, 4, 4)}

    cols = math.ceil(math.sqrt(n))
    rows = math.ceil(n / cols)
    cell = 128 + gutter * 2
    atlas_w = cols * cell
    atlas_h = rows * cell + cell  # extra row for the white block
    pixels = [(0, 0, 0)] * (atlas_w * atlas_h)

    def blit(px, py, w, h, getter):
        for y in range(h):
            for x in range(w):
                pixels[(py + y) * atlas_w + (px + x)] = getter(x, y)

    for idx, lm in enumerate(lightmaps):
        col, row = idx % cols, idx // cols
        px, py = col * cell, row * cell

        def sample(x, y, lm=lm):
            sx = max(0, min(127, x - gutter))
            sy = max(0, min(127, y - gutter))
            o = (sy * 128 + sx) * 3
            return (lm[o], lm[o + 1], lm[o + 2])

        blit(px, py, cell, cell, sample)

    white_y = rows * cell
    blit(0, white_y, cell, cell, lambda x, y: (255, 255, 255))

    write_tga(out_path, atlas_w, atlas_h, pixels)
    return {'cols': cols, 'rows': rows, 'cell': cell, 'gutter': gutter,
            'atlas_w': atlas_w, 'atlas_h': atlas_h, 'white_block': (0, white_y, cell, cell)}


def remap_lightmap_uv(face_lm_index, uv, atlas_info):
    """Q3 lightmap UVs are already in [0,1] within their own 128x128 lightmap;
    remap into this lightmap's cell in the atlas (Y flipped: glTF/UE V grows
    downward like the source lightmap, no flip needed - see M0 map probe)."""
    cell = atlas_info['cell']
    gutter = atlas_info.get('gutter', 0)
    if face_lm_index is None or face_lm_index < 0 or atlas_info['cols'] == 0:
        bx, by, bw, bh = atlas_info['white_block']
        # LIGHTMAP_NONE/BY_VERTEX UVs contain compiler sentinels, not normalized
        # coordinates (oa_bases3 liquids include U=866). Sample one white texel.
        return ((bx + bw * 0.5) / atlas_info['atlas_w'],
                (by + bh * 0.5) / atlas_info['atlas_h'])
    else:
        col = face_lm_index % atlas_info['cols']
        row = face_lm_index // atlas_info['cols']
        bx, by = col * cell, row * cell
        bw = bh = cell
        u, v = uv
    inner = cell - gutter * 2 if atlas_info['cols'] else bw
    px = bx + gutter + u * inner
    py = by + gutter + v * inner
    return (px / atlas_info['atlas_w'], py / atlas_info['atlas_h'])


def stage_map(map_name):
    bsp_path = os.path.join(ASSETS, 'maps', map_name + '.bsp')
    if not os.path.isfile(bsp_path):
        print(f'MISSING map: {map_name}.bsp')
        return None
    bsp = read_bsp(bsp_path)
    shader_table = load_shader_scripts(ASSETS)

    def find_file(base):
        base = base.replace('\\', '/').rsplit('.', 1)[0]
        for ext in ('.tga', '.jpg', '.png'):
            if os.path.isfile(os.path.join(ASSETS, base + ext)):
                return base + ext
        return None

    out_dir = os.path.join(STAGING, map_name)
    os.makedirs(out_dir, exist_ok=True)

    # ---- lightmap atlas ----
    atlas_info = build_lightmap_atlas(bsp, os.path.join(out_dir, 'Lightmap.tga'))

    # ---- world geometry, bucketed by (texture, render bucket) ----
    buckets = {}  # (tex_path_or_None, bucket_name) -> {'verts':[], 'tris':[]}
    worldmodel = bsp['models'][0]
    sky_present = False
    for face, fverts, tris in _gather_render_faces(bsp, worldmodel):
        tex = bsp['textures'][face['shader_num']]
        cls = classify_face(tex['name'], tex['contents'], tex['surface_flags'], shader_table)
        bucket = RENDER_BUCKET.get(cls)
        if bucket is None:
            continue
        if bucket == 'Sky':
            sky_present = True
            continue  # sky geometry doesn't need a real mesh - Sky.glb is a skybox cube, handled separately
        tex_path = resolve_diffuse(tex['name'], shader_table, find_file)
        key = (tex_path, bucket)
        b = buckets.setdefault(key, {'verts': [], 'tris': []})
        base = len(b['verts'])
        for v in fverts:
            b['verts'].append({
                'pos': quake_to_gltf_pos(v['pos']),
                'uv': v['uv'],
                'lm_uv': remap_lightmap_uv(face['lm_index'], v['lm_uv'], atlas_info),
                'normal': quake_to_gltf_dir(v['normal']),
                'color': v['color'],
            })
        for t in tris:
            b['tris'].append((base + t[0], base + t[2], base + t[1]))

    world_glb = GlbBuilder()
    primitives = []
    primitive_info = []  # parallel to `primitives`, in the same order - ImportOAMaps.py
    # zips this against the imported mesh's static_materials BY INDEX, since glTF
    # primitives with no 'material' index import as one slot per primitive in
    # order but with auto-generated names (nothing meaningful to string-match on).
    for (tex_path, bucket), data in buckets.items():
        if not data['verts']:
            continue
        positions = [v['pos'] for v in data['verts']]
        uvs = [v['uv'] for v in data['verts']]
        lm_uvs = [v['lm_uv'] for v in data['verts']]
        normals = [v['normal'] for v in data['verts']]
        colors = [v['color'] for v in data['verts']]
        pos_acc = world_glb.add_vec3f(positions, TARGET_ARRAY_BUFFER, with_bounds=True)
        nrm_acc = world_glb.add_vec3f(normals, TARGET_ARRAY_BUFFER)
        uv_acc = world_glb.add_vec2f(uvs, TARGET_ARRAY_BUFFER)
        lm_acc = world_glb.add_vec2f(lm_uvs, TARGET_ARRAY_BUFFER)
        col_acc = world_glb.add_color_ubyte(colors, TARGET_ARRAY_BUFFER)
        idx_acc = world_glb.add_indices(data['tris'])
        # A distinct (dummy) glTF material per primitive - without this,
        # Interchange sees every primitive as using the same implicit default
        # material and MERGES them all into a single mesh section, collapsing
        # 23 primitives with 23 different textures into one material slot.
        # The material's own content doesn't matter (ImportOAMaps.py replaces
        # it immediately after import); only its per-primitive distinctness
        # does - the index MUST be in the name too, not just bucket+texture,
        # since two different untextured ("notex") primitives would otherwise
        # generate identically-named materials, which Interchange deduplicates
        # by name at import time - re-merging exactly the sections this dummy
        # material was meant to keep separate (caught on oa_koth1/oa_koth2's
        # batch import: "primitive count mismatch (manifest=67 mesh=66)").
        material_idx = len(primitives)
        slot_name = f'{bucket}_{os.path.basename(tex_path) if tex_path else "notex"}_{material_idx}'
        primitives.append({
            'attributes': {'POSITION': pos_acc, 'NORMAL': nrm_acc, 'TEXCOORD_0': uv_acc,
                            'TEXCOORD_1': lm_acc, 'COLOR_0': col_acc},
            'indices': idx_acc,
            'material': material_idx,
            'extras': {'bucket': bucket, 'texture': tex_path, 'slotName': slot_name},
        })
        primitive_info.append({'bucket': bucket, 'texture': tex_path})
    if primitives:
        materials = [{'name': p['extras']['slotName']} for p in primitives]
        world_glb.write_glb(os.path.join(out_dir, 'World.glb'), f'SM_{map_name}_World', primitives, materials)

    # ---- collision from brush windings (SOLID|PLAYERCLIP, not TRIGGER) ----
    collision_verts, collision_tris = [], []
    hurt_brushes = []  # (contents, windings) for lava/slime -> per-brush HurtVolume (workstream B entity pass)
    # Scoped to the worldspawn model's own brush range, mirroring
    # _gather_render_faces(bsp, worldmodel) above - NOT the flat bsp['brushes']
    # array. CONTENTS_TRIGGER never actually appears on real content (verified
    # across all 72 staged maps: 0/3054 textures set it - "trigger-ness" is a
    # brush-ENTITY property, not a content flag), so without this scoping every
    # solid brush belonging to trigger_teleport/push/hurt/multiple and
    # func_door/button/plat/train submodels was baked into permanent static
    # collision - an invisible solid wall sitting on top of every teleporter,
    # jump pad, hazard trigger, and door on most of the map roster.
    worldspawn_brushes = range(worldmodel['first_brush'], worldmodel['first_brush'] + worldmodel['num_brushes'])
    winding_mismatches = 0
    for brush_idx in worldspawn_brushes:
        brush = bsp['brushes'][brush_idx]
        if brush['shader_num'] < 0:
            continue
        tex = bsp['textures'][brush['shader_num']]
        contents = tex['contents']
        if contents & CONTENTS_TRIGGER:
            continue
        windings = None
        if contents & (CONTENTS_SOLID | CONTENTS_PLAYERCLIP):
            windings, mismatches = brush_windings(brush, bsp['brushsides'], bsp['planes'])
            winding_mismatches += mismatches
            for w in windings:
                base = len(collision_verts)
                for p in w:
                    collision_verts.append(quake_to_gltf_pos(p))
                for i in range(1, len(w) - 1):
                    if _triangle_area(w[0], w[i], w[i + 1]) < MIN_TRIANGLE_AREA_QU2:
                        continue
                    collision_tris.append((base, base + i, base + i + 1))
        if contents & (CONTENTS_LAVA | CONTENTS_SLIME):
            if windings is None:
                windings, mismatches = brush_windings(brush, bsp['brushsides'], bsp['planes'])
                winding_mismatches += mismatches
            # Spawned directly as an ArenaHurtVolume actor (ImportOAMaps.py),
            # bypassing Interchange - needs the direct mirror, not the glTF one
            # (see quake_to_ue_direct docstring). Transform every corner then
            # take min/max, since negating Y can swap which raw corner is min/max.
            all_pts_ue = [quake_to_ue_direct(p) for w in windings for p in w]
            mins_ue = tuple(min(p[a] for p in all_pts_ue) for a in range(3))
            maxs_ue = tuple(max(p[a] for p in all_pts_ue) for a in range(3))
            hurt_brushes.append({
                'kind': 'lava' if contents & CONTENTS_LAVA else 'slime',
                'mins_ue': mins_ue, 'maxs_ue': maxs_ue,
            })

    if collision_tris:
        coll_glb = GlbBuilder()
        pos_acc = coll_glb.add_vec3f(collision_verts, TARGET_ARRAY_BUFFER, with_bounds=True)
        idx_acc = coll_glb.add_indices(collision_tris)
        coll_glb.write_glb(os.path.join(out_dir, 'Collision.glb'), f'SM_{map_name}_Collision',
                            [{'attributes': {'POSITION': pos_acc}, 'indices': idx_acc}])

    # ---- resolved entities (UE space; yaw_ue = -yaw_q3, verified by M0 map probe) ----
    resolved_entities = []
    for e in bsp['entities']:
        entry = dict(e)
        if 'origin' in e:
            ox, oy, oz = (float(c) for c in e['origin'].split())
            entry['location_ue'] = quake_to_ue_direct((ox, oy, oz))
        elif 'model' in e and e['model'].startswith('*'):
            # Brush entities (trigger_teleport, trigger_hurt, etc.) have no
            # `origin` key - their volume IS one of the BSP's submodels
            # (model[0] is worldspawn, so "*N" indexes bsp['models'][N]).
            # Resolve center + half-extent from the submodel's own mins/maxs,
            # same corner-transform-then-minmax approach as the map bounds
            # above (negating Y can swap which raw corner is min/max).
            submodel = bsp['models'][int(e['model'][1:])]
            smins, smaxs = submodel['mins'], submodel['maxs']
            scorners_ue = [quake_to_ue_direct((x, y, z))
                            for x in (smins[0], smaxs[0]) for y in (smins[1], smaxs[1]) for z in (smins[2], smaxs[2])]
            brush_mins_ue = tuple(min(c[a] for c in scorners_ue) for a in range(3))
            brush_maxs_ue = tuple(max(c[a] for c in scorners_ue) for a in range(3))
            entry['location_ue'] = tuple((brush_mins_ue[a] + brush_maxs_ue[a]) / 2.0 for a in range(3))
            entry['brush_extent_ue'] = tuple((brush_maxs_ue[a] - brush_mins_ue[a]) / 2.0 for a in range(3))
        if 'angle' in e:
            entry['yaw_ue'] = -float(e['angle'])
        resolved_entities.append(entry)

    # ---- overall map bounds (final UE space) for the workstream-B boundary safety net ----
    wmins, wmaxs = worldmodel['mins'], worldmodel['maxs']
    corners_ue = [quake_to_ue_direct((x, y, z))
                  for x in (wmins[0], wmaxs[0]) for y in (wmins[1], wmaxs[1]) for z in (wmins[2], wmaxs[2])]
    bounds_ue_min = tuple(min(c[a] for c in corners_ue) for a in range(3))
    bounds_ue_max = tuple(max(c[a] for c in corners_ue) for a in range(3))

    manifest = {
        'map': map_name,
        'has_world': bool(primitives), 'has_collision': bool(collision_tris), 'has_sky': sky_present,
        'bounds_ue_min': bounds_ue_min, 'bounds_ue_max': bounds_ue_max,
        'entities': resolved_entities,
        'hurt_brushes': hurt_brushes,
        'primitives': primitive_info,
        'winding_mismatches': winding_mismatches,
        'world_glb': os.path.abspath(os.path.join(out_dir, 'World.glb')) if primitives else None,
        'collision_glb': os.path.abspath(os.path.join(out_dir, 'Collision.glb')) if collision_tris else None,
        'lightmap_tga': os.path.abspath(os.path.join(out_dir, 'Lightmap.tga')),
    }
    print(f'{map_name}: {len(primitives)} world primitives, {len(collision_tris)} collision tris, '
          f'{len(resolved_entities)} entities, {len(hurt_brushes)} lava/slime brushes, sky={sky_present}')
    if winding_mismatches:
        print(f'{map_name}: WINDING SANITY FAIL - {winding_mismatches} collision winding(s) disagree '
              f'with their plane normal (inverted-collision bug class, see commit 9c57750) - '
              f'navmesh/collision on this map is likely corrupted', file=sys.stderr)
    return manifest


def main():
    if len(sys.argv) < 2:
        print('usage: python stage_oa_maps.py <mapname> [<mapname>...] | all', file=sys.stderr)
        sys.exit(1)
    if sys.argv[1:] == ['all']:
        map_names = sorted(os.path.splitext(os.path.basename(p))[0]
                            for p in glob.glob(os.path.join(ASSETS, 'maps', '*.bsp')))
    else:
        map_names = sys.argv[1:]
    os.makedirs(STAGING, exist_ok=True)
    manifest = {'maps': {}}
    failed = []
    for map_name in map_names:
        try:
            entry = stage_map(map_name)
        except Exception as ex:
            # A batch of ~70 varied third-party maps WILL include outliers
            # (unusual brush/patch data, missing textures) - one map's bug
            # must not blow up the whole batch. Logged, not silently skipped.
            print(f'FAILED staging {map_name}: {ex}', file=sys.stderr)
            failed.append(map_name)
            continue
        if entry:
            manifest['maps'][map_name] = entry
    with open(os.path.join(STAGING, 'manifest_maps.json'), 'w') as f:
        json.dump(manifest, f, indent=1)
    print(f'\nStaged {len(manifest["maps"])}/{len(map_names)} map(s) -> {os.path.abspath(STAGING)}')
    if failed:
        print(f'FAILED ({len(failed)}): {", ".join(failed)}')
    winding_bad = [m for m, e in manifest['maps'].items() if e.get('winding_mismatches')]
    if winding_bad:
        print(f'WINDING SANITY FAIL ({len(winding_bad)}): {", ".join(winding_bad)} - '
              f'see per-map warnings above, do not trust these maps\' navmesh/collision until fixed')


if __name__ == '__main__':
    main()
