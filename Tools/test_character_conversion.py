"""Geometry regressions, independent of Blender/Unreal and local OA assets."""
import json
import math
import struct
import tempfile
import unittest
from pathlib import Path

from md3_lib import QU_TO_UU, tag_to_ue
from md3_to_gltf import write_gltf


def rotate(q, v):
    x, y, z, w = q
    tx = 2 * (y * v[2] - z * v[1])
    ty = 2 * (z * v[0] - x * v[2])
    tz = 2 * (x * v[1] - y * v[0])
    return (v[0] + w * tx + y * tz - z * ty,
            v[1] + w * ty + z * tx - x * tz,
            v[2] + w * tz + x * ty - y * tx)


class CharacterConversionTests(unittest.TestCase):
    def test_attachment_matches_original_basis_in_mirrored_space(self):
        # Check all three rotation axes, with real tag scale and translation.
        for axis in range(3):
            for degrees in (-135, -30, 20, 90):
                for scale in (0.9, 1.0, 4.668):
                    a = math.radians(degrees)
                    q = [0.0, 0.0, 0.0, math.cos(a / 2)]
                    q[axis] = math.sin(a / 2)
                    basis = [rotate(q, v) for v in [(scale, 0, 0), (0, scale, 0), (0, 0, scale)]]
                    tag = {'origin': (2, -3, 5), 'axis': basis}
                    origin, ue_q, ue_scale = tag_to_ue(tag)
                    child = (7, -11, 13)
                    parent = [tag['origin'][i] + sum(basis[j][i] * child[j] for j in range(3)) for i in range(3)]
                    expected = [parent[0] * QU_TO_UU, -parent[1] * QU_TO_UU, parent[2] * QU_TO_UU]
                    local = (child[0] * QU_TO_UU * ue_scale, -child[1] * QU_TO_UU * ue_scale, child[2] * QU_TO_UU * ue_scale)
                    actual = [o + v for o, v in zip(origin, rotate(ue_q, local))]
                    for x, y in zip(actual, expected):
                        self.assertAlmostEqual(x, y, places=5)

    def test_gltf_outside_faces_frame_identity_and_exact_repeated_pose(self):
        # Clockwise source triangle with an outward +Z normal.
        base = [(0, 0, 0), (0, 1, 0), (1, 0, 0)]
        moved = [(x, y, z + 2) for x, y, z in base]
        normals = [(0, 0, 1)] * 3
        surface = dict(name='body', shaders=[], tris=[(0, 1, 2)],
                       st=[(0, 0), (0, 1), (1, 0)], num_frames=3,
                       frame_verts=[base, base, moved], frame_normals=[normals] * 3)
        md3 = dict(name='test', num_frames=3, frame_names=['same'] * 3, surfaces=[surface])
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / 'mesh.gltf'
            write_gltf(md3, str(path))
            gltf = json.loads(path.read_text())
            blob = path.with_suffix('.bin').read_bytes()
            def values(index, fmt):
                acc = gltf['accessors'][index]
                view = gltf['bufferViews'][acc['bufferView']]
                return list(struct.iter_unpack(fmt, blob[view['byteOffset']:view['byteOffset'] + view['byteLength']]))
            mesh = gltf['meshes'][0]
            prim = mesh['primitives'][0]
            pos = values(prim['attributes']['POSITION'], '<3f')
            ids = [v[0] for v in values(prim['indices'], '<H')]
            a, b, c = [pos[i] for i in ids]
            ab, ac = [b[i] - a[i] for i in range(3)], [c[i] - a[i] for i in range(3)]
            cross = (ab[1]*ac[2]-ab[2]*ac[1], ab[2]*ac[0]-ab[0]*ac[2], ab[0]*ac[1]-ab[1]*ac[0])
            normal = values(prim['attributes']['NORMAL'], '<3f')[0]
            self.assertGreater(sum(a*b for a, b in zip(cross, normal)), 0)
            self.assertEqual(mesh['extras']['targetNames'], ['frame_0001', 'frame_0002'])
            self.assertEqual(values(prim['targets'][0]['POSITION'], '<3f'), [(0, 0, 0)] * 3)
            self.assertAlmostEqual(values(prim['targets'][1]['POSITION'], '<3f')[0][1], 0.0625)


if __name__ == '__main__':
    unittest.main()
