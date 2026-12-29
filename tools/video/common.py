# SPDX-License-Identifier: GPL-3.0-or-later
#
# Folders, fonts and ffmpeg calls shared by film.py, montage.py and thumbnails.py.
import os
import subprocess
from functools import lru_cache
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
ASSETS = ROOT / "assets"
# Everything is written here, outside Git. ZG_VIDEO_DIR chooses another folder.
OUT = Path(os.environ.get("ZG_VIDEO_DIR", ROOT / "build" / "video")).resolve()
TAKES_DIR = OUT / "takes"
WORK = OUT / "work"

GOLD, DARK = "#f0dfb4", "#14100c"
TITLE_FONT, BOLD, REGULAR = "grenze-gotisch-700", "alegreya-sans-700", "alegreya-sans-400"


def ffmpeg(*args):
    done = subprocess.run(["ffmpeg", "-loglevel", "error", "-y", *map(str, args)],
                          capture_output=True, text=True)
    if done.returncode:
        raise SystemExit(f"ffmpeg: {done.stderr[-900:]}")


def frame(video, second, target):
    from PIL import Image

    ffmpeg("-ss", second, "-i", video, "-frames:v", 1, target)
    return Image.open(target).convert("RGB")


@lru_cache(maxsize=None)
def font(name, size):
    """The fonts of the web page, which Pillow can only read once unpacked."""
    from fontTools.ttLib import TTFont
    from PIL import ImageFont

    unpacked = WORK / f"{name}.ttf"
    if not unpacked.exists():
        WORK.mkdir(parents=True, exist_ok=True)
        packed = TTFont(ROOT / "web" / "fonts" / f"{name}.woff2")
        packed.flavor = None
        packed.save(unpacked)
    return ImageFont.truetype(str(unpacked), size)


def logo(size):
    from PIL import Image

    return Image.open(ROOT / "web/images/logo.avif").convert("RGBA").resize(size, Image.LANCZOS)
