import errno
import os, sys, json, base64, socket, time, subprocess, hashlib, tempfile, ssl, re
from pathlib import Path
from contextlib import contextmanager
from urllib.parse import urlsplit, parse_qsl, unquote
from urllib.request import build_opener, HTTPRedirectHandler, ProxyHandler, HTTPSHandler

APP = Path(__file__).resolve().parent
ROOT = APP.parent if APP.name=='app' else APP
CORE = ROOT/'bin'/'xray'
sys.path.insert(0,str(APP))
import transport
import fcntl
import secrets
import stat


def check_executable(binary):
    parent=binary.parent.lstat()
    item=binary.lstat()
    if (not stat.S_ISDIR(parent.st_mode) or parent.st_uid!=os.geteuid() or parent.st_mode&0o022
        or not stat.S_ISREG(item.st_mode)
        or item.st_nlink!=1 or item.st_uid!=os.geteuid()
        or item.st_mode&0o022 or not os.access(binary,os.X_OK)):
        raise ValueError()


@contextmanager
def file_lock(name,exclusive=True):
    path=ROOT/'tmp'
    if path.is_symlink() or not path.is_dir():
        raise ValueError()
    flags=os.O_CREAT|os.O_WRONLY|os.O_NOFOLLOW|os.O_NONBLOCK
    with os.fdopen(os.open(path/name,flags,0o600),'wb') as lock:
        info=os.fstat(lock.fileno())
        if not stat.S_ISREG(info.st_mode) or info.st_nlink!=1 or info.st_uid!=os.geteuid():
            raise ValueError()
        operation=fcntl.LOCK_EX if exclusive else fcntl.LOCK_SH
        fcntl.flock(lock,operation|fcntl.LOCK_NB)
        yield


def strict_settings(items):
    def normalized(name):
        return name.casefold().replace('-','').replace('_','')
    seen=set()
    for key,value in items:
        field=normalized(key)
        if not field or field in seen:
            raise ValueError()
        seen.add(field)
        if field in ('allowinsecure','insecure','skipcertverify','tlsinsecure','insecureskipverify','skipverify','skipcertificateverification') and str(value).lower() not in ('0','false'):
            raise ValueError()
        if field in ('verify','tlsverify','verifycert','verifycertificate') and str(value).lower() not in ('1','true'):
            raise ValueError()
        if field.startswith(('pinnedpeer','pinsha','certificate','verifypeer')) or field in ('extra','pin','pincert','disablesystemroot'):
            raise ValueError()


class ProfileError(ValueError):
    pass


