# PlatformIO pre-build script: converts assets/face.png to
# src/generated/face_image.h with uv when the header is missing or stale.
import subprocess
from pathlib import Path

Import("env")  # noqa: F821  (provided by PlatformIO)

root = Path(env["PROJECT_DIR"])  # noqa: F821
png = root / "assets" / "face.png"
out = root / "src" / "generated" / "face_image.h"
sources = [png, root / "tools" / "export_face.py"]

if not out.exists() or any(src.stat().st_mtime > out.stat().st_mtime for src in sources):
    print("Generating", out.relative_to(root))
    cmd = ["uv", "run", "-q", "tools/export_face.py", "header", str(png), str(out)]
    if subprocess.run(cmd, cwd=root).returncode != 0:
        env.Exit(1)  # noqa: F821
