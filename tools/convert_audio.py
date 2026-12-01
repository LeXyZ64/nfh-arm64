#!/usr/bin/env python3
"""
Convert the PSP-only ATRAC3/ATRAC3+ (.at3) music of Neighbours from Hell to OGG Vorbis
so that SDL2_mixer can play it.

Why two steps (decode to WAV, then encode)?
  ffmpeg's ATRAC3+ decoder emits irregular timestamps; piping it straight into the
  Ogg muxer silently drops most of the audio (a 183 s track came out as 18 s).
  Decoding to WAV first ignores timestamps and is reliable.

Why trim to the 'smpl' loop points?
  Every .at3 carries a sample loop [start, end] (start == codec priming delay, end ==
  last real sample). Cutting the decoded audio to exactly that range yields an OGG whose
  start and end are the true audio boundaries, so Mix_PlayMusic(-1) loops seamlessly.

Usage:  convert_audio.py <game_dir> [--keep-at3] [--quality 4]
Needs:  python3, ffmpeg (with libvorbis)
"""
import argparse, os, struct, subprocess, sys, tempfile, shutil

def read_riff_info(path):
    d = open(path, 'rb').read()
    if d[:4] != b'RIFF' or d[8:12] != b'WAVE':
        raise ValueError('not a RIFF/WAVE file')
    p, fact, loop = 12, None, None
    while p + 8 <= len(d):
        cid, sz = d[p:p+4], struct.unpack('<I', d[p+4:p+8])[0]
        body = d[p+8:p+8+sz]
        if cid == b'fact' and sz >= 4:
            fact = struct.unpack('<I', body[:4])[0]
        elif cid == b'smpl' and sz >= 36:
            nloops = struct.unpack('<I', body[28:32])[0]
            if nloops >= 1 and sz >= 36 + 24:
                _cue, _typ, start, end, _frac, _play = struct.unpack('<6I', body[36:60])
                loop = (start, end)
        p += 8 + sz + (sz & 1)
    return fact, loop

def run(cmd):
    r = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
    if r.returncode != 0:
        raise RuntimeError('command failed: ' + ' '.join(cmd) + '\n' + r.stderr[-800:])

def convert(at3, ogg, quality):
    fact, loop = read_riff_info(at3)
    with tempfile.TemporaryDirectory() as tmp:
        wav = os.path.join(tmp, 'full.wav')
        run(['ffmpeg', '-hide_banner', '-loglevel', 'error', '-y', '-i', at3, '-f', 'wav', wav])
        af = []
        if loop:                                  # trim to the real audio region
            start, end = loop
            af = ['-af', 'atrim=start_sample=%d:end_sample=%d,asetpts=N/SR/TB' % (start, end + 1)]
        elif fact:
            af = ['-af', 'atrim=end_sample=%d,asetpts=N/SR/TB' % fact]
        run(['ffmpeg', '-hide_banner', '-loglevel', 'error', '-y', '-i', wav] + af +
            ['-c:a', 'libvorbis', '-q:a', str(quality), ogg])
    return fact, loop

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('game_dir')
    ap.add_argument('--keep-at3', action='store_true', help='do not delete the .at3 files')
    ap.add_argument('--quality', type=int, default=4, help='libvorbis -q:a (default 4, ~128 kbps)')
    a = ap.parse_args()
    if not shutil.which('ffmpeg'):
        sys.exit('ffmpeg not found in PATH')
    found = 0
    for root, _dirs, files in os.walk(a.game_dir):
        for f in sorted(files):
            if f.lower().endswith('.at3'):
                found += 1
                src = os.path.join(root, f)
                dst = os.path.splitext(src)[0] + '.ogg'
                fact, loop = convert(src, dst, a.quality)
                print('OK  %-60s samples=%s loop=%s' % (os.path.relpath(src, a.game_dir), fact, loop))
                if not a.keep_at3:
                    os.remove(src)
    if not found:
        print('no .at3 files found under', a.game_dir)

if __name__ == '__main__':
    main()
