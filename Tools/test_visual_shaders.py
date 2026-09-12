"""Regression coverage for MD3 surface texture resolution."""
import os
import tempfile
import unittest
from unittest.mock import patch
import stage_oa_assets


class ShaderTextureTests(unittest.TestCase):
    def parse(self, content):
        with tempfile.TemporaryDirectory() as directory:
            os.mkdir(os.path.join(directory, 'scripts'))
            with open(os.path.join(directory, 'scripts', 'weapons.shader'), 'w') as out:
                out.write(content)
            with patch.object(stage_oa_assets, 'ASSETS', directory):
                return stage_oa_assets.load_shader_scripts()

    def test_animated_muzzle_uses_flash_texture(self):
        parsed = self.parse('''models/weapons2/shotgun/fuzz
{
 cull disable
 {
  animmap 8 textures/oa/muzzle/muz1.tga textures/oa/muzzle/muz2.tga
  blendFunc GL_ONE GL_ONE
 }
}
''')
        self.assertEqual(parsed['models/weapons2/shotgun/fuzz']['map'], 'textures/oa/muzzle/muz1.tga')
        self.assertTrue(parsed['models/weapons2/shotgun/fuzz']['two_sided'])

    def test_masked_sight_keeps_alpha_test(self):
        parsed = self.parse('''models/weapons2/gun/sight
{
 {
  map $lightmap
 }
 {
  clampmap models/weapons2/gun/sight.tga
  alphaFunc GE128
 }
}
''')
        self.assertEqual(parsed['models/weapons2/gun/sight']['map'], 'models/weapons2/gun/sight.tga')
        self.assertTrue(parsed['models/weapons2/gun/sight']['masked'])


if __name__ == '__main__':
    unittest.main()
