"""Build/cook/archive Arena with explicit dependencies, then audit the native IoStore manifest.
Run PrepareArenaRuntimeAssets.py inside the Editor after importing content. No CookAll.
"""
import argparse,csv,json,pathlib,re,subprocess,sys
p=argparse.ArgumentParser()
p.add_argument('--engine',default='C:/Program Files/Epic Games/UE_5.8/Engine')
p.add_argument('--output',required=True)
p.add_argument('--configuration',choices=['Development','Shipping'],default='Development')
p.add_argument('--skip-build',action='store_true')
a=p.parse_args()
root=pathlib.Path(__file__).resolve().parents[1];engine=pathlib.Path(a.engine);out=pathlib.Path(a.output).resolve()
if out.exists() and any(out.iterdir()):p.error('--output must be a new or empty archive directory')
if not (root/'Content/Arena/Runtime/DA_RuntimePresentation.uasset').is_file():p.error('Generate the runtime manifest inside Unreal first')
out.mkdir(parents=True,exist_ok=True)
dotnet=engine/'Binaries/ThirdParty/DotNet/10.0/win-x64/dotnet.exe'
def run(name,args):
    (out/(name+'_command.json')).write_text(json.dumps([str(x) for x in args],indent=2))
    with (out/(name+'.log')).open('w',encoding='utf-8') as log:
        result=subprocess.run([str(x) for x in args],cwd=root,stdout=log,stderr=subprocess.STDOUT,creationflags=subprocess.CREATE_NO_WINDOW)
    if result.returncode:raise RuntimeError(name+' failed; see '+str(out/(name+'.log')))
if not a.skip_build:
    run('Build',[dotnet,engine/'Binaries/DotNET/UnrealBuildTool/UnrealBuildTool.dll','ArenaGame','Win64',a.configuration,
                '-Project='+str(root/'ArenaGame.uproject'),'-WaitMutex','-NoHotReloadFromIDE','-UBARootDir='+str(root/'Saved/UnrealBuildAccelerator')])
run('Package',[dotnet,engine/'Binaries/DotNET/AutomationTool/AutomationTool.dll','BuildCookRun','-project='+str(root/'ArenaGame.uproject'),
 '-noP4','-platform=Win64','-clientconfig='+a.configuration,'-skipbuild','-cook','-stage','-pak','-archive','-archivedirectory='+str(out),
 '-unattended','-skipbuildeditor','-nocompileeditor','-AdditionalCookerOptions=-ModelContextProtocolPort=8002 -DisablePlugins=NNEDenoiser'])
container=out/'Windows/ArenaGame/Content/Paks/ArenaGame-Windows.utoc'
manifest=out/'cooked_manifest.csv'
run('IoStore',[engine/'Binaries/Win64/UnrealEditor-Cmd.exe',root/'ArenaGame.uproject','-run=IoStore','-List='+str(container),
 '-CSV='+str(manifest),'-unattended','-NullRHI','-nosound','-ModelContextProtocolPort=8002'])
with manifest.open(encoding='utf-8-sig',newline='') as f:rows=list(csv.DictReader(f,skipinitialspace=True))
packages={r['PackageName'].lower() for r in rows}
expected=['L_MainMenu','L_TrainingCenter','CTF_Face','DM_Crossfire','L_MovementGym','L_TestRange','OA/aggressor','OA/oa_bases3']
for m in expected:assert ('/Game/Arena/Maps/'+m).lower() in packages,'Missing map: '+m
assert '/game/arena/runtime/da_runtimepresentation' in packages,'Runtime manifest missing'
assert not any(x.startswith('/nnedenoiser/') for x in packages),'Offline denoiser content leaked into game'
for m in ['L_CharacterRepairReview','TempSkinReview','L_SargeViewer','__Empty']:
    assert ('/Game/Arena/Maps/'+m).lower() not in packages,'Review map leaked: '+m
summary={'configuration':a.configuration,'chunks':len(rows),'compressed_chunk_bytes':sum(int(r['CompressedSize']) for r in rows),
         'main_container_bytes':container.with_suffix('.ucas').stat().st_size,'maps':expected,
         'offline_denoiser_packages':0,'review_maps':0,'runtime_manifest':True}
cook_log=(out/'Package.log').read_text(encoding='utf-8-sig',errors='replace')
pso_counts=[{'total':int(t),'graphics':int(g),'compute':int(c),'raytracing':int(r)} for t,g,c,r in re.findall(r'Wrote (\d+) binary PSOs \(graphics: (\d+) compute: (\d+) RT: (\d+)\)',cook_log)]
summary['stable_pso_caches']=pso_counts
if list((root/'Build/Windows/PipelineCaches').glob('*ArenaGame_PCD3D_SM6.spc')):
    assert any(c['graphics']>0 for c in pso_counts),'Stable graphics PSOs were not built into this cook'
(out/'audit.json').write_text(json.dumps(summary,indent=2));print(json.dumps(summary,indent=2),flush=True)
