"""Rebuild the local Windows renderer and run the campaign regression."""
import os,subprocess,sys
from pathlib import Path
os.chdir(Path(__file__).parent)
base=Path(os.environ['TEMP'])/'opencode'
zig=base/'cru-zig/ziglang/zig.exe'
lib=base/'revc-lua.lib'
sources=list(Path('main/lua').glob('*.c'))
if not lib.exists() or any(p.stat().st_mtime>lib.stat().st_mtime for p in Path('main/lua').glob('*')):
    subprocess.run([zig,'build-lib','-lc','-O','ReleaseSmall','-femit-bin='+str(lib),*sources],check=True)
save='--save' in sys.argv
exe=base/('revc-save.exe' if save else 'revc-test.exe')
subprocess.run([zig,'c++','-std=c++20','-O2','-fno-exceptions','-fno-rtti','-o',exe,'test.cpp',lib]+(['-DTEST_SAVE'] if save else []),check=True)
if not save:
    subprocess.run([exe,'core'],check=True)
    subprocess.run([exe,'life'],check=True)
    subprocess.run([exe,'roadtest'],check=True)
    raw=subprocess.check_output([exe,'drive'])
    data=raw[raw.index(b'Model,'):].replace(b'\r\n',b'\n')
    assert len(data.splitlines())==85
    Path('driving.csv').write_bytes(data)
    subprocess.run([exe,'physics'],check=True)
    subprocess.run([exe,'language'],check=True)
    subprocess.run([exe,'shore'],check=True)
    subprocess.run([exe,'features'],check=True)
    subprocess.run([exe,'rooms'],check=True)
    subprocess.run([exe,'police'],check=True)
    subprocess.run([exe,'combat'],check=True)
    subprocess.run([exe,'street'],check=True)
    subprocess.run([exe,'campaign'],check=True)
    subprocess.run([exe],check=True)
    subprocess.run([sys.executable,'report.py'],check=True)
