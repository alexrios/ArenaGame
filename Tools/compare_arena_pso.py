"""Compare global compute PSO retention on the same package, in 1/0/0/1 order.
This is a travel/GC diagnostic, not a steady FPS benchmark or a cold driver test.
"""
import argparse,csv,json,pathlib,statistics,subprocess,sys
p=argparse.ArgumentParser();p.add_argument('executable');p.add_argument('--output',required=True)
a=p.parse_args();exe=pathlib.Path(a.executable).resolve();out=pathlib.Path(a.output).resolve()
if out.exists() and any(out.iterdir()):p.error('--output must be new or empty')
out.mkdir(parents=True,exist_ok=True);results=[]
for i,value in enumerate([1,0,0,1]):
    dest=out/(str(i+1)+'_keep'+str(value))
    subprocess.run([sys.executable,str(pathlib.Path(__file__).with_name('test_arena_travel.py')),str(exe),'--output',str(dest),'--keep-global-compute',str(value)],check=True)
    result=json.loads((dest/'summary.json').read_text());memory=[]
    with (dest/'lifecycle.csv').open(encoding='utf-8-sig',newline='') as f:
        for row in csv.DictReader(f):
            try:memory.append(float(row['PhysicalUsedMB']))
            except (ValueError,KeyError,TypeError):pass
    h=result['runtime_pso_hitches_over_2ms'];late=[x for x in h if x['csv_frame'] is not None and x['csv_frame']>=200]
    result={'value':value,'exit_code':result['exit_code'],'validations':result['resource_validations'],'hitches_over_2ms':len(h),
        'max_pso_ms':max((x['ms'] for x in h),default=0),'after_startup_hitches':len(late),'after_startup_max_ms':max((x['ms'] for x in late),default=0),
        'physical_mb_mean':statistics.mean(memory),'physical_mb_peak':max(memory)}
    results.append(result);(out/'comparison.json').write_text(json.dumps(results,indent=2));print(json.dumps(result),flush=True)
