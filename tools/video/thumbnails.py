#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Draws the YouTube thumbnails (1280x720) from the takes: three designs, in both languages.
from PIL import Image, ImageDraw, ImageEnhance, ImageFilter

from common import BOLD, OUT, TAKES_DIR, TITLE_FONT, WORK, font, frame, logo
from scenario import THUMBNAILS

W, H = 1280, 720
GOLD = "#ffdf94"


def background(name):
    take, second, x, y, width = THUMBNAILS[name]["frame"]
    image = frame(TAKES_DIR / f"{take}.mkv", second, WORK / "thumbnail.png")
    image = image.crop((x, y, x + width, y + width * 9 // 16)).resize((W, H), Image.NEAREST)
    return ImageEnhance.Contrast(ImageEnhance.Brightness(image).enhance(1.15)).enhance(1.15)


def shade(image, amount):
    """Darkens the picture, by an amount from 0 to 1 that depends on the place."""
    mask = Image.new("L", (W, H))
    mask.putdata([max(0, min(255, int(255 * amount(x / W, y / H)))) for y in range(H) for x in range(W)])
    return Image.composite(Image.new("RGB", (W, H), "#0d0805"), image, mask)


def text(image, place, words, name, size, fill, anchor="lm", stroke=8):
    shadow = Image.new("RGBA", image.size, (0, 0, 0, 0))
    ImageDraw.Draw(shadow).text((place[0] + 5, place[1] + 8), words, font=font(name, size),
                                fill=(0, 0, 0, 220), anchor=anchor, stroke_width=stroke + 4,
                                stroke_fill=(0, 0, 0, 220))
    image.paste(shadow, (0, 0), shadow.filter(ImageFilter.GaussianBlur(8)))
    ImageDraw.Draw(image).text(place, words, font=font(name, size), fill=fill, anchor=anchor,
                               stroke_width=stroke, stroke_fill="#120a05")


def nain(_):
    image = shade(background("nain").filter(ImageFilter.GaussianBlur(3)), lambda x, y: 0.62)
    dwarf = logo((720, 660))
    shadow = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    shadow.paste((0, 0, 0, 230), (555, 45), dwarf.split()[3])
    image.paste(shadow, (0, 0), shadow.filter(ImageFilter.GaussianBlur(18)))
    image.paste(dwarf, (545, 28), dwarf)
    text(image, (50, 190), "ZeGame", TITLE_FONT, 200, GOLD)
    text(image, (50, 350), "Reborn", TITLE_FONT, 200, GOLD)
    text(image, (54, 540), "1998 - 2026", BOLD, 96, "white")
    return image


def duel(language):
    image = shade(background("duel"), lambda x, y: 0.85 * max(0, 1 - x / 0.55))
    for y, words in zip((190, 350), THUMBNAILS["duel"][language]):
        text(image, (45, y), words, TITLE_FONT, 190, GOLD)
    text(image, (50, 540), "ZeGame, 1998 - 2026", BOLD, 68, "white", stroke=6)
    return image


def cercle(language):
    image = shade(background("cercle"), lambda x, y: 0.9 * max(0, (y - 0.7) / 0.2))
    text(image, (640, 620), THUMBNAILS["cercle"][language], TITLE_FONT, 150, GOLD, "mm")
    text(image, (36, 60), "ZeGame Reborn", BOLD, 72, "white", stroke=7)
    return image


if __name__ == "__main__":
    WORK.mkdir(parents=True, exist_ok=True)
    folder = OUT / "thumbnails"
    folder.mkdir(exist_ok=True)
    for design in (nain, duel, cercle):
        for language in ("fr", "en"):
            design(language).save(folder / f"{design.__name__}-{language}.png")
    print(f"Thumbnails in {folder}")
