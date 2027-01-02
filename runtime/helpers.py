"""Optional Linux adapters"""
import gzip
import hashlib
import io
import json
import os
import stat
import re
import tarfile
import tempfile
from pathlib import Path
import zipfile

SOURCES = {'sing':('SagerNet/sing-box','sing-box'),
           'tun2proxy':('tun2proxy/tun2proxy','tun2proxy-bin')}


def install(mode, root, download):
    repo,name = SOURCES[mode]
    info = json.loads(download('https://api.github.com/repos/'+repo+'/releases/latest',2097152))
    tag = info['tag_name']
    if info['draft'] is not False or info['prerelease'] is not False or not re.fullmatch(r'v?[0-9]+\.[0-9]+\.[0-9]+',tag):
        raise ValueError()
    def rank(file):
        if mode=='sing':
            return int(file=='sing-box-'+tag.lstrip('v')+'-linux-amd64.tar.gz')
        if not re.fullmatch(r'tun2proxy[-.a-zA-Z0-9_]*x86_64-unknown-linux-(musl|gnu)\.(zip|tar.gz)',file):
            return 0
        return 2 if 'musl' in file else 1
    asset = max(info['assets'],key=lambda x:rank(x['name']))
    url = 'https://github.com/'+repo+'/releases/download/'+tag+'/'+asset['name']
    if (not rank(asset['name']) or asset['browser_download_url']!=url or
        asset.get('state')!='uploaded' or type(asset['size'])!=int or not 0<asset['size']<=67108864):
        raise ValueError()
    data = download(url,asset['size'])
    if len(data)!=asset['size'] or 'sha256:'+hashlib.sha256(data).hexdigest()!=asset['digest']:
        raise ValueError()
    def pick(files):
        item, = [f for f in files if f[0].split('/')[-1]==name and 0<f[1]<=134217728]
        return item[2]
    if url.endswith('.zip'):
        with zipfile.ZipFile(io.BytesIO(data)) as archive:
            if len(archive.infolist())>512:
                raise ValueError()
            item=pick((f.filename,f.file_size,f) for f in archive.infolist())
            if item.filename!=item.orig_filename or stat.S_IFMT(item.external_attr>>16) not in (0,stat.S_IFREG):
                raise ValueError()
            binary = archive.read(item)
    else:
        limit=160*1024**2
        with gzip.GzipFile(fileobj=io.BytesIO(data)) as compressed:
            raw=compressed.read(limit+1)
        if len(raw)>limit:
            raise ValueError()
        with tarfile.open(fileobj=io.BytesIO(raw),mode='r:') as archive:
            entries=[]
            for index,member in enumerate(archive):
                if index>=512 or member.issparse():
                    raise ValueError()
                if member.isfile():
                    entries.append((member.name,member.size,member))
            item=pick(entries)
            binary=archive.extractfile(item).read()
    if binary[:6]!=b'\x7fELF\x02\x01' or binary[18:20]!=b'\x3e\x00':
        raise ValueError()
    if (root/'bin').is_symlink() or (root/'tmp').is_symlink():
        raise ValueError()
    dest = root/'bin'/name
    with tempfile.TemporaryDirectory(dir=root/'tmp') as tmp:
        path = Path(tmp)/name
        path.write_bytes(binary)
        path.chmod(0o700)
        os.replace(path,dest)
    return 'installed'
