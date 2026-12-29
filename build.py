#!/usr/bin/env python3
"""Builds Otto Matic 2 on Windows and macOS. Usage: build.py [--package]   (--package: also a zip to share, in dist/)"""
import os
import pathlib
import platform
import re
import shutil
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parent
BUILD, DIST, SYSTEM = ROOT / "build", ROOT / "dist", platform.system()


# The Python of Xcode sets these, and then CMake doesn't find the compiler
ENV = {k: v for k, v in os.environ.items() if k not in ("SDKROOT", "CPATH", "LIBRARY_PATH", "MANPATH")}


def run(*command):
    print(">", *command, flush=True)
    if subprocess.run([str(c) for c in command], cwd=ROOT, env=ENV).returncode:
        sys.exit("Build stopped: see the messages above.")


def main():
    if SYSTEM not in ("Windows", "Darwin"):
        sys.exit("This script is for Windows and macOS.")
    if not shutil.which("cmake"):
        sys.exit("CMake not found: see 'Build' in README.md.")

    run("cmake", *(["-G", "Xcode"] if SYSTEM == "Darwin" else ["-A", "x64"]), "-S", ".", "-B", "build")
    run("cmake", "--build", "build", "--config", "Release", "--parallel")
    out = BUILD / "Release"

    if "--package" not in sys.argv[1:]:
        print("\nDone:", out / ("OttoMatic2.app" if SYSTEM == "Darwin" else "OttoMatic2.exe"))
        return

    version = re.search(r'GAME_VERSION\s+"([\d.]+)"', (ROOT / "CMakeLists.txt").read_text(encoding="utf-8"))[1]
    name = f"OttoMatic2-{version}-" + ("mac" if SYSTEM == "Darwin" else "windows-x64")
    folder = DIST / name
    shutil.rmtree(folder, ignore_errors=True)
    folder.mkdir(parents=True)
    shutil.copy(BUILD / "ReadMe.txt", folder)
    shutil.copy(ROOT / "LICENSE.md", folder / "License.txt")
    if SYSTEM == "Darwin":
        app = folder / "Otto Matic 2.app"
        run("ditto", out / "OttoMatic2.app", app)
        run("codesign", "--force", "--deep", "--sign", "-", app)      # without an Apple account: enough to open it
        archive = DIST / (name + ".zip")
        archive.unlink(missing_ok=True)
        run("ditto", "-c", "-k", "--keepParent", folder, archive)
    else:
        for file in ("OttoMatic2.exe", "SDL3.dll"):
            shutil.copy(out / file, folder)
        shutil.copytree(out / "Data", folder / "Data")
        archive = pathlib.Path(shutil.make_archive(str(folder), "zip", DIST, name))
    shutil.rmtree(folder)
    print("\nDone:", archive)


if __name__ == "__main__":
    main()