def profile(uri, port):
    if (not isinstance(uri,str) or len(uri)>16384 or type(port)!=int or
        any(ord(c)<32 or ord(c)==127 for c in uri)):
        raise ValueError()
    link = urlsplit(uri)
    proto = link.scheme
    if proto not in ('vless','trojan','vmess','ss','hy2','hysteria2') or not 1024 <= port <= 65535:
        raise ValueError()
    if proto in ('hy2','hysteria2'):
        auth=unquote(link.username or '')
        params=parse_qsl(link.query.replace('+','%2B'),keep_blank_values=True,max_num_fields=4)
        strict_settings(params)
        q=dict(params)
        if (not link.hostname or not link.port or not auth or link.password is not None or
            link.path not in ('','/') or len(params)!=len(q) or set(q)-{'sni','insecure','allowInsecure'} or
            any(q.get(k,'0').lower() not in ('0','false') for k in ('insecure','allowInsecure')) or
            any(ord(c)<32 for c in auth+q.get('sni','')+link.hostname)):
            raise ValueError()
        stream=dict(network='hysteria',security='tls',tlsSettings=dict(serverName=q.get('sni') or link.hostname,alpn=['h3']),
                    hysteriaSettings=dict(version=2,auth=auth))
        peer=dict(address=link.hostname,port=link.port,version=2)
        return dict(log=dict(loglevel='none'),
                    inbounds=[dict(listen='127.0.0.1',port=port,protocol='socks',settings=dict(auth='noauth',udp=False))],
                    outbounds=[dict(protocol='hysteria',settings=peer,streamSettings=stream)])
    if proto == 'ss':
        password=unquote(link.password or '')
        modern={'2022-blake3-aes-128-gcm':16,'2022-blake3-aes-256-gcm':32,'2022-blake3-chacha20-poly1305':32}
        if link.username in modern:
            keys=password.split(':')
            if len(keys)>8 or ('chacha20' in link.username and len(keys)>1):
                raise ValueError()
            for item in keys:
                raw=base64.b64decode(item,validate=True)
                if len(raw)!=modern[link.username] or base64.b64encode(raw).decode()!=item:
                    raise ValueError()
        if (link.query or not link.hostname or not link.port or not password or
            any(ord(c)<32 for c in password+link.hostname) or
            link.username not in (*modern,'aes-128-gcm','aes-256-gcm','chacha20-ietf-poly1305')):
            raise ValueError()
        peer=dict(address=link.hostname,port=link.port,method=link.username,password=password)
        return dict(log=dict(loglevel='none'),
                    inbounds=[dict(listen='127.0.0.1',port=port,protocol='socks',settings=dict(auth='noauth',udp=False))],
                    outbounds=[dict(protocol='shadowsocks',settings=dict(servers=[peer]),streamSettings=dict(network='tcp'))])
    if proto == 'vmess':
        encoded=uri.split('://',1)[1].split('#')[0].encode("ascii")
        raw=base64.b64decode(encoded+b'='*(-len(encoded)%4),altchars=b'-_',validate=True)
        data = json.loads(raw)
        if not isinstance(data,dict):
            raise ValueError()
        strict_settings(data.items())
        host, remote, secret = data['add'], int(data['port']), data['id']
        q = dict(type=data.get('net') or 'tcp',security=data.get('tls'),sni=data.get('sni'),
                 host=data.get('host'),path=data.get('path'),fp=data.get('fp'),
                 alpn=data.get('alpn'),authority=data.get('authority'),mode=data.get('mode'))
        if isinstance(q['alpn'],list):
            q['alpn']=','.join(q['alpn'])
    else:
        host, remote, secret = link.hostname, link.port, unquote(link.username or '')
        if link.password is not None:
            raise ValueError()
        items=parse_qsl(link.query.replace('+','%2B'),keep_blank_values=True,max_num_fields=64,errors='strict')
        strict_settings(items)
        q = {k:v for k,v in items if v}
        if q.get('encryption','none')!='none' and not (proto=='vless' and re.fullmatch(
                r'mlkem768x25519plus\.[a-zA-Z0-9._+-]{10,4096}',q['encryption'])):
            raise ValueError()
    if not secret or not host or not remote or not 1 <= remote <= 65535:
        raise ValueError()
    network = q.get('type','tcp')
    network = {'websocket':'ws','splithttp':'xhttp'}.get(network,network)
    security = q.get('security','tls' if proto == 'trojan' else '')
    if security not in ('tls','reality') or network not in ('tcp','raw','ws','grpc','xhttp','httpupgrade'):
        raise ValueError()
    if any(not isinstance(x,str) or any(ord(c)<32 for c in x) for x in (host,secret,*[v for v in q.values() if v is not None])):
        raise ValueError()
    tls = dict(serverName=q.get('sni') or host, fingerprint=q.get('fp') or 'chrome')
    if security == 'reality':
        if network not in ('tcp','raw','grpc','xhttp'):
            raise ProfileError(12)
        key=q.get('pbk','').rstrip('=')
        if not re.fullmatch(r'[A-Za-z0-9_-]{43}',key) or not re.fullmatch(r'(?:[0-9a-fA-F]{2}){0,8}',q.get('sid','')):
            raise ProfileError(13)
        tls.update(publicKey=key,shortId=q.get('sid',''))
        if q.get('spx'):
            tls['spiderX']=q['spx']
    elif q.get('alpn'):
        names=[value.strip() for value in q['alpn'].split(',')]
        if len(names)>8 or any(not re.fullmatch(r'[A-Za-z0-9._/-]{1,32}',value) for value in names):
            raise ValueError()
        tls['alpn']=names
    stream = {'network':network,'security':security,security+'Settings':tls}
    if network in ('ws','httpupgrade'):
        stream[network+'Settings'] = dict(path=q.get('path') or '/',host=q.get('host') or tls['serverName'])
    if network == 'grpc':
        stream['grpcSettings'] = dict(serviceName=q.get('serviceName') or q.get('path') or '')
        if q.get('authority'):
            stream['grpcSettings']['authority']=q['authority']
        if q.get('mode') in ('multi','multiMode'):
            stream['grpcSettings']['multiMode']=True
    if network == 'xhttp':
        mode=q.get('mode') or 'auto'
        if mode not in ('auto','packet-up','stream-up','stream-one'):
            raise ValueError()
        stream['xhttpSettings']=dict(path=q.get('path') or '/',host=q.get('host') or tls['serverName'],mode=mode)
    peer = dict(address=host,port=remote)
    if proto == 'trojan':
        peer['password'] = secret
        settings = dict(servers=[peer])
    else:
        user = dict(id=secret)
        if proto == 'vless':
            user.update(encryption=q.get('encryption','none'),flow=q.get('flow',''))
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
    if outbound['protocol']=='hysteria':
        yield config
        return
    if 'servers' in settings:
        peer = settings['servers'][0].copy()
    else:
        peer = settings['vnext'][0].copy()
        peer.update(peer.pop('users')[0])
    yield dict(config,outbounds=[dict(outbound,settings=peer)]+config["outbounds"][1:])
    yield config

