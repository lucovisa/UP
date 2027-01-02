"""Portable entry point kept outside the versioned directory"""
import ctypes
import fcntl
import os
from pathlib import Path
import resource
import runpy
import stat
import sys


def owned(path,directory=False):
    mode=path.lstat()
    valid=stat.S_ISDIR(mode.st_mode) if directory else stat.S_ISREG(mode.st_mode) and mode.st_nlink==1
    if not valid or mode.st_uid!=os.geteuid() or mode.st_mode&0o022:
        raise ValueError()


def marker_value(path):
    owned(path)
    with path.open('rb') as src:
        value=src.read(129)
    if not 0<len(value)<=128:
        raise ValueError()
    return value


def mark_failed(state):
    try:
        with (state/'up-failed').open('xb'):
            pass
    except FileExistsError:
        pass


def check_bundle(folder):
    owned(folder,True)
    owned(folder/'bin',True)
    for name in ('app_update.py','version.txt','start.py','bin/UP'):
        owned(folder/name)


def walk_error(error):
    raise error


def recover_before_import(app,state):
    trial=state/'up-trial'
    if not os.path.lexists(trial):
        return None
    owned(trial,True)
    backup=trial/'bundle'
    if os.path.lexists(backup):
        owned(backup,True)
    marker=trial/'starting'
    if not os.path.lexists(marker) or marker_value(marker)!=marker_value(app/'version.txt'):
        return None
    check_bundle(backup)
    for folder,dirs,files in os.walk(backup,onerror=walk_error):
        for name in dirs:
            owned(Path(folder)/name,True)
        for name in files:
            owned(Path(folder)/name)
    # Restore the previous installation before loading any module
    swap=ctypes.CDLL(None,use_errno=True).renameat2
    swap.argtypes=[ctypes.c_int,ctypes.c_char_p,ctypes.c_int,ctypes.c_char_p,ctypes.c_uint]
    if swap(-100,os.fsencode(app),-100,os.fsencode(backup),2)!=0:
        raise OSError(ctypes.get_errno(),'Cannot restore UP')
    marker.unlink()
    mark_failed(state)
    return backup


def main():
    os.umask(0o077)
    resource.setrlimit(resource.RLIMIT_CORE,(0,0))
    data=Path(__file__).resolve().parent
    app=data/'app'
    state=data/'state'
    owned(data.parent,True)
    owned(data,True)
    owned(app,True)
    owned(data/'bin',True)
    state.mkdir(exist_ok=True)
    owned(state,True)
    state.chmod(0o700)
    lock=os.open(data,os.O_RDONLY|os.O_DIRECTORY|os.O_NOFOLLOW)
    try:
        fcntl.flock(lock,fcntl.LOCK_EX|fcntl.LOCK_NB)
    except BlockingIOError:
        fcntl.flock(lock,fcntl.LOCK_SH)
    else:
        if sys.argv[1:]!=['--prepare-desktop']:
            previous=recover_before_import(app,state)
            check_bundle(app)
            updater=runpy.run_path(str(app/'app_update.py'))
            try:
                if previous:
                    updater['sync_translations'](data,previous,app)
                updater['apply'](data)
            except Exception:
                mark_failed(state)
        fcntl.flock(lock,fcntl.LOCK_SH)
    check_bundle(app)
    os.set_inheritable(lock,True)
    os.execv(sys.executable,[sys.executable,'-I','-B',str(app/'start.py'),*sys.argv[1:]])


if __name__=='__main__':
    try:
        main()
    except (OSError,ValueError,AttributeError):
        sys.exit(2)
