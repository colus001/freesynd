"""On macOS: launcher_smoke.py campaign_smoke PLUS_ROOT ORIGINAL_ROOT."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

exe, plus, original = [Path(p).resolve() for p in sys.argv[1:]]
resources = Path(__file__).resolve().parents[1] / "data"
with tempfile.TemporaryDirectory() as tmp:
    home = Path(tmp)
    (home / "Library/Application Support").mkdir(parents=True)
    ini = home / "freesynd.ini"

    def run(action, folder=None):
        if folder is not None:
            ini.write_text(f"data_dir = {folder}\n" if folder else "")
            with ini.open("a") as out:
                out.write(f"freesynd_data_dir = {resources}\nlanguage = 4\nplay_intro = false\nwindow_scale = 1\n")
        before = ini.read_bytes()
        result = subprocess.run([exe, ini, f"launcher-{action}"], check=True,
                                env=dict(os.environ, HOME=tmp), cwd=tmp,
                                stdout=subprocess.PIPE, text=True, timeout=20)
        if action in ("cancel", "retry", "scan"):
            assert ini.read_bytes() == before
        print(action, result.stdout.splitlines()[:2], flush=True)
        return result.stdout.splitlines()

    for path in (plus, plus / "DATA", plus / "DATADISK/DATA", plus / "SB16/SYNDICAT/DATA"):
        assert run("scan", path) == ["Plus SB16", "American Revolt SB16"]
    assert run("scan", original)[0] == "Syndicate"
    moved = home / "이전 설치 폴더"
    moved.mkdir()
    (moved / "SYNDICAT").symlink_to(plus / "SYNDICAT")
    disk = moved / "DATADISK/DATA"
    disk.mkdir(parents=True)
    (disk / "COL01.DAT").write_bytes(b"corrupt")
    assert run("scan", moved) == ["Plus", "Unavailable:col01.dat"]
    (disk / "COL01.DAT").unlink()
    assert run("scan", moved) == ["Plus", "Unavailable:col01.dat"]
    run("cancel", "")
    moved.rename(home / "Moved")
    run("retry", moved)
    run("retry", home / "Moved/DATADISK/DATA/Missing")
    run("direct", original)
    ini.write_text(ini.read_text().replace("language = 4\n", ""))
    assert "language =" not in ini.read_text()
    run("direct")
    assert "language =" in ini.read_text()
    run("language", plus)
    assert "language = 0" in ini.read_text()
    run("base")
    assert "language = 0" in ini.read_text()
    run("revolt", plus / "SYNDICAT/DATA")
    assert "last_campaign = revolt" in ini.read_text()
    assert "SB16/DATADISK/DATA/" in ini.read_text()
    run("base")
    assert "last_campaign = base" in ini.read_text()
    assert "SB16/SYNDICAT/DATA/" in ini.read_text()
    print("Launcher checks passed")
