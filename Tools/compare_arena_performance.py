"""Alternating before/after measurements; do not run alongside Editor or other GPU work.
Reports variation instead of treating one favorable run as a proven FPS improvement.
Both executables must use the same content, camera and user-visible quality settings.
"""
import argparse,json,pathlib,statistics,subprocess,sys
p=argparse.ArgumentParser();p.add_argument('before');p.add_argument('after');p.add_argument('--output',required=True)
a=p.parse_args();out=pathlib.Path(a.output).resolve()
if out.exists() and any(out.iterdir()):p.error('--output must be new or empty')
out.mkdir(parents=True,exist_ok=True);tool=pathlib.Path(__file__).with_name('benchmark_arena.py');runs=[]
for index,variant in enumerate(['before','after','after','before','before','after']):
    dest=out/(str(index+1)+'_'+variant)
    args=[sys.executable,str(tool),str(pathlib.Path(getattr(a,variant)).resolve()),'--output',str(dest),'--profiles','Quality','--map','CTF_Face','--camera','900','-1700','90','-5','30','0']
    if variant=='after':args+=['--require-prepared']
    proc=subprocess.run(args,check=True)
    result=json.loads((dest/'Quality_summary.json').read_text());runs.append({'variant':variant,**result})
    (out/'runs.json').write_text(json.dumps(runs,indent=2))
summary={}
for variant in ['before','after']:
    group=[r for r in runs if r['variant']==variant];timings={}
    for thread in ['FrameTime','GameThreadTime','RenderThreadTime','RHIThreadTime','GPUTime']:
        timings[thread]={}
        for metric in ['mean','p95','p99']:
            values=[r['timings_ms'][thread][metric] for r in group]
            timings[thread][metric]={'median':statistics.median(values),'min':min(values),'max':max(values)}
    summary[variant]={'runs':len(group),'timings_ms':timings,'physical_used_mb_median':statistics.median(r['memory_mb']['PhysicalUsedMB'] for r in group)}
summary['method']='ABBAAB, 1920x1080 native Quality, CTF 7 bots, fixed camera, 4800 frames, 1200 warmup, fresh processes with warm OS/driver caches; stationary offscreen smoke, not input latency or worst-case match.'
(out/'comparison.json').write_text(json.dumps(summary,indent=2));print(json.dumps(summary,indent=2))
