"""Exercise real executable with generated plates and negative cases."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

fixtures = Path(__file__).resolve().parent / "fixtures"
with tempfile.TemporaryDirectory() as tmp:
    work = Path(tmp)
    listing, output = work/"图片.txt", work/"result.tsv"
    damaged = work/"损坏.jpg"
    damaged.write_bytes(b"invalid")
    samples = [fixtures/"synthetic-7.png", fixtures/"synthetic-8.png",
               fixtures/"blank.png",damaged,work/"missing.png"]
    listing.write_text("".join(str(path)+"\n" for path in samples),encoding="utf8")
    cmd = [sys.argv[1],"--batch",listing,output,"adaptive"]
    subprocess.run(cmd,check=True,timeout=45)
    lines = [line.split("\t") for line in output.read_text(encoding="utf8").splitlines()]
    expected = [("ok","京Q12345"),("ok","沪XF45678"),("detect",""),("read",""),("read","")]
    if [(r[0],r[6]) for r in lines] != expected:
        raise RuntimeError(lines)
    if subprocess.run(cmd,env=dict(os.environ,PLATE_TEMPLATES=tmp),timeout=45).returncode != 3:
        raise RuntimeError("missing templates accepted")
    print("6 integration cases passed")

