"""Check the public failure paths and optional local staged examples."""
import base64
import json
from pathlib import Path
import subprocess
import sys
import tempfile

exe = Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp)
    broken = root/"broken.jpg"
    broken.write_bytes(b"broken")
    response = root/"response.json"

    def stage(path, step):
        subprocess.run([exe, "--step", path, str(step), response], check=True, timeout=30)
        data = json.loads(response.read_text("utf8"))
        assert data["step"] == step
        return data

    for p in [broken, root/"missing.jpg"]:
        assert "error" in stage(p,1)
    count = 0
    for name in ("01.jpg", "02.jpg"):
        sample=exe.parent/"examples"/name
        if not sample.exists():
            continue
        for i in range(1,7):
            data=stage(sample,i)
            assert base64.b64decode(data["image"]).startswith(b"\x89PNG")
            assert ("number" in data) == ("scores" in data) == (i==6)
        assert len(data["number"])==len(data["scores"])==8
        count+=1
    print("Failure checks passed. Local flows tested:",count)

