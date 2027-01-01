"""Portable entry point kept outside the versioned directory"""
import fcntl
import os
from pathlib import Path
import sys

os.umask(0o077)
data=Path(__file__).resolve().parent
app=data/'app'
state=data/'state'
if state.is_symlink() or app.is_symlink():
    sys.exit(2)
state.mkdir(exist_ok=True)
lock=os.open(data,os.O_RDONLY|os.O_DIRECTORY)
try:
    fcntl.flock(lock,fcntl.LOCK_EX|fcntl.LOCK_NB)
except BlockingIOError:
    fcntl.flock(lock,fcntl.LOCK_SH)
else:
    if sys.argv[1:]!=['--prepare-desktop']:
        previous=state/'up-trial'/'bundle'
        marker=state/'up-trial'/'starting'
        recover=marker.is_file() and (app/'version.txt').is_file() and marker.read_bytes()==(app/'version.txt').read_bytes()
        sys.path.insert(0,str(previous if recover and (previous/'app_update.py').is_file() else app))
        import app_update
        try:
            app_update.apply(data)
        except Exception:
            (state/'up-failed').touch()
    fcntl.flock(lock,fcntl.LOCK_SH)
os.set_inheritable(lock,True)
os.execv(sys.executable,[sys.executable,'-I','-B',str(app/'start.py'),*sys.argv[1:]])
