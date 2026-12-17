import concurrent.futures
import socket
import subprocess
import sys
import time
import urllib.request
from pathlib import Path

build = Path(sys.argv[1] if len(sys.argv)>1 else 'build')
def metrics(port):
    with urllib.request.urlopen(f'http://127.0.0.1:{port}/metrics', timeout=2) as r:
        return {k:float(v) for k,v in (line.rsplit(' ',1) for line in r.read().decode().splitlines() if not line.startswith('#'))}
def eventually(fn, timeout=10):
    deadline=time.monotonic()+timeout
    while time.monotonic()<deadline:
        try:
            value=fn()
            if value:return value
        except OSError:pass
        time.sleep(.03)
    raise AssertionError('condition timed out')
def port(kind):
    with socket.socket(socket.AF_INET,kind) as s:
        s.bind(('127.0.0.1',0))
        return s.getsockname()[1]
udp,http=port(socket.SOCK_DGRAM),port(socket.SOCK_STREAM)
p=subprocess.Popen([str(build/'collector'),str(udp),str(http),'4'],stdout=subprocess.PIPE,text=True)
def send(lines):
    with socket.socket(socket.AF_INET,socket.SOCK_DGRAM) as s:
        for line in lines:
            s.sendto(line.encode(),('127.0.0.1',udp))
            time.sleep(.001)
try:
    eventually(lambda:metrics(http))
    with socket.create_connection(('127.0.0.1',http),timeout=2) as s:
        s.sendall(b'GET /hea')
        time.sleep(.05)
        s.sendall(b'lth HTTP/1.1\r\nHost: localhost\r\n\r\n')
        assert b'200 OK' in s.recv(4096)
    send(['1 20 0 10']*8+['1 99 0 10','1 99 0 10','1 20 0 10','1 99 0 10','bad','2 20 -1 10'])
    eventually(lambda:metrics(http)['telemetry_received_total']==14)
    eventually(lambda:metrics(http)['telemetry_processed_total']==12)
    m=metrics(http)
    assert m['telemetry_alerts_total']==2 and m['telemetry_invalid_total']==2
    with concurrent.futures.ThreadPoolExecutor(max_workers=8) as ex:
        list(ex.map(lambda i:send([f'{i*100+j+1000} 20 0 10' for j in range(100)]),range(8)))
    eventually(lambda:metrics(http)['telemetry_processed_total']==812)
    m=metrics(http)
    assert m['telemetry_devices']==801 and m['telemetry_dropped_total']==0
    assert m['telemetry_pending']==0
    assert m['telemetry_processing_seconds_count']==812
finally:
    p.terminate()
    out,_=p.communicate(timeout=10)
    assert p.returncode==0,out
print('PASS: fragmented HTTP, malformed telemetry, alert transitions, concurrent senders, metrics, graceful shutdown')
