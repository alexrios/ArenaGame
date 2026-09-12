"""Back up local player assets and restage only characters, without wiping OA.

Run with Python, then run RepairOACharacters.py in Unreal (editor or MCP).
Backups live under Saved/CharacterRepair/backups; original MD3s are untouched.
"""
import datetime
import json
import shutil
from pathlib import Path

import stage_oa_assets as stage

PROJECT = Path(__file__).resolve().parents[1]
OUTPUT = PROJECT / 'Saved/CharacterRepair'


def main():
    stamp = datetime.datetime.now().strftime('%Y%m%d_%H%M%S')
    backup = OUTPUT / 'backups' / stamp
    backup.mkdir(parents=True, exist_ok=False)
    players = PROJECT / 'Content/Arena/OA/Players'
    if players.exists():
        shutil.copytree(players, backup / 'Players')
    manifest_path = PROJECT / 'Saved/OpenArena/staging/manifest.json'
    if manifest_path.exists():
        shutil.copy2(manifest_path, backup / 'manifest.json')
    stage.STAGING = str(OUTPUT / 'staging')
    manifest = {'players': [], 'backup': str(backup)}
    stage.stage_players(manifest, {})
    (OUTPUT / 'manifest.json').write_text(json.dumps(manifest, indent=2), encoding='utf-8')
    print(f'Character backup: {backup}')
    print(f'Repair manifest: {OUTPUT / "manifest.json"}')


if __name__ == '__main__':
    main()
