"""MD3 (all frames) -> glTF 2.0 skeletal-mesh-with-morph-targets writer,
dependency-free (stdlib json + struct only).

One glTF per MD3 part (lower/upper). Base mesh = frame 0; one morph target
per subsequent frame (glTF morph targets are POSITION/NORMAL *deltas* from
the base, which is exactly frame0->frameN, i.e. Q3's own vertex-lerp
representation - GPU morph blend (1-f)*A + f*B is mathematically identical
to Q3's per-frame vertex lerp). A trivial 1-joint skin is attached solely so
UE's Interchange glTF pipeline treats this as a SkeletalMesh (morph targets
are a SkeletalMesh-only feature in UE; StaticMesh has none) - every vertex
is 100% weighted to the single joint, which never moves.

Axis convention: Quake is right-handed (X-forward, Y-left, Z-up); glTF is
also right-handed but Y-up. Going RH-Zup -> RH-Yup is a pure rotation (no
mirror needed, unlike the Quake->UE OBJ pipeline which crosses into UE's
left-handed space): quake (x,y,z) -> gltf (x, z, -y). UV: unlike the OBJ
path, glTF/UE do not need a V-flip (empirically verified UV convention
differs - see M0 probe). **This axis mapping is the M0-probe GO/NO-GO
target** - adjust QUAKE_TO_GLTF_POS/NORMAL below if the probe shows the
imported mesh is mirrored/rotated wrong; nothing else in this file depends
on the specific convention chosen.

Usage: python md3_to_gltf.py <in.md3> <out.gltf>
Writes <out.gltf> + <out>.bin next to it.
"""
import json
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from md3_lib import read_md3, QU_TO_UU

COMPONENT_FLOAT = 5126
COMPONENT_USHORT = 5123
TARGET_ARRAY_BUFFER = 34962
TARGET_ELEMENT_ARRAY_BUFFER = 34963


def required_morph_names(path, threshold_uu=0.001):
    """Frames with positional changes UE must retain (zero deltas may be culled)."""
    with open(path, encoding='utf-8') as stream:
        gltf = json.load(stream)
    mesh = gltf['meshes'][0]
    names = mesh.get('extras', {}).get('targetNames', [])
    required = set()
    for primitive in mesh['primitives']:
        for name, target in zip(names, primitive.get('targets', [])):
            accessor = gltf['accessors'][target['POSITION']]
            if any(abs(c) * 100 > threshold_uu for c in accessor['min'] + accessor['max']):
                required.add(name)
    return required


# glTF's spec unit is meters; UE's Interchange glTF importer always treats
# incoming positions as meters and multiplies by 100 to land in UE's
# centimeter-equivalent "uu" convention. QU_TO_UU already converts quake
# units straight to that final uu scale (matching the OBJ/tag pipelines), so
# writing QU_TO_UU-scaled positions into a glTF file double-applies the
# conversion once here and again on import - every OA player model rendered
# ~100x too big (legs/torso; head/weapon/map meshes go through OBJ, which UE
# imports unitless/1:1, so they were never affected). Pre-divide by 100 so
# Interchange's own meters->uu conversion lands on the correct value.
GLTF_UU_TO_METERS = 0.01


def quake_to_gltf_pos(v):
    x, y, z = v
    s = QU_TO_UU * GLTF_UU_TO_METERS
    return (x * s, z * s, -y * s)


def quake_to_gltf_dir(v):
    x, y, z = v
    return (x, z, -y)


