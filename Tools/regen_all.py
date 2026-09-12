"""Full clean-checkout regen pipeline: wipe -> extract -> stage -> import -> build -> smoke-test.

This is the "R" milestone's scripted gate: proves the whole game (every OA
model, every OA map, and the hand-authored DM_Crossfire/CTF_Face/L_MainMenu/
L_MovementGym/L_SargeViewer levels) regenerates from nothing but this repo's
scripts plus the one manual prerequisite below. Content/ and Saved/OpenArena/
{assets,staging,staging_maps} are entirely machine-generated and git-ignored
by design - if this script can't rebuild them from scratch, something in the
pipeline silently started depending on hand-edited state, which is exactly
the anti-pattern this project's "everything regenerable from scripts" rule
exists to catch (see PLAN_OA_INTEGRATION.md's extract_oa_pk3.py bug for a
real example of this happening once already).

Prerequisite (the one manual step - GPLv2 assets are never committed):
    Saved/OpenArena/zip/openarena-0.8.8/baseoa/*.pk3
This script never touches Saved/OpenArena/zip/ - that's the source, not an
output.

A second, separate manual-prerequisite category exists for AI-generated props
(see .docs/PLAN_HYWORLD_INTEGRATION.md): Saved/Hunyuan3D/staging/ is populated
by Tools/stage_hunyuan3d.py, which requires a whole separate local install
(Hunyuan3D-2.0, its own Python env with a running Gradio server) that this
script does not set up, does not invoke, and never will - same reasoning as
the OA pk3 prerequisite (an external, heavyweight, non-reproducible-from-this-
repo dependency). This script's regen loop does NOT stage new AI props; it
only re-imports whatever is already staged, via Tools/ImportHunyuan3DProps.py.

Usage:
    python Tools/regen_all.py            # full regen: all 11 models, every extracted map
    python Tools/regen_all.py --quick     # reduced map set, for iterating on this script itself

Aborts on the first stage that fails (non-zero exit or a crash signature in
its output), printing the tail of that stage's output. Per-item import
failures (a single map or model failing to import) are logged by the
underlying scripts but do NOT abort the run - that's this project's
established "batch resilience, log don't block" policy (see the B3/C3
milestone) - only a crash or non-zero process exit does.
"""
import glob
import json
import os
import queue
import shutil
import subprocess
import sys
import threading
import time

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, '..'))
UPROJECT = os.path.join(ROOT, 'ArenaGame.uproject')
UE_EDITOR_CMD = r'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
PYTHON = sys.executable

QUICK = '--quick' in sys.argv[1:]
QUICK_MAPS = ['aggressor', 'oa_bases3']  # small representative set: FFA-style + CTF map

STAGING_MAPS = os.path.join(ROOT, 'Saved', 'OpenArena', 'staging_maps')
CRASH_SIGNATURES = ('Assertion failed', 'Fatal error', 'Unhandled Exception')

_stage_times = []


def wipe(path):
    if os.path.isdir(path):
        shutil.rmtree(path)
        print(f'[regen] wiped {path}')


def run(cmd, label, extra_check=None):
    print(f'[regen] >>> {label}')
    start = time.time()
    result = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True,
                             encoding='utf-8', errors='ignore')
    elapsed = time.time() - start
    out = (result.stdout or '') + (result.stderr or '')
    ok = result.returncode == 0 and not any(sig in out for sig in CRASH_SIGNATURES)
    if ok and extra_check is not None:
        ok = extra_check(out)
    _stage_times.append((label, elapsed, ok))
    status = 'PASS' if ok else 'FAIL'
    print(f'[regen] <<< {label}: {status} ({elapsed:.0f}s)')
    if not ok:
        print(out[-4000:])
        print(f'[regen] ABORTING at stage: {label}')
        sys.exit(1)
    return out


def run_editor(python_script, label, required_markers=None):
    cmd = [UE_EDITOR_CMD, UPROJECT, f'-ExecutePythonScript={python_script}',
           '-nullrhi', '-nosound', '-unattended', '-stdout', '-FullStdOutLogOutput']

    def check(out):
        if required_markers:
            return all(marker in out for marker in required_markers)
        return True

    return run(cmd, label, check)


def _drain_pipe_to_queue(pipe, q):
    for line in iter(pipe.readline, ''):
        q.put(line)
    q.put(None)  # sentinel: pipe closed (process exited)


