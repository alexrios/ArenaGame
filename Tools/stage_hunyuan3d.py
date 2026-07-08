"""Stage one AI-generated prop from Hunyuan3D-2.0 for import into ArenaGame.

Unlike every other Tools/*.py script in this repo, this one is NOT
dependency-free stdlib Python - it needs `gradio_client`, which only exists
in the separate Hunyuan3D-2.0 install (its own repo/venv, outside this
project, per .docs/PLAN_HYWORLD_INTEGRATION.md). Run it with THAT install's
own python.exe, not the system Python used for the rest of Tools/:

    C:\\AI\\Hunyuan3D2_WinPortable\\python_standalone\\python.exe \\
        Tools/stage_hunyuan3d.py <PropName> <path/to/reference_image.png>

Prerequisites (manual, same "external prerequisite" status as HY-World-2.0's
own generation environment would have been):
  1. Hunyuan3D-2.0 (WinPortable) installed at C:\\AI\\Hunyuan3D2_WinPortable\\
  2. Its Gradio server already running (WinScripts-Legacy/en-us/3-start.bat,
     or the python_standalone python running gradio_app.py directly) -
     listening on http://localhost:8080. This script does not start it,
     since a hand-rolled direct pipeline call was found to hang for 37+
     minutes at ~1% GPU utilization in testing - only the Gradio server's
     own code path (used via its API here) was confirmed fast (~30s/prop)
     and correct (real UV + baked-texture output, not vertex colors).

Output: copies the generated textured_mesh.glb into
Saved/Hunyuan3D/staging/<PropName>/Prop.glb plus a manifest entry in
Saved/Hunyuan3D/staging/manifest.json (bounds are NOT computed here -
UE's own import gives us actual mesh bounds more reliably than re-parsing
the GLB by hand; ImportHunyuan3DProps.py records them after import).
"""
import json
import os
import shutil
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..'))
STAGING_ROOT = os.path.join(ROOT, 'Saved', 'Hunyuan3D', 'staging')
MANIFEST_PATH = os.path.join(STAGING_ROOT, 'manifest.json')
GRADIO_URL = os.environ.get('HY3D_GRADIO_URL', 'http://localhost:8080')


def load_manifest():
    if os.path.exists(MANIFEST_PATH):
        with open(MANIFEST_PATH, 'r', encoding='utf-8') as f:
            return json.load(f)
    return {'props': {}}


def save_manifest(manifest):
    os.makedirs(STAGING_ROOT, exist_ok=True)
    with open(MANIFEST_PATH, 'w', encoding='utf-8') as f:
        json.dump(manifest, f, indent=2)


def stage_prop(prop_name, image_path, steps=5, guidance_scale=5.0, seed=1234,
               octree_resolution=256, num_chunks=8000):
    from gradio_client import Client, handle_file

    if not os.path.isfile(image_path):
        raise FileNotFoundError(f'reference image not found: {image_path}')

    print(f'[stage_hunyuan3d] connecting to {GRADIO_URL} ...')
    client = Client(GRADIO_URL)

    print(f'[stage_hunyuan3d] generating "{prop_name}" from {image_path} ...')
    result = client.predict(
        caption=None,
        image=handle_file(image_path),
        mv_image_front=None, mv_image_back=None, mv_image_left=None, mv_image_right=None,
        steps=steps,
        guidance_scale=guidance_scale,
        seed=seed,
        octree_resolution=octree_resolution,
        check_box_rembg=True,
        num_chunks=num_chunks,
        randomize_seed=False,
        api_name='/generation_all',
    )
    white_mesh, textured_mesh, _html, stats, used_seed = result
    textured_path = textured_mesh['value']
    if not os.path.isfile(textured_path):
        raise RuntimeError(f'generation reported success but output missing: {textured_path}')

    dest_dir = os.path.join(STAGING_ROOT, prop_name)
    os.makedirs(dest_dir, exist_ok=True)
    dest_glb = os.path.join(dest_dir, 'Prop.glb')
    shutil.copyfile(textured_path, dest_glb)

    print(f"[stage_hunyuan3d] {prop_name}: {stats['number_of_vertices']} verts, "
          f"{stats['number_of_faces']} faces, {stats['time']['total']:.1f}s total -> {dest_glb}")

    manifest = load_manifest()
    manifest['props'][prop_name] = {
        'glb': os.path.relpath(dest_glb, ROOT).replace('\\', '/'),
        'source_image': os.path.relpath(image_path, ROOT).replace('\\', '/')
                         if image_path.startswith(ROOT) else image_path,
        'seed': used_seed,
        'params': stats['params'],
        'model': stats['model'],
        'number_of_vertices': stats['number_of_vertices'],
        'number_of_faces': stats['number_of_faces'],
    }
    save_manifest(manifest)
    return dest_glb


if __name__ == '__main__':
    if len(sys.argv) != 3:
        print('usage: stage_hunyuan3d.py <PropName> <path/to/reference_image.png>')
        sys.exit(1)
    stage_prop(sys.argv[1], sys.argv[2])
