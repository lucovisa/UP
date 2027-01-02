"""Portable Linux client releases"""
import ctypes
import fcntl
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import stat
import sys
import tempfile
from urllib.error import HTTPError
from urllib.parse import quote
import zipfile

API='https://api.github.com/repos/lucovisa/UP/releases/latest'
RELEASES='https://github.com/lucovisa/UP/releases/download/'
LIMIT=384*1024**2
UNPACK_LIMIT=1200*1024**2
PREFIX='UP/data/app/'
REQUIRED={'version.txt','bin/UP','start.py','app_update.py','engine.py','transport.py',
          'helpers.py','clash.py','ip_check.py','plugins/platforms/libqxcb.so','lib/libQt6Core.so.6'}


def directory(path):
    info=path.lstat()
    if not stat.S_ISDIR(info.st_mode) or info.st_uid!=os.geteuid() or info.st_mode&0o022:
        raise ValueError()


def checked_file(path,limit):
    info=path.lstat()
    if (not stat.S_ISREG(info.st_mode) or info.st_nlink!=1 or info.st_uid!=os.geteuid()
        or info.st_mode&0o022 or not 0<info.st_size<=limit):
        raise ValueError()
    fd=os.open(path,os.O_RDONLY|os.O_NOFOLLOW|os.O_NONBLOCK)
    if not os.path.samestat(info,os.fstat(fd)):
        os.close(fd)
        raise ValueError()
    return os.fdopen(fd,'rb')


def read_meta(path):
    with checked_file(path,128) as stream:
        return stream.read(129).decode('ascii')


def version(tag):
    if re.fullmatch(r'[vV]?[0-9]{1,9}(?:\.[0-9]{1,9}){0,3}',tag):
        parts=tuple(int(n) for n in tag.lstrip('vV').split('.'))
        return parts+(0,)*(4-len(parts))
    return None


def current(app):
    return read_meta(app/'version.txt').strip()


def newer(tag,local):
    return bool(version(tag) and version(local) and version(tag)>version(local))


def release(info):
    tag=info['tag_name']
    if info['draft'] is not False or info['prerelease'] is not False:
        raise ValueError()
    if not re.fullmatch(r'[A-Za-z0-9][A-Za-z0-9._+-]{0,127}',tag):
        raise ValueError()
    asset,=[item for item in info['assets'] if item['name']=='UP.zip']
    url=asset['browser_download_url']
    allowed={RELEASES+t+'/UP.zip' for t in (tag,quote(tag,safe=''))}
    digest=asset['digest']
    size=asset['size']
    if url not in allowed or asset['state']!='uploaded' or type(size)!=int or not 0<size<=LIMIT:
        raise ValueError()
    if not isinstance(digest,str) or not re.fullmatch('sha256:[0-9a-f]{64}',digest):
        raise ValueError()
    return tag,url,digest[7:],size


def unpack(archive,tag,target=None):
    seen=set()
    files=set()
    total=0
    with zipfile.ZipFile(archive) as z:
        if len(z.infolist())>30000:
            raise ValueError()
        for item in z.infolist():
            name=item.filename
            parts=name.rstrip('/').split('/')
            kind=stat.S_IFMT(item.external_attr>>16)
            if (name!=item.orig_filename or len(name)>1024 or len(parts)>48 or
                not name.startswith('UP/') or '\\' in name or item.flag_bits&1 or
                any(p in ('','.','..') for p in parts) or name.rstrip('/') in seen or
                kind not in (0,stat.S_IFREG,stat.S_IFDIR)):
                raise ValueError()
            if item.is_dir()!=(kind==stat.S_IFDIR) and kind!=0:
                raise ValueError()
            seen.add(name.rstrip('/'))
            if not name.startswith(PREFIX) or item.is_dir():
                continue
            if item.compress_type not in (zipfile.ZIP_DEFLATED,zipfile.ZIP_STORED):
                raise ValueError()
            files.add(name)
            total+=item.file_size
            if total>UNPACK_LIMIT or item.file_size>LIMIT:
                raise ValueError()
            rel=name[len(PREFIX):]
            if rel=='version.txt' and (item.file_size>128 or z.read(item)!=tag.encode('ascii')):
                raise ValueError()
            if rel=='bin/UP':
                with z.open(item) as f:
                    header=f.read(20)
                    if header[:6]!=b'\x7fELF\x02\x01' or header[18:20]!=b'\x3e\x00':
                        raise ValueError()
            if target:
                dest=target/rel
                dest.parent.mkdir(parents=True,exist_ok=True)
                with z.open(item) as src,dest.open('xb') as out:
                    shutil.copyfileobj(src,out)
                dest.chmod(0o700 if rel=='bin/UP' else 0o600)
        if not all(PREFIX+f in files for f in REQUIRED):
            raise ValueError()


