"""Measure a packaged Windows build with Unreal CSV, explicit quality and native resolution.
Close PIE and other GPU workloads first. Uses a Crossfire overview or CTF/training spawn camera; this is a
repeatable smoke benchmark, not a representative worst-case competitive match.
"""
import argparse,pathlib,subprocess,re,json,shutil,time,struct
from analyze_arena_csv import summarize
p=argparse.ArgumentParser();p.add_argument('executable');p.add_argument('--output',required=True);p.add_argument('--frames',type=int,default=4800);p.add_argument('--warmup',type=int,default=1200)
p.add_argument('--width',type=int,default=1920);p.add_argument('--height',type=int,default=1080);p.add_argument('--profiles',nargs='+',default=['Competitive','Balanced','Quality'])
p.add_argument('--map',choices=['CTF_Face','DM_Crossfire','L_TrainingCenter'],default='CTF_Face');p.add_argument('--roster',action='store_true');p.add_argument('--native-rig',type=int,choices=[0,1],default=1)
p.add_argument('--require-prepared',action='store_true',help='Require the runtime presentation manifest to be resident before gameplay')
p.add_argument('--shadow-method',choices=['preset','conventional','virtual'],default='preset')
p.add_argument('--camera',nargs=6,type=float,metavar=('X','Y','Z','PITCH','YAW','ROLL'),help='Reproducible BugItGo camera; overrides the map default')
a=p.parse_args();exe=pathlib.Path(a.executable).resolve();out=pathlib.Path(a.output).resolve();out.mkdir(parents=True,exist_ok=True)
if a.camera and a.roster:p.error('--camera cannot be combined with the fixed roster scenario')
results={}
for name in a.profiles:
    level={'Competitive':1,'Balanced':2,'Quality':3}[name]
    quality=name=='Quality'
    commands=[f'sg.{group}Quality {level}' for group in ['ViewDistance','AntiAliasing','Shadow','PostProcess','Effects','Foliage','Shading']]
    commands += [f'sg.TextureQuality {3 if quality else 2}',f'sg.GlobalIlluminationQuality {2 if quality else 0}',f'sg.ReflectionQuality {2 if quality else 1}',
      f'r.DynamicGlobalIlluminationMethod {1 if quality else 0}',f'r.ReflectionMethod {1 if quality else 2}',f'r.AntiAliasingMethod {2 if level==1 else 4}',
      f'r.SetRes {a.width}x{a.height}w','r.ScreenPercentage 100','r.MotionBlurQuality 0','r.DefaultFeature.MotionBlur 0','r.VSync 0','t.MaxFPS 0']
    virtual_shadows=quality if a.shadow_method=='preset' else a.shadow_method=='virtual'
    commands += ['Arena.Visual.NativeRig '+str(a.native_rig),'r.Shadow.Virtual.Enable '+str(int(virtual_shadows))]
    logfile=out/(name+'.log')
    map_url='/Game/Arena/Maps/L_TestRange?game=ffa?bots=0?warmup=0?timelimit=0' if a.roster else f'/Game/Arena/Maps/{a.map}?game={"ctf" if a.map=="CTF_Face" else "ffa"}?bots=7?warmup=0?timelimit=0'
    if a.map=='L_TrainingCenter' and not a.roster:
        map_url='/Game/Arena/Maps/L_TrainingCenter?bots=0?warmup=0?timelimit=0'
    setup='100:Arena.Benchmark.Roster,' if a.roster else '100:BugItGo 0 -2700 1900 -25 90 0,' if a.map=='DM_Crossfire' else ''
    if a.camera:
        setup='100:BugItGo '+' '.join(str(v) for v in a.camera)+','
    capture_commands=setup+'800:Shot filename='+str(out/(name+'_view_'))
    args=[str(exe),map_url,'-RenderOffscreen','-csvNoProcessingThread','-csvAllCategoriesDisabled','-csvCategories=GLOBAL','-unattended','-nosound','-windowed',f'-ResX={a.width}',f'-ResY={a.height}',
      f'-csvCaptureFrames={a.frames}','-csvGpuStats','-csvCompression=0','-ExitAfterCsvProfiling',f'-csvMetadata=variant={name}',
      '-ini:Engine:[SystemSettings]:Arena.Visual.NativeRig='+str(a.native_rig),'-ExecCmds='+','.join(commands),'-csvExecCmds='+capture_commands,'-abslog='+str(logfile)]
    (out/(name+'_command.json')).write_text(json.dumps(args,indent=2))
    start=time.monotonic()
    with open(out/(name+'_process.log'),'w') as log:
        process=subprocess.run(args,stdout=log,stderr=log,timeout=300,creationflags=subprocess.CREATE_NO_WINDOW)
    log=logfile.read_text(encoding='utf-8-sig',errors='replace')
    matches=re.findall(r'Writing CSV to file : (.+)',log);assert matches,'No CSV produced: '+name
    csvpath=pathlib.Path(matches[-1].strip())
    if not csvpath.is_absolute():csvpath=exe.parent/csvpath
    assert csvpath.is_file(),csvpath
    target=out/(name+'.csv');shutil.copyfile(csvpath,target)
    shots=sorted(out.glob(name+'_view_*.png'),key=lambda p:p.stat().st_mtime)
    assert shots,'No resolution evidence: '+name
    dimensions=struct.unpack('>II',shots[-1].read_bytes()[16:24]);assert dimensions==(a.width,a.height),dimensions
    assert not any(message in log for message in ('missing usage flag','Failed to find object','No SkeletalMesh for Component','Invalid Lod 0','Handled ensure','Fatal error:')),'Cooked asset/runtime error: '+name
    assert 'r.Shadow.Virtual.Enable = "'+str(int(virtual_shadows))+'"' in log,'Shadow method was not applied: '+name
    if a.roster:
        assert '[ArenaRoster] characters=22 native='+str(a.native_rig)+' active_native='+str(22*a.native_rig) in log,'Roster mismatch: '+name
        assert log.count('[Arena] bot joined:')==0,'Unexpected bots: '+name
    elif a.map=='L_TrainingCenter':
        assert '[ArenaTraining] ready: solo, eight weapons, automatic supplies, no limits' in log,'Training mode missing: '+name
        assert log.count('[Arena] bot joined:')==0,'Unexpected training bots: '+name
    else:
        assert log.count('[Arena] bot joined:')==7,'Bot count mismatch: '+name
        if a.map=='DM_Crossfire' and not a.camera:assert 'BugItGo to: X=0.000 Y=-2700.000 Z=1900.000' in log,'Overview camera command did not run: '+name
    if a.camera:
        assert 'BugItGo to: X=%.3f Y=%.3f Z=%.3f'%tuple(a.camera[:3]) in log,'Camera command did not run: '+name
    assert not re.search(r'(?:virtual shadow map|\[vsm\]|non-nanite vsm)[^\n]*overflow',log,re.I),'Virtual shadow overflow: '+name
    if a.require_prepared:
        assert re.search(r'\[ArenaAssets\] ready assets=\d+ elapsed_ms=',log),'Presentation resources not ready'
        assert re.search(r'\[ArenaLoad\] world_ready .+ presentation_ready=1',log),'Gameplay started before resource preparation'
        assert '[ArenaAssets] preparation failed' not in log and '[ArenaAssets] missing resident asset' not in log,'Presentation failure'
    result=summarize(target,a.warmup);assert result['measured_frames']==a.frames-a.warmup,result
    result.update({'width':a.width,'height':a.height,'render_scale':100,'profile':name,'scenario':'roster' if a.roster else 'training_targets' if a.map=='L_TrainingCenter' else 'ctf_bots' if a.map=='CTF_Face' else 'crossfire_bots','map':'L_TestRange' if a.roster else a.map,'shadow_method':'virtual' if virtual_shadows else 'conventional','camera':a.camera if a.camera else 'roster_fixed' if a.roster else 'crossfire_overview' if a.map=='DM_Crossfire' else 'spawn','native_rig':a.native_rig,'exit_code':process.returncode,'elapsed_seconds':time.monotonic()-start})
    assert process.returncode==0,(name,process.returncode)
    results[name]=result
    (out/(name+'_summary.json')).write_text(json.dumps(result,indent=2))
    print(name,json.dumps(result['timings_ms']),flush=True)
(out/'summary.json').write_text(json.dumps(results,indent=2))
