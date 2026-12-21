"""Relocate the four runtime libraries before signing the app."""
import re
import subprocess
import shutil
import sys
from pathlib import Path


def output(*args):
    return subprocess.check_output(args, text=True)


contents = Path(sys.argv[1]) / "Contents"
frameworks = contents / "Frameworks"
frameworks.mkdir(exist_ok=True)
extensions = Path(sys.argv[2])
for lib in [
    extensions / "libSDL2_image-2.0.0.dylib",
    extensions / "libSDL2_mixer-2.0.0.dylib",
    Path(output("brew", "--prefix", "sdl2").strip()) / "lib/libSDL2-2.0.0.dylib",
    Path(output("brew", "--prefix", "libpng").strip()) / "lib/libpng16.16.dylib",
]:
    shutil.copy2(lib, frameworks / lib.name)

for binary in [contents / "MacOS/OpenSynd", *frameworks.glob("*.dylib")]:
    binary.chmod(0o755)
    args = []
    if binary.parent == frameworks:
        args.extend(["-id", "@rpath/" + binary.name])
    for path in re.findall(r"cmd LC_RPATH\s+cmdsize \d+\s+path (.*?) \(offset", output("otool", "-l", binary)):
        args.extend(["-delete_rpath", path])
    for line in output("otool", "-L", binary).splitlines()[1:]:
        old = line.strip().split(" (")[0]
        name = Path(old).name
        if name == binary.name or old.startswith(("/System/", "/usr/lib/")):
            continue
        if not (frameworks / name).is_file():
            sys.exit(f"Unbundled dependency: {old}")
        args.extend(["-change", old, "@executable_path/../Frameworks/" + name])
    subprocess.run(["install_name_tool", *args, binary], check=True)
