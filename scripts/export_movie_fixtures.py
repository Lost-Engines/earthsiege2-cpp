#!/usr/bin/env python3
"""Capture independent CLI decode checksums for every bundled original AVI."""
import argparse
import json
from pathlib import Path
import struct
import subprocess
import zlib

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('movies', type=Path)
parser.add_argument('output', type=Path)
args = parser.parse_args()
records = []
for path in sorted(args.movies.glob('*.AVI')):
    metadata = json.loads(subprocess.check_output([
        'ffprobe', '-v', 'error', '-show_streams', '-of', 'json', str(path)]))
    video = next(s for s in metadata['streams'] if s['codec_type'] == 'video')
    width, height = video['width'], video['height']
    length = width * height * 3
    proc = subprocess.Popen(['ffmpeg', '-v', 'error', '-i', str(path), '-map', '0:v:0',
                             '-fps_mode', 'passthrough', '-f', 'rawvideo', '-pix_fmt', 'rgb24', 'pipe:1'], stdout=subprocess.PIPE)
    hashes = bytearray()
    while frame := proc.stdout.read(length):
        assert len(frame) == length, (path, len(frame), length)
        hashes += struct.pack('<I', zlib.crc32(frame))
    assert proc.wait() == 0, path
    pcm = scalar = b''
    if any(s['codec_type'] == 'audio' for s in metadata['streams']):
        audio = ['-v', 'error', '-i', str(path), '-map', '0:a:0',
                 '-ar', '44100', '-ac', '2', '-f', 's16le', 'pipe:1']
        pcm = subprocess.check_output(['ffmpeg', *audio])
        scalar = subprocess.check_output(['ffmpeg', '-cpuflags', '0', *audio])
        assert len(pcm) == len(scalar)
    records.append(f'{path.name} {width} {height} {len(hashes)//4} {zlib.crc32(hashes)} {len(pcm)} {zlib.crc32(pcm)} {zlib.crc32(scalar)}')
args.output.write_text('\n'.join(records)+'\n')
print(f'{len(records)} AVI references written to {args.output}')
