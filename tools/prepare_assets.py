#!/usr/bin/env python3
"""
Prepare the game data of the PSP release (NFH_PSP_v0_2_2.zip) for the SDL2 port.

  prepare_assets.py <NFH_PSP_v0_2_2.zip | extracted folder> <output folder>

Copies assets_thq/, assets_my/ and data/ and converts the PSP-only .at3 music to .ogg
(see convert_audio.py for why that needs care). The PSP EBOOT.PBP / ICON files are left out.
Copy the output folder's three directories into the port folder on the handheld:
    ports/neighboursfromhell/{assets_thq,assets_my,data}

Needs: python3 and ffmpeg (with libvorbis) on the PC.
"""
import os, shutil, sys, zipfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from convert_audio import convert   # noqa: E402

KEEP = ('assets_thq', 'assets_my', 'data')

def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    src, out = sys.argv[1], sys.argv[2]
    if not shutil.which('ffmpeg'):
        sys.exit('ffmpeg not found in PATH (needed to convert the .at3 music)')
    os.makedirs(out, exist_ok=True)

    if os.path.isfile(src) and zipfile.is_zipfile(src):
        with zipfile.ZipFile(src) as z:
            members = [m for m in z.namelist() if m.split('/')[0] in KEEP]
            if not members:
                sys.exit('no assets_thq/assets_my/data folders inside the zip')
            z.extractall(out, members)
    elif os.path.isdir(src):
        for k in KEEP:
            if os.path.isdir(os.path.join(src, k)):
                shutil.copytree(os.path.join(src, k), os.path.join(out, k), dirs_exist_ok=True)
    else:
        sys.exit('source must be the release .zip or an extracted folder')

    n = 0
    for root, _d, files in os.walk(out):
        for f in sorted(files):
            if f.lower().endswith('.at3'):
                at3 = os.path.join(root, f)
                convert(at3, os.path.splitext(at3)[0] + '.ogg', 4)
                os.remove(at3)
                n += 1
                print('converted', os.path.relpath(at3, out))
    missing = [k for k in KEEP if not os.path.isdir(os.path.join(out, k))]
    if missing:
        sys.exit('missing folders in output: %s' % ', '.join(missing))
    print('done: %d music files converted -> %s' % (n, out))

if __name__ == '__main__':
    main()
