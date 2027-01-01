import os,sys,stat
from pathlib import Path
os.umask(0o077)
app=Path(__file__).resolve().parent
data=app.parent if app.name=="app" else app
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
    if icon.is_symlink() or not icon.is_file() or icon.stat().st_size!=len(descriptor)+len(png) or icon.read_bytes()!=descriptor+png:
        with tempfile.NamedTemporaryFile(dir=data,delete=False) as out:
            out.write(descriptor+png)
        os.replace(out.name,icon)
    path=str(icon).replace('\\','\\\\').replace('\n','\\n').replace('\r','\\r')
    original=desktop.read_text(encoding='utf-8')
    changed=re.sub('^Icon=.*$',lambda m:'Icon='+path,original,flags=re.M)
    if changed==original:
        return
    with tempfile.NamedTemporaryFile(dir=root,delete=False) as out:
        out.write(changed.encode())
    os.chmod(out.name,stat.S_IMODE(desktop.stat().st_mode)&0o755)
    os.replace(out.name,desktop)

if sys.argv[1:]==['--prepare-desktop']:
    prepare_desktop()
    sys.exit(0)

try:
    prepare_desktop()
except (OSError,ValueError):
    print('UP desktop icon unavailable',file=sys.stderr)

cache=root/'cache'
for d in [cache,data/'config',data/'store',data/'state',data/'tmp',data/'home']:
    if d.is_symlink() or d.resolve().parent not in (root,data):
        sys.exit(2)
    d.mkdir(exist_ok=True)
if 'DISPLAY' in os.environ and not os.getenv('XAUTHORITY'):
    os.environ['XAUTHORITY']=str(Path.home()/'.Xauthority')
os.environ.update(HOME=str(data/'home'),XDG_CONFIG_HOME=str(data/'config'),XDG_DATA_HOME=str(data/'store'),
                  XDG_CACHE_HOME=str(cache),XDG_STATE_HOME=str(data/'state'),TMPDIR=str(data/'tmp'),
                  LD_LIBRARY_PATH=str(app/'lib'),QT_PLUGIN_PATH=str(app/'plugins'),
                  QML_IMPORT_PATH=str(app/'qml'),QML2_IMPORT_PATH=str(app/'qml'))
os.execv(app/'bin'/'UP',[str(app/'bin'/'UP'),*sys.argv[1:]])
