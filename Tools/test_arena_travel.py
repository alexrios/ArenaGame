"""Packaged session lifecycle/PSO diagnostic. Capped, with deliberate GC: not an FPS benchmark."""
import argparse,json,pathlib,re,shutil,struct,subprocess
p=argparse.ArgumentParser();p.add_argument('executable');p.add_argument('--output',required=True)
p.add_argument('--keep-global-compute',type=int,choices=[0,1],help='Startup-only A/B override; default uses project settings')
a=p.parse_args();exe=pathlib.Path(a.executable).resolve();out=pathlib.Path(a.output).resolve()
if out.exists() and any(out.iterdir()):p.error('--output must be new or empty')
out.mkdir(parents=True,exist_ok=True)
commands=['sg.'+group+'Quality 3' for group in ['ViewDistance','AntiAliasing','Shadow','PostProcess','Effects','Foliage','Shading','Texture']]
commands += ['sg.GlobalIlluminationQuality 2','sg.ReflectionQuality 2','r.DynamicGlobalIlluminationMethod 1','r.ReflectionMethod 1','r.AntiAliasingMethod 4',
    'r.SetRes 1920x1080w','r.ScreenPercentage 100','r.MotionBlurQuality 0','r.DefaultFeature.MotionBlur 0','r.VSync 0','t.MaxFPS 120','r.Shadow.Virtual.Enable 1']
timed=['200:Arena.Assets.Validate','300:obj gc','400:Arena.Assets.Validate',
    '500:open /Game/Arena/Maps/CTF_Face?game=ctf?bots=7?warmup=0?timelimit=0',
    '700:Arena.Assets.Validate','800:obj gc','900:Arena.Assets.Validate',
    '1200:open /Game/Arena/Maps/L_TrainingCenter?game=/Script/ArenaGameplay.ArenaTrainingGameMode?bots=0?warmup=0?timelimit=0',
    '1400:Arena.Assets.Validate','1500:obj gc','1600:Arena.Assets.Validate','1700:Arena.Benchmark.Weapon 5','1850:Arena.Benchmark.Weapon fire',
    '1900:Shot filename='+str(out/'training_'),
    '2400:open /Game/Arena/Maps/DM_Crossfire?game=ffa?bots=7?warmup=0?timelimit=0',
    '2600:Arena.Assets.Validate','2700:obj gc','2800:Arena.Assets.Validate',
    '3100:open /Game/Arena/Maps/L_MainMenu?game=/Script/ArenaUI.ArenaMenuGameMode?bots=0',
    '3300:Arena.Assets.Validate','3400:obj gc','3500:Arena.Assets.Validate','3600:Shot filename='+str(out/'menu_')]
args=[str(exe),'/Game/Arena/Maps/L_MainMenu?bots=0?warmup=0?timelimit=0','-RenderOffscreen','-unattended','-windowed','-ResX=1920','-ResY=1080',
    '-ini:Engine:[SystemSettings]:Arena.Visual.NativeRig=1','-ini:Engine:[SystemSettings]:r.PSOPrecache.Validation=2',
    '-LogCmds=LogPSOHitching Verbose','-ini:Engine:[SystemSettings]:r.PSO.RuntimeCreationHitchThreshold=2',
    '-csvNoProcessingThread','-csvAllCategoriesDisabled','-csvCategories=GLOBAL,PSO','-csvGpuStats','-csvCompression=0','-csvCaptureFrames=3800','-ExitAfterCsvProfiling',
    '-ExecCmds='+','.join(commands),'-csvExecCmds='+','.join(timed),'-abslog='+str(out/'runtime.log')]
if a.keep_global_compute is not None:args+=['-ini:Engine:[SystemSettings]:r.PSOPrecache.KeepGlobalComputePSOsInMemory='+str(a.keep_global_compute)]
(out/'command.json').write_text(json.dumps(args,indent=2))
with (out/'process.log').open('w') as f:proc=subprocess.run(args,stdout=f,stderr=subprocess.STDOUT,timeout=180,creationflags=subprocess.CREATE_NO_WINDOW)
log=(out/'runtime.log').read_text(encoding='utf-8-sig',errors='replace');assert proc.returncode==0,proc.returncode
assert not any(x in log for x in ['Failed to find object','Handled ensure','Fatal error:','Assertion failed:','[ArenaAssets] preparation failed','[ArenaAssets] missing resident asset','[ArenaWeaponProbe] fire blocked'])
assert len(re.findall(r'\[ArenaAssets\] ready assets=',log))==1,'Session prepared more than once'
validations=re.findall(r'\[ArenaAssets\] validation ready=(\d) failed=(\d) missing=(\d+)',log)
assert len(validations)==10 and all(x==('1','0','0') for x in validations),validations
worlds=re.findall(r'\[ArenaLoad\] world_ready map=(\w+) elapsed_ms=([\d.]+) presentation_ready=(\d) pending_psos=(\d+)',log)
assert [w[0] for w in worlds]==['L_MainMenu','CTF_Face','L_TrainingCenter','DM_Crossfire','L_MainMenu'],worlds
assert all(w[2]=='1' for w in worlds[1:]),worlds
assert '[ArenaWeaponProbe] fire slot=5 activated=1' in log
for prefix in ['training_','menu_']:
    shots=list(out.glob(prefix+'*.png'));assert shots,prefix
    assert struct.unpack('>II',shots[-1].read_bytes()[16:24])==(1920,1080)
paths=re.findall(r'Writing CSV to file : (.+)',log);assert paths
csv=pathlib.Path(paths[-1].strip());csv=csv if csv.is_absolute() else exe.parent/csv;shutil.copyfile(csv,out/'lifecycle.csv')
hitches=[]
for line in log.splitlines():
    m=re.search(r'Runtime (graphics|compute) PSO creation hitch \(([\d.]+) msec\)',line)
    if m:
        frame=re.search(r'CsvFrame (\d+)',line)
        hitches.append({'kind':m[1],'ms':float(m[2]),'csv_frame':int(frame[1]) if frame else None})
result={'exit_code':proc.returncode,'worlds':[{'map':w[0],'load_ms':float(w[1]),'ready':int(w[2]),'pending_psos':int(w[3])} for w in worlds],
    'resource_validations':len(validations),'startup_keep_global_compute_override':a.keep_global_compute,'runtime_pso_hitches_over_2ms':hitches,
    'note':'Fresh process, warm OS/driver cache, 1080p Quality capped at 120 FPS, audio on, forced GC and screenshots. PSO creation durations are not equivalent to frame stalls.'}
(out/'summary.json').write_text(json.dumps(result,indent=2));print(json.dumps({'worlds':len(worlds),'validations':len(validations),'pso_hitches_over_2ms':len(hitches),'max_pso_ms':max((h['ms'] for h in hitches),default=0)}),flush=True)
