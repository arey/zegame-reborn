#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Films the takes of scenario.py, on Linux, without a screen and without anyone at the keyboard.
#   tools/video/film.py              every take
#   tools/video/film.py robot night  only these
import os
import shutil
import subprocess
import sys
import tempfile
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from common import ASSETS, OUT, ROOT, TAKES_DIR, WORK, ffmpeg, frame
from scenario import TAKES

BUILD = Path(os.environ.get("ZG_BUILD", ROOT / "build" / "linux"))
SITE = os.environ.get("ZG_SITE", "https://arey.github.io/zegame-reborn/")
RUNTIME = Path(tempfile.gettempdir()) / f"zegame-video-{os.getuid()}"  # sockets need a short path
TRIES = 15


class Screen:
    """A hidden screen, with a window manager: without one, the game picture is cropped."""

    def __init__(self, width, height, home, sound=False, manager=True):
        self.size, self.processes, self.sink = f"{width}x{height}", [], None
        read, write = os.pipe()
        self.processes.append(subprocess.Popen(
            ["Xvfb", "-displayfd", str(write), "-screen", "0", f"{self.size}x24"],
            pass_fds=[write], stderr=subprocess.DEVNULL))
        os.close(write)
        with os.fdopen(read) as pipe:
            self.display = f":{pipe.readline().strip()}"
        home.mkdir(parents=True, exist_ok=True)
        self.env = {**os.environ, "DISPLAY": self.display, "HOME": str(home),
                    "XDG_RUNTIME_DIR": str(RUNTIME), "SDL_VIDEO_DRIVER": "x11",
                    "SDL_AUDIO_DRIVER": "pulseaudio" if sound else "dummy"}
        self.env.pop("XDG_DATA_HOME", None)
        if sound:
            # One output per take, so that takes do not hear each other.
            self.sink = f"zegame{self.display[1:]}"
            self.module = self.run("pactl", "load-module", "module-null-sink",
                                   f"sink_name={self.sink}").strip()
            self.env["PULSE_SINK"] = self.sink
        if manager:
            self.start("openbox")
            time.sleep(0.5)

    def __enter__(self):
        return self

    def __exit__(self, *_):
        for process in reversed(self.processes):
            process.terminate()
            try:
                process.wait(3)
            except subprocess.TimeoutExpired:  # the editor asks whether to save the map
                process.kill()
                process.wait()
        if self.sink:
            self.run("pactl", "unload-module", self.module)

    def run(self, *command):
        return subprocess.run([str(c) for c in command], env=self.env, check=True,
                              stdout=subprocess.PIPE, text=True).stdout

    def start(self, *command, log=subprocess.DEVNULL):
        process = subprocess.Popen([str(c) for c in command], env=self.env,
                                   stdout=log, stderr=subprocess.STDOUT)
        self.processes.append(process)
        return process

    def record(self, target, seconds, rate=60, mouse=False):
        sound = ["-thread_queue_size", 1024, "-f", "pulse", "-i", f"{self.sink}.monitor",
                 "-c:a", "pcm_s16le"] if self.sink else []
        return subprocess.Popen(
            [str(a) for a in ["ffmpeg", "-loglevel", "error", "-y", "-thread_queue_size", 1024,
                              "-f", "x11grab", "-draw_mouse", int(mouse), "-framerate", rate,
                              "-video_size", self.size, "-i", self.display, *sound,
                              "-t", seconds, "-c:v", "libx264", "-preset", "ultrafast", "-crf", 10,
                              target]], env=self.env)

    # The game reads the keyboard at a fixed pace: a key must stay down for a moment to be seen.
    def hold(self, key, seconds):
        self.run("xdotool", "keydown", key)
        time.sleep(seconds)
        self.run("xdotool", "keyup", key)

    def move(self, x, y):
        self.run("xdotool", "mousemove", int(x), int(y))

    def click(self, x, y, pause=0.25):
        self.move(x, y)
        time.sleep(pause)
        self.run("xdotool", "mousedown", 1)
        time.sleep(0.15)
        self.run("xdotool", "mouseup", 1)

    def play(self, keys):
        for step in filter(None, (s.split() for s in keys.split(";"))):
            if step[0] == "wait":
                time.sleep(float(step[1]))
            elif step[0] == "hold":
                self.hold(step[1], float(step[2]))
            else:
                {"click": self.click, "move": self.move}[step[0]](step[1], step[2])


