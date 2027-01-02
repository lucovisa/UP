import json
from pathlib import Path
import stat
import sys
import tempfile
from unittest.mock import patch
import unittest

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'runtime'))
import engine

binary=Path(sys.argv.pop(1)).resolve() if len(sys.argv)>1 else None


class ProfileTests(unittest.TestCase):
    def test_httpupgrade(self):
        for proto in ('trojan','vless'):
            config=engine.profile(proto+'://abc@example.org:443?security=tls&type=httpupgrade&host=test.example&path=%2Fedge',10808)
            stream=config['outbounds'][0]['streamSettings']
            self.assertEqual(stream['httpupgradeSettings'],{'host':'test.example','path':'/edge'})
            if binary:
                engine.checked_config(binary,config)

    def test_hysteria(self):
        for scheme in ['hy2','hysteria2']:
            uri=scheme+'://pass%3Aword@example.org:443/?sni=example.org'
            config=engine.profile(uri,10808)
            stream=config['outbounds'][0]['streamSettings']
            self.assertEqual(stream['hysteriaSettings']['auth'],'pass:word')
            self.assertEqual(stream['security'],'tls')
            self.assertEqual(len(list(engine.formats(config))),1)
            if binary:
                engine.checked_config(binary,config)

    def test_no_downgrade(self):
        for extra in ['insecure=1','allowInsecure=true','obfs=salamander','pinSHA256=bad','sni=x&sni=y','sni=z%0D']:
            with self.assertRaises(ValueError):
                engine.profile('hy2://pass@example.org:443?'+extra,10808)

    def test_no_partial_export(self):
        with tempfile.TemporaryDirectory() as td,patch.object(engine,'ROOT',Path(td)),patch.object(engine,'checked_config',return_value={}),patch.object(engine,'check_executable'):
            (engine.ROOT/'tmp').mkdir()
            with patch('os.fsync',side_effect=OSError()),self.assertRaises(OSError):
                engine.export_profile(dict(uri='trojan://test@example.org:443',port=10808))
            self.assertEqual(list((engine.ROOT/'exports').iterdir()),[])

    def test_control_characters(self):
        with self.assertRaises(ValueError):
            engine.profile("ss://aes-128-gcm:secret%0A@example.org:443",10808)

    def test_reject_linked_destination(self):
        with tempfile.TemporaryDirectory() as td,patch.object(engine,'ROOT',Path(td)),patch.object(engine,'checked_config',return_value={}),patch.object(engine,'check_executable'):
            (engine.ROOT/'tmp').mkdir()
            (engine.ROOT/'exports').symlink_to(engine.ROOT/'tmp')
            with self.assertRaises(ValueError):
                engine.export_profile(dict(uri='trojan://test@example.org:443',port=10808))

    @unittest.skipUnless(binary,'Release binary required')
    def test_export_password(self):
        with tempfile.TemporaryDirectory() as td,patch.object(engine,'ROOT',Path(td)),patch.object(engine,'CORE',binary):
            (engine.ROOT/'tmp').mkdir()
            passwords=set()
            for _ in range(2):
                name=engine.export_profile(dict(uri='trojan://demo@example.org:443',port=10808,localAuth=True))
                cfg=json.loads((engine.ROOT/'exports'/name).read_bytes())
                settings=cfg['inbounds'][0]['settings']
                self.assertEqual(settings['auth'],'password')
                passwords.add(settings['accounts'][0]['pass'])
            self.assertEqual(len(passwords),2)

    @unittest.skipUnless(binary,'Release binary required')
    def test_export(self):
        with tempfile.TemporaryDirectory() as td,patch.object(engine,'ROOT',Path(td)),patch.object(engine,'CORE',binary):
            (engine.ROOT/'tmp').mkdir()
            for uri in ['hy2://test@example.org:443','trojan://test@example.org:443','ss://aes-128-gcm:test@example.org:443']:
                name=engine.export_profile(dict(uri=uri,port=10808))
                path=engine.ROOT/'exports'/name
                self.assertEqual(stat.S_IMODE(path.stat().st_mode),0o600)
                self.assertEqual(stat.S_IMODE(path.parent.stat().st_mode),0o700)
                cfg=json.loads(path.read_bytes())
                self.assertEqual(cfg['inbounds'][0]['listen'],'127.0.0.1')
                self.assertEqual(len(cfg['outbounds']),1)
                self.assertNotIn('routing',cfg)
            self.assertEqual(len(list((engine.ROOT/'exports').glob('*.json'))),3)


if __name__=='__main__':
    unittest.main()