@contextmanager
def config_file(config,directory):
    # Keep credentials in memory
    with tempfile.TemporaryDirectory(dir=directory) as tmp:
        path = Path(tmp)/'config.json'
        with os.fdopen(os.memfd_create('up-config',os.MFD_CLOEXEC|os.MFD_ALLOW_SEALING),'w+b') as data:
            data.write(json.dumps(config).encode())
            data.flush()
            # Linux fcntl constants are missing in some Python builds
            add_seals=getattr(fcntl,'F_ADD_SEALS',1033)
            seals=(getattr(fcntl,'F_SEAL_WRITE',8)|getattr(fcntl,'F_SEAL_GROW',4)|
                   getattr(fcntl,'F_SEAL_SHRINK',2)|getattr(fcntl,'F_SEAL_SEAL',1))
            fcntl.fcntl(data.fileno(),add_seals,seals)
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

def export_profile(request):
    config=profile(request['uri'],request['port'])
    if request.get('localAuth') is True:
        transport.protect(config,secrets.token_hex(16))
    with core_lock(False):
        check_executable(CORE)
        verified=checked_config(CORE,config)
    folder=ROOT/'exports'
    if folder.is_symlink():
        raise ValueError()
    folder.mkdir(mode=0o700,exist_ok=True)
    directory=os.open(folder,os.O_DIRECTORY|os.O_NOFOLLOW|os.O_RDONLY)
    try:
        if os.fstat(directory).st_uid!=os.geteuid():
            raise ValueError()
        os.fchmod(directory,0o700)
        content=json.dumps(verified,ensure_ascii=False,indent=2).encode()+b'\n'
        name='UP-'+secrets.token_hex(8)+'.json'
        fd=os.open(name,os.O_CREAT|os.O_EXCL|os.O_WRONLY|os.O_NOFOLLOW,0o600,dir_fd=directory)
        try:
            with os.fdopen(fd,'wb') as out:
                os.fchmod(out.fileno(),0o600)
                out.write(content)
                out.flush()
                os.fsync(out.fileno())
                if os.fstat(out.fileno()).st_mode&0o077:
                    raise ValueError()
        except BaseException:
            os.unlink(name,dir_fd=directory)
            raise
        return name
    finally:
        os.close(directory)


def serve(request):
    config = transport.configure(profile(request['uri'],request['port']), request)
    with core_lock(False):
        try:
            check_executable(CORE)
        except ValueError:
            return 8
        if request.get('mode') in ('sing','tun2proxy'):
            name='sing-box' if request['mode']=='sing' else 'tun2proxy-bin'
            check_executable(CORE.with_name(name))
        try:
            verified=checked_config(CORE,config)
        except subprocess.CalledProcessError:
            return 9
        return transport.run(request,CORE,verified,config_file)

