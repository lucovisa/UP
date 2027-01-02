import os,sys,resource
from pathlib import Path
os.umask(0o077)
resource.setrlimit(resource.RLIMIT_CORE,(0,0))
for key in ('SSLKEYLOGFILE','QT_SSL_KEYLOG','QML_IMPORT_TRACE','QML_XHR_DUMP'):
    os.environ.pop(key,None)
app=Path(__file__).resolve().parent
data=app.parent if app.name=="app" else app
root=data.parent
os.chdir(data)
if sys.argv[1:]==['--prepare-desktop']:
    sys.exit(0)

cache=root/'cache'
for d in [cache,data/'config',data/'store',data/'state',data/'tmp',data/'home']:
    if d.is_symlink() or d.resolve().parent not in (root,data):
        sys.exit(2)
    d.mkdir(exist_ok=True)
    if d.stat().st_uid!=os.geteuid():
        sys.exit(2)
    d.chmod(0o700)
config=data/'config'/'UP'
if config.is_symlink():
    sys.exit(2)
config.mkdir(exist_ok=True,mode=0o700)
config.chmod(0o700)
for name in ['UP.conf','UP.ini']:
    path=config/name
    if path.is_symlink() or (path.exists() and (not path.is_file() or path.stat().st_nlink!=1)):
        sys.exit(2)
    if path.exists():
        path.chmod(0o600)
if 'DISPLAY' in os.environ and not os.getenv('XAUTHORITY'):
    os.environ['XAUTHORITY']=str(Path.home()/'.Xauthority')
os.environ.update(HOME=str(data/'home'),XDG_CONFIG_HOME=str(data/'config'),XDG_DATA_HOME=str(data/'store'),
                  XDG_CACHE_HOME=str(cache),XDG_STATE_HOME=str(data/'state'),TMPDIR=str(data/'tmp'),
                  LD_LIBRARY_PATH=str(app/'lib'),QT_PLUGIN_PATH=str(app/'plugins'),
                  QML_IMPORT_PATH=str(app/'qml'),QML2_IMPORT_PATH=str(app/'qml'))
os.execv(app/'bin'/'UP',[str(app/'bin'/'UP'),*sys.argv[1:]])
