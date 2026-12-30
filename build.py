#!/usr/bin/env python3
"""Builds Otto Matic 2 on Windows, macOS and Linux. Usage: build.py [--package]   (--package: also an archive to share, in dist/)"""
import hashlib
import os
import pathlib
import platform
import re
import shutil
import subprocess
import sys
import tarfile
import urllib.request

ROOT = pathlib.Path(__file__).resolve().parent
BUILD, DIST, SYSTEM = ROOT / "build", ROOT / "dist", platform.system()

# On Linux SDL is built together with the game
SDL_VERSION, SDL_SHA256 = "3.2.22", "f29d00cbcee273c0a54f3f32f86bf5c595e8823a96b1d92a145aac40571ebfcc"


# The Python of Xcode sets these, and then CMake doesn't find the compiler
ENV = {k: v for k, v in os.environ.items() if k not in ("SDKROOT", "CPATH", "LIBRARY_PATH", "MANPATH")}


def run(*command):
    print(">", *command, flush=True)
    if subprocess.run([str(c) for c in command], cwd=ROOT, env=ENV).returncode:
        sys.exit("Build stopped: see the messages above.")


def get_sdl():
    """Downloads the source of SDL, once"""
    source = BUILD / f"SDL3-{SDL_VERSION}"
    if not (source / "CMakeLists.txt").exists():
        url = f"https://github.com/libsdl-org/SDL/releases/download/release-{SDL_VERSION}/{source.name}.tar.gz"
        print("> download", url, flush=True)
        BUILD.mkdir(exist_ok=True)
        archive = BUILD / (source.name + ".tar.gz")
        with urllib.request.urlopen(url) as page:
            archive.write_bytes(page.read())
        if hashlib.sha256(archive.read_bytes()).hexdigest() != SDL_SHA256:
            sys.exit("The download of SDL is damaged: try again.")
        with tarfile.open(archive) as tar:
            tar.extractall(BUILD)
        archive.unlink()
    return source


def main():
    if SYSTEM not in ("Windows", "Darwin", "Linux"):
        sys.exit("This script is for Windows, macOS and Linux.")
    if not shutil.which("cmake"):
        sys.exit("CMake not found: see 'Build' in README.md.")

    if SYSTEM == "Linux":
        options = ["-DCMAKE_BUILD_TYPE=Release", "-DBUILD_SDL_FROM_SOURCE=ON", f"-DSDL3_DIR={get_sdl()}"]
    else:
        options = ["-G", "Xcode"] if SYSTEM == "Darwin" else ["-A", "x64"]
    run("cmake", *options, "-S", ".", "-B", "build")
    run("cmake", "--build", "build", "--config", "Release", "--parallel", os.cpu_count() or 2)
    out = BUILD if SYSTEM == "Linux" else BUILD / "Release"

    if "--package" not in sys.argv[1:]:
        print("\nDone:", out / {"Darwin": "OttoMatic2.app", "Windows": "OttoMatic2.exe", "Linux": "OttoMatic2"}[SYSTEM])
        return

    version = re.search(r'GAME_VERSION\s+"([\d.]+)"', (ROOT / "CMakeLists.txt").read_text(encoding="utf-8"))[1]
    name = f"OttoMatic2-{version}-" + {"Darwin": "mac", "Windows": "windows-x64", "Linux": "linux-" + platform.machine()}[SYSTEM]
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
        for file in ("OttoMatic2", "libSDL3.so.0") if SYSTEM == "Linux" else ("OttoMatic2.exe", "SDL3.dll"):
            shutil.copy(out / file, folder)
        shutil.copytree(ROOT / "Data", folder / "Data")
        archive = pathlib.Path(shutil.make_archive(str(folder), "gztar" if SYSTEM == "Linux" else "zip", DIST, name))
    shutil.rmtree(folder)
    print("\nDone:", archive)


if __name__ == "__main__":
    main()