def run_match(travel_url, label, expect_marker, timeout_seconds=300):
    # -unattended matches auto-rematch forever once they hit their limit -
    # the process never exits on its own, so (unlike every other stage) this
    # can't just block on subprocess.run(). Kill it ourselves the moment we
    # see the marker (or a crash, or we time out waiting).
    #
    # Read via a background thread + queue rather than a plain readline()
    # loop: a single readline() call blocks until a line actually arrives,
    # so a slow stretch with no output (e.g. editor startup) would delay our
    # own timeout check past the deadline. Polling the queue with a short
    # per-iteration timeout lets us enforce the wall-clock budget precisely
    # regardless of how bursty the child's output is.
    cmd = [UE_EDITOR_CMD, UPROJECT, travel_url, '-game', '-nullrhi', '-nosound',
           '-unattended', '-stdout', '-FullStdOutLogOutput']
    print(f'[regen] >>> {label}')
    start = time.time()
    proc = subprocess.Popen(cmd, cwd=ROOT, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                             text=True, encoding='utf-8', errors='ignore', bufsize=1)
    q = queue.Queue()
    reader = threading.Thread(target=_drain_pipe_to_queue, args=(proc.stdout, q), daemon=True)
    reader.start()

    lines = []
    found = False
    crashed = False
    while time.time() - start <= timeout_seconds:
        try:
            line = q.get(timeout=1.0)
        except queue.Empty:
            continue
        if line is None:
            break  # pipe closed - process exited on its own without the marker
        lines.append(line)
        if expect_marker in line:
            found = True
            break
        if any(sig in line for sig in CRASH_SIGNATURES):
            crashed = True
            break

    proc.terminate()
    try:
        proc.wait(timeout=10)
    except subprocess.TimeoutExpired:
        proc.kill()
        proc.wait()

    elapsed = time.time() - start
    ok = found and not crashed
    _stage_times.append((label, elapsed, ok))
    status = 'PASS' if ok else 'FAIL'
    print(f'[regen] <<< {label}: {status} ({elapsed:.0f}s)')
    if not ok:
        print(''.join(lines[-200:]))
        print(f'[regen] ABORTING at stage: {label}')
        sys.exit(1)
    return ''.join(lines)


def main():
    pk3_dir = os.path.join(ROOT, 'Saved', 'OpenArena', 'zip', 'openarena-0.8.8', 'baseoa')
    if not os.path.isdir(pk3_dir) or not glob.glob(os.path.join(pk3_dir, '*.pk3')):
        print(f'[regen] FATAL: missing pk3 prerequisite at {pk3_dir}')
        print('[regen] Place the OpenArena 0.8.8 baseoa pk3 zips there and re-run.')
        sys.exit(1)

    print('[regen] === wiping regenerable directories ===')
    wipe(os.path.join(ROOT, 'Saved', 'OpenArena', 'assets'))
    wipe(os.path.join(ROOT, 'Saved', 'OpenArena', 'staging'))
    wipe(STAGING_MAPS)
    wipe(os.path.join(ROOT, 'Content'))

    run([PYTHON, os.path.join(HERE, 'extract_oa_pk3.py')], 'extract_oa_pk3')
    run([PYTHON, os.path.join(HERE, 'stage_oa_assets.py')], 'stage_oa_assets')
    run([PYTHON, os.path.join(HERE, 'stage_oa_maps.py'), 'all'], 'stage_oa_maps (all)')

    targets_path = os.path.join(STAGING_MAPS, '_import_targets.json')
    if QUICK:
        os.makedirs(STAGING_MAPS, exist_ok=True)
        with open(targets_path, 'w') as f:
            json.dump(QUICK_MAPS, f)
    elif os.path.isfile(targets_path):
        os.remove(targets_path)

    run_editor(os.path.join(HERE, 'ImportOAAssets.py'), 'ImportOAAssets')
    run_editor(os.path.join(HERE, 'ImportOAMaps.py'),
               'ImportOAMaps' + (' (quick)' if QUICK else ' (all)'))

    for script in ('CreateMainMenu.py', 'CreateMovementGym.py', 'CreateCrossfire.py',
                   'CreateCTFArena.py', 'CreateSargeViewer.py'):
        run_editor(os.path.join(HERE, script), script)

    run_editor(os.path.join(HERE, 'RepairVisualPresentation.py'), 'Visual presentation',
               required_markers=['PRESENTATION_PASS'])

    print('[regen] === smoke matrix (ffa/tdm/duel/ctf) ===')
    run_match('DM_Crossfire?game=ffa?fraglimit=10?warmup=0?bots=3', 'smoke: FFA', 'MATCH OVER')
    run_match('DM_Crossfire?game=tdm?fraglimit=10?warmup=0?bots=4', 'smoke: TDM', 'MATCH OVER')
    run_match('DM_Crossfire?game=duel?fraglimit=10?warmup=0?bots=2', 'smoke: Duel', 'MATCH OVER')
    run_match('CTF_Face?game=ctf?capturelimit=1?warmup=0?bots=4', 'smoke: CTF', 'MATCH OVER')

    print('[regen] === ALL STAGES PASSED ===')
    for label, elapsed, ok in _stage_times:
        print(f'  {"OK " if ok else "FAIL"}  {elapsed:7.1f}s  {label}')


if __name__ == '__main__':
    main()
