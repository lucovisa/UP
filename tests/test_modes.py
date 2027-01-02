import hashlib
import io
import json
import subprocess
import sys
import tarfile
import tempfile
import unittest
import zipfile
from pathlib import Path
from unittest.mock import patch

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'runtime'))
import engine
import helpers
import transport


class Modes(unittest.TestCase):
    def config(self,**params):
        return transport.configure(engine.profile("trojan://test@example.org:443",10808),params)

    def test_proxy_defaults(self):
        default=self.config()
        self.assertEqual(len(default['inbounds']),1)
        self.assertFalse(default['inbounds'][0]['settings']['udp'])
        self.assertTrue(self.config(udp=True)['inbounds'][0]['settings']['udp'])
        with self.assertRaises(ValueError):
            self.config(mode="invalid")

    def test_client_options(self):
        for config in engine.formats(self.config(ip="IPv6",mux=True)):
            outbound=config["outbounds"][0]
            self.assertTrue(outbound["mux"]["enabled"])
            self.assertEqual(outbound["streamSettings"]["sockopt"]["domainStrategy"],"UseIPv6")
        self.assertNotIn("mux",self.config()["outbounds"][0])

    def test_ss_flat_then_legacy(self):
        for method in ('aes-128-gcm','aes-256-gcm','chacha20-ietf-poly1305'):
            with self.subTest(method=method):
                client=engine.profile(f'ss://{method}:pass%3Aword@127.0.0.1:23456',10808)
                config=transport.configure(client,dict(mode='xray',localDns=True,ip='IPv4'))
                flat,legacy=engine.formats(config)
                peer=dict(address='127.0.0.1',port=23456,method=method,password='pass:word')
                self.assertEqual(flat['outbounds'][0]['settings'],peer)
                self.assertEqual(legacy['outbounds'][0]['settings'],dict(servers=[peer]))
                self.assertEqual(flat['outbounds'][1:],legacy['outbounds'][1:])
                self.assertEqual(flat['outbounds'][0]['streamSettings'],legacy['outbounds'][0]['streamSettings'])
                self.assertEqual(flat['inbounds'],legacy['inbounds'])

    def test_ss_config_retry(self):
        client=engine.profile('ss://aes-128-gcm:example@127.0.0.1:23456',10808)
        flat,legacy=engine.formats(client)
        with tempfile.TemporaryDirectory() as tmp:
            binary=Path(tmp)/'xray'
            with patch('subprocess.run') as run:
                self.assertEqual(engine.checked_config(binary,client),flat)
                run.assert_called_once()
            rejected=subprocess.CalledProcessError(23,'xray')
            with patch('subprocess.run',side_effect=[rejected,None]) as run:
                self.assertEqual(engine.checked_config(binary,client),legacy)
                self.assertEqual(run.call_count,2)
            with patch('subprocess.run',side_effect=rejected) as run:
                with self.assertRaises(subprocess.CalledProcessError):
                    engine.checked_config(binary,client)
                self.assertEqual(run.call_count,2)

    def test_dns(self):
        self.assertNotIn('dns',self.config(mode='xray'))
        for config in engine.formats(self.config(mode='xray',localDns=True)):
            self.assertEqual(config['inbounds'][1]['settings']['name'],'up0')
            self.assertEqual(config['outbounds'][1]['tag'],'resolver')
            self.assertEqual(config['routing']['rules'][0]['port'],'53')
        sing=transport.sing_config(12345,True)
        self.assertFalse(sing['inbounds'][0]['auto_route'])
        self.assertEqual(sing['outbounds'][0]['server_port'],12345)
        self.assertNotIn('dns',transport.sing_config(12345,False))

    def test_missing_device(self):
        with patch.object(transport.os,'access',return_value=False),patch.object(transport,'spawn') as child:
            for mode in ('xray','sing','tun2proxy'):
                request=dict(mode=mode,port=10808)
                self.assertEqual(transport.run(request,None,None,None),5)
            child.assert_not_called()

    def test_helpers(self):
        binary=b'\x7fELF\x02\x01'+bytes(12)+b'\x3e\x00'+bytes(100)
        for mode,(repo,name) in helpers.SOURCES.items():
            output=io.BytesIO()
            if mode=='sing':
                filename='sing-box-1.2.3-linux-amd64.tar.gz'
                with tarfile.open(fileobj=output,mode='w:gz') as f:
                    info=tarfile.TarInfo('folder/'+name)
                    info.size=len(binary)
                    f.addfile(info,io.BytesIO(binary))
            else:
                filename='tun2proxy-x86_64-unknown-linux-musl.zip'
                with zipfile.ZipFile(output,'w') as f:
                    f.writestr(name,binary)
                    f.writestr('../escaped',b'no')
            raw=output.getvalue()
            url=f'https://github.com/{repo}/releases/download/v1.2.3/{filename}'
            asset=dict(browser_download_url=url,state='uploaded',size=len(raw),name=filename,digest='sha256:'+hashlib.sha256(raw).hexdigest())
            release=dict(assets=[asset],draft=False,prerelease=False,tag_name='v1.2.3')
            def fetch(address,limit):
                if address==url:return raw
                self.assertEqual(address,'https://api.github.com/repos/'+repo+'/releases/latest')
                return json.dumps(release).encode()
            with tempfile.TemporaryDirectory() as tmp:
                root=Path(tmp)
                (root/'tmp').mkdir()
                (root/'bin').mkdir()
                self.assertEqual(helpers.install(mode,root,fetch),'installed')
                self.assertFalse((root/'escaped').exists())
                asset['digest']='sha256:'+'0'*64
                with self.assertRaises(ValueError):
                    helpers.install(mode,root,fetch)
                self.assertEqual((root/'bin'/name).read_bytes(),binary)

if __name__=='__main__':
    unittest.main()
