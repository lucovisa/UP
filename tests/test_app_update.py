import hashlib
import io
import json
from pathlib import Path
import stat
import sys
import tempfile
import unittest
from urllib.error import HTTPError
import zipfile

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'runtime'))
import app_update as update


def package(tag,extra=None):
    stream=io.BytesIO()
    with zipfile.ZipFile(stream,'w') as archive:
        for name in sorted(update.REQUIRED):
            value=b'mock'
            if name=='version.txt':
                value=tag.encode()
            if name=='bin/UP':
                value=b'\x7fELF\x02\x01'+bytes(12)+b'\x3e\x00'
            archive.writestr(update.PREFIX+name,value)
        archive.writestr(update.PREFIX+'languages/en.json',b'new')
        archive.writestr(update.PREFIX+'languages/ru.json',b'new')
        archive.writestr('UP/data/config/UP/UP.conf',b'foreign')
        archive.writestr('UP/data/bin/xray',b'foreign')
        if extra:
            archive.writestr(extra,b'untrusted')
    return stream.getvalue()


class Releases(unittest.TestCase):
    def setUp(self):
        tmp=tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.data=Path(tmp.name)/'UP user'/ 'data'
        self.app=self.data/'app'
        self.state=self.data/'state'
        for sub in ('app/languages','bin','state','config/UP','mods','languages'):
            (self.data/sub).mkdir(parents=True)
        for folder in (self.data,self.app):
            (folder/'languages/en.json').write_bytes(b'old')
            (folder/'languages/ru.json').write_bytes(b'old')
        (self.data/'languages/ru.json').write_bytes(b'user')
        for path in ('bin/xray','config/UP/UP.conf','mods/example'):
            (self.data/path).write_bytes(b'local')
        (self.app/'version.txt').write_text('v1.9')
        self.tag='v1.10.0'
        self.blob=package(self.tag)
        self.asset=dict(name='UP.zip',state='uploaded',size=len(self.blob),
                        digest='sha256:'+hashlib.sha256(self.blob).hexdigest(),
                        browser_download_url=update.RELEASES+self.tag+'/UP.zip')
        self.info=dict(tag_name=self.tag,draft=False,prerelease=False,assets=[self.asset])
        self.requests=[]

    def download(self,url,limit):
        self.requests.append(url)
        if url==update.API:
            return json.dumps(self.info).encode()
        self.assertEqual(url,update.RELEASES+self.tag+'/UP.zip')
        self.assertEqual(limit,len(self.blob))
        return self.blob

    def test_check_only(self):
        self.assertEqual(update.check(self.app,'check',self.download),('appAvailable',self.tag))
        self.assertEqual(self.requests,[update.API])
        self.assertFalse(update.apply(self.data))

    def test_no_downgrade(self):
        for tag in ['v1.10','2.1','v1.10.0']:
            (self.app/'version.txt').write_text(tag)
            self.assertEqual(update.check(self.app,'auto',self.download)[0],'appCurrent')
        self.assertEqual(self.requests,[update.API]*3)

    def test_untagged(self):
        (self.app/'version.txt').write_text('&&')
        self.assertEqual(update.check(self.app,'auto',self.download)[0],'appAvailable')
        self.assertFalse(update.apply(self.data))
        self.assertEqual(update.check(self.app,'install',self.download)[0],'appReady')
        self.assertTrue(update.apply(self.data))

    def test_no_releases(self):
        body=io.BytesIO()
        def absent(url,limit):
            raise HTTPError(url,404,'missing',{},body)
        self.assertEqual(update.check(self.app,'check',absent)[0],'appMissing')
        self.assertTrue(body.closed)

    def test_missing_package(self):
        self.asset['name']='sources.zip'
        self.assertEqual(update.check(self.app,'auto',self.download),('appMissing',self.tag))
        self.assertEqual(self.requests,[update.API])

    def test_invalid_asset(self):
        for key,value in [('browser_download_url','https://example.org/UP.zip'),('state','new'),
                          ('size',update.LIMIT+1),('digest','sha256:'+'1'*64)]:
            before=self.asset[key]
            self.asset[key]=value
            with self.assertRaises(ValueError):
                update.check(self.app,'auto',self.download)
            self.asset[key]=before
        self.assertFalse(update.apply(self.data))

    def test_untrusted_zip(self):
        symlink=zipfile.ZipInfo(update.PREFIX+'link')
        symlink.external_attr=(stat.S_IFLNK|0o777)<<16
        for blob in [package('v2'),package(self.tag,symlink),package(self.tag,update.PREFIX+'../secrets')]:
            with self.assertRaises(ValueError):
                update.unpack(io.BytesIO(blob),self.tag)

    def test_tampering(self):
        update.check(self.app,'auto',self.download)
        (self.state/'up-pending/package').write_bytes(b'changed')
        with self.assertRaises(ValueError):
            update.apply(self.data)
        self.assertEqual(update.current(self.app),'v1.9')

    def test_atomic_install(self):
        self.assertEqual(update.check(self.app,'auto',self.download),('appReady',self.tag))
        self.assertEqual(update.current(self.app),'v1.9')
        self.assertTrue(update.apply(self.data))
        self.assertEqual(update.current(self.app),self.tag)
        (self.state/'up-trial/starting').unlink()
        self.assertFalse(update.apply(self.data))
        self.assertEqual(update.current(self.app),self.tag)
        for f in ('bin/xray','mods/example','config/UP/UP.conf'):
            self.assertEqual((self.data/f).read_bytes(),b'local')
        self.assertEqual((self.data/'languages/ru.json').read_bytes(),b'user')
        self.assertEqual((self.data/'languages/en.json').read_bytes(),b'new')

    def test_rollback(self):
        update.check(self.app,'auto',self.download)
        update.apply(self.data)
        self.assertFalse(update.apply(self.data))
        self.assertEqual(update.current(self.app),'v1.9')
        self.assertTrue((self.state/'up-failed').is_file())
        self.assertEqual((self.data/'languages/en.json').read_bytes(),b'old')


if __name__=='__main__':
    if len(sys.argv)==2 and sys.argv[1].endswith('.zip'):
        update.unpack(Path(sys.argv[1]),Path('build/version.txt').read_text())
    else:
        unittest.main()
