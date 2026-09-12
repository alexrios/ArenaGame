"""Regression for BSP compiler-sentinel UVs on vertex-lit/liquid faces."""
import unittest
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
from stage_oa_maps import remap_lightmap_uv


class LightmapUVTests(unittest.TestCase):
    atlas = {'cell': 132, 'gutter': 2, 'cols': 4, 'atlas_w': 528,
             'atlas_h': 660, 'white_block': (0, 528, 132, 132)}

    def test_compiler_sentinels_sample_the_same_white_texel(self):
        # U=866 is an actual lavahell_2000 vertex in oa_bases3 (-3 lightmap).
        for index in (-3, -1, None):
            for source_uv in ((866, 0), (32, 0), (-12, 999), (0, 0), (1, 1)):
                self.assertEqual(remap_lightmap_uv(index, source_uv, self.atlas), (0.125, 0.9))

    def test_lightmapped_faces_keep_their_tile_and_gutter(self):
        u, v = remap_lightmap_uv(5, (0.25, 0.75), self.atlas)
        self.assertAlmostEqual(u, 166 / 528)
        self.assertAlmostEqual(v, 230 / 660)

    def test_map_without_lightmaps_also_ignores_source_uv(self):
        atlas = {'cell': 4, 'gutter': 0, 'cols': 0, 'atlas_w': 4,
                 'atlas_h': 4, 'white_block': (0, 0, 4, 4)}
        self.assertEqual(remap_lightmap_uv(-3, (866, 0), atlas), (0.5, 0.5))


if __name__ == '__main__':
    unittest.main()
