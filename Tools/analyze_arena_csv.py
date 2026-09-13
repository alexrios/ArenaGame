"""Summarize Unreal CSV captures after warmup; retain raw frames for reproducibility."""
import argparse, csv, json, statistics

def summarize(path, warmup=600):
    csv.field_size_limit(10000000)
    with open(path, newline='', encoding='utf-8-sig') as f:
        reader = csv.DictReader(f)
        rows = [r for r in reader if (r.get('FrameTime') or '').replace('.','',1).isdigit()]
    rows = rows[warmup:]
    result = {'file': str(path), 'warmup_frames': warmup, 'measured_frames': len(rows), 'timings_ms': {}}
    for key in ['FrameTime','GameThreadTime','RenderThreadTime','RHIThreadTime','GPUTime']:
        values = sorted(float(r[key]) for r in rows if r.get(key) and float(r[key]) > 0)
        if values:
            result['timings_ms'][key] = {'mean': statistics.fmean(values), 'p50': statistics.median(values), 'p95': values[int((len(values)-1)*.95)], 'p99': values[int((len(values)-1)*.99)]}
    timings = result['timings_ms']
    if 'FrameTime' in timings:
        result['average_fps'] = 1000 / timings['FrameTime']['mean']
        result['p99_fps'] = 1000 / timings['FrameTime']['p99']
    result['gpu_pass_means_ms'] = {k:statistics.fmean(float(r.get(k) or 0) for r in rows) for k in rows[0] if k and k.startswith('GPU/')} if rows else {}
    result['memory_mb'] = {k:statistics.fmean(float(r[k]) for r in rows if r.get(k)) for k in ['PhysicalUsedMB','VirtualUsedMB'] if rows and rows[0].get(k)}
    return result

if __name__ == '__main__':
    p=argparse.ArgumentParser(); p.add_argument('csv'); p.add_argument('--warmup',type=int,default=600); p.add_argument('--output')
    a=p.parse_args(); result=summarize(a.csv,a.warmup); text=json.dumps(result,indent=2)
    if a.output:
        with open(a.output,'w',encoding='utf-8') as f: f.write(text)
    print(text)
