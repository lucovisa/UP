"""Portable entry point kept outside the versioned directory"""
import ctypes
import errno
import fcntl
import os
from pathlib import Path
import resource
import runpy
import stat
import signal
import subprocess
import sys


class LaunchError(ValueError):
    pass


def report(code,desktop):
    ru=os.getenv('LC_ALL') or os.getenv('LC_MESSAGES') or os.getenv('LANG','')
    hints={
        'E02':('Не удалось восстановить права. Распакуйте UP в отдельную папку в домашнем каталоге.',
               'Could not restore file permissions. Extract UP into its own folder in your home directory.'),
        'E03':('Файлы UP отсутствуют. Распакуйте весь архив заново.',
               'Missing UP files. Extract the complete release again.'),
        'E04':('Обнаружена ссылка, неверный владелец или повреждённый файл. Распакуйте UP в новую личную папку.',
               'Unsafe file, wrong owner or invalid data. Extract UP in a fresh private folder.'),
        'E05':('Нет доступа к папке UP. Распакуйте архив в новую папку на локальном диске с правом записи.',
               'Cannot access UP. Extract the archive into a new writable folder on a local disk.'),
        'E06':('UP не запустился. Распакуйте архив полностью в новую папку и откройте UP.desktop.',
               'UP could not start. Extract the full archive into a new folder and open UP.desktop.'),
        'E07':('На этом диске запрещён запуск программ. Перенесите всю папку UP на диск, где запуск разрешён.',
               'This volume blocks execution. Move the entire UP folder to a volume that allows running applications.')
    }
    message='UP '+code+'  '+hints[code][0 if ru.lower().startswith('ru') else 1]
    print(message,file=sys.stderr,flush=True)
    if not desktop or not (os.getenv('DISPLAY') or os.getenv('WAYLAND_DISPLAY')):
        return
    for cmd in (['/usr/bin/kdialog','--title','UP','--error',message],
                ['/usr/bin/zenity','--error','--no-markup','--title=UP','--text',message],
                ['/usr/bin/notify-send','UP',message],
                ['/usr/bin/xmessage','-center',message]):
        try:
            if subprocess.run(cmd,timeout=90).returncode==0:
                return
        except subprocess.TimeoutExpired:
            return
        except OSError:
            continue


def metadata(path,directory=False):
    mode=path.lstat()
    valid=stat.S_ISDIR(mode.st_mode) if directory else stat.S_ISREG(mode.st_mode) and mode.st_nlink==1
    if not valid or mode.st_uid!=os.geteuid() or mode.st_mode&stat.S_ISUID:
        raise ValueError()
    return mode


def owned(path,directory=False,executable=False):
    mode=metadata(path,directory)
    if mode.st_mode&0o022 or (executable and not mode.st_mode&stat.S_IXUSR):
        raise LaunchError()


def repair_launch_files(data):
    root=data.parent
    if root==Path.home().resolve() or root==Path('/'):
        raise ValueError()
    folders=[root,data,data/'bin',data/'app',data/'app/bin']
    if os.path.lexists(data/'state'):
        folders.append(data/'state')
    scripts=[data/name for name in ('launcher.py','app/start.py','app/app_update.py','app/version.txt')]
    binaries=[root/'UP.desktop',data/'UP',data/'app/bin/UP',data/'bin/xray']
    changes=[]
    # Validate the full list before changing permissions
    for path in folders+scripts+binaries:
        folder=path in folders
        info=metadata(path,folder)
        if not folder and info.st_mode&stat.S_ISGID:
            raise ValueError()
        bits=stat.S_IMODE(info.st_mode)&~0o022
        if folder:
            bits|=0o700
        if path in binaries:
            bits|=stat.S_IXUSR
        if bits!=stat.S_IMODE(info.st_mode):
            changes.append((path,info,bits,folder))
    if os.statvfs(data/'app/bin/UP').f_flag & os.ST_NOEXEC:
        raise LaunchError('E07')
    for path,info,bits,folder in changes:
        flags=os.O_RDONLY|os.O_NOFOLLOW|os.O_NONBLOCK
        fd=os.open(path,flags | (os.O_DIRECTORY if folder else 0))
        try:
            current=os.fstat(fd)
            if (not os.path.samestat(info,current) or current.st_uid!=os.geteuid()
                or current.st_nlink!=info.st_nlink or current.st_mode!=info.st_mode):
                raise ValueError()
            os.fchmod(fd,bits)
            if stat.S_IMODE(os.fstat(fd).st_mode)!=bits:
                raise LaunchError()
        finally:
            os.close(fd)
    for path in binaries:
        owned(path,executable=True)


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


def main(desktop,repair):
    os.umask(0o077)
    resource.setrlimit(resource.RLIMIT_CORE,(0,0))
    data=Path(__file__).resolve().parent
    app=data/'app'
    state=data/'state'
    if desktop or repair:
        repair_launch_files(data)
    owned(data.parent,True)
    owned(data/'launcher.py')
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
    owned(app/'bin/UP',executable=True)
    args=[sys.executable,'-I','-B',str(app/'start.py'),*sys.argv[1:]]
    if desktop:
        child=subprocess.Popen(args,pass_fds=(lock,))
        os.close(lock)
        try:
            status=child.wait(timeout=8)
        except subprocess.TimeoutExpired:
            return
        if status not in (0,-signal.SIGTERM,-signal.SIGHUP,-signal.SIGINT):
            report('E06',True)
            sys.exit(2)
        return
    os.set_inheritable(lock,True)
    os.execv(sys.executable,args)


if __name__=='__main__':
    desktop=sys.argv[1:]==['--desktop']
    repair=sys.argv[1:]==['--repair']
    if desktop or repair:
        del sys.argv[1:]
    try:
        main(desktop,repair)
    except LaunchError as exc:
        report('E07' if exc.args==('E07',) else 'E02',desktop)
    except FileNotFoundError:
        report('E03',desktop)
    except (ValueError,AttributeError):
        report('E04',desktop)
    except OSError as exc:
        report('E05' if exc.errno in (errno.EROFS,errno.EACCES,errno.EPERM) else 'E06',desktop)
    except Exception:
        report('E06',desktop)
    else:
        sys.exit(0)
    sys.exit(2)
