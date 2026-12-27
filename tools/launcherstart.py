#!/usr/bin/env python3
"""tools/launcherstart.py UNPACKED-PACKAGE GAME-FOLDER [OPTION...] -- starts a package as RecompLauncher does, with everything from its recomplauncher.json

It makes the folder recompdata in the package, writes the settings (the last choice of each) and starts the program with the options of the file and those
given here. The code at the end is that of the game.
"""
import json
import os
import pathlib
import subprocess
import sys

install, game = pathlib.Path(sys.argv[1]).resolve(), pathlib.Path(sys.argv[2]).absolute()
profile = json.loads((install / "recomplauncher.json").read_text(encoding="utf-8"))
data = install / "recompdata"
data.mkdir(exist_ok=True)


def fill(text):
    return text.replace("{input:game}", str(game)).replace("{data}", str(data)).replace("{install}", str(install))


if not (game / profile["inputs"][0]["check"]["file"]).exists():
    sys.exit("This is not the game")
sections = {}
for setting in profile["settings"]:
    for key, value in setting["choices"][-1].get("set", {}).items():
        section, name = key.split("/")
        sections.setdefault(section, []).append(f"{name}={value}\n")
pathlib.Path(fill(profile["config"][0]["file"][0]["path"])).write_text("".join(f"[{s}]\n{''.join(v)}" for s, v in sections.items()), encoding="utf-8")

windows = os.name == "nt"
program = next(p for p in profile["start"]["program"] if p.endswith(".exe") == windows)
program = install / ("AppRun" if program.endswith(".AppImage") else program)
environment = dict(os.environ, RECOMPLAUNCHER="1", RECOMPLAUNCHER_DATA=str(data), RECOMPLAUNCHER_MODE="desktop")
environment.pop("APPIMAGE", None)
if not windows:
    environment.update(APPDIR=str(install), OWD=str(install), ARGV0="AppRun")
sys.exit(subprocess.run([str(program)] + [fill(a) for a in profile["start"]["args"]] + sys.argv[3:], cwd=program.parent, env=environment, check=False).returncode)
