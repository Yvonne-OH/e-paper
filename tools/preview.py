"""Generate examples from the actual display renderer."""
import calendar
from pathlib import Path
import subprocess
from PIL import Image

for mode, name in [(1,'calendar'),(1,'calendar-air'),(2,'clock')]:
    stamp = calendar.timegm((2026, 12, 16, 8, 36, 0))
    raw = subprocess.check_output(['.build/preview', str(stamp), str(mode), '0', '2940'] + (['4','0','358','271','331'] if name!="calendar" else []))
    assert len(raw) == 296*128 and set(raw) == {0,1,2}
    im = Image.frombytes('P', (296,128), raw)
    im.putpalette([255,255,255, 0,0,0, 197,33,29])
    Path('docs/ink').mkdir(parents=True,exist_ok=True)
    im.save(f'docs/ink/{name}.png')
    im.resize((888,384), 0).save(f"docs/ink/{name}-3x.png")
    im.resize((888,384), 0).save(f'.build/{name}.png')
