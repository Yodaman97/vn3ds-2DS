"""Real updater core and TLS transport against controlled local HTTPS fixtures."""
import hashlib, http.server, os, pathlib, shutil, ssl, struct, subprocess, tempfile, threading, unittest
ROOT = pathlib.Path(__file__).resolve().parents[1]
MARKER = b"VN3DS-2DS:fork-executable:1"
def executable(payload=b'old', marker=True):
    data = (MARKER if marker else b'upstream') + payload
    data = data.ljust(128,b'\0')
    return struct.pack('<4sHH6I',b'3DSX',32,8,0,0,128,0,0,0)+b'\0'*24+data
class Tests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.temp=tempfile.TemporaryDirectory(); cls.root=pathlib.Path(cls.temp.name)
        cls.exe=cls.root/'driver'
        subprocess.run(['cc','-std=gnu11','-g','-Wall','-Wextra','-DVN_UPDATE_TEST','-Iengine/source',
            'tests/stability/update_driver.c','engine/source/update_core.c','engine/source/update_http.c',
            'engine/source/sha256.c','-lcurl','-o',str(cls.exe)],cwd=ROOT,check=True)
        cls.flow=cls.root/'flow'
        subprocess.run(['cc','-std=gnu11','-g','-DVN_UPDATE_TEST','-Iengine/source',
            'tests/stability/update_flow.c','engine/source/update.c','engine/source/update_core.c',
            'engine/source/update_http.c','engine/source/sha256.c','-lcurl','-lpthread','-o',str(cls.flow)],cwd=ROOT,check=True)
        cls.cert=cls.root/'cert.pem'; key=cls.root/'key.pem'
        subprocess.run(['openssl','req','-x509','-newkey','rsa:2048','-nodes','-keyout',str(key),'-out',str(cls.cert),
            '-days','1','-subj','/CN=127.0.0.1','-addext','subjectAltName=IP:127.0.0.1'],check=True,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
        class Handler(http.server.BaseHTTPRequestHandler):
            def log_message(self,*a): pass
            def do_GET(self):
                if self.path=='/redirect':
                    self.send_response(302);self.send_header('Location','http://127.0.0.1/unsafe');self.end_headers();return
                body=b'verified fixture'
                if self.path=='/player': body=executable(b'new')
                if self.path=='/manifest':
                    data=executable(b'new')
                    body=('vn3ds-2ds-update-1 Yodaman97/vn3ds-2DS development v0.3.4-test '+str(len(data))+' '+hashlib.sha256(data).hexdigest()+' 0\ncontrolled fixture notes\n').encode()
                self.send_response(200);self.send_header('Content-Length',str(len(body)+(10 if self.path=='/cut' else 0)))
                self.end_headers();self.wfile.write(body)
        cls.server=http.server.ThreadingHTTPServer(('127.0.0.1',0),Handler)
        ctx=ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER);ctx.load_cert_chain(cls.cert,key)
        cls.server.socket=ctx.wrap_socket(cls.server.socket,server_side=True)
        cls.thread=threading.Thread(target=cls.server.serve_forever,daemon=True);cls.thread.start()
    @classmethod
    def tearDownClass(cls): cls.server.shutdown();cls.server.server_close();cls.thread.join();cls.temp.cleanup()
    def setUp(self): self.case=pathlib.Path(tempfile.mkdtemp(dir=self.root));self.self=self.case/'vn3ds.3dsx';self.stage=pathlib.Path(str(self.self)+'.download')
    def run_driver(self,*args,ok=True,trust=True):
        env=dict(os.environ);env['NO_PROXY']='127.0.0.1'
        if trust: env['VN_UPDATE_TEST_CA']=str(self.cert)
        else: env.pop('VN_UPDATE_TEST_CA',None)
        r=subprocess.run([str(self.exe),*map(str,args)],env=env,capture_output=True,text=True,timeout=25)
        self.assertEqual(r.returncode,0 if ok else 1,r.stdout+r.stderr);return r
    def write_pair(self): self.self.write_bytes(executable());self.stage.write_bytes(executable(b'new'))
    def test_install_and_recover(self):
        self.write_pair();old=self.self.read_bytes();new=self.stage.read_bytes()
        self.run_driver('install',self.self,self.stage,1000000)
        self.assertEqual(self.self.read_bytes(),new);self.assertEqual(pathlib.Path(str(self.self)+'.previous.3dsx').read_bytes(),old)
        self.run_driver('recover',self.self,0);self.assertEqual(self.self.read_bytes(),new)
        self.run_driver('recover',self.self,1);self.assertEqual(self.self.read_bytes(),old)
    def test_rejected_downloads(self):
        for corrupt,space,sha in [(True,1000000,None),(False,1,None),(False,1000000,'0'*64)]:
            self.write_pair();old=self.self.read_bytes()
            if corrupt:self.stage.write_bytes(executable(marker=False))
            args=['install',self.self,self.stage,space]+([sha] if sha else [])
            self.run_driver(*args,ok=False);self.assertEqual(self.self.read_bytes(),old)
    def test_interrupted_install(self):
        self.write_pair();old=self.self.read_bytes();new=self.stage.read_bytes()
        # Persisted journal + backup, power loss before second rename.
        journal=pathlib.Path(str(self.self)+'.update-journal')
        journal.write_text('vn3ds-2ds-journal-1 '+hashlib.sha256(old).hexdigest()+' '+hashlib.sha256(new).hexdigest()+'\n')
        self.self.rename(str(self.self)+'.previous.3dsx')
        self.run_driver('recover',self.self,0);self.assertEqual(self.self.read_bytes(),old)
    def test_corrupted_backup(self):
        self.write_pair();self.run_driver('install',self.self,self.stage,1000000);current=self.self.read_bytes()
        pathlib.Path(str(self.self)+'.previous.3dsx').write_bytes(b'bad')
        self.run_driver('recover',self.self,1,ok=False);self.assertEqual(self.self.read_bytes(),current)
    def test_manifest(self):
        good='vn3ds-2ds-update-1 Yodaman97/vn3ds-2DS development v0.3.4-test 1024 '+'a'*64+' 0\nNotes\n'
        variants=[(good,True),(good.replace('Yodaman97','arminjamak'),False),(good.replace('v0.3.4-test','v0.4.1-test'),False),
            (good.replace('v0.3.4-test','v0.3.x'),False),(good.replace('1024','999999999'),False),
            (good.replace('development','stable').replace('-test',''),False)]
        for content,ok in variants:
            p=self.case/'manifest';p.write_text(content);self.run_driver('manifest',p,'development' if 'development' in content else 'stable',ok=ok)
        p.write_text(good.replace('development','stable').replace('-test','').replace(' 0\n',' 1\n'));self.run_driver('manifest',p,'stable')
    def test_tls_and_network_failures(self):
        url=f'https://127.0.0.1:{self.server.server_port}'
        self.run_driver('https',url+'/ok',self.stage);self.assertEqual(self.stage.read_bytes(),b'verified fixture')
        self.run_driver('https',url+'/ok',self.stage,ok=False,trust=False);self.assertFalse(self.stage.exists())
        self.run_driver('https',url+'/cut',self.stage,ok=False);self.assertFalse(self.stage.exists())
        self.run_driver('https',url+'/redirect',self.stage,ok=False)
        self.run_driver('https','http://127.0.0.1/test',ok=False)
        self.run_driver('https','https://127.0.0.1:1/down',ok=False)
    def test_ui_controls(self):
        exe=self.case/'ui'
        subprocess.run(['cc','-std=gnu11','-Iengine/source','tests/stability/update_ui_driver.c',
            'engine/source/update_ui.c','-o',str(exe)],cwd=ROOT,check=True)
        subprocess.run([str(exe)],check=True)
    def test_manifest_tool(self):
        self.self.write_bytes(executable());notes=self.case/'notes';notes.write_text('fixture notes')
        manifest=self.case/'update.txt'
        cmd=['python3',str(ROOT/'tools/build/make_update_manifest.py'),str(self.self),'--version','v0.3.3-test',
             '--channel','development','--notes',str(notes),'--output',str(manifest)]
        subprocess.run(cmd,check=True,capture_output=True)
        self.run_driver('manifest',manifest,'development')
        cmd[cmd.index('v0.3.3-test')]='v0.3.3';cmd[cmd.index('development')]='stable'
        self.assertNotEqual(subprocess.run(cmd,capture_output=True).returncode,0)
    def test_worker_lifecycle(self):
        old=executable();self.self.write_bytes(old)
        env=dict(os.environ,NO_PROXY='127.0.0.1',VN_UPDATE_TEST_CA=str(self.cert),VN_UPDATE_TEST_BASE=f'https://127.0.0.1:{self.server.server_port}')
        subprocess.run([str(self.flow),str(self.case),str(self.self)],env=env,check=True,timeout=30)
        self.assertEqual(self.self.read_bytes(),old)
    def test_executable_headers(self):
        for data in [b'3DSX', executable(marker=False), b'BAD!'+executable()[4:], executable()[:100]]:
            self.stage.write_bytes(data);self.run_driver('validate',self.stage,ok=False)
        self.stage.write_bytes(executable());self.run_driver('validate',self.stage)
if __name__=='__main__': unittest.main()
