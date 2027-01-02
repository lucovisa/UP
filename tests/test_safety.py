"""Portable runtime regression checks without external network access"""
import base64
import io
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch,MagicMock
import zipfile

SOURCE=Path(__file__).resolve().parents[1]/'runtime'
sys.path.insert(0,str(SOURCE))
import app_update
import engine
import ip_check
import transport


class Updates(unittest.TestCase):
    def setUp(self):
        tmp=tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root=Path(tmp.name)
        self.data=self.root/'data'
        self.state=self.data/'state'
        self.pending=self.state/'up-pending'
        self.app=self.data/'app'
        self.backup=self.state/'up-trial'/'bundle'
        self.state.mkdir(parents=True)
        (self.data/'bin').mkdir()
        (self.data/'tmp').mkdir()
        shutil.copy(SOURCE/'bootstrap.py',self.data/'launcher.py')
        self.bundle(self.app,'v2')

    @staticmethod
    def bundle(folder,tag):
        (folder/'bin').mkdir(parents=True)
        (folder/'version.txt').write_text(tag)
        (folder/'start.py').write_text('import sys\nsys.exit(0)\n')
        (folder/'bin'/'UP').write_bytes(b'test')
        (folder/'bin'/'UP').chmod(0o700)
        shutil.copy(SOURCE/'app_update.py',folder/'app_update.py')

    def launch(self):
        return subprocess.run([sys.executable,'-I','-B',self.data/'launcher.py'],
                              cwd=self.root,timeout=8,capture_output=True).returncode

    def test_recover_before_loading_new_code(self):
        self.bundle(self.backup,'v1')
        (self.backup.parent/'starting').write_text('v2')
        (self.app/'app_update.py').write_text('raise RuntimeError()')
        self.assertEqual(self.launch(),0)
        self.assertEqual(app_update.current(self.app),'v1')
        self.assertTrue((self.state/'up-failed').is_file())
        self.assertFalse(self.backup.parent.exists())

    def test_reject_linked_backup(self):
        self.bundle(self.root/'foreign','v1')
        self.backup.parent.mkdir()
        (self.backup.parent/'starting').write_text('v2')
        self.backup.symlink_to(self.root/'foreign')
        self.assertEqual(self.launch(),2)
        self.assertEqual(app_update.current(self.app),'v2')
        self.assertEqual(app_update.current(self.root/'foreign'),'v1')

    def test_reject_linked_backup_file(self):
        self.bundle(self.backup,'v1')
        (self.backup.parent/'starting').write_text('v2')
        path=self.backup/'app_update.py'
        path.unlink()
        path.symlink_to(SOURCE/'app_update.py')
        self.assertEqual(self.launch(),2)
        self.assertEqual(app_update.current(self.app),'v2')

    def test_reject_linked_package(self):
        self.pending.mkdir()
        (self.pending/'tag').write_text('v3')
        (self.pending/'from').write_text('v2')
        (self.pending/'package').symlink_to(self.app/'version.txt')
        with self.assertRaises(ValueError):
            app_update.apply(self.data)
        self.assertEqual(app_update.current(self.app),'v2')

    def test_reject_invalid_marker(self):
        self.pending.mkdir()
        (self.pending/'tag').write_bytes(b'x'*129)
        with self.assertRaises(ValueError):
            app_update.check(self.app,'auto',None)

    def test_reject_conflicting_paths(self):
        for extra in ['name/','deep/'*52+'leaf']:
            stream=io.BytesIO()
            with zipfile.ZipFile(stream,'w') as archive:
                for key in app_update.REQUIRED:
                    content=b'test'
                    if key=='version.txt':content=b'v2'
                    if key=='bin/UP':content=b'\x7fELF\x02\x01'+bytes(12)+b'\x3e\x00'
                    archive.writestr(app_update.PREFIX+key,content)
                archive.writestr(app_update.PREFIX+'name',b'test')
                archive.writestr(app_update.PREFIX+extra,b'')
            with self.assertRaises(ValueError):
                app_update.unpack(stream,'v2')

    def test_local_binary_checks(self):
        file=self.data/'bin'/'xray'
        file.symlink_to(self.app/'version.txt')
        with self.assertRaises(ValueError):
            engine.check_executable(file)
        file.unlink()
        file.write_bytes(b'test')
        file.chmod(0o702)
        with self.assertRaises(ValueError):
            engine.check_executable(file)
        file.chmod(0o720)
        with self.assertRaises(ValueError):
            engine.check_executable(file)
        file.chmod(0o700)
        engine.check_executable(file)

    def test_group_permissions(self):
        for target in (self.data,self.app/'app_update.py',self.app/'bin'/'UP'):
            with self.subTest(path=target.name):
                mode=target.stat().st_mode & 0o777
                target.chmod(mode|0o020)
                self.assertEqual(self.launch(),2)
                target.chmod(mode)
        self.assertEqual(self.launch(),0)
        self.pending.mkdir()
        (self.pending/'tag').write_text('v3')
        (self.pending/'tag').chmod(0o660)
        with self.assertRaises(ValueError):
            app_update.check(self.app,'auto',None)

    def test_linked_lock(self):
        (self.data/'tmp'/'core.lock').symlink_to(self.app/'version.txt')
        with patch.object(engine,'ROOT',self.data),self.assertRaises(OSError):
            with engine.core_lock(True):
                self.fail()
        self.assertEqual(app_update.current(self.app),'v2')


