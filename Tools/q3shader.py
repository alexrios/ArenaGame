"""Q3 .shader script parser + render/collision classification, dependency-free.

Q3 BSP texture entries already carry authoritative surfaceFlags/contentFlags
(baked in at compile time), so those drive the liquid/sky/excluded buckets
directly - no shader script needed for that. Shader *scripts* are only
needed for two things a compiled BSP doesn't carry: (1) the actual diffuse
image behind a shader name, (2) blend-mode classification for translucent/
additive surfaces (opaque vs alpha-blended vs additive is a rendering
concept with no BSP-level flag).

Usage: from q3shader import load_shader_scripts, classify_face
"""
import os

# Q3 contents flags (bg_public.h / surfaceflags.h) - only the ones we act on.
CONTENTS_SOLID = 0x1
CONTENTS_LAVA = 0x8
CONTENTS_SLIME = 0x10
CONTENTS_WATER = 0x20
CONTENTS_PLAYERCLIP = 0x10000
CONTENTS_TRIGGER = 0x40000000  # signed int32 sign bit in practice; masked compare only

# Q3 surface flags.
SURF_SKY = 0x4
SURF_NODRAW = 0x80
SURF_HINT = 0x100
SURF_SKIP = 0x200
SURF_NONSOLID = 0x4000


def load_shader_scripts(assets_dir):
    """Parses every scripts/*.shader into {name.lower(): shader_dict}.

    shader_dict: {'maps': [stage image paths in order], 'blend_funcs':
    [(src,dst) or None per stage], 'alpha_funcs': [str or None per stage],
    'surfaceparms': set of lowercase tokens, 'sky': bool, 'sun': (r,g,b,
    intensity,yaw_deg,pitch_deg) or None}.
    """
    table = {}
    sdir = os.path.join(assets_dir, 'scripts')
    if not os.path.isdir(sdir):
        return table
    for fn in sorted(os.listdir(sdir)):
        if not fn.endswith('.shader'):
            continue
        _parse_shader_file(os.path.join(sdir, fn), table)
    return table


def _parse_shader_file(path, table):
    name = None
    depth = 0
    stage_depth = 0
    shader = None
    stage_map = None
    stage_blend = None
    stage_alpha = None

    def finish_stage():
        if stage_map is not None or stage_blend is not None or stage_alpha is not None:
            shader['maps'].append(stage_map)
            shader['blend_funcs'].append(stage_blend)
            shader['alpha_funcs'].append(stage_alpha)

    for raw in open(path, errors='ignore'):
        line = raw.split('//')[0].strip()
        if not line:
            continue
        if line == '{':
            depth += 1
            if depth == 2:
                stage_map, stage_blend, stage_alpha = None, None, None
            continue
        if line == '}':
            if depth == 2:
                finish_stage()
            depth -= 1
            if depth == 0 and shader is not None:
                if name and name not in table:
                    table[name] = shader
                name, shader = None, None
            continue
        if depth == 0:
            name = line.lower().replace('\\', '/')
            shader = {'maps': [], 'blend_funcs': [], 'alpha_funcs': [],
                      'surfaceparms': set(), 'sky': False, 'sun': None}
            continue

        toks = line.split()
        if not toks:
            continue
        key = toks[0].lower()
        if depth == 1:
            if key == 'surfaceparm' and len(toks) > 1:
                shader['surfaceparms'].add(toks[1].lower())
                if toks[1].lower() == 'sky':
                    shader['sky'] = True
            elif key == 'skyparms':
                shader['sky'] = True
            elif key == 'q3map_sun' and len(toks) >= 7:
                try:
                    r, g, b, inten, yaw, pitch = (float(t) for t in toks[1:7])
                    shader['sun'] = (r, g, b, inten, yaw, pitch)
                except ValueError:
                    pass
        elif depth == 2:
            if key in ('map', 'clampmap', 'animmap') and len(toks) > 1:
                # animmap fps map1 map2 ... - frame 0 only (module docstring: no runtime tcMod).
                image = toks[2] if key == 'animmap' and len(toks) > 2 else toks[1]
                if stage_map is None and image != '$lightmap':
                    stage_map = image.replace('\\', '/')
            elif key == 'blendfunc' and len(toks) > 1:
                stage_blend = tuple(t.upper() for t in toks[1:3]) if len(toks) > 2 else toks[1].lower()
            elif key == 'alphafunc' and len(toks) > 1:
                stage_alpha = toks[1].upper()

    if depth != 0:
        pass  # tolerate unbalanced braces in third-party content; partial shader dropped


def classify_shader_stages(shader):
    """opaque / masked / translucent / additive, from the FIRST render stage
    (Q3 renders passes in order; the base stage determines the bucket)."""
    if not shader or not shader['blend_funcs']:
        return 'masked' if (shader and shader['alpha_funcs'] and shader['alpha_funcs'][0]) else 'opaque'

    blend = shader['blend_funcs'][0]
    alpha = shader['alpha_funcs'][0] if shader['alpha_funcs'] else None
    if alpha:
        return 'masked'
    if blend is None:
        return 'opaque'
    if blend in ('add',) or blend == ('GL_ONE', 'GL_ONE'):
        return 'additive'
    if blend in ('blend',) or blend == ('GL_SRC_ALPHA', 'GL_ONE_MINUS_SRC_ALPHA'):
        return 'translucent'
    if blend == ('GL_ONE', 'GL_ZERO'):
        return 'opaque'
    # filter / GL_DST_COLOR / anything else exotic: closest bucket we render is translucent.
    return 'translucent'


def classify_face(shader_name, contents, surface_flags, shader_table):
    """Returns one of: opaque, masked, translucent, additive, liquid, sky, excluded."""
    if surface_flags & (SURF_NODRAW | SURF_HINT | SURF_SKIP):
        return 'excluded'
    if contents & (CONTENTS_LAVA | CONTENTS_SLIME | CONTENTS_WATER):
        return 'liquid'
    if surface_flags & SURF_SKY:
        return 'sky'

    shader = shader_table.get(shader_name.lower().replace('\\', '/'))
    if shader:
        if shader['sky']:
            return 'sky'
        if 'nodraw' in shader['surfaceparms'] or 'hint' in shader['surfaceparms'] or 'skip' in shader['surfaceparms']:
            return 'excluded'
        return classify_shader_stages(shader)
    return 'opaque'


def resolve_diffuse(shader_name, shader_table, find_file_fn):
    """shader_name -> staged image path, using the shader's first stage map
    if present, else trying shader_name itself as a direct image (find_file_fn
    is stage_oa_assets.find_file-style: base-path-no-ext -> found path or None)."""
    shader = shader_table.get(shader_name.lower().replace('\\', '/'))
    if shader and shader['maps'] and shader['maps'][0]:
        hit = find_file_fn(shader['maps'][0])
        if hit:
            return hit
    return find_file_fn(shader_name)