def check(app,operation,download):
    data=app.parent
    state=data/'state'
    pending=state/'up-pending'
    directory(state)
    if os.path.lexists(pending):
        directory(pending)
        tag=read_meta(pending/'tag')
        if not version(tag):
            raise ValueError()
        return 'appReady',tag
    try:
        info=json.loads(download(API,2*1024**2))
    except HTTPError as err:
        err.close()
        if err.code==404:
            return 'appMissing',''
        raise
    local=current(app)
    tag=info['tag_name']
    if not re.fullmatch(r'[A-Za-z0-9][A-Za-z0-9._+-]{0,127}',tag) or info['draft'] or info['prerelease']:
        raise ValueError()
    if tag==local or (version(local) and version(tag) and not newer(tag,local)):
        return 'appCurrent',tag
    if not version(tag) or not (version(local) or local=='&&'):
        return 'appManual',tag
    if not any(a.get('name')=='UP.zip' for a in info['assets']):
        return 'appMissing',tag
    tag,url,digest,size=release(info)
    if operation=='check' or (operation=='auto' and local=='&&'):
        return 'appAvailable',tag
    if operation not in ('install','auto'):
        raise ValueError()
    with tempfile.TemporaryDirectory(dir=state) as folder:
        folder=Path(folder)
        package=folder/'package'
        blob=download(url,size)
        if len(blob)!=size or hashlib.sha256(blob).hexdigest()!=digest:
            raise ValueError()
        package.write_bytes(blob)
        del blob
        unpack(package,tag)
        for key,value in [('tag',tag),('digest',digest),('from',local)]:
            (folder/key).write_text(value,encoding='ascii')
        os.rename(folder,pending)
    return 'appReady',tag


def exchange(a,b):
    # Atomic directory exchange on Linux
    swap=ctypes.CDLL(None,use_errno=True).renameat2
    swap.argtypes=[ctypes.c_int,ctypes.c_char_p,ctypes.c_int,ctypes.c_char_p,ctypes.c_uint]
    if swap(-100,os.fsencode(a),-100,os.fsencode(b),2)!=0:
        raise OSError(ctypes.get_errno(),'Cannot switch client')


def sync_translations(data,old,active):
    translations=data/'languages'
    if translations.is_symlink() or not translations.is_dir():
        return
    if (active/'languages').is_symlink() or (old/'languages').is_symlink():
        return
    for new in (active/'languages').glob('*.json'):
        if new.is_symlink() or not new.is_file() or new.stat().st_size>262144:
            continue
        previous=old/'languages'/new.name
        dest=translations/new.name
        if not dest.is_symlink() and (not dest.exists() or
            (not previous.is_symlink() and previous.is_file() and dest.is_file() and dest.stat().st_size==previous.stat().st_size<=262144
             and dest.read_bytes()==previous.read_bytes())):
            with tempfile.NamedTemporaryFile(dir=translations,delete=False) as tmp:
                tmp.write(new.read_bytes())
            os.replace(tmp.name,dest)


def apply(data):
    state=data/'state'
    app=data/'app'
    pending=state/'up-pending'
    trial=state/'up-trial'
    backup=trial/'bundle'
    directory(state)
    directory(app)
    if os.path.lexists(trial):
        directory(trial)
        if os.path.lexists(backup):
            directory(backup)
        marker=trial/'starting'
        if os.path.lexists(marker) and current(app)==read_meta(marker):
            directory(backup)
            exchange(app,backup)
            sync_translations(data,backup,app)
            try:
                with (state/'up-failed').open('xb'):
                    pass
            except FileExistsError:
                pass
        shutil.rmtree(trial)
    if not os.path.lexists(pending):
        return False
    directory(pending)
    try:
        tag=read_meta(pending/'tag')
        local=current(app)
        if local!=read_meta(pending/'from') or not version(tag) or (local!='&&' and not newer(tag,local)):
            raise ValueError()
        package=pending/'package'
        with checked_file(package,LIMIT) as f:
            digest=hashlib.sha256()
            for chunk in iter(lambda:f.read(1024**2),b''):
                digest.update(chunk)
            if digest.hexdigest()!=read_meta(pending/'digest'):
                raise ValueError()
            backup.mkdir(parents=True)
            f.seek(0)
            unpack(f,tag,backup)
        (trial/'starting').write_text(tag)
        exchange(app,backup)
    finally:
        shutil.rmtree(pending,ignore_errors=True)
    sync_translations(data,backup,app)
    return True


if __name__=='__main__':
    os.umask(0o077)
    app=Path(__file__).resolve().parent
    sys.path.insert(0,str(app))
    import engine
    try:
        state=app.parent/'state'
        directory(state)
        with os.fdopen(os.open(state/'up.lock',os.O_WRONLY|os.O_CREAT|os.O_NOFOLLOW|os.O_NONBLOCK,0o600),'wb') as lock:
            fcntl.flock(lock,fcntl.LOCK_EX|fcntl.LOCK_NB)
            print(*check(app,sys.argv[1],engine.download),flush=True)
    except Exception:
        sys.exit(3)
