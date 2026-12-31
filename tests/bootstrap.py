from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'runtime'))
import engine

binary = Path('build/xray').resolve()
wanted,asset = engine.latest()
print('XTLS/Xray-core',asset['browser_download_url'],asset['digest'])
engine.unpack(asset,binary,binary.with_name('Xray-LICENSE'))
import os
os.environ.pop("UP_BUILD_TOKEN",None)
engine.validate(binary,wanted)
