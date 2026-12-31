import os, sys, json, base64, socket, time, subprocess, hashlib, tempfile, ssl, re
from pathlib import Path
from contextlib import contextmanager
from urllib.parse import urlsplit, parse_qsl, unquote
from urllib.request import build_opener, HTTPRedirectHandler, ProxyHandler, HTTPSHandler

ROOT = Path(__file__).resolve().parent
CORE = ROOT/'bin'/'xray'

def profile(uri, port):
    link = urlsplit(uri)
    proto = link.scheme
    if proto not in ('vless','trojan','vmess') or not 1024 <= port <= 65535:
        raise ValueError()
    if proto == 'vmess':
        data = json.loads(base64.urlsafe_b64decode(uri.split('://',1)[1].split('#')[0]+'==='))
        host, remote, secret = data['add'], int(data['port']), data['id']
        q = dict(type=data.get('net','tcp'),security=data.get('tls'),sni=data.get('sni'),
                 host=data.get('host'),path=data.get('path'),fp=data.get('fp'))
    else:
        host, remote, secret = link.hostname, link.port, unquote(link.username or '')
        q = dict(parse_qsl(link.query))
    if not secret or not host or not remote or not 1 <= remote <= 65535:
        raise ValueError()
    network = q.get('type','tcp')
    security = q.get('security','tls' if proto == 'trojan' else '')
    if security not in ('tls','reality') or network not in ('tcp','raw','ws','grpc'):
        raise ValueError()
    tls = dict(serverName=q.get('sni') or host, fingerprint=q.get('fp') or 'chrome')
    if security == 'reality':
        tls.update(publicKey=q['pbk'],shortId=q.get('sid',''))
    stream = {'network':network,'security':security,security+'Settings':tls}
    if network == 'ws':
        stream['wsSettings'] = dict(path=q.get('path') or '/',host=q.get('host') or tls['serverName'])
    if network == 'grpc':
        stream['grpcSettings'] = dict(serviceName=q.get('serviceName',''))
    peer = dict(address=host,port=remote)
    if proto == 'trojan':
        peer['password'] = secret
        settings = dict(servers=[peer])
    else:
        user = dict(id=secret)
        if proto == 'vless':
            user.update(encryption='none',flow=q.get('flow',''))
        else:
            user.update(security='auto')
        peer['users'] = [user]
        settings = dict(vnext=[peer])
    return dict(log=dict(loglevel='none'),
                inbounds=[dict(listen='127.0.0.1',port=port,protocol='socks',settings=dict(auth='noauth',udp=False))],
                outbounds=[dict(protocol=proto,settings=settings,streamSettings=stream)])

def formats(config):
    outbound = config['outbounds'][0]
    settings = outbound['settings']
    if 'servers' in settings:
        peer = settings['servers'][0].copy()
    else:
        peer = settings['vnext'][0].copy()
        peer.update(peer.pop('users')[0])
    yield dict(config,outbounds=[dict(outbound,settings=peer)])
    yield config

@contextmanager
def config_file(config,directory):
    # Keep credentials in memory
    with tempfile.TemporaryDirectory(dir=directory) as tmp:
        path = Path(tmp)/'config.json'
        with os.fdopen(os.memfd_create('up-config'),'w+b') as data:
            data.write(json.dumps(config).encode())
            data.seek(0)
            path.symlink_to('/proc/self/fd/'+str(data.fileno()))
            yield path,data.fileno()

def checked_config(binary,config,diagnose=False):
    for variant in formats(config):
        with config_file(variant,binary.parent) as (path,fd):
            try:
                subprocess.run([binary,'run','-test','-c',path],pass_fds=(fd,),
                               stdin=subprocess.DEVNULL,timeout=12,check=True,
                               stdout=subprocess.PIPE if diagnose else subprocess.DEVNULL,
                               stderr=subprocess.STDOUT)
                return variant
            except subprocess.CalledProcessError as error:
                if diagnose and error.stdout:
                    message = (error.stdout or b'')[-2048:].decode('utf-8','replace')
                    print('Xray config test',error.returncode,repr(message),file=sys.stderr)
                if error.returncode!=23:
                    raise
                failure = error
    raise failure

def serve(request):
    config = checked_config(CORE,profile(request['uri'],request['port']))
    address = ('127.0.0.1',request['port'])
    with socket.socket() as test:
        test.bind(address)
    with config_file(config,CORE.parent) as (path,fd), subprocess.Popen(
            [CORE,'run','-c',path],pass_fds=(fd,),stdin=subprocess.DEVNULL,
            stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL) as child:
        try:
            for _ in range(100):
                if child.poll() is not None:
                    return 4
                try:
                    with socket.create_connection(address,.25) as client:
                        client.sendall(b'\x05\x01\x00')
                        if client.recv(2)==b'\x05\x00' and child.poll() is None:
                            print('ready',flush=True)
                            import select
                            while child.poll() is None:
                                if select.select([sys.stdin],[],[],.3)[0]:
                                    return 0
                            return 4
                except OSError:
                    pass
                time.sleep(.05)
            return 4
        finally:
            if child.poll() is None:
                child.terminate()
                try:
                    child.wait(2)
                except subprocess.TimeoutExpired:
                    child.kill()

