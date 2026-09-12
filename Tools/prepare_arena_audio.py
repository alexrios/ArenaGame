"""Convert original OA music to PCM WAV and stage announcer/teamplay audio for Unreal.
Usage: Python with soundfile installed: prepare_arena_audio.py PROJECT_ROOT
"""
import ast,json,pathlib,sys
root=pathlib.Path(sys.argv[1]);out=root/'Saved/Modernization/Audio';out.mkdir(parents=True,exist_ok=True)
localdeps=root/'Saved/Modernization/pydeps'
if localdeps.is_dir():sys.path.insert(0,str(localdeps))
import soundfile
source=root/'Saved/OpenArena/assets';rows=[]
tree=ast.parse((root/'Tools/stage_oa_assets.py').read_text(encoding='utf-8-sig'))
for node in tree.body:
    if isinstance(node,ast.Assign) and any(isinstance(t,ast.Name) and t.id in ('ANNOUNCER_SOUNDS','TEAMPLAY_SOUNDS') for t in node.targets):
        for path,name,folder in ast.literal_eval(node.value):
            src=source/path;assert src.is_file(),src
            rows.append({'source':str(src),'folder':folder,'name':name})
for src in sorted((source/'music').glob('OA*.ogg')):
    wav=out/(src.stem+'.wav');data,rate=soundfile.read(src);soundfile.write(wav,data,rate,subtype='PCM_16')
    rows.append({'source':str(wav),'folder':'Music','name':'M_'+src.stem})
(out/'manifest.json').write_text(json.dumps(rows,indent=2))
print('AUDIO_STAGED',len(rows))
