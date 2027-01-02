import os
import base64
import sys
import json
import socket
import unittest
import tempfile
import subprocess
from pathlib import Path
from unittest.mock import patch

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'runtime'))
import engine
import transport
import clash


class Privacy(unittest.TestCase):
    def test_isolated_yaml(self):
        payload=b'proxies:\n - {name: Test, type: trojan, password: 001, server: example.org, port: 443}\nrules: [DIRECT]'
        result=json.loads(clash.convert(payload))
        self.assertEqual(list(result),['proxies'])
        self.assertEqual(result['proxies'][0]['password'],'001')
        for bad in (b'proxies: [{server: a, server: b}]', b'proxies: [&x 1, *x]', b'proxies: [!!str hello]', b'proxies: '+b'['*24+b']'*24):
            with self.assertRaises(ValueError):
                clash.convert(bad)

    def test_profiles(self):
        ss=engine.profile('ss://aes-128-gcm:pass%3Aword@example.org:443',10808)
        self.assertEqual(ss['outbounds'][0]['settings']['servers'][0]['password'],'pass:word')
        client=engine.profile('vless://test@example.org:443?security=tls&type=xhttp&path=%2Fa%2Bb&mode=auto',10808)
        self.assertEqual(client['outbounds'][0]['streamSettings']['xhttpSettings']['path'],'/a+b')
        for config in [ss,client]:
            self.assertEqual(len(config['outbounds']),1)
            self.assertEqual(config['inbounds'][0]['listen'],'127.0.0.1')
            self.assertEqual(config['log']['loglevel'],'none')
        for invalid in ['ss://rc4:pass@example.org:1','ss://aes-128-gcm:test@example.org:1?plugin=x',
                        'trojan://test@example.org:1?security=tls&security=none',
                        'trojan://test@example.org:1?sni=invalid%0D%0Ahost',
                        'vless://test@example.org:1?security=none']:
            with self.assertRaises(ValueError):
                engine.profile(invalid,10808)

    def test_insecure_vmess(self):
        for key in ['allowInsecure','insecure','skip-cert-verify','AllowInsecure']:
            profile={'add':'example.org','port':443,'id':'test','tls':'tls',key:True}
            link='vmess://'+base64.urlsafe_b64encode(json.dumps(profile).encode()).decode()
            with self.assertRaises(ValueError):
                engine.profile(link,10808)

    def test_do_not_replace_live_core(self):
        with tempfile.TemporaryDirectory() as tmp, patch.object(engine,'ROOT',Path(tmp)):
            (Path(tmp)/'tmp').mkdir()
            with engine.core_lock(False):
                with self.assertRaises(BlockingIOError):
                    with engine.core_lock(True):
                        self.fail()

    def test_memory_config(self):
        with tempfile.TemporaryDirectory() as root:
            with engine.config_file({'secret':'test'},root) as (path,fd):
                self.assertTrue(path.is_symlink())
                self.assertEqual(os.readlink(path),'/proc/self/fd/'+str(fd))
                self.assertEqual(json.loads(path.read_bytes()),{'secret':'test'})
            self.assertEqual(list(Path(root).iterdir()),[])

    def test_port_conflict(self):
        with socket.socket() as sock, patch.object(transport,'spawn') as spawn:
            sock.bind(('127.0.0.1',0))
            with self.assertRaises(OSError):
                transport.run({'port':sock.getsockname()[1]},None,None,None)
            spawn.assert_not_called()

    def test_desktop(self):
        with tempfile.TemporaryDirectory(prefix='UP icons ') as tmp:
            root=Path(tmp)/'UP'
            data=root/'data'
            (data/'bin').mkdir(parents=True)
            (data/'bin'/'UP').symlink_to('/bin/true')
            desktop=root/'UP.desktop'
            desktop.write_bytes((ROOT/'cmake/up.desktop.in').read_bytes())
            desktop.chmod(0o755)
            (data/'launcher.py').write_bytes((ROOT/'runtime/launcher.py').read_bytes())
            original=desktop.read_bytes()
            self.assertIn(b'Icon=go-up-symbolic\n',original)
            for folder in ('UP','Moved UP'):
                if root.name!=folder:
                    root=root.rename(root.parent/folder)
                subprocess.run([sys.executable,'-I','-B',root/'data/launcher.py'],check=True)
                self.assertEqual((root/'UP.desktop').read_bytes(),original)
                self.assertFalse(any(f.suffix.lower() in ('.ico','.png','.svg') for f in root.rglob('*')))
                self.assertEqual((root/'data/config/UP').stat().st_mode & 0o777,0o700)
                self.assertEqual(list((root/'cache').iterdir()),[])


    def test_refuse_linked_config(self):
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp)
            data=root/'data'
            (data/'bin').mkdir(parents=True)
            (data/'bin'/'UP').symlink_to('/bin/true')
            (data/'config'/'UP').mkdir(parents=True)
            (data/'config'/'UP'/'UP.conf').symlink_to(root/'outside')
            (data/'launcher.py').write_bytes((ROOT/'runtime/launcher.py').read_bytes())
            rc=subprocess.run([sys.executable,'-I','-B',data/'launcher.py']).returncode
            self.assertEqual(rc,2)
            self.assertFalse((root/'outside').exists())


if __name__=='__main__':
    unittest.main()
