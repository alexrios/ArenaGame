"""Exercise packaged presentation paths and collect DX12 SM6 stable PSOs.
Coverage runs are capped at 120 FPS and are not performance benchmarks. Run with the
Editor/PIE closed. Uses real standalone training abilities; never drives a network match.
"""
import argparse,hashlib,json,pathlib,re,shutil,struct,subprocess,time
p=argparse.ArgumentParser()
p.add_argument('executable');p.add_argument('--output',required=True)
p.add_argument('--engine',default='C:/Program Files/Epic Games/UE_5.8/Engine')
p.add_argument('--cases',nargs='+',help='Optional exact scenario names, for focused validation after recooking')
p.add_argument('--expand',action='store_true',help='Write a stable cache using shader keys from the matching cook')
a=p.parse_args();root=pathlib.Path(__file__).resolve().parents[1];exe=pathlib.Path(a.executable).resolve();out=pathlib.Path(a.output).resolve()
if out.exists() and any(out.iterdir()):p.error('--output must be new or empty')
out.mkdir(parents=True,exist_ok=True);collected=exe.parents[2]/'Saved/CollectedPSOs'
keys=out/'keys';keys.mkdir()
source_keys=root/'Saved/Cooked/Windows/ArenaGame/Metadata/PipelineCaches'
for src in source_keys.glob('*PCD3D_SM6.shk'):shutil.copy2(src,keys/src.name)
provenance={'executable':str(exe),'executable_sha256':hashlib.sha256(exe.read_bytes()).hexdigest(),'keys':{f.name:hashlib.sha256(f.read_bytes()).hexdigest() for f in keys.glob('*.shk')}}
(out/'provenance.json').write_text(json.dumps(provenance,indent=2))
start=time.time();results=[]
cases=[]
for profile in ['Quality','Balanced','Competitive']:
    for level in ['L_MainMenu','CTF_Face','DM_Crossfire','L_TrainingCenter','L_TestRange']:
        cases.append((profile,level,1))
cases += [('Quality',level,1) for level in ['L_MovementGym','OA/aggressor','OA/oa_bases3']]
cases += [('Quality','L_TestRange',0),('Quality','L_TrainingCenter',0)]
def case_name(profile,level,native):return profile+'_'+level.replace('/','_')+('_legacy' if not native else '')
if a.cases:
    unknown=set(a.cases)-{case_name(*case) for case in cases}
    if unknown:p.error('Unknown scenarios: '+', '.join(sorted(unknown)))
    cases=[case for case in cases if case_name(*case) in a.cases]
