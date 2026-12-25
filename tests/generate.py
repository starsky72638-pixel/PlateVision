"""Synthetic integration samples. No camera images or real identifiers."""
from pathlib import Path
import cv2
import numpy as np

root = Path(__file__).resolve().parents[1]
out = root / "tests" / "fixtures"
out.mkdir(parents=True, exist_ok=True)
for n, text, color in [(7,"京Q12345",(171,67,13)), (8,"沪XF45678",(120,228,145))]:
    img = np.full((360,640,3),58,np.uint8)
    plate = img[120:240,100:540]
    plate[:] = color
    for i, token in enumerate(text):
        glyph = cv2.imdecode(np.fromfile(root/"templates"/(token+".jpg"),np.uint8),0)
        x = 15 + int((i+(.45 if i>=2 else 0))*410/(n+.45))
        mask = cv2.resize(glyph,(38,84))>127
        plate[18:102,x:x+38][mask] = 245 if n==7 else 14
    cv2.imencode(".png",img)[1].tofile(out/f"synthetic-{n}.png")
cv2.imencode(".png",np.full((100,300,3),127,np.uint8))[1].tofile(out/"blank.png")

