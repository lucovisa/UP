import json
import errno
import subprocess
import base64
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
    def test_modern_shadowsocks(self):
        for method,size in [('aes-128-gcm',16),('aes-256-gcm',32),('chacha20-poly1305',32)]:
            link='ss://2022-blake3-'+method+':{}@127.0.0.1:443'
            key=base64.b64encode(bytes(range(size))).decode()
            cfg=engine.profile(link.format(key),10808)
            if binary:
                engine.checked_config(binary,cfg)
            for bad in (key[:-1], 'bad', base64.b64encode(b'wrong').decode()):
                with self.assertRaises(ValueError):
                    engine.profile(link.format(bad),10808)

    def test_insecure_tls_aliases(self):
        for option in ('verify=false','tls_verify=0','insecureSkipVerify=yes','skip-certificate-verification=1'):
            with self.assertRaises(ValueError):
                engine.profile('trojan://demo@example.org:443?'+option,10808)

    def test_grpc_and_alpn(self):
        uri='vless://demo@127.0.0.1:443?security=tls&type=grpc&serviceName=edge&authority=example.org&mode=multi&alpn=h2%2Chttp%2F1.1'
        cfg=engine.profile(uri,10808)
        stream=cfg['outbounds'][0]['streamSettings']
        self.assertEqual(stream['grpcSettings'],dict(serviceName='edge',authority='example.org',multiMode=True))
        self.assertEqual(stream['tlsSettings']['alpn'],['h2','http/1.1'])
        if binary:
            engine.checked_config(binary,cfg)

    def test_reality_transport(self):
        key=base64.urlsafe_b64encode(bytes(range(32))).decode().rstrip('=')
        uri='vless://demo@127.0.0.1:443?security=reality&sni=example.org&pbk='+key+'&sid=32ab&spx=%2Fedge'
        for net in ('tcp','grpc','xhttp','raw'):
            cfg=engine.profile(uri+'&type='+net,10808)
            stream=cfg['outbounds'][0]['streamSettings']
            self.assertEqual(stream['realitySettings']['spiderX'],'/edge')
            if binary:
                engine.checked_config(binary,cfg)
        self.assertEqual(engine.start(dict(uri=uri+'&type=ws',port=10808)),12)
        self.assertEqual(engine.start(dict(uri=uri.replace('32ab','32abc'),port=10808)),13)

    def test_error_codes(self):
        for error,code in [(PermissionError(),8),(BlockingIOError(),10),
                           (OSError(errno.EADDRINUSE,'test'),7),(subprocess.TimeoutExpired('xray',1),11)]:
            with patch.object(engine,'serve',side_effect=error):
                self.assertEqual(engine.start({}),code)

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
