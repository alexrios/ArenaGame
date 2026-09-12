"""Dependency-free MD3 / animation.cfg / .skin parsing, shared by every OA
staging script. Full parse: all frames (not just frame 0), per-frame tags,
animation.cfg (with the Q3 legs frame-offset quirk), .skin surface->texture
tables.

Scale: 1 qu = 3.125 uu (ArenaGame convention) is applied by callers, not here -
this module returns raw Quake units so tag math (which composes rotations)
stays exact; multiply by QU_TO_UU only when emitting final vertex/origin data.

Axes: raw Quake coordinates throughout (X forward, Y left, Z up). Callers pick
the axis convention for their output format (OBJ: UE's importer mirrors Y;
glTF: RH Y-up, handled by md3_to_gltf.py).
"""
import math
import os
import struct

QU_TO_UU = 3.125

# Q3's 25 named animations, in the fixed order animation.cfg rows appear.
ANIM_NAMES = [
    'BOTH_DEATH1', 'BOTH_DEAD1', 'BOTH_DEATH2', 'BOTH_DEAD2', 'BOTH_DEATH3', 'BOTH_DEAD3',
    'TORSO_GESTURE', 'TORSO_ATTACK', 'TORSO_ATTACK2', 'TORSO_DROP', 'TORSO_RAISE',
    'TORSO_STAND', 'TORSO_STAND2',
    'LEGS_WALKCR', 'LEGS_WALK', 'LEGS_RUN', 'LEGS_BACK', 'LEGS_SWIM',
    'LEGS_JUMP', 'LEGS_LAND', 'LEGS_JUMPB', 'LEGS_LANDB', 'LEGS_IDLE', 'LEGS_IDLECR', 'LEGS_TURN',
]
LEGS_NAMES = [n for n in ANIM_NAMES if n.startswith('LEGS_')]


def _decode_normal(n):
    lat = ((n >> 8) & 0xFF) * (2 * math.pi) / 255.0
    lng = (n & 0xFF) * (2 * math.pi) / 255.0
    return (math.cos(lat) * math.sin(lng),
            math.sin(lat) * math.sin(lng),
            math.cos(lng))


def read_md3(path):
    """Full MD3 parse: every frame's verts+normals, every frame's tags.

    Returns {'name', 'num_frames', 'num_tags', 'frame_names', 'tags_by_frame'
    (list[frame] of dict tagName -> {'origin':(x,y,z) qu, 'axis':3x3 rows}),
    'surfaces': [{'name','shaders','tris','st','frame_verts' (list[frame] of
    list[(x,y,z)] qu), 'frame_normals' (list[frame] of list[(x,y,z)])}]}.
    """
    d = open(path, 'rb').read()
    ident, version = struct.unpack_from('<4si', d, 0)
    assert ident == b'IDP3', f'not an MD3: {path}'
    (name,) = struct.unpack_from('<64s', d, 8)
    flags, num_frames, num_tags, num_surfaces, num_skins = struct.unpack_from('<5i', d, 72)
    ofs_frames, ofs_tags, ofs_surfaces, ofs_eof = struct.unpack_from('<4i', d, 92)

    frame_names = []
    off = ofs_frames
    for _ in range(num_frames):
        (fname,) = struct.unpack_from('<16s', d, off + 40)
        frame_names.append(fname.split(b'\0')[0].decode('latin1'))
        off += 56  # 3f min + 3f max + 3f origin + f radius + 16s name

    tags_by_frame = []
    off = ofs_tags
    for _f in range(num_frames):
        frame_tags = {}
        for _t in range(num_tags):
            (tname,) = struct.unpack_from('<64s', d, off)
            ox, oy, oz = struct.unpack_from('<3f', d, off + 64)
            ax = struct.unpack_from('<9f', d, off + 76)
            frame_tags[tname.split(b'\0')[0].decode('latin1')] = {
                'origin': (ox, oy, oz),
                'axis': ((ax[0], ax[1], ax[2]), (ax[3], ax[4], ax[5]), (ax[6], ax[7], ax[8])),
            }
            off += 112  # 64s name + 3f origin + 9f axis
        tags_by_frame.append(frame_tags)

    surfaces = []
    off = ofs_surfaces
    for _ in range(num_surfaces):
        s_ident, s_name = struct.unpack_from('<4s64s', d, off)
        (s_flags, s_frames, s_shaders, s_verts, s_tris,
         o_tris, o_shaders, o_st, o_xyz, o_end) = struct.unpack_from('<10i', d, off + 68)
        shaders = []
        for i in range(s_shaders):
            sh_name, _sh_idx = struct.unpack_from('<64si', d, off + o_shaders + i * 68)
            shaders.append(sh_name.split(b'\0')[0].decode('latin1'))
        tris = [struct.unpack_from('<3i', d, off + o_tris + i * 12) for i in range(s_tris)]
        st = [struct.unpack_from('<2f', d, off + o_st + i * 8) for i in range(s_verts)]

        frame_verts, frame_normals = [], []
        for f in range(s_frames):
            base = off + o_xyz + f * s_verts * 8
            verts, normals = [], []
            for i in range(s_verts):
                x, y, z, n = struct.unpack_from('<3hH', d, base + i * 8)
                verts.append((x / 64.0, y / 64.0, z / 64.0))
                normals.append(_decode_normal(n))
            frame_verts.append(verts)
            frame_normals.append(normals)

        surfaces.append({
            'name': s_name.split(b'\0')[0].decode('latin1'),
            'shaders': shaders, 'tris': tris, 'st': st,
            'frame_verts': frame_verts, 'frame_normals': frame_normals,
            'num_frames': s_frames,
        })
        off += o_end

    return {
        'name': name.split(b'\0')[0].decode('latin1'),
        'num_frames': num_frames, 'num_tags': num_tags,
        'frame_names': frame_names, 'tags_by_frame': tags_by_frame,
        'surfaces': surfaces,
    }


