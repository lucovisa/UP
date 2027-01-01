import os,sys
from pathlib import Path
os.umask(0o077)
data=Path(__file__).resolve().parent
root=data.parent
os.chdir(data)
ICON_DATA = ""

def prepare_desktop():
    import base64,struct,tempfile,re
    desktop=root/'UP.desktop'
    if not desktop.is_file() or desktop.is_symlink():
        raise ValueError('Missing UP.desktop')
    png=base64.b64decode(ICON_DATA,validate=True)
    if png[:8]!=b'\x89PNG\r\n\x1a\n' or struct.unpack('>II',png[16:24])!=(256,256):
        raise ValueError('Invalid icon')
    icon=data/'up.ico'
    descriptor=struct.pack('<HHHBBBBHHII',0,1,1,0,0,0,0,1,32,len(png),22)
    with tempfile.NamedTemporaryFile(dir=data,delete=False) as out:
        out.write(descriptor+png)
    os.replace(out.name,icon)
    path=str(icon).replace('\\','\\\\').replace('\n','\\n').replace('\r','\\r')
    changed=re.sub('^Icon=.*$',lambda m:'Icon='+path,desktop.read_text(),flags=re.M)
    with tempfile.NamedTemporaryFile(dir=root,delete=False) as out:
        out.write(changed.encode())
    os.chmod(out.name,0o755)
    os.replace(out.name,desktop)

if sys.argv[1:]==['--prepare-desktop']:
    prepare_desktop()
    sys.exit(0)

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
