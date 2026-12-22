#!/usr/bin/env python3
"""The rendered parts made ready for the plugin: python3 pack_parts.py RENDERED OUTDIR
   Every picture is written as it is, small; the clips also get their soft shadow (clipNNs), which is laid on the panel apart
   from them: a clip hangs above it."""
import sys, os, glob
from PIL import Image, ImageFilter
src, out = sys.argv[1:3]; os.makedirs(out, exist_ok=True)
for f in sorted(glob.glob(os.path.join(src, "*.png"))):
    n = os.path.basename(f)[:-4]; im = Image.open(f).convert("RGBA")
    if n.startswith("clip") and n.endswith("w"):
        a = im.getchannel("A").resize((im.width // 2, im.height // 2), Image.LANCZOS).filter(ImageFilter.GaussianBlur(4.5)).point(lambda v: int(v * 0.42))
        s = Image.new("RGBA", a.size, (8, 14, 11, 0)); s.putalpha(a); s.save(os.path.join(out, n[:-1] + "s.png"), optimize=True)
    im.save(os.path.join(out, n + ".png"), optimize=True)