def read_md3_frame0(path):
    """Back-compat shim for md3_to_obj.py: frame-0-only surface list in the
    original (pre-refactor) shape [{'name','shaders','tris','st','verts','normals'}].
    """
    full = read_md3(path)
    out = []
    for s in full['surfaces']:
        out.append({
            'name': s['name'], 'shaders': s['shaders'], 'tris': s['tris'], 'st': s['st'],
            'verts': s['frame_verts'][0], 'normals': s['frame_normals'][0],
        })
    return out


def parse_animation_cfg(path):
    """Returns {'sex': 'm'|'f'|'n', 'footsteps': str, 'anims': {name: {'first','num','looping','fps'}}}.

    Applies the Q3 legs frame-offset quirk: animation.cfg numbers LEGS_* frames
    as if lower.md3 and upper.md3 shared one frame space (torso frames first),
    but lower.md3's own frame 0 is LEGS_WALKCR's first frame. skip =
    raw LEGS_WALKCR.first - raw TORSO_GESTURE.first is subtracted from every
    LEGS_* row so 'first' indexes directly into lower.md3 (verified: sarge skip=63).

    'footsteps' is the model's own `footsteps <class>` directive (verified varies
    per model: gargoyle=flesh, smarine=mech, most others=boot) - not every
    animation.cfg has one (sarge/kyonshi/liz/sorceress don't), defaults to
    'boot' when absent, matching Q3's own bg_public.c FOOTSTEP_NORMAL default.
    """
    sex = 'm'
    footsteps = 'boot'
    rows = []
    for raw in open(path, errors='ignore'):
        line = raw.split('//')[0].strip()
        if not line:
            continue
        toks = line.split()
        if toks[0].lower() == 'sex' and len(toks) >= 2:
            sex = toks[1].lower()
            continue
        if toks[0].lower() == 'footsteps' and len(toks) >= 2:
            footsteps = toks[1].lower()
            continue
        if len(toks) >= 4:
            try:
                first, num, loop, fps = (int(toks[0]), int(toks[1]), int(toks[2]), int(toks[3]))
            except ValueError:
                continue
            rows.append({'first': first, 'num': num, 'looping': loop, 'fps': fps})
            if len(rows) == len(ANIM_NAMES):
                break

    assert len(rows) == len(ANIM_NAMES), \
        f'{path}: expected {len(ANIM_NAMES)} animation rows, found {len(rows)}'
    anims = dict(zip(ANIM_NAMES, rows))

    skip = anims['LEGS_WALKCR']['first'] - anims['TORSO_GESTURE']['first']
    if skip:
        for n in LEGS_NAMES:
            anims[n]['first'] -= skip

    return {'sex': sex, 'footsteps': footsteps, 'anims': anims}


def parse_skin(path):
    """.skin -> {surfaceName: texturePath}. Skips tag_* lines (no comma / empty
    value) and 'null' textures (surface not rendered in this variant)."""
    out = {}
    for raw in open(path, errors='ignore'):
        line = raw.split('//')[0].strip()
        if not line or ',' not in line:
            continue
        surf, tex = line.split(',', 1)
        surf, tex = surf.strip(), tex.strip()
        if not tex or tex.lower() == 'null' or surf.startswith('tag_'):
            continue
        out[surf] = tex.replace('\\', '/')
    return out


