"""Interleave three native/legacy roster trials; preserve raw data and compare medians.
Run only after closing PIE, the editor and other GPU work. Requires a Development package.
"""
import argparse,pathlib,subprocess,sys,json,statistics
p=argparse.ArgumentParser();p.add_argument('executable');p.add_argument('--output',required=True);a=p.parse_args()
out=pathlib.Path(a.output).resolve();out.mkdir(parents=True,exist_ok=True);rows=[]
for trial in range(3):
    for native in ([0,1] if trial%2==0 else [1,0]):
        folder=out/('Trial'+str(trial+1)+('_Native' if native else '_Legacy'))
        command=[sys.executable,str(pathlib.Path(__file__).with_name('benchmark_arena.py')),a.executable,'--output',str(folder),'--roster','--native-rig',str(native)]
        folder.mkdir(parents=True,exist_ok=True)
        with open(folder/'harness.log','w') as log:
            result=subprocess.run(command,stdout=log,stderr=subprocess.STDOUT,creationflags=subprocess.CREATE_NO_WINDOW)
        assert result.returncode==0,(trial,native,result.returncode)
        values=json.loads((folder/'summary.json').read_text())
        rows.append({'trial':trial+1,'native':native,'profiles':values})
        (out/'trials.json').write_text(json.dumps(rows,indent=2))
summary={}
for profile in ['Competitive','Balanced','Quality']:
    groups={str(native):{} for native in [0,1]}
    for native in [0,1]:
        for metric in ['FrameTime','GameThreadTime','RenderThreadTime','RHIThreadTime','GPUTime']:
            groups[str(native)][metric]={stat:statistics.median(r['profiles'][profile]['timings_ms'][metric][stat] for r in rows if r['native']==native) for stat in ['mean','p95','p99']}
    memory={str(native):statistics.median(r['profiles'][profile]['memory_mb']['PhysicalUsedMB'] for r in rows if r['native']==native) for native in [0,1]}
    summary[profile]={'memory_physical_mb':memory,'legacy':groups['0'],'native':groups['1'],'frame_mean_reduction_percent':100*(1-groups['1']['FrameTime']['mean']/groups['0']['FrameTime']['mean'])}
(out/'comparison.json').write_text(json.dumps(summary,indent=2));print(json.dumps(summary,indent=2),flush=True)
