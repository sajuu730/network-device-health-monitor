"""Single-consumer durable spool relay; at-least-once Kafka publication."""
import json, os, random, time, signal, sys
from pathlib import Path

def sync_directory(path):
    fd=os.open(path,os.O_RDONLY|os.O_DIRECTORY)
    try:os.fsync(fd)
    finally:os.close(fd)

def atomic_json(path, value):
    tmp=path.with_suffix('.tmp')
    with tmp.open('w') as f:
        json.dump(value,f); f.flush(); os.fsync(f.fileno())
    os.replace(tmp,path);sync_directory(path.parent)

def deliver(path, publish, max_attempts=5, sleep=time.sleep):
    state=path.with_suffix('.retry')
    dlq=path.parent/'dlq'
    dlq.mkdir(exist_ok=True)
    try:
        event=json.loads(path.read_text())
        key=str(event['device_id'])
        assert event['event_id']==path.stem
    except (ValueError, KeyError, AssertionError) as exc:
        atomic_json(dlq/(path.stem+'.json'),{'raw':path.read_text(),'reason':str(exc)})
        path.unlink();sync_directory(path.parent)
        return 'dead_letter'
    attempts=json.loads(state.read_text())['attempts'] if state.exists() else 0
    while attempts<max_attempts:
        try:
            publish(key,event)
        except Exception as exc:
            attempts+=1
            atomic_json(state,{'attempts':attempts,'reason':str(exc)})
            if attempts<max_attempts:sleep(min(30,2**(attempts-1))+random.random())
        else:
            path.unlink();sync_directory(path.parent)
            state.unlink(missing_ok=True)
            return 'published'
    atomic_json(dlq/(path.stem+'.json'),{'event':event,'attempts':attempts,'reason':'retry budget exhausted'})
    path.unlink();sync_directory(path.parent)
    state.unlink(missing_ok=True)
    return 'dead_letter'

def main():
    from confluent_kafka import Producer
    import fcntl
    spool=Path(os.environ.get('ALERT_OUTBOX_DIR','/spool'))
    spool.mkdir(parents=True,exist_ok=True)
    lock=(spool/'.relay.lock').open('w')
    fcntl.flock(lock,fcntl.LOCK_EX|fcntl.LOCK_NB)
    producer=Producer({'bootstrap.servers':os.environ.get('KAFKA_BOOTSTRAP_SERVERS','kafka:9092'),'enable.idempotence':True,'acks':'all','message.timeout.ms':10000})
    topic=os.environ.get('KAFKA_ALERT_TOPIC','network-health-alerts')
    def publish(key,event):
        errors=[]
        producer.produce(topic,key=key,value=json.dumps(event),on_delivery=lambda err,msg:errors.append(err))
        if producer.flush(12)!=0 or len(errors)!=1 or errors[0] is not None:
            raise RuntimeError(str(errors) or 'delivery timeout')
    stopping=False
    def stop(*_):
        nonlocal stopping
        stopping=True
    signal.signal(signal.SIGTERM,stop);signal.signal(signal.SIGINT,stop)
    while not stopping:
        for path in sorted(spool.glob('*.json')):
            if stopping:break
            print(path.name,deliver(path,publish),flush=True)
        time.sleep(.25)

if __name__=='__main__':main()
