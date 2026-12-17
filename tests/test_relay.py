import json,tempfile,unittest,sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'alerts'))
from relay import deliver

class RelayTests(unittest.TestCase):
    def setUp(self):
        self.tmp=tempfile.TemporaryDirectory()
        self.path=Path(self.tmp.name)/'abc.json'
        self.path.write_text(json.dumps({'event_id':'abc','device_id':42}))
    def tearDown(self):self.tmp.cleanup()
    def test_retry_success(self):
        calls=[]
        def publish(key,event):
            calls.append(key)
            if len(calls)<3:raise OSError('broker offline')
        self.assertEqual(deliver(self.path,publish,sleep=lambda _:None),'published')
        self.assertEqual(calls,['42']*3)
        self.assertFalse(self.path.exists())
    def test_dlq(self):
        def publish(*_):raise OSError('offline')
        self.assertEqual(deliver(self.path,publish,2,lambda _:None),'dead_letter')
        self.assertEqual(json.loads((self.path.parent/'dlq/abc.json').read_text())['attempts'],2)
        self.assertFalse(self.path.exists())
    def test_restart_budget(self):
        self.path.with_suffix('.retry').write_text('{"attempts":4}')
        calls=[]
        def publish(*_):calls.append(1);raise OSError('offline')
        self.assertEqual(deliver(self.path,publish,5,lambda _:None),'dead_letter')
        self.assertEqual(len(calls),1)
    def test_poison(self):
        self.path.write_text('not JSON')
        self.assertEqual(deliver(self.path,lambda *_:self.fail('unexpected publish')),'dead_letter')
if __name__=='__main__':unittest.main()