class GltfBuilder:
    def __init__(self):
        self.bin = bytearray()
        self.accessors = []
        self.buffer_views = []

    def _pad(self):
        while len(self.bin) % 4 != 0:
            self.bin.append(0)

    def add_accessor(self, packed_bytes, component_type, acc_type, count,
                      target=None, minmax=None, normalized=False):
        self._pad()
        offset = len(self.bin)
        self.bin.extend(packed_bytes)
        bv = {'buffer': 0, 'byteOffset': offset, 'byteLength': len(packed_bytes)}
        if target is not None:
            bv['target'] = target
        bv_idx = len(self.buffer_views)
        self.buffer_views.append(bv)
        acc = {
            'bufferView': bv_idx, 'componentType': component_type,
            'count': count, 'type': acc_type,
        }
        if normalized:
            acc['normalized'] = True
        if minmax:
            acc['min'], acc['max'] = minmax
        acc_idx = len(self.accessors)
        self.accessors.append(acc)
        return acc_idx

    def add_vec3f(self, vecs, target=None, with_bounds=False):
        packed = b''.join(struct.pack('<3f', *v) for v in vecs)
        minmax = None
        if with_bounds and vecs:
            mn = [min(v[i] for v in vecs) for i in range(3)]
            mx = [max(v[i] for v in vecs) for i in range(3)]
            minmax = (mn, mx)
        return self.add_accessor(packed, COMPONENT_FLOAT, 'VEC3', len(vecs), target, minmax)

    def add_vec2f(self, vecs, target=None):
        packed = b''.join(struct.pack('<2f', *v) for v in vecs)
        return self.add_accessor(packed, COMPONENT_FLOAT, 'VEC2', len(vecs), target)

    def add_vec4f(self, vecs, target=None):
        packed = b''.join(struct.pack('<4f', *v) for v in vecs)
        return self.add_accessor(packed, COMPONENT_FLOAT, 'VEC4', len(vecs), target)

    def add_vec4us(self, vecs, target=None):
        packed = b''.join(struct.pack('<4H', *v) for v in vecs)
        return self.add_accessor(packed, COMPONENT_USHORT, 'VEC4', len(vecs), target)

    def add_indices(self, tris):
        flat = [i for t in tris for i in t]
        packed = b''.join(struct.pack('<H', i) for i in flat)
        return self.add_accessor(packed, COMPONENT_USHORT, 'SCALAR', len(flat),
                                  TARGET_ELEMENT_ARRAY_BUFFER)