API = 'https://api.github.com/repos/XTLS/Xray-core/releases/latest'
ASSET = 'Xray-linux-64.zip'
MAX_SIZE = 128 * 1024 * 1024

class SecureRedirect(HTTPRedirectHandler):
    def redirect_request(self,req,fp,code,msg,headers,url):
        target = urlsplit(url)
        if target.scheme != 'https' or target.netloc not in (
                'github.com','release-assets.githubusercontent.com',
                'objects.githubusercontent.com','github-releases.githubusercontent.com'):
            raise ValueError()
        return super().redirect_request(req,fp,code,msg,headers,url)

def download(url,limit):
    from urllib.request import Request
    req = Request(url,headers={'User-Agent':'UP-Xray-Updater'})
    if url == API and os.getenv('UP_BUILD_TOKEN'):
        req.add_unredirected_header('Authorization','Bearer '+os.environ['UP_BUILD_TOKEN'])
    opener = build_opener(ProxyHandler({}),SecureRedirect,HTTPSHandler(context=ssl.create_default_context()))
    with opener.open(req,timeout=25) as response:
        if response.status != 200 or int(response.headers.get('Content-Length',0)) > limit:
            raise ValueError()
        content = response.read(limit+1)
        if len(content)>limit:
            raise ValueError()
        return content

def latest():
    release = json.loads(download(API,2*1024*1024))
    tag = release['tag_name']
    if release['draft'] or release['prerelease'] or not re.fullmatch(r'v[0-9]{1,5}\.[0-9]{1,5}\.[0-9]{1,5}',tag):
        raise ValueError()
    asset, = [a for a in release['assets'] if a['name']==ASSET]
    url = f'https://github.com/XTLS/Xray-core/releases/download/{tag}/{ASSET}'
    if asset['browser_download_url']!=url or asset['state']!='uploaded':
        raise ValueError()
    if not 0 < asset['size'] <= MAX_SIZE or not re.fullmatch(r'sha256:[a-f0-9]{64}',asset['digest'] or ''):
        raise ValueError()
    return tuple(map(int,tag[1:].split('.'))),asset

def version(binary):
    out = subprocess.check_output([binary,'version'],timeout=8,stderr=subprocess.DEVNULL)
    return tuple(map(int,re.match(rb'Xray ([0-9]+)\.([0-9]+)\.([0-9]+)\s',out).groups()))

def unpack(asset,candidate,license_path=None):
    import zipfile,io
    blob = download(asset['browser_download_url'],asset['size'])
    if len(blob)!=asset['size'] or 'sha256:'+hashlib.sha256(blob).hexdigest()!=asset['digest']:
        raise ValueError()
    with zipfile.ZipFile(io.BytesIO(blob)) as archive:
        def entry(name,limit):
            member, = [item for item in archive.infolist() if item.filename in (name,'./'+name)]
            if not 0 < member.file_size <= limit or member.flag_bits & 1:
                raise ValueError()
            return archive.read(member)
        binary = entry('xray',MAX_SIZE)
        if binary[:6]!=b'\x7fELF\x02\x01' or binary[18:20]!=b'\x3e\x00':
            raise ValueError()
        if license_path:
            license_path.write_bytes(entry('LICENSE',1024*1024))
        candidate.write_bytes(binary)
        candidate.chmod(0o755)

def validate(candidate,wanted):
    if version(candidate)!=wanted:
        raise ValueError()
    example = profile('trojan://up-config-check-2026@example.org:443?security=tls&type=raw',10808)
    checked_config(candidate,example,diagnose=True)

def update(install):
    import fcntl
    with (ROOT/'tmp'/'update.lock').open('a') as lock:
        fcntl.flock(lock,fcntl.LOCK_EX|fcntl.LOCK_NB)
        wanted,asset = latest()
        if wanted <= version(CORE):
            return 'current'
        if not install:
            return 'available'
        with tempfile.TemporaryDirectory(dir=ROOT/'tmp') as tmp:
            candidate = Path(tmp)/'xray'
            unpack(asset,candidate)
            validate(candidate,wanted)
            os.replace(candidate,CORE)
        return 'updated'

if __name__=='__main__':
    os.umask(0o077)
    try:
        if sys.argv[1]=='serve':
            sys.exit(serve(json.loads(sys.stdin.buffer.readline())))
        if sys.argv[1] not in ('install','check'):
            sys.exit(2)
        print(update(sys.argv[1]=='install'))
    except Exception:
        sys.exit(3)
