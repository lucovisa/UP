import os,sys,base64,re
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
desktop=root/'UP.desktop'
if desktop.is_file() and not desktop.is_symlink():
    text=desktop.read_text()
    logo=re.search(r'^X-UP-Icon=(.+)$',text,re.M)
    if logo:
        icon=cache/'up.png'
        blob=base64.b64decode(logo[1],validate=True)
        if not icon.exists() or icon.is_symlink() or icon.read_bytes()!=blob:
            import tempfile
            with tempfile.NamedTemporaryFile(dir=cache,delete=False) as f:
                f.write(blob)
            os.replace(f.name,icon)
        path=str(icon).replace('\\','\\\\').replace('\n','\\n').replace('\r','\\r')
        new=re.sub('^Icon=.*$',lambda m:'Icon='+path,text,flags=re.M)
        if text!=new:
            with desktop.open('r+') as f:
                f.write(new)
                f.truncate()
if 'DISPLAY' in os.environ and not os.getenv('XAUTHORITY'):
    os.environ['XAUTHORITY']=str(Path.home()/'.Xauthority')
os.environ.update(HOME=str(data/'home'),XDG_CONFIG_HOME=str(data/'config'),XDG_DATA_HOME=str(data/'store'),
                  XDG_CACHE_HOME=str(cache),XDG_STATE_HOME=str(data/'state'),TMPDIR=str(data/'tmp'),
                  LD_LIBRARY_PATH=str(data/'lib'),QT_PLUGIN_PATH=str(data/'plugins'),
                  QML_IMPORT_PATH=str(data/'qml'),QML2_IMPORT_PATH=str(data/'qml'))
os.execv(data/'bin'/'UP',[str(data/'bin'/'UP'),*sys.argv[1:]])
