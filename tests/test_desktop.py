"""Portable desktop launch checks on Linux"""
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import sys
import tempfile
import time
import unittest

SOURCE=Path(__file__).resolve().parents[1]


class Desktop(unittest.TestCase):
    def setUp(self):
        tmp=tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root=Path(tmp.name)/"UP тест 'portable' #1 + 50%"
        self.data=self.root/'data'
        self.app=self.data/'app'
        (self.app/'bin').mkdir(parents=True)
        (self.data/'bin').mkdir()
        self.desktop=self.root/'UP.desktop'
        shutil.copyfile(SOURCE/'cmake/up.desktop.in',self.desktop)
        shutil.copyfile(SOURCE/'runtime/bootstrap.py',self.data/'launcher.py')
        shutil.copyfile(SOURCE/'runtime/app_update.py',self.app/'app_update.py')
        (self.app/'version.txt').write_text('v1')
        (self.app/'start.py').write_text("from pathlib import Path\nPath(__file__).with_name('started').touch()\n")
        for f in (self.data/'bin/xray',self.app/'bin/UP',self.data/'UP'):
            f.write_bytes(b'fixture')
            f.chmod(0o700)
        for f in self.root.rglob('*'):
            f.chmod(0o700 if f.is_dir() else f.stat().st_mode&0o755)
        self.root.chmod(0o700)
        self.desktop.chmod(0o700)
        self.started=self.app/'started'
        self.env={'HOME':tmp.name,'PATH':'/usr/bin:/bin','LANG':'C.UTF-8'}
        line=next(s[5:] for s in self.desktop.read_text().splitlines() if s.startswith('Exec='))
        self.cmd=shlex.split(line)
        self.assertEqual(self.cmd.pop(),'%k')

    def test_expanded_paths(self):
        for arg in (str(self.desktop),self.desktop.as_uri()):
            with self.subTest(path=arg):
                subprocess.run(self.cmd+[arg],cwd=self.root.parent,env=self.env,timeout=5,check=True)
                self.assertTrue(self.started.is_file())
                self.started.unlink()

    def test_gio_environment(self):
        env=dict(self.env,GIO_LAUNCHED_DESKTOP_FILE=str(self.desktop))
        subprocess.run(self.cmd,cwd=self.root.parent,env=env,timeout=5,check=True)
        self.assertTrue(self.started.is_file())

    def test_gio_launch(self):
        subprocess.run(['gio','launch','./UP.desktop'],cwd=self.root,env=self.env,timeout=5,check=True)
        end=time.monotonic()+5
        while not self.started.is_file() and time.monotonic()<end:
            time.sleep(.05)
        self.assertTrue(self.started.is_file())

    def test_unrelated_folder(self):
        result=subprocess.run(self.cmd,cwd=self.root.parent,env=self.env,timeout=5,capture_output=True)
        self.assertNotEqual(result.returncode,0)
        self.assertIn(b'E01',result.stderr)
        self.assertFalse(self.started.exists())

    def test_linked_launcher(self):
        launcher=self.data/'launcher.py'
        launcher.unlink()
        launcher.symlink_to(SOURCE/'runtime/bootstrap.py')
        result=subprocess.run(self.cmd,cwd=self.root,env=self.env,timeout=5,capture_output=True)
        self.assertNotEqual(result.returncode,0)
        self.assertIn(b'E01',result.stderr)
        self.assertFalse(self.started.exists())

    def test_desktop_repairs_and_launches(self):
        for d in (self.root,self.data,self.app,self.data/'bin',self.app/'bin'):
            d.chmod(0o775)
        files=[self.desktop,self.data/'UP',self.data/'bin/xray',self.app/'bin/UP']
        scripts=[self.data/'launcher.py',self.app/'start.py',self.app/'version.txt',self.app/'app_update.py']
        for path in files+scripts:
            path.chmod(0o664)
        private=self.data/'unrelated'
        private.write_text('leave alone')
        private.chmod(0o640)
        for arg in (self.desktop.as_uri(),str(self.desktop)):
            result=subprocess.run(self.cmd+[arg],cwd=self.root.parent,env=self.env,
                                  timeout=5,capture_output=True,check=True)
            self.assertNotIn(b'--repair',result.stderr)
            self.assertTrue(self.started.is_file())
            self.started.unlink()
            for path in files:
                self.assertEqual(path.stat().st_mode&0o122,0o100)
            for path in scripts:
                self.assertEqual(path.stat().st_mode&0o133,0)
            self.assertEqual(private.stat().st_mode&0o777,0o640)
            self.assertFalse(any(f.suffix.lower() in ('.png','.ico','.svg') for f in self.root.rglob('*')))

    def test_desktop_refuses_unsafe_target_before_repair(self):
        path=self.data/'bin/xray'
        path.unlink()
        target=self.root.parent/'outside'
        target.write_text('not a binary')
        target.chmod(0o600)
        self.root.chmod(0o775)
        for kind in ('symlink','hardlink'):
            with self.subTest(kind=kind):
                if kind=='symlink':
                    path.symlink_to(target)
                else:
                    os.link(target,path)
                result=subprocess.run(self.cmd+[str(self.desktop)],env=self.env,timeout=5,capture_output=True)
                self.assertNotEqual(result.returncode,0)
                self.assertIn(b'E04',result.stderr)
                self.assertNotIn(b'python3',result.stderr)
                self.assertEqual(target.stat().st_mode&0o777,0o600)
                self.assertEqual(self.root.stat().st_mode&0o777,0o775)
                self.assertFalse(self.started.exists())
                path.unlink()

    def test_noexec_error(self):
        import runpy
        from types import SimpleNamespace
        from unittest.mock import patch
        loader=runpy.run_path(str(self.data/'launcher.py'))
        binary=self.app/'bin/UP'
        binary.chmod(0o600)
        with patch('os.statvfs',return_value=SimpleNamespace(f_flag=os.ST_NOEXEC)):
            with self.assertRaisesRegex(loader['LaunchError'],'E07'):
                loader['repair_launch_files'](self.data)
        self.assertEqual(binary.stat().st_mode&0o777,0o600)

    def test_repair(self):
        self.root.chmod(0o775)
        for path in (self.desktop,self.data/'UP',self.app/'bin/UP',self.data/'bin/xray'):
            path.chmod(0o664)
        cli=[sys.executable,'-I','-B','data/launcher.py']
        result=subprocess.run(cli,cwd=self.root,env=self.env,capture_output=True,timeout=5)
        self.assertEqual(result.returncode,2)
        self.assertIn(b'E02',result.stderr)
        self.assertFalse(self.started.exists())
        subprocess.run(cli+['--repair'],cwd=self.root,env=self.env,check=True,timeout=5)
        self.assertTrue(self.started.is_file())
        for path in (self.root,self.desktop,self.data/'UP',self.app/'bin/UP',self.data/'bin/xray'):
            self.assertEqual(path.stat().st_mode&0o122,0o100)

    def test_repair_refuses_links(self):
        binary=self.app/'bin/UP'
        binary.unlink()
        target=self.root.parent/'target'
        target.write_bytes(b'fixture')
        target.chmod(0o600)
        binary.symlink_to(target)
        cli=[sys.executable,'-I','-B','data/launcher.py','--repair']
        result=subprocess.run(cli,cwd=self.root,env=self.env,capture_output=True,timeout=5)
        self.assertEqual(result.returncode,2)
        self.assertIn(b'E04',result.stderr)
        self.assertEqual(target.stat().st_mode&0o777,0o600)
        self.assertFalse(self.started.exists())


if __name__=='__main__':
    unittest.main()