for profile,level,native in cases:
    name=profile+'_'+level.replace('/','_')+('_legacy' if not native else '')
    case=out/name;case.mkdir();q=profile=='Quality';tier={'Competitive':1,'Balanced':2,'Quality':3}[profile]
    commands=[f'sg.{group}Quality {tier}' for group in ['ViewDistance','AntiAliasing','Shadow','PostProcess','Effects','Foliage','Shading']]
    commands += [f'sg.TextureQuality {3 if q else 2}',f'sg.GlobalIlluminationQuality {2 if q else 0}',f'sg.ReflectionQuality {2 if q else 1}',
        f'r.DynamicGlobalIlluminationMethod {1 if q else 0}',f'r.ReflectionMethod {1 if q else 2}',f'r.AntiAliasingMethod {2 if tier==1 else 4}',
        'r.SetRes 1920x1080w','r.ScreenPercentage 100','r.MotionBlurQuality 0','r.DefaultFeature.MotionBlur 0','r.VSync 0','t.MaxFPS 120',f'r.Shadow.Virtual.Enable {int(q)}']
    roster=level=='L_TestRange';training=level=='L_TrainingCenter';menu=level=='L_MainMenu'
    frames=3000 if training else 1000
    timed=['200:Arena.Assets.Validate','550:obj gc','650:Arena.Assets.Validate']
    if roster:timed += ['100:Arena.Benchmark.Roster']
    elif level=='CTF_Face':timed += ['100:BugItGo 900 -1700 90 -5 30 0']
    elif level=='DM_Crossfire':timed += ['100:BugItGo 0 -2700 1900 -25 90 0']
    if training:
        timed += ['100:BugItGo -600 0 90 0 0 0']
        for slot in range(1,9):
            frame=300+(slot-1)*300
            timed += [f'{frame}:Arena.Benchmark.Weapon {slot}',f'{frame+100}:Arena.Benchmark.Weapon fire',f'{frame+101}:Shot filename='+str(case/f'weapon_{slot}_')]
        timed += ['2600:obj gc','2700:Arena.Assets.Validate']
    timed += ['800:Shot filename='+str(case/'view_'),f'{frames-100}:r.ShaderPipelineCache.Save']
    timed.sort(key=lambda item:int(item.split(':',1)[0]))
    bots=0 if roster or training or menu else 7
    mode='ctf' if level in ('CTF_Face','OA/oa_bases3') else 'ffa'
    url='/Game/Arena/Maps/'+level+(f'?game={mode}?bots={bots}?warmup=0?timelimit=0' if not training and not menu else '?bots=0?warmup=0?timelimit=0')
    logpath=case/'runtime.log'
    args=[str(exe),url,'-RenderOffscreen','-unattended','-windowed','-ResX=1920','-ResY=1080','-logPSO',
        '-ini:Engine:[SystemSettings]:Arena.Visual.NativeRig='+str(native),'-ini:Engine:[SystemSettings]:r.PSOPrecache.Validation=2',
        '-LogCmds=LogPSOHitching Verbose','-ini:Engine:[SystemSettings]:r.PSO.RuntimeCreationHitchThreshold=2','-csvNoProcessingThread','-csvAllCategoriesDisabled','-csvCategories=GLOBAL,PSO','-csvCaptureFrames='+str(frames),'-csvGpuStats','-csvCompression=0','-ExitAfterCsvProfiling',
        '-ExecCmds='+','.join(commands),'-csvExecCmds='+','.join(timed),'-abslog='+str(logpath)]
    (case/'command.json').write_text(json.dumps(args,indent=2));begin=time.monotonic()
    with (case/'process.log').open('w') as output:
        proc=subprocess.run(args,cwd=root,stdout=output,stderr=subprocess.STDOUT,timeout=180,creationflags=subprocess.CREATE_NO_WINDOW)
    log=logpath.read_text(encoding='utf-8-sig',errors='replace');assert proc.returncode==0,(name,proc.returncode)
    bad=['Failed to find object','missing usage flag','No SkeletalMesh for Component','Invalid Lod 0','Handled ensure','Fatal error:',
        '[ArenaAssets] preparation failed','[ArenaAssets] missing resident asset','[ArenaWeaponProbe] fire blocked','[ArenaWeaponProbe] unknown']
    assert not any(x in log for x in bad),'Runtime error: '+name
    validations=re.findall(r'\[ArenaAssets\] validation ready=(\d) failed=(\d) missing=(\d+)',log)
    assert len(validations)>=(3 if training else 2) and all(v==('1','0','0') for v in validations),(name,validations)
    assert re.search(r'\[ArenaAssets\] ready assets=\d+ elapsed_ms=',log),'No asset readiness: '+name
    if not menu:assert re.search(r'\[ArenaLoad\] world_ready .+ presentation_ready=1',log),'World started before resources: '+name
    if roster:assert f'[ArenaRoster] characters=22 native={native} active_native={22*native}' in log,'Roster: '+name
    if training:
        assert '[ArenaTraining] ready: solo, eight weapons, automatic supplies, no limits' in log,'Training mode missing'
        for slot in range(1,9):assert f'[ArenaWeaponProbe] fire slot={slot} activated=1' in log,'Weapon missing: '+name+':'+str(slot)
    shots=list(case.glob('view_*.png'));assert shots,'No screenshot: '+name
    assert struct.unpack('>II',shots[-1].read_bytes()[16:24])==(1920,1080),'Wrong resolution: '+name
    result={'case':name,'exit_code':proc.returncode,'elapsed_seconds':time.monotonic()-begin,'validations':len(validations),
        'asset_ready':re.findall(r'\[ArenaAssets\] ready .+',log),'world_ready':re.findall(r'\[ArenaLoad\] world_ready .+',log),
        'runtime_pso_hitches_over_2ms':len(re.findall(r'Runtime (?:graphics|compute) PSO creation hitch',log)),
        'late_psos':len(re.findall(r'PSOPrecachingState:\s+Too Late',log)),'missed_psos':len(re.findall(r'PSOPrecachingState:\s+Missed',log))}
    results.append(result);(out/'coverage.json').write_text(json.dumps(results,indent=2));print(json.dumps(result),flush=True)
records=out/'records';records.mkdir()
for src in collected.glob('*.rec.upipelinecache'):
    if src.stat().st_mtime>=start-1:shutil.copy2(src,records/src.name)
assert list(records.glob('*.rec.upipelinecache')),'No recorded PSOs; check ShaderPipelineCache settings'
if a.expand:
    assert list(keys.glob('*PCD3D_SM6.shk')),'Cook with stable shader keys first'
    dest=root/'Build/Windows/PipelineCaches/ArenaCoverage_ArenaGame_PCD3D_SM6.spc';dest.parent.mkdir(parents=True,exist_ok=True)
    args=[str(pathlib.Path(a.engine)/'Binaries/Win64/UnrealEditor-Cmd.exe'),str(root/'ArenaGame.uproject'),'-run=ShaderPipelineCacheTools','expand',
        str(records/'*.rec.upipelinecache'),str(keys/'*PCD3D_SM6.shk'),str(dest),'-unattended','-NullRHI','-nosound','-ModelContextProtocolPort=8002']
    (out/'expand_command.json').write_text(json.dumps(args,indent=2))
    with (out/'expand.log').open('w') as log:proc=subprocess.run(args,cwd=root,stdout=log,stderr=subprocess.STDOUT,timeout=300,creationflags=subprocess.CREATE_NO_WINDOW)
    assert proc.returncode==0 and dest.is_file() and dest.stat().st_size>0,'Stable PSO expansion failed; see expand.log'
    print('Stable PSO cache: '+str(dest),flush=True)
