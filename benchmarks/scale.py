"""Explicit sustained-load scenarios; outputs measurements, never assumed capacity."""
import argparse,json,subprocess,time,urllib.request,platform
from pathlib import Path
p=argparse.ArgumentParser()
p.add_argument('--build',default='build')
p.add_argument('--devices',type=int,default=1000000)
p.add_argument('--rate',type=int,default=50000)
p.add_argument('--seconds',type=int,default=60)
p.add_argument('--workers',type=int,default=4)
a=p.parse_args()
assert a.devices>0 and a.rate*a.seconds>=a.devices, 'duration must cover every device'
build=Path(a.build)
c=subprocess.Popen([str(build/'collector'),'19000','19100',str(a.workers)],stdout=subprocess.DEVNULL)
def scrape():
    with urllib.request.urlopen('http://127.0.0.1:19100/metrics',timeout=2) as r:
        return {k:float(v) for k,v in (x.rsplit(' ',1) for x in r.read().decode().splitlines() if not x.startswith('#'))}
try:
    for _ in range(100):
        try:scrape();break
        except OSError:time.sleep(.05)
    else:raise RuntimeError('collector not ready')
    start=time.monotonic()
    output=subprocess.check_output([str(build/'simulator'),'127.0.0.1','19000',str(a.devices),str(a.rate),str(a.seconds)],text=True,timeout=a.seconds*3+30)
    elapsed=time.monotonic()-start
    previous=None
    for _ in range(100):
        m=scrape()
        if m['telemetry_pending']==0 and m['telemetry_received_total']==previous:break
        previous=m['telemetry_received_total'];time.sleep(.1)
    else:raise RuntimeError('collector did not drain')
    sent=int(output.split()[0].split('=')[1]);processed=int(m['telemetry_processed_total'])
    count=m['telemetry_processing_seconds_count']
    bucket=next((float(k.split('"')[1])*1000 for k,v in m.items() if k.startswith('telemetry_processing_seconds_bucket') and v>=count*.99),None) if count else None
    print(json.dumps(dict(platform=platform.platform(),devices_target=a.devices,devices_seen=int(m['telemetry_devices']),workers=a.workers,offered_rate=a.rate,sent=sent,processed=processed,processed_per_second=processed/elapsed,loss_fraction=(sent-processed)/sent if sent else None,application_drops=int(m['telemetry_dropped_total']),p99_upper_ms=bucket if bucket is not None and bucket!=float('inf') else None,elapsed_seconds=elapsed),indent=2,allow_nan=False))
finally:
    c.terminate();c.wait(timeout=15)
