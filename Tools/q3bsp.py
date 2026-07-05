"""Q3 IBSP v46 map parser, dependency-free (stdlib struct only).

Only the lumps needed to rebuild render geometry + brush collision + entity
placement are parsed (visibility/BSP-traversal lumps - nodes, leafs,
leaffaces, leafbrushes, lightgrid, visdata - are skipped: UE does its own
culling, we don't need Q3's).

Usage: python q3bsp.py --dump <map.bsp>   (lump stats + entity histogram)
       from q3bsp import read_bsp          (library use)
"""
import struct
import sys

LUMP_ENTITIES = 0
LUMP_TEXTURES = 1
LUMP_PLANES = 2
LUMP_MODELS = 7
LUMP_BRUSHES = 8
LUMP_BRUSHSIDES = 9
LUMP_VERTEXES = 10
LUMP_MESHVERTS = 11
LUMP_FACES = 13
LUMP_LIGHTMAPS = 14

FACE_POLYGON = 1
FACE_PATCH = 2
FACE_MESH = 3
FACE_BILLBOARD = 4


def read_bsp(path):
    d = open(path, 'rb').read()
    ident, version = struct.unpack_from('<4si', d, 0)
    assert ident == b'IBSP' and version == 46, f'not a Q3 IBSP v46 map: {path} ({ident!r} v{version})'

    lumps = []
    for i in range(17):
        off, length = struct.unpack_from('<2i', d, 8 + i * 8)
        lumps.append((off, length))

    def lump_bytes(index):
        off, length = lumps[index]
        return d[off:off + length]

    # --- entities: null-terminated text, one {...} block per entity ---
    entities_text = lump_bytes(LUMP_ENTITIES).split(b'\x00', 1)[0].decode('latin1')
    entities = _parse_entities(entities_text)

    # --- textures/shaders: name[64] + surfaceFlags(i32) + contentFlags(i32) ---
    tex_bytes = lump_bytes(LUMP_TEXTURES)
    textures = []
    for i in range(len(tex_bytes) // 72):
        name, surface_flags, contents = struct.unpack_from('<64s2i', tex_bytes, i * 72)
        textures.append({
            'name': name.split(b'\0')[0].decode('latin1'),
            'surface_flags': surface_flags,
            'contents': contents,
        })

    # --- planes: normal[3] float + dist float ---
    plane_bytes = lump_bytes(LUMP_PLANES)
    planes = []
    for i in range(len(plane_bytes) // 16):
        nx, ny, nz, dist = struct.unpack_from('<4f', plane_bytes, i * 16)
        planes.append({'normal': (nx, ny, nz), 'dist': dist})

    # --- models (submodels): mins/maxs float[3] + firstFace/numFaces/firstBrush/numBrushes i32 ---
    model_bytes = lump_bytes(LUMP_MODELS)
    models = []
    for i in range(len(model_bytes) // 40):
        mins = struct.unpack_from('<3f', model_bytes, i * 40)
        maxs = struct.unpack_from('<3f', model_bytes, i * 40 + 12)
        first_face, num_faces, first_brush, num_brushes = struct.unpack_from('<4i', model_bytes, i * 40 + 24)
        models.append({
            'mins': mins, 'maxs': maxs,
            'first_face': first_face, 'num_faces': num_faces,
            'first_brush': first_brush, 'num_brushes': num_brushes,
        })

    # --- brushes: firstSide/numSides/shaderNum i32 ---
    brush_bytes = lump_bytes(LUMP_BRUSHES)
    brushes = []
    for i in range(len(brush_bytes) // 12):
        first_side, num_sides, shader_num = struct.unpack_from('<3i', brush_bytes, i * 12)
        brushes.append({'first_side': first_side, 'num_sides': num_sides, 'shader_num': shader_num})

    # --- brushsides: planeNum/shaderNum i32 ---
    bside_bytes = lump_bytes(LUMP_BRUSHSIDES)
    brushsides = []
    for i in range(len(bside_bytes) // 8):
        plane_num, shader_num = struct.unpack_from('<2i', bside_bytes, i * 8)
        brushsides.append({'plane_num': plane_num, 'shader_num': shader_num})

    # --- vertexes: xyz[3]f + st[2]f + lm_st[2]f + normal[3]f + color[4]B ---
    vert_bytes = lump_bytes(LUMP_VERTEXES)
    verts = []
    for i in range(len(vert_bytes) // 44):
        base = i * 44
        x, y, z = struct.unpack_from('<3f', vert_bytes, base)
        u, v = struct.unpack_from('<2f', vert_bytes, base + 12)
        lu, lv = struct.unpack_from('<2f', vert_bytes, base + 20)
        nx, ny, nz = struct.unpack_from('<3f', vert_bytes, base + 28)
        r, g, b, a = struct.unpack_from('<4B', vert_bytes, base + 40)
        verts.append({
            'pos': (x, y, z), 'uv': (u, v), 'lm_uv': (lu, lv),
            'normal': (nx, ny, nz), 'color': (r, g, b, a),
        })

    # --- meshverts: offset i32 ---
    mv_bytes = lump_bytes(LUMP_MESHVERTS)
    meshverts = [struct.unpack_from('<i', mv_bytes, i * 4)[0] for i in range(len(mv_bytes) // 4)]

    # --- faces: 14 int32 fields + 12 float fields (see module docstring math) ---
    face_bytes = lump_bytes(LUMP_FACES)
    faces = []
    for i in range(len(face_bytes) // 104):
        base = i * 104
        (shader_num, fog_num, face_type, first_vert, num_verts, first_meshvert, num_meshverts,
         lm_index, lm_start_s, lm_start_t, lm_size_s, lm_size_t) = struct.unpack_from('<12i', face_bytes, base)
        lm_origin = struct.unpack_from('<3f', face_bytes, base + 48)
        lm_vecs = (struct.unpack_from('<3f', face_bytes, base + 60),
                   struct.unpack_from('<3f', face_bytes, base + 72))
        normal = struct.unpack_from('<3f', face_bytes, base + 84)
        patch_w, patch_h = struct.unpack_from('<2i', face_bytes, base + 96)
        faces.append({
            'shader_num': shader_num, 'fog_num': fog_num, 'type': face_type,
            'first_vert': first_vert, 'num_verts': num_verts,
            'first_meshvert': first_meshvert, 'num_meshverts': num_meshverts,
            'lm_index': lm_index, 'lm_start': (lm_start_s, lm_start_t), 'lm_size': (lm_size_s, lm_size_t),
            'lm_origin': lm_origin, 'lm_vecs': lm_vecs, 'normal': normal,
            'patch_size': (patch_w, patch_h),
        })

    # --- lightmaps: 128x128 RGB, no header ---
    lm_bytes = lump_bytes(LUMP_LIGHTMAPS)
    lightmap_size = 128 * 128 * 3
    lightmaps = [lm_bytes[i * lightmap_size:(i + 1) * lightmap_size]
                 for i in range(len(lm_bytes) // lightmap_size)]

    return {
        'entities': entities, 'entities_text': entities_text,
        'textures': textures, 'planes': planes, 'models': models,
        'brushes': brushes, 'brushsides': brushsides,
        'verts': verts, 'meshverts': meshverts, 'faces': faces,
        'lightmaps': lightmaps,
    }


def _parse_entities(text):
    """Q3 entity lump: sequence of { "key" "value" ... } blocks."""
    entities = []
    current = None
    i = 0
    n = len(text)
    while i < n:
        c = text[i]
        if c == '{':
            current = {}
        elif c == '}':
            if current is not None:
                entities.append(current)
            current = None
        elif c == '"':
            end = text.index('"', i + 1)
            key = text[i + 1:end]
            i = end + 1
            start2 = text.index('"', i)
            end2 = text.index('"', start2 + 1)
            value = text[start2 + 1:end2]
            if current is not None:
                current[key] = value
            i = end2
        i += 1
    return entities


def dump(path):
    bsp = read_bsp(path)
    print(f'{path}:')
    print(f'  entities: {len(bsp["entities"])}')
    print(f'  textures: {len(bsp["textures"])}')
    print(f'  planes: {len(bsp["planes"])}')
    print(f'  models (submodels): {len(bsp["models"])}')
    print(f'  brushes: {len(bsp["brushes"])}')
    print(f'  brushsides: {len(bsp["brushsides"])}')
    print(f'  verts: {len(bsp["verts"])}')
    print(f'  meshverts: {len(bsp["meshverts"])}')
    print(f'  faces: {len(bsp["faces"])}')
    print(f'  lightmaps: {len(bsp["lightmaps"])}')

    face_types = {}
    for f in bsp['faces']:
        face_types[f['type']] = face_types.get(f['type'], 0) + 1
    print(f'  face types: {face_types} (1=polygon 2=patch 3=mesh 4=billboard)')

    classnames = {}
    for e in bsp['entities']:
        cn = e.get('classname', '?')
        classnames[cn] = classnames.get(cn, 0) + 1
    print('  entity histogram:')
    for cn, count in sorted(classnames.items(), key=lambda kv: -kv[1]):
        print(f'    {cn}: {count}')


if __name__ == '__main__':
    if len(sys.argv) >= 3 and sys.argv[1] == '--dump':
        dump(sys.argv[2])
    else:
        print('usage: python q3bsp.py --dump <map.bsp>', file=sys.stderr)
        sys.exit(1)