def start(request):
    try:
        return serve(request)
    except ProfileError as error:
        return error.args[0]
    except BlockingIOError:
        return 10
    except (PermissionError,FileNotFoundError):
        return 8
    except OSError as error:
        return 7 if error.errno==errno.EADDRINUSE else 8
    except subprocess.TimeoutExpired:
        return 11
    except (ValueError,TypeError,KeyError,UnicodeError):
        return 3
    except Exception:
        return 4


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
    if release['draft'] is not False or release['prerelease'] is not False or not re.fullmatch(r'v[0-9]{1,5}\.[0-9]{1,5}\.[0-9]{1,5}',tag):
        raise ValueError()
    asset, = [a for a in release['assets'] if a['name']==ASSET]
    url = f'https://github.com/XTLS/Xray-core/releases/download/{tag}/{ASSET}'
    if asset['browser_download_url']!=url or asset['state']!='uploaded':
        raise ValueError()
    if type(asset['size'])!=int or not 0 < asset['size'] <= MAX_SIZE or not re.fullmatch(r'sha256:[a-f0-9]{64}',asset['digest'] or ''):
        raise ValueError()
    return tuple(map(int,tag[1:].split('.'))),asset

def version(binary):
    check_executable(binary)
    out = subprocess.check_output([binary,'version'],timeout=8,stderr=subprocess.DEVNULL)
    return tuple(map(int,re.match(rb'Xray ([0-9]+)\.([0-9]+)\.([0-9]+)\s',out).groups()))

def unpack(asset,candidate,license_path=None):
    import zipfile,io
    blob = download(asset['browser_download_url'],asset['size'])
    if len(blob)!=asset['size'] or 'sha256:'+hashlib.sha256(blob).hexdigest()!=asset['digest']:
        raise ValueError()
    with zipfile.ZipFile(io.BytesIO(blob)) as archive:
        if len(archive.infolist())>512:
            raise ValueError()
        def entry(name,limit):
            member, = [item for item in archive.infolist() if item.filename in (name,'./'+name)]
            if (not 0 < member.file_size <= limit or member.flag_bits & 1 or
                member.filename!=member.orig_filename or stat.S_IFMT(member.external_attr>>16) not in (0,stat.S_IFREG)):
                raise ValueError()
            return archive.read(member)
        binary = entry('xray',MAX_SIZE)
        if binary[:6]!=b'\x7fELF\x02\x01' or binary[18:20]!=b'\x3e\x00':
            raise ValueError()
        if license_path:
            license_path.write_bytes(entry('LICENSE',1024*1024))
        with candidate.open('xb') as out:
            out.write(binary)
            out.flush()
            os.fsync(out.fileno())
        candidate.chmod(0o700)

def validate(candidate,wanted):
    if version(candidate)!=wanted:
        raise ValueError()
    with socket.socket() as sock:
        sock.bind(('127.0.0.1',0))
        port=sock.getsockname()[1]
    example = profile('trojan://up-config-check@127.0.0.1:1?security=tls&type=raw&sni=example.org',port)
    config=checked_config(candidate,example,diagnose=True)
    transport.check_startup(candidate,config,config_file)

def core_lock(exclusive):
    return file_lock('core.lock',exclusive)


def update(install):
    with file_lock('update.lock'):
        wanted,asset = latest()
        if wanted <= version(CORE):
            return 'current'
        if not install:
            return 'available'
        with tempfile.TemporaryDirectory(dir=ROOT/'tmp') as tmp:
            candidate = Path(tmp)/'xray'
            unpack(asset,candidate)
            validate(candidate,wanted)
            with core_lock(True):
                os.replace(candidate,CORE)
        return 'updated'

if __name__=='__main__':
    os.umask(0o077)
    try:
        if sys.argv[1]=='export':
            message=sys.stdin.buffer.read(131073)
            if len(message)>131072:
                sys.exit(3)
            print(export_profile(json.loads(message)))
            sys.exit(0)
        if sys.argv[1]=='serve':
            message=sys.stdin.buffer.readline(131073)
            if len(message)>131072:
                sys.exit(3)
            sys.exit(start(json.loads(message)))
        if sys.argv[1] in ('sing','tun2proxy'):
            import helpers
            with file_lock('update.lock'),core_lock(True):
                print(helpers.install(sys.argv[1],ROOT,download))
            sys.exit(0)
        if sys.argv[1] not in ('install','check'):
            sys.exit(2)
        print(update(sys.argv[1]=='install'))
    except Exception:
        sys.exit(3)