def write_gltf(md3, out_path):
    """md3: result of md3_lib.read_md3(). Writes out_path (.gltf) + sibling .bin."""
    b = GltfBuilder()
    num_frames = md3['num_frames']

    primitives = []
    materials = []
    for surf in md3['surfaces']:
        base_pos = [quake_to_gltf_pos(v) for v in surf['frame_verts'][0]]
        base_nrm = [quake_to_gltf_dir(n) for n in surf['frame_normals'][0]]
        uvs = [(u, v) for (u, v) in surf['st']]  # no V-flip for glTF (see module docstring)
        n_verts = len(base_pos)

        pos_acc = b.add_vec3f(base_pos, TARGET_ARRAY_BUFFER, with_bounds=True)
        nrm_acc = b.add_vec3f(base_nrm, TARGET_ARRAY_BUFFER)
        uv_acc = b.add_vec2f(uvs, TARGET_ARRAY_BUFFER)
        joints_acc = b.add_vec4us([(0, 0, 0, 0)] * n_verts, TARGET_ARRAY_BUFFER)
        weights_acc = b.add_vec4f([(1.0, 0.0, 0.0, 0.0)] * n_verts, TARGET_ARRAY_BUFFER)
        # MD3 triangles are clockwise; glTF requires counterclockwise faces.
        # Our axis conversion is a rotation (determinant +1), so it does not
        # change winding. Without this swap UE culls the outside of the body.
        idx_acc = b.add_indices([(a, c, b) for a, b, c in surf['tris']])

        targets = []
        target_names = []
        for f in range(1, surf['num_frames']):
            frame_pos = [quake_to_gltf_pos(v) for v in surf['frame_verts'][f]]
            frame_nrm = [quake_to_gltf_dir(n) for n in surf['frame_normals'][f]]
            dpos = [(fp[0] - bp[0], fp[1] - bp[1], fp[2] - bp[2])
                    for fp, bp in zip(frame_pos, base_pos)]
            dnrm = [(fn[0] - bn[0], fn[1] - bn[1], fn[2] - bn[2])
                    for fn, bn in zip(frame_nrm, base_nrm)]
            # Leave repeated poses exact. UE may omit an all-zero target;
            # the runtime resolves frame names, so omission means base pose
            # and cannot shift subsequent frames. Nudging here used meters,
            # introducing a visible 5 cm spike into otherwise static frames.
            dpos_acc = b.add_vec3f(dpos, with_bounds=True)
            dnrm_acc = b.add_vec3f(dnrm)
            targets.append({'POSITION': dpos_acc, 'NORMAL': dnrm_acc})
            target_names.append(f'frame_{f:04d}')

        # A distinct (dummy) glTF material per surface, named after the MD3
        # surface - without this, Interchange sees every primitive as using
        # the same implicit default material (imported_material_slot_name
        # comes back as the sentinel '-1'), so ImportOAAssets.py's surface-
        # name -> skin-texture lookup (materials_for_part) always misses and
        # silently falls back to the untextured placeholder material. The
        # material's own content doesn't matter - ImportOAAssets.py replaces
        # it immediately after import via set_skeletal_materials().
        material_idx = len(materials)
        materials.append({'name': surf['name']})

        prim = {
            'attributes': {
                'POSITION': pos_acc, 'NORMAL': nrm_acc, 'TEXCOORD_0': uv_acc,
                'JOINTS_0': joints_acc, 'WEIGHTS_0': weights_acc,
            },
            'indices': idx_acc,
            'material': material_idx,
            'extras': {'targetNames': target_names, 'surfaceName': surf['name'],
                       'shader': surf['shaders'][0] if surf['shaders'] else ''},
        }
        if targets:  # glTF schema: a present "targets" array must be non-empty
            prim['targets'] = targets
        primitives.append(prim)

    mesh = {'name': md3['name'] or 'md3_part', 'primitives': primitives}
    if num_frames > 1:
        mesh['weights'] = [0.0] * (num_frames - 1)
        # Interchange and Blender read names on the mesh, not the primitive.
        # MD3 labels can repeat; absolute frame numbers are unambiguous.
        mesh['extras'] = {'targetNames': [f'frame_{f:04d}' for f in range(1, num_frames)]}

    # Trivial 1-joint skin: identity inverse-bind matrix, joint node never moves.
    identity16 = [1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1]
    ibm_acc = b.add_accessor(struct.pack('<16f', *identity16), COMPONENT_FLOAT, 'MAT4', 1)

    gltf = {
        'asset': {'version': '2.0', 'generator': 'ArenaGame md3_to_gltf.py'},
        'scene': 0,
        'scenes': [{'nodes': [0, 1]}],
        'nodes': [
            {'name': 'MD3Part', 'mesh': 0, 'skin': 0},
            {'name': 'Root_Joint'},
        ],
        'meshes': [mesh],
        'materials': materials,
        'skins': [{'joints': [1], 'inverseBindMatrices': ibm_acc}],
        'accessors': b.accessors,
        'bufferViews': b.buffer_views,
        'buffers': [{'uri': os.path.basename(out_path).rsplit('.', 1)[0] + '.bin',
                     'byteLength': len(b.bin)}],
    }

    bin_path = out_path.rsplit('.', 1)[0] + '.bin'
    with open(bin_path, 'wb') as f:
        f.write(bytes(b.bin))
    with open(out_path, 'w') as f:
        json.dump(gltf, f)

    return {'num_frames': num_frames, 'num_surfaces': len(md3['surfaces']),
            'num_morph_targets': num_frames - 1,
            'bin_bytes': len(b.bin)}


if __name__ == '__main__':
    src, dst = sys.argv[1], sys.argv[2]
    md3 = read_md3(src)
    info = write_gltf(md3, dst)
    print(f'{dst}: {info["num_surfaces"]} surfaces, {info["num_frames"]} frames '
          f'({info["num_morph_targets"]} morph targets), {info["bin_bytes"]} bin bytes')
