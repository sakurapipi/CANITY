"""Refresh native volume bytecode only when its checked-in HLSL differs.

The shader generation is deliberately deferred until a requested native build.
The Web renderer does not use these byte arrays.
"""
from pathlib import Path
import hashlib
import subprocess
import sys


def ensure_volume_shader(root):
    root = Path(root)
    folder = root / "src/platform"
    source = folder / "volume.hlsl"
    tag = "source-sha256: " + hashlib.sha256(source.read_bytes().replace(b'\r\n', b'\n')).hexdigest()
    stages = [folder / ("volume_" + stage + ".inc") for stage in ("vs", "ps", "shadow")]
    def current():
        return all(path.is_file() and tag in path.read_text(encoding="ascii").partition("\n")[0]
                   for path in stages)
    if not current():
        print("Regenerating native volume shaders for changed HLSL", flush=True)
        subprocess.run([sys.executable, str(root / "tools/build_volume_shader.py")],
                       cwd=root, check=True)
        if not current():
            raise RuntimeError("Volume shader generator did not publish matching source digests")
