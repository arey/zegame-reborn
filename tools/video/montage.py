#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Cuts the takes, writes the words on them, adds the music: one video per language, and a sheet of
# pictures to check it at a glance.
#   tools/video/montage.py        both languages
#   tools/video/montage.py en     English only
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

from PIL import Image, ImageDraw

from common import ASSETS, BOLD, DARK, GOLD, OUT, REGULAR, TAKES_DIR, TITLE_FONT, WORK, ffmpeg, font, logo
from scenario import END, MUSIC, SHOTS, TAKES, TITLE

W, H = 1920, 1080
SILENCE = ["-f", "lavfi", "-i", "anullsrc=r=48000:cl=stereo"]
PICTURES = {"full": f"scale={W}:{H}:flags=neighbor", "smooth": f"scale={W}:{H}:flags=lanczos"}


def words(title, line, top, target):
    image = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    draw = ImageDraw.Draw(image)
    for y in range(380):
        row = y if top else H - 1 - y
        draw.line((0, row, W, row), fill=(10, 7, 4, min(235, 300 * (380 - y) // 380)))
    first, second = (95, 195) if top else (905, 1005)
    draw.text((W // 2, first), title, font=font(TITLE_FONT, 124), fill=GOLD, anchor="mm",
              stroke_width=3, stroke_fill="#1a120a")
    draw.text((W // 2, second), line, font=font(REGULAR, 54), fill="white", anchor="mm")
    image.save(target)


def title_card(language, target):
    image = Image.new("RGB", (W, H), DARK)
    picture = logo((764, 700))
    image.paste(picture, ((W - 764) // 2, 90), picture)
    draw = ImageDraw.Draw(image)
    line, years = TITLE[language]
    draw.text((W // 2, 880), line, font=font(BOLD, 64), fill=GOLD, anchor="mm")
    draw.text((W // 2, 965), years, font=font(REGULAR, 56), fill="white", anchor="mm")
    image.save(target)


def end_card(language, target):
    image = Image.new("RGB", (W, H), DARK)
    draw, end = ImageDraw.Draw(image), END[language]
    draw.text((W // 2, 210), end["title"], font=font(TITLE_FONT, 150), fill=GOLD, anchor="mm")
    draw.text((W // 2, 380), end["address"], font=font(BOLD, 84), fill="white", anchor="mm")
    for i, line in enumerate(end["lines"]):
        draw.text((W // 2, 490 + 70 * i), line, font=font(REGULAR, 50), fill="#e9d9b0", anchor="mm")
    for i, line in enumerate(end["credits"]):
        draw.text((W // 2, 740 + 72 * i), line, font=font(REGULAR, 46), fill="#c9bb98", anchor="mm")
    image.save(target)


def phone_frame(target):
    image = Image.new("RGB", (W, H), DARK)
    ImageDraw.Draw(image).rounded_rectangle((116, 18, 1804, 808), 62, fill="#2a2622",
                                            outline="#5b5146", width=4)
    hole = Image.new("L", (W, H), 255)
    ImageDraw.Draw(hole).rounded_rectangle((144, 46, 1776, 780), 36, fill=0)
    image.putalpha(hole)
    image.save(target)


def duration(shot):
    return shot["length"] / shot.get("speed", 1)


def render(job):
    index, shot, language = job
    seconds, joined = duration(shot), shot.get("joined")
    target = WORK / f"{index:02}-{language}.mkv"
    still = WORK / f"{index:02}-{language}.png"
    loop = ["-loop", 1, "-framerate", 60, "-i"]
    fades = [] if joined == "start" else ["fade=in:d=0.3"]
    fades += [] if joined == "end" else [f"fade=out:st={seconds - 0.3:.3f}:d=0.3"]
    fades = ",".join(fades)

    if "card" in shot:
        {"title": title_card, "end": end_card}[shot["card"]](language, still)
        inputs = [*loop, still, *SILENCE]
        graph = f"[0]{fades},format=yuv420p[v];[1]anull[a]"
    else:
        words(*shot[language], shot.get("top", False), still)
        inputs = ["-ss", shot["start"], "-t", shot["length"], "-i", TAKES_DIR / f"{shot['take']}.mkv",
                  *loop, still, *SILENCE]
        picture = shot["picture"]
        if picture == "phone":
            inputs += [*loop, WORK / "phone.png"]
            graph = (f"[0:v]crop=954:428:0:88,scale=1636:734:flags=lanczos,pad={W}:{H}:142:46:0x14100c,"
                     "fps=60[p];[p][3]overlay[b];")
        else:
            view = PICTURES.get(picture) or f"crop=640:360:160:{picture},{PICTURES['full']}"
            graph = f"[0:v]setpts=(PTS-STARTPTS)/{shot.get('speed', 1)},{view},fps=60[b];"
        begin, finish = shot["text"]
        text = ["format=rgba"]
        if begin > 0:
            text.append(f"fade=in:st={begin}:d=0.35:alpha=1")
        if finish < seconds:
            text.append(f"fade=out:st={finish - 0.35}:d=0.35:alpha=1")
        graph += f"[1]{','.join(text)}[t];[b][t]overlay,{fades},setsar=1,format=yuv420p[v];"
        # Takes of the editor and of the browser are silent.
        graph += (f"[0:a]aresample=48000,aformat=channel_layouts=stereo,afade=in:d=0.1,"
                  f"afade=out:st={seconds - 0.25}:d=0.25[a]" if "kind" not in TAKES[shot["take"]]
                  else "[2]anull[a]")
    ffmpeg("-threads", 2, *inputs, "-filter_complex", graph, "-map", "[v]", "-map", "[a]",
           "-t", f"{seconds:.3f}", "-r", 60, "-c:v", "libx264", "-preset", "veryfast", "-crf", 16,
           "-c:a", "pcm_s16le", "-ar", 48000, target)
    return target


def assemble(language, parts):
    total, first = sum(map(duration, SHOTS)), duration(SHOTS[0])
    playlist, target = WORK / f"{language}.txt", OUT / f"ZeGame-Reborn-{language.upper()}.mp4"
    playlist.write_text("".join(f"file '{part}'\n" for part in parts))
    # -14 LUFS is the level YouTube plays at.
    mix = (f"[1]aresample=48000,aformat=channel_layouts=stereo,atrim=0:{total - first},volume=0.6,"
           f"adelay={int(first * 1000)}:all=1,apad=whole_dur={total}[m];[0:a]volume=1.6[s];"
           f"[s][m]amix=inputs=2:normalize=0:duration=first,loudnorm=I=-14:TP=-1.5:LRA=11,"
           f"aresample=48000,afade=out:st={total - 3}:d=3[a]")
    ffmpeg("-f", "concat", "-safe", 0, "-i", playlist, "-i", ASSETS / MUSIC, "-filter_complex", mix,
           "-map", "0:v", "-map", "[a]", "-c:v", "copy", "-c:a", "aac", "-b:a", "256k",
           "-movflags", "+faststart", target)
    sheet = target.with_suffix(".jpg")
    ffmpeg("-i", target, "-vf", "fps=1/3,scale=400:-1,tile=6x6", "-frames:v", 1, sheet)
    report = subprocess.run(["ffmpeg", "-i", target, "-af", "ebur128=peak=true", "-vn", "-f", "null", "-"],
                            capture_output=True, text=True).stderr.split("Summary:")[-1].split()
    print(f"{target}: {total:.1f} s, {report[report.index('I:') + 1]} LUFS, "
          f"peak {report[report.index('Peak:') + 1]} dBFS. To check: {sheet.name}")


def main():
    languages = sys.argv[1:] or ["fr", "en"]
    missing = sorted({s["take"] for s in SHOTS if "take" in s and not (TAKES_DIR / f"{s['take']}.mkv").exists()})
    if missing:
        raise SystemExit(f"Not filmed yet: tools/video/film.py {' '.join(missing)}")
    WORK.mkdir(parents=True, exist_ok=True)
    phone_frame(WORK / "phone.png")
    for name, size in ((TITLE_FONT, 124), (BOLD, 64), (REGULAR, 54)):
        font(name, size)  # unpacked once, before the threads need them
    with ThreadPoolExecutor(3) as pool:
        for language in languages:
            assemble(language, list(pool.map(render, [(i, s, language) for i, s in enumerate(SHOTS)])))


if __name__ == "__main__":
    main()
