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
    extensions / "libSDL2-2.0.0.dylib",
    extensions / "libpng16.16.dylib",
]:
    shutil.copy2(lib, frameworks / lib.name)

for binary in [contents / "MacOS/OpenSynd", *frameworks.glob("*.dylib")]:
    if set(output("lipo", "-archs", binary).split()) != {"arm64", "x86_64"}:
        sys.exit(f"Unexpected architecture: {binary}")
    for arch in ("arm64", "x86_64"):
        if not re.search(r"minos 15\.0(?:\.0)?\s", output("vtool", "-arch", arch, "-show-build", binary)):
            sys.exit(f"Expected a macOS 15.0 deployment target: {binary} ({arch})")
    binary.chmod(0o755)
    args = []
    if binary.parent == frameworks:
        args.extend(["-id", "@rpath/" + binary.name])
    # otool prints a section per architecture; install_name_tool edits both at once.
    for path in sorted(set(re.findall(r"cmd LC_RPATH\s+cmdsize \d+\s+path (.*?) \(offset", output("otool", "-l", binary)))):
        args.extend(["-delete_rpath", path])
    for line in sorted(set(output("otool", "-L", binary).splitlines())):
        if not line.startswith("\t"):
            continue
        old = line.strip().split(" (")[0]
        name = Path(old).name
        if name == binary.name or old.startswith(("/System/", "/usr/lib/")):
            continue
        if not (frameworks / name).is_file():
            sys.exit(f"Unbundled dependency: {old}")
        args.extend(["-change", old, "@executable_path/../Frameworks/" + name])
    subprocess.run(["install_name_tool", *args, binary], check=True)
