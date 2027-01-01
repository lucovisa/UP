import os,sys
from pathlib import Path
os.umask(0o077)
data=Path(__file__).resolve().parent
root=data.parent
os.chdir(data)
cache=root/'cache'
for d in [cache,data/'config',data/'store',data/'state',data/'tmp',data/'home']:
    if d.is_symlink() or d.resolve().parent not in (root,data):
        sys.exit(2)
    d.mkdir(exist_ok=True)
if 'DISPLAY' in os.environ and not os.getenv('XAUTHORITY'):
    os.environ['XAUTHORITY']=str(Path.home()/'.Xauthority')
os.environ.update(HOME=str(data/'home'),XDG_CONFIG_HOME=str(data/'config'),XDG_DATA_HOME=str(data/'store'),
                  XDG_CACHE_HOME=str(cache),XDG_STATE_HOME=str(data/'state'),TMPDIR=str(data/'tmp'),
                  LD_LIBRARY_PATH=str(data/'lib'),QT_PLUGIN_PATH=str(data/'plugins'),
                  QML_IMPORT_PATH=str(data/'qml'),QML2_IMPORT_PATH=str(data/'qml'))
os.execv(data/'bin'/'UP',[str(data/'bin'/'UP'),*sys.argv[1:]])