class ProfileSafety(unittest.TestCase):
    def test_tls_constraints(self):
        for field in ('allow_insecure=true','Skip-Cert-Verify=YES','pinSHA256=bad',
                      'pinnedPeerCertificateChainSha256=test','certificate_path=key',
                      'verifyPeerCertByName=name','sni=test&SNI=second','insecure='):
            with self.subTest(field=field),self.assertRaises(ValueError):
                engine.profile('trojan://demo@example.org:443?'+field,10808)

    def test_vmess_pins(self):
        raw=dict(add='example.org',port=443,id='demo',tls='tls',certificate_public_key_sha256='unused')
        with self.assertRaises(ValueError):
            engine.profile('vmess://'+base64.urlsafe_b64encode(json.dumps(raw).encode()).decode(),10808)

    def test_sealed_config(self):
        with tempfile.TemporaryDirectory() as td,engine.config_file({'item':'test'},td) as (path,fd):
            with self.assertRaises(PermissionError):
                os.write(fd,b'x')
            self.assertEqual(json.loads(path.read_bytes()),{'item':'test'})

    def test_protected_mode(self):
        password='a'*32
        config=engine.profile('trojan://test@example.org:443',10808)
        transport.configure(config,dict(mode='proxy',localAuth=True,sessionPassword=password))
        item=config['inbounds'][0]
        self.assertEqual(item['listen'],'127.0.0.1')
        self.assertFalse(item['settings']['udp'])
        self.assertEqual(item['settings']['auth'],'password')
        self.assertEqual(item['settings']['accounts'],[{'user':'up','pass':password}])
        self.assertNotIn(password,json.dumps(config['outbounds']))

    def test_fail_closed_on_invalid_local_auth(self):
        for request in [dict(localAuth=True),dict(localAuth=True,sessionPassword=''),
                        dict(localAuth=True,sessionPassword='a'*32,udp=True),
                        dict(localAuth=True,sessionPassword='a'*32,mode='sing'),
                        dict(localAuth='true'),dict(sessionPassword='a'*32)]:
            config=engine.profile('trojan://test@example.org:443',10808)
            with self.assertRaises(ValueError):
                transport.configure(config,request)

    def test_no_ip_fallback(self):
        sock=MagicMock()
        sock.recv.return_value=b'\x05\x00'
        with self.assertRaises(ConnectionError):
            ip_check.connect_proxy(sock,'a'*32)
        sock.sendall.assert_called_once_with(b'\x05\x01\x02')
        with patch('socket.create_connection') as connect,self.assertRaises(ValueError):
            ip_check.check(None,'a'*32)
        connect.assert_not_called()


if __name__=='__main__':
    unittest.main()
