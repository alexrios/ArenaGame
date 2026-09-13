"""Re-extract additional OpenArena 0.8.8 content from the original pk3 zips.

The prior extraction pass (Saved/OpenArena/assets) is PARTIAL: only 4 of 13
player models are complete, env/ skyboxes were never extracted, and the
pak1-maps.pk3 "classic" map pack was never extracted. This script extracts
exactly the additional prefixes needed (env/, models/players/, sound/player/,
maps/*.bsp+*.aas, scripts/maps_*.cfg.org, scripts/bots.txt, textures/,
scripts/*.shader) using stdlib zipfile, idempotent (re-running just rewrites
the same bytes).

textures/ and scripts/ are included in full: map BSPs reference shader names
(e.g. textures/e7/e7bricks01) resolved by stage_oa_maps.py against whatever
image files + .shader scripts are on disk, and different classic maps pull
from different texture theme sets scattered across pak0/pak4/pak6 - there's
no small curated subset that covers every map, so this takes the same
full-prefix approach as maps/*.bsp rather than a per-map allowlist.

Prerequisite (the one manual step - GPLv2 assets are never committed):
place the OpenArena 0.8.8 baseoa pk3s at
    Saved/OpenArena/zip/openarena-0.8.8/baseoa/*.pk3
(pak0, pak1-maps, pak2-players, pak2-players-mature, pak4-textures,
pak5-TA, pak6-misc, pak6-patch085, pak6-patch088).

Pak precedence (later overrides earlier on identical paths) - verified by
inspecting each pak's models/players/* contents; pak2-players-mature.pk3
is required for angelyss (the only model with an upper.md3/head.md3 there,
and the sole source of its "hnt/" shared texture library; see
docs/CONTENT_PIPELINE.md for current prerequisites):
    pak0 < pak1-maps < pak4-textures < pak2-players < pak2-players-mature
    < pak6-patch085 < pak6-patch088

Usage: python Tools/extract_oa_pk3.py
"""
import os
import zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
PAKS_DIR = os.path.join(HERE, '..', 'Saved', 'OpenArena', 'zip', 'openarena-0.8.8', 'baseoa')
ASSETS = os.path.join(HERE, '..', 'Saved', 'OpenArena', 'assets')

PAK_PRECEDENCE = [
    'pak0.pk3',
    'pak1-maps.pk3',
    'pak4-textures.pk3',
    'pak2-players.pk3',
    'pak2-players-mature.pk3',
    'pak5-TA.pk3',
    'pak6-misc.pk3',
    'pak6-patch085.pk3',
    'pak6-patch088.pk3',
]

# Path prefixes to extract; a name matches if it startswith() any of these,
# or equals one of the exact filenames.
PREFIXES = (
    'env/',
    # The staging manifest also needs weapons, ammo, health, armor and flags.
    # A players-only extraction silently left every pickup and weapon invisible.
    'models/',
    'sound/',
    'icons/',
    'gfx/',
    'menu/',
    'levelshots/',
    'music/',
    'maps/',
    'textures/',
    'scripts/',
)
EXACT_FILES = ('scripts/bots.txt',)


def wanted(name):
    if name.endswith('/'):
        return False  # directory entry
    if any(name.startswith(p) for p in PREFIXES):
        # maps/: only bsp + aas (skip huge .bmp lightgrid dumps etc if any)
        if name.startswith('maps/'):
            return name.endswith('.bsp') or name.endswith('.aas')
        return True
    if name in EXACT_FILES:
        return True
    # maps_ctf.cfg.org etc. (gametype membership lists) live at the pak root.
    if name.startswith('maps_') and name.endswith('.cfg.org'):
        return True
    return False


def main():
    written = 0
    identical = 0
    by_pak = {}
    for pak_name in PAK_PRECEDENCE:
        pak_path = os.path.join(PAKS_DIR, pak_name)
        if not os.path.isfile(pak_path):
            print(f'MISSING pak (skipped): {pak_name}')
            continue
        count = 0
        with zipfile.ZipFile(pak_path) as z:
            for info in z.infolist():
                name = info.filename.replace('\\', '/')
                if not wanted(name):
                    continue
                data = z.read(info)
                dest = os.path.join(ASSETS, name)
                os.makedirs(os.path.dirname(dest), exist_ok=True)
                if os.path.isfile(dest):
                    with open(dest, 'rb') as f:
                        if f.read() == data:
                            identical += 1
                            count += 1
                            continue
                with open(dest, 'wb') as f:
                    f.write(data)
                written += 1
                count += 1
        by_pak[pak_name] = count
        print(f'{pak_name}: {count} files extracted/verified')

    print(f'\nTotal: {written} files written, {identical} already up to date '
          f'-> {os.path.abspath(ASSETS)}')

    # Sanity: report per-model completeness (lower/upper/head/cfg all present).
    players_dir = os.path.join(ASSETS, 'models', 'players')
    if os.path.isdir(players_dir):
        print('\nPlayer model completeness:')
        for model in sorted(os.listdir(players_dir)):
            mdir = os.path.join(players_dir, model)
            if not os.path.isdir(mdir):
                continue
            need = ('lower.md3', 'upper.md3', 'head.md3', 'animation.cfg')
            have = [n for n in need if os.path.isfile(os.path.join(mdir, n))]
            status = 'OK' if len(have) == len(need) else f'MISSING {sorted(set(need) - set(have))}'
            print(f'  {model}: {status}')


if __name__ == '__main__':
    main()
