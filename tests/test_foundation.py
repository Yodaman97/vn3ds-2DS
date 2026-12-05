"""Compile and run the real GC and updater regression harnesses on the host."""
from pathlib import Path
import os
import shlex
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
cc = shlex.split(os.environ.get("CC", "cc"))
with tempfile.TemporaryDirectory(prefix="vn3ds-foundation-") as temp:
    for name, sources, flags in [
        ("gc", ["tests/foundation/gc_policy.c"],
         ["-Iengine/third_party/pocketpy", "-DPK_ENABLE_OS=0", "-lm"]),
        ("updater", ["tests/foundation/updater_disabled.c", "engine/source/update.c"],
         ["-Iengine/source", '-DVN3DS_VERSION="v0.3.2"']),
    ]:
        exe = str(Path(temp) / name)
        subprocess.run(cc + ["-O2", "-std=gnu11"] + sources + flags + ["-o", exe],
                       cwd=ROOT, check=True)
        subprocess.run([exe], cwd=temp, check=True, timeout=60)
print("foundation regressions passed")
