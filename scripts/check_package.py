#!/usr/bin/env python3
"""Validate the archive a player downloads, including library and data lookup."""
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp) / "earthsiege2-cpp"
    shutil.unpack_archive(sys.argv[1], tmp)
    exe = root / ("earthsiege2.exe" if os.name == "nt" else "earthsiege2")
    for item in (exe, root / "assets/manual/index.html", root / "assets/game/VOL/SIMVOL0.VOL",
                 root / "assets/game/CD/track07.flac", root / "NOTICE.md",
                 root / "licenses/HERCULAN-LICENSE.txt", root / "licenses/GLFW.md",
                 root / "licenses/miniaudio.txt", root / "licenses/FFmpeg-LGPL-2.1.txt",
                 root / "source/ffmpeg-8.1.2.tar.xz", root / "source/build-ffmpeg.sh"):
        if not item.is_file() or item.stat().st_size == 0:
            sys.exit(f"Missing package file {item}")
    if any((root / name).exists() for name in ("tests", "build", ".git", "saves")):
        sys.exit("Unexpected development files in package")
    for name in ("avcodec", "avformat", "avutil", "swscale", "swresample"):
        pattern = f"{name}-*.dll" if os.name == "nt" else f"lib/lib{name}.*"
        if not any(p.is_file() for p in root.glob(pattern)):
            sys.exit(f"Missing shared library {name}")
    env = dict(os.environ, EARTHSIEGE2_HEADLESS="1", EARTHSIEGE2_IGNORE_JOYSTICKS="1")
    for key in ("LD_LIBRARY_PATH", "DYLD_LIBRARY_PATH"):
        env.pop(key, None)
    if os.name == "nt":
        env["PATH"] = str(Path(os.environ["SYSTEMROOT"]) / "System32")
    shot = Path(tmp) / "flight.ppm"
    subprocess.run([exe, "--no-audio", "--demo", "3", "--frames", "2",
                    "--screenshot", shot, "--save-dir", Path(tmp) / "saves"],
                   env=env, cwd=tmp, check=True, timeout=60)
    if not shot.read_bytes().startswith(b"P6\n640 480\n255\n"):
        sys.exit("Unexpected demo frame")
