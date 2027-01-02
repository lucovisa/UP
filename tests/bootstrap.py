from pathlib import Path
import os
import sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'runtime'))
import engine

binary = Path('build/xray').resolve()
wanted,asset = engine.latest()
os.environ.pop("UP_BUILD_TOKEN",None)
print('XTLS/Xray-core',asset['browser_download_url'],asset['digest'])
engine.unpack(asset,binary)
engine.validate(binary,wanted)
