"""Measure a packaged Windows build with Unreal CSV, explicit quality and native resolution.
Close PIE and other GPU workloads first. Captures bots from a spawn camera; this is a
repeatable smoke benchmark, not a representative worst-case competitive match.
"""
import argparse,pathlib,subprocess,re,json,shutil,time,struct
from analyze_arena_csv import summarize
p=argparse.ArgumentParser();p.add_argument('executable');p.add_argument('--output',required=True);p.add_argument('--frames',type=int,default=4800);p.add_argument('--warmup',type=int,default=1200)
p.add_argument('--width',type=int,default=1920);p.add_argument('--height',type=int,default=1080);p.add_argument('--profiles',nargs='+',default=['Competitive','Balanced','Quality'])
a=p.parse_args();exe=pathlib.Path(a.executable).resolve();out=pathlib.Path(a.output).resolve();out.mkdir(parents=True,exist_ok=True)
results={}
for name in a.profiles:
    level={'Competitive':1,'Balanced':2,'Quality':3}[name]
    quality=name=='Quality'
    commands=[f'sg.{group}Quality {level}' for group in ['ViewDistance','AntiAliasing','Shadow','PostProcess','Effects','Foliage','Shading']]
    commands += [f'sg.TextureQuality {3 if quality else 2}',f'sg.GlobalIlluminationQuality {2 if quality else 0}',f'sg.ReflectionQuality {2 if quality else 1}',
      f'r.DynamicGlobalIlluminationMethod {1 if quality else 0}',f'r.ReflectionMethod {1 if quality else 2}',f'r.AntiAliasingMethod {2 if level==1 else 4}',
      f'r.SetRes {a.width}x{a.height}w','r.ScreenPercentage 100','r.MotionBlurQuality 0','r.DefaultFeature.MotionBlur 0','r.VSync 0','t.MaxFPS 0']
    logfile=out/(name+'.log')
    args=[str(exe),'/Game/Arena/Maps/CTF_Face?game=ctf?bots=7?warmup=0?timelimit=0','-RenderOffscreen','-csvNoProcessingThread','-unattended','-nosound','-windowed',f'-ResX={a.width}',f'-ResY={a.height}',
      f'-csvCaptureFrames={a.frames}','-csvGpuStats','-csvCompression=0','-ExitAfterCsvProfiling',f'-csvMetadata=variant={name}',
      '-ExecCmds='+','.join(commands),'-csvExecCmds=800:Shot filename='+str(out/(name+'_view_')),'-abslog='+str(logfile)]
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
    assert not any(message in log for message in ('missing usage flag','Failed to find object','No SkeletalMesh for Component','Fatal error:')),'Cooked asset/runtime error: '+name
    assert log.count('[Arena] bot joined:')==7,'Bot count mismatch: '+name
    result=summarize(target,a.warmup);assert result['measured_frames']==a.frames-a.warmup,result
    result.update({'width':a.width,'height':a.height,'render_scale':100,'profile':name,'exit_code':process.returncode,'elapsed_seconds':time.monotonic()-start})
    assert process.returncode==0,(name,process.returncode)
    results[name]=result
    (out/(name+'_summary.json')).write_text(json.dumps(result,indent=2))
    print(name,json.dumps(result['timings_ms']),flush=True)
(out/'summary.json').write_text(json.dumps(results,indent=2))
