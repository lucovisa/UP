import base64, json, os, sys, tempfile, subprocess, hashlib, shutil, socket, select
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'runtime'))
import engine

uid='1b79f820-83b8-4656-8a01-d6f3069ce237'
link=f'vless://{uid}@example.org:443?security=tls&type=ws&path=%2Fa#Example'
config=engine.profile(link,10808)
assert config['inbounds'][0]['listen']=='127.0.0.1'
assert config['outbounds'][0]['streamSettings']['wsSettings']['path']=='/a'
for bad in ['file:///tmp/test','http://example.org','vless://a@example.org:443?security=none']:
    try: engine.profile(bad,10808)
    except ValueError: pass
    else: raise AssertionError()
vmess='vmess://'+base64.b64encode(json.dumps(dict(id=uid,port=443,add='example.org',tls='tls')).encode()).decode()
assert engine.profile(vmess,10808)['outbounds'][0]['protocol']=='vmess'
assert engine.profile('trojan://abc@example.org:443',10808)['outbounds'][0]['protocol']=='trojan'
with tempfile.TemporaryDirectory() as tmp:
    root=Path(tmp)
    engine.ROOT=root
    engine.CORE=root/'xray'
    (root/'tmp').mkdir()
    import io,zipfile
    from unittest.mock import patch
    old=b"original"
    engine.CORE.write_bytes(old)
    new=b'\x7fELF\x02\x01'+bytes(12)+b'\x3e\x00'+bytes(100)
    stream=io.BytesIO()
    with zipfile.ZipFile(stream,'w') as archive:
        archive.writestr('xray',new)
        archive.writestr('../escaped',b'bad')
        archive.writestr('LICENSE',b'test')
    blob=stream.getvalue()
    url='https://github.com/XTLS/Xray-core/releases/download/v26.1.1/Xray-linux-64.zip'
    asset=dict(browser_download_url=url,state='uploaded',name=engine.ASSET,size=len(blob),
               digest='sha256:'+hashlib.sha256(blob).hexdigest())
    meta=dict(tag_name='v26.1.1',draft=False,prerelease=False,assets=[asset])
    requests=[]
    def download(address,limit):
        requests.append(address)
        if address==engine.API: return json.dumps(meta).encode()
        assert address==url
        return blob
    def reject():
        try: engine.update(True)
        except (ValueError,TypeError,subprocess.CalledProcessError): pass
        else: raise AssertionError('unsafe update accepted')
        assert engine.CORE.read_bytes()==old
    with patch.object(engine,'download',download), patch.object(engine,'version',return_value=(25,1,1)):
        assert engine.update(False)=='available' and requests==[engine.API]
        for field,key,value in [(meta,'draft',True),(meta,'prerelease',True),(meta,'tag_name','beta'),
                (asset,'browser_download_url','https://example.org/xray.zip'),(asset,'digest',None),
                (asset,'size',engine.MAX_SIZE+1),(asset,'digest','sha256:'+'0'*64)]:
            with patch.dict(field,{key:value}): reject()
        reject()
        with patch.object(engine,'version',return_value=(26,1,2)):
            assert engine.update(True)=='current' and engine.CORE.read_bytes()==old
        with patch.object(engine,'version',side_effect=lambda f:(25,1,1) if f==engine.CORE else (26,1,1)):
            with patch('subprocess.run',side_effect=subprocess.CalledProcessError(1,'test')): reject()
            with patch('subprocess.run'),patch.object(engine.transport,'check_startup',side_effect=ValueError):
                reject()
            with patch('subprocess.run') as check, patch.object(engine.transport,'check_startup') as startup:
                assert engine.update(True)=='updated'
                check.assert_called_once()
                startup.assert_called_once()
        assert engine.CORE.read_bytes()==new and not (root/'tmp'/'escaped').exists()
    print('Profiles, source, digest, candidate validation and rollback checks passed')
    if len(sys.argv)>1:
        (root/'bin').mkdir()
        shutil.copy(sys.argv[1],root/'bin'/'xray')
        shutil.copy(engine.transport.__file__,root/'transport.py')
        shutil.copy(engine.__file__,root/'engine.py')
        with socket.socket() as sock:
            sock.bind(('127.0.0.1',0))
            port=sock.getsockname()[1]
        with subprocess.Popen([sys.executable,'-I','-B','engine.py','serve'],cwd=root,stdin=subprocess.PIPE,stdout=subprocess.PIPE) as p:
            p.stdin.write(json.dumps(dict(uri=link,port=port)).encode()+b'\n')
            p.stdin.flush()
            assert select.select([p.stdout],[],[],12)[0] and p.stdout.readline()==b'ready\n'
            p.stdin.close()
            assert p.wait(6)==0
            print('Local SOCKS5 handshake passed')