def orthonormalize_axis(axis):
    """MD3 tag axes drift from exact orthonormality over frames (float
    compression); re-orthonormalize via Gram-Schmidt before quat conversion."""
    def norm(v):
        m = math.sqrt(sum(c * c for c in v))
        return tuple(c / m for c in v) if m > 1e-8 else v

    def dot(a, b):
        return sum(x * y for x, y in zip(a, b))

    def sub(a, b):
        return tuple(x - y for x, y in zip(a, b))

    def scale(a, s):
        return tuple(x * s for x in a)

    def cross(a, b):
        return (a[1] * b[2] - a[2] * b[1],
                a[2] * b[0] - a[0] * b[2],
                a[0] * b[1] - a[1] * b[0])

    x = norm(axis[0])
    y = norm(sub(axis[1], scale(x, dot(x, axis[1]))))
    z = norm(cross(x, y))
    return (x, y, z)


def axis_to_quat(axis):
    """3x3 row-major rotation matrix -> quaternion (x, y, z, w)."""
    m = orthonormalize_axis(axis)
    m00, m01, m02 = m[0]
    m10, m11, m12 = m[1]
    m20, m21, m22 = m[2]
    trace = m00 + m11 + m22
    if trace > 0:
        s = 0.5 / math.sqrt(trace + 1.0)
        w = 0.25 / s
        x = (m21 - m12) * s
        y = (m02 - m20) * s
        z = (m10 - m01) * s
    elif m00 > m11 and m00 > m22:
        s = 2.0 * math.sqrt(1.0 + m00 - m11 - m22)
        w = (m21 - m12) / s
        x = 0.25 * s
        y = (m01 + m10) / s
        z = (m02 + m20) / s
    elif m11 > m22:
        s = 2.0 * math.sqrt(1.0 + m11 - m00 - m22)
        w = (m02 - m20) / s
        x = (m01 + m10) / s
        y = 0.25 * s
        z = (m12 + m21) / s
    else:
        s = 2.0 * math.sqrt(1.0 + m22 - m00 - m11)
        w = (m10 - m01) / s
        x = (m02 + m20) / s
        y = (m12 + m21) / s
        z = 0.25 * s
    return (x, y, z, w)


def _mirror_y(v):
    return (v[0], -v[1], v[2])


def _row_mag(v):
    return math.sqrt(sum(c * c for c in v))


def tag_to_ue(tag):
    """MD3 tag -> (origin_uu (x,y,z), quat (x,y,z,w), uniform_scale) in FINAL
    UE SPACE - the same space every other OA asset lands in via the OBJ
    pipeline's Quake->UE mirror M(v) = (x,-y,z) (UE's OBJ importer negates Y
    on import).

    Tags are consumed directly by C++ (ArenaMD3BodyComponent), bypassing
    Interchange entirely, so they need this conversion applied explicitly
    here rather than relying on an importer's built-in axis fixup.

    Derivation: for a child-local point c, parent-space position is
    origin + axis[0]*cx + axis[1]*cy + axis[2]*cz (MD3 axis rows are the
    child's local X/Y/Z basis vectors expressed in parent space). Requiring
    M(parent(c)) == parent_ue(M(c)) for all c (since child vertices are
    mirrored by this same M when the child part's own mesh is converted)
    and matching coefficients of (cx,-cy,cz) gives:
        origin_ue  = M(origin)
        axis_ue[0] = M(axis[0])
        axis_ue[1] = -M(axis[1])   (the mirrored axis's row negates too)
        axis_ue[2] = M(axis[2])

    Scale: MD3 tag axes are NOT always unit length - several stock OA models
    bake a genuine uniform scale into every row of tag_weapon (and, for a
    couple of models, tag_head too) - e.g. sarge tag_weapon 1.41x, neko/
    sorceress tag_weapon AND tag_head ~4.6x, verified constant across every
    frame and perfectly orthogonal (not drift/noise). Discarding it via
    naive normalization would render attached weapons/heads at the wrong
    size, so it's extracted here and must survive into FArenaMD3TagTrack's
    FTransform (Scale3D), not just Location+Rotation.
    """
    origin_ue = _mirror_y(tag['origin'])
    a0, a1, a2 = tag['axis']
    scale = (_row_mag(a0) + _row_mag(a1) + _row_mag(a2)) / 3.0
    axis_ue = (_mirror_y(a0), tuple(-c for c in _mirror_y(a1)), _mirror_y(a2))
    ox, oy, oz = origin_ue
    # MD3 stores the child's basis vectors as rows. axis_to_quat expects
    # the conventional matrix acting on column vectors, so transpose first.
    # Passing the basis rows directly produces the inverse rotation.
    rotation_matrix = tuple(zip(*axis_ue))
    return (ox * QU_TO_UU, oy * QU_TO_UU, oz * QU_TO_UU), axis_to_quat(rotation_matrix), scale