def game_data():
    """The data of the game with its music off: montage.py adds the music."""
    data = WORK / "data"
    shutil.rmtree(data, ignore_errors=True)
    data.mkdir(parents=True)
    for source in ASSETS.iterdir():
        if source.name == "ZeGame.ini":
            lines = source.read_bytes().split(b"\n")
            (data / source.name).write_bytes(b"\n".join(
                b"MusicVolume = 0\r" if line.startswith(b"MusicVolume") else line for line in lines))
        else:
            (data / source.name).symlink_to(source)
    return data


def sound_server():
    RUNTIME.mkdir(mode=0o700, exist_ok=True)
    env = {**os.environ, "XDG_RUNTIME_DIR": str(RUNTIME)}
    quiet = dict(env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    if subprocess.run(["pactl", "info"], **quiet).returncode == 0:
        return None
    server = subprocess.Popen(["pulseaudio", "-n", "--exit-idle-time=-1", "--use-pid-file=no",
                               "-L", "module-native-protocol-unix"], **quiet)
    for _ in range(50):
        if subprocess.run(["pactl", "info"], **quiet).returncode == 0:
            return server
        time.sleep(0.1)
    raise SystemExit("PulseAudio does not start.")


def finish(process):
    if process.wait():
        raise SystemExit("The recording failed.")


def film_game(name, take, target, data):
    home = WORK / "home" / take.get("home", name)
    if "home" not in take:
        shutil.rmtree(home, ignore_errors=True)
    # 540 lines, or the picture is enlarged unevenly.
    with Screen(960, 540, home, sound=True) as screen, open(WORK / f"{name}.log", "w") as log:
        game = screen.start(BUILD / "game/zegame", "--data", data, "--fullscreen", "--height", 540,
                            *take["args"].split(), log=log)
        screen.move(959, 539)
        time.sleep(3)
        recording = screen.record(target, take["seconds"], mouse=take.get("mouse", False))
        time.sleep(1)
        screen.play(take.get("keys", ""))
        finish(recording)
        if game.poll() is not None:
            raise SystemExit(f"The game stopped during \"{name}\": see {WORK / name}.log")


def film_editor(name, take, target, data):
    """Draws a small map, then clicks on "try it", which saves it as _essai.niv."""
    home = WORK / "home" / name
    shutil.rmtree(home, ignore_errors=True)
    with Screen(1440, 810, home, manager=False) as screen, open(WORK / f"{name}.log", "w") as log:
        screen.start(BUILD / "game/zegame-editor", "--data", data, log=log)
        time.sleep(3)
        window = screen.run("xdotool", "search", "--onlyvisible", "--name", "diteur").split()[0]
        screen.run("xdotool", "windowmove", window, 0, 0, "windowsize", window, 1440, 810)
        time.sleep(0.7)
        at = [700, 500]

        def glide(x, y, seconds=0.35):
            steps = max(6, int(seconds * 50))
            for i in range(1, steps + 1):
                t = (i / steps) ** 2 * (3 - 2 * i / steps)
                screen.move(at[0] + (x - at[0]) * t, at[1] + (y - at[1]) * t)
                time.sleep(max(0, seconds / steps - 0.004))
            at[:] = [x, y]

        def click(x, y, seconds=0.35):
            glide(x, y, seconds)
            screen.click(x, y, pause=0.08)
            time.sleep(0.12)

        def search(word):
            glide(1250, 106)
            screen.run("xdotool", "click", "--repeat", 3, 1)
            screen.run("xdotool", "type", word)
            time.sleep(0.5)

        # Before the recording: a new map, of 30 squares by 30 rather than 60.
        click(580, 494)
        for y in (391, 417):
            glide(600, y)
            screen.run("xdotool", "click", "--repeat", 2, "--delay", 80, 1)
            time.sleep(0.2)
            screen.run("xdotool", "key", "ctrl+a")
            screen.run("xdotool", "type", "30")
            screen.run("xdotool", "key", "Tab")
            time.sleep(0.2)
        glide(700, 500)
        recording = screen.record(target, take["seconds"], rate=30, mouse=True)
        time.sleep(1.5)
        click(566, 469)  # create
        time.sleep(0.6)
        click(1078, 79)  # scenery
        click(1210, 423)  # oaks
        for x, y in ((300, 330), (760, 290), (640, 650)):
            click(x, y)
        click(1311, 423)
        click(420, 590)
        click(1311, 563)  # engine
        click(700, 460)
        search("maison")
        click(1115, 200)
        click(530, 260)
        search("pig")
        click(1115, 200)
        click(300, 470)
        click(400, 520)
        click(1237, 79)  # characters
        click(1212, 195)  # ogre
        click(620, 340)
        click(1113, 310)
        click(760, 520)
        click(1311, 195)
        click(400, 420)
        time.sleep(0.5)
        click(760, 42, 0.5)  # try it
        finish(recording)
    if not list(home.rglob("_essai.niv")):
        raise SystemExit("The editor saved no map: its buttons have probably moved (film_editor).")


def film_browser(name, take, target, _):
    with Screen(1280, 720, WORK / "home" / name, manager=False) as screen:
        screen.env["HOME"] = os.environ["HOME"]  # where Playwright keeps its browser
        subprocess.run(["node", Path(__file__).with_name("browser.js"), name, SITE,
                        str(take["seconds"]), target], env=screen.env, check=True)


def death(target):
    """True once the game offers to live again: its dark box covers the ground below the hero."""
    box = (330, 372, 635, 405)
    before, after = (sum(frame(target, s, target.with_suffix(".png")).crop(box).convert("L").histogram()[:48])
                     for s in (1, 4.5))
    target.with_suffix(".png").unlink()
    return after > before + 3000


def tints(target):
    """The mean colour of the picture, four times a second."""
    small = subprocess.run(["ffmpeg", "-loglevel", "error", "-i", target, "-vf", "fps=4,scale=1:1",
                            "-f", "rawvideo", "-pix_fmt", "rgb24", "-"],
                           capture_output=True, check=True).stdout
    return [tuple(max(1, c) for c in small[i:i + 3]) for i in range(0, len(small), 3)]


def blows(target):
    """True if the hero is hit, which reddens the picture, twice in the part of the take that is shown."""
    red = [r / g for r, g, _ in tints(target)]
    hit = [r > red[0] * 1.12 for r in red]
    return sum(now and not before for before, now in zip(hit[12:], hit[13:42])) >= 2


def night(target):
    """Cuts the take 1.5 s before night falls. False if it does not fall early enough."""
    blue = [b / r for r, _, b in tints(target)]
    fallen = next((i for i, b in enumerate(blue) if b > blue[0] * 1.15), None)
    if fallen is None or fallen / 4 < 1.5 or fallen / 4 + 7 > len(blue) / 4:
        return False
    whole = target.with_name(f"{target.stem}-whole.mkv")
    target.rename(whole)
    ffmpeg("-ss", fallen / 4 - 1.5, "-i", whole, "-t", 9, "-c:v", "libx264", "-preset", "ultrafast",
           "-crf", 10, "-c:a", "pcm_s16le", target)
    whole.unlink()
    return True


def film(name, data):
    take, target = TAKES[name], TAKES_DIR / f"{name}.mkv"
    kind = {"game": film_game, "editor": film_editor, "browser": film_browser}[take.get("kind", "game")]
    check = {"blows": blows, "death": death, "night": night}.get(take.get("until"), lambda _: True)
    for attempt in range(1, TRIES + 1):
        kind(name, take, target, data)
        if check(target):
            print(f"{name}: filmed" + (f" ({attempt} tries)" if attempt > 1 else ""), flush=True)
            return
    raise SystemExit(f"{name}: no \"{take['until']}\" in {TRIES} tries")


def main():
    names = sys.argv[1:] or list(TAKES)
    if unknown := [n for n in names if n not in TAKES]:
        raise SystemExit(f"Unknown take: {', '.join(unknown)}. Known: {', '.join(TAKES)}")
    for tool in ("Xvfb", "openbox", "xdotool", "pactl", "pulseaudio", "ffmpeg", "node"):
        if not shutil.which(tool):
            raise SystemExit(f"{tool} is missing: see tools/video/README.md")
    if not (BUILD / "game/zegame").exists() or not (ASSETS / "ZeGame.ini").exists():
        raise SystemExit("Build the game and fetch its data first: see tools/video/README.md")
    TAKES_DIR.mkdir(parents=True, exist_ok=True)
    data, server = game_data(), sound_server()
    try:
        # Three games at once leave the computer time to record all of them smoothly. A browser takes
        # more, so it comes alone; so does a take that needs the home of another one.
        alone = [n for n in names if "home" in TAKES[n] or TAKES[n].get("kind") == "browser"]
        with ThreadPoolExecutor(3) as pool:
            list(pool.map(lambda n: film(n, data), [n for n in names if n not in alone]))
        for name in alone:
            film(name, data)
    finally:
        if server:
            server.terminate()
    print(f"Takes in {OUT / 'takes'}")


if __name__ == "__main__":
    main()
