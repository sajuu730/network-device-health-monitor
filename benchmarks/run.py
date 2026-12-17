import subprocess,time,urllib.request,json,platform,sys
from pathlib import Path
root=Path(__file__).resolve().parents[1]
build=Path(sys.argv[1]) if len(sys.argv)>1 else root/'build'
results=[]
for devices,rate in [(10000,20000),(50000,50000),(100000,100000)]:
 p=subprocess.Popen([str(build/'collector'),'19000','19100','4'],stdout=subprocess.DEVNULL)
 try:
  for _ in range(100):
   try: urllib.request.urlopen('http://127.0.0.1:19100/health',timeout=1);break
   except OSError:time.sleep(.05)
  t=time.monotonic(); output=subprocess.check_output([str(build/'simulator'),'127.0.0.1','19000',str(devices),str(rate),'3'],text=True); elapsed=time.monotonic()-t
  for _ in range(100):
   raw=urllib.request.urlopen('http://127.0.0.1:19100/metrics').read().decode(); m={k:float(v) for k,v in (line.rsplit(' ',1) for line in raw.splitlines() if not line.startswith('#'))}
   if m['telemetry_pending']==0:break
   time.sleep(.05)
  sent=int(output.split()[0].split('=')[1]); processed=int(m['telemetry_processed_total']); target=processed*.99
  p99=next((float(k.split('"')[1])*1000 for k,v in m.items() if k.startswith('telemetry_processing_seconds_bucket') and v>=target),None)
  results.append(dict(devices_target=devices,devices_seen=int(m['telemetry_devices']),target_eps=rate,sent=sent,processed=processed,elapsed_seconds=round(elapsed,3),processed_per_second=round(processed/elapsed),unprocessed=sent-processed,p99_bucket_upper_ms=p99,alerts=int(m['telemetry_alerts_total'])))
 finally:p.terminate();p.wait(timeout=10)
print(json.dumps({'platform':platform.platform(),'workers':4,'transport':'UDP loopback','results':results},indent=2))
