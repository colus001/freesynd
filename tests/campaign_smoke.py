"""Run with the built campaign_smoke executable, Plus root, and optional original DATA."""
import subprocess
import os
import sys
import tempfile
from pathlib import Path

exe, plus, *original = [Path(arg).resolve() for arg in sys.argv[1:]]
data = Path(__file__).resolve().parents[1] / "data"
cases = [(plus / "DATADISK", "revolt"), (plus / "SB16/DATADISK", "revolt"),
         (plus, "base"), (plus / "SB16", "base")]
cases += [(path, "base") for path in original]
for path, campaign in cases:
    with tempfile.TemporaryDirectory() as tmp:
        ini = Path(tmp) / "test.ini"
        ini.write_text(f"""language = 4
test_data = true
fullscreen = false
window_scale = 1
play_intro = false
freesynd_data_dir = {data}
data_dir = {path}
""")
        if path == plus and os.getenv("OPENSYND_TEST_FULLSCREEN"):
            settings = ini.read_text()
            for borderless in ("true", "false"):
                ini.write_text(settings.replace("fullscreen = false", "fullscreen = true")
                               + f"borderless = {borderless}\n")
                subprocess.run([exe, ini, "fullscreen"], cwd=tmp, check=True, timeout=60)
                print(f"Passed macOS fullscreen launch: borderless={borderless}", flush=True)
            ini.write_text(settings)
        subprocess.run([exe, ini, campaign], cwd=tmp, check=True, timeout=180)
