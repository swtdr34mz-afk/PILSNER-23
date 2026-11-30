#!/usr/bin/env python3
"""PILSNER-23's 30-second teaser, cut from what tools/film.cpp filmed (the panel at 3x, every frame, and its sound).

  edit_teaser.py FILMDIR OUT.mp4 [--stills FRAME ...]

16 bars at 128 BPM, 1920x1080 at 30 fps. Fixed framings of the real panel with a slow drift, hard cuts on the beat
with a short RGB split, the frame kicked by every kick drum, a white flash on the drop, big type wiped in. Rendered in
sections of two bars (one MP4 each, joined without encoding again, then the sound).
"""
import csv, math, os, subprocess, sys
import numpy as np
from PIL import Image, ImageDraw, ImageFont, ImageFilter

W, H, FPS, BPM = 1920, 1080, 30, 128.0
FPB = FPS * 60.0 / BPM            # frames a beat
SRC = 3.0                         # the filmed frames' pixels a panel unit
PW, PH = 1600, 900
RED = (226, 40, 30)
BIG = "/usr/share/fonts/opentype/inter/Inter-Black.otf"
SUB = "/usr/share/fonts/opentype/inter/InterDisplay-Bold.otf"

FILM = sys.argv[1]
OUT = sys.argv[2]
STILLS = [int(s) for s in sys.argv[4:]] if len(sys.argv) > 3 and sys.argv[3] == "--stills" else []

# ------------------------------------------------------------------------------------------------ framings
def r16(x, y, w): return (x, y, w, w * 9.0 / 16.0)
def cx(c): return 40 + 250 * c
FR = {
    "bdk": r16(cx(0) + 4, 62, 300), "bsk": r16(cx(1) + 4, 62, 300), "sdk": r16(cx(2) + 4, 62, 300), "hhk": r16(cx(3) + 4, 62, 300),
    "bdsh": r16(cx(0) + 4, 200, 300), "bssh": r16(cx(1) + 4, 200, 300), "sdsh": r16(cx(2) + 4, 200, 300), "hhsh": r16(cx(3) + 4, 200, 300),
    "pads": r16(40, 300, 520), "pads_r": r16(540, 300, 520), "chans": r16(40, 40, 1000),
    "patch_l": r16(280, 520, 560), "patch_m": r16(640, 520, 560), "patch_r": r16(1000, 520, 560), "patch": r16(40, 470, 1000),
    "wirr": r16(1180, 44, 380), "clock": r16(1040, 44, 340), "out": r16(1260, 44, 330),
    "full": (0, 0, 1600, 900), "wide": (80, 45, 1440, 810),
}

# the edit: (beat from, beat to, framing start, framing end (drift to), text)
SHOTS = [
    (0, 4, "bsk", "bsk+", None),
    (4, 6, "patch_l", "patch_l+", None),
    (6, 8, "bssh", "bssh+", None),
    (8, 10, "bdk", "bdk+", None),
    (10, 12, "pads", "pads+", None),
    (12, 14, "hhk", "hhk+", None),
    (14, 16, "chans", "chans+", None),
    (16, 18, "sdk", "sdk+", None),
    (18, 19, "pads_r", "pads_r+", None),
    (19, 20, "bsk", "bsk+", None),
    (20, 22, "pads", "pads+", None),
    (22, 24, "sdsh", "sdsh+", None),
    (24, 26, "patch_r", "patch_r+", None),
    (26, 28, "wirr", "wirr+", None),
    (28, 30, "patch_m", "patch_m+", None),
    (30, 32, "hhk", "hhk+", None),
    (32, 36, "out", "out+", None),
    (36, 40, "sdk", "sdk+", None),
    (40, 44, "wide", "full", None),
    (44, 45, "patch_r", "patch_r+", None), (45, 46, "pads", "pads+", None), (46, 47, "sdk", "sdk+", None),
    (47, 47.5, "hhk", "hhk+", None), (47.5, 48, "clock", "clock+", None),
    (48, 50, "full", "full", None),
    (50, 51, "bdk", "bdk+", None), (51, 52, "patch_l", "patch_l+", None), (52, 53, "bsk", "bsk+", None),
    (53, 54, "wirr", "wirr+", None), (54, 56, "chans", "chans+", None),
    (56, 57, "pads_r", "pads_r+", None), (57, 58, "patch", "patch+", None), (58, 59, "hhk", "hhk+", None),
    (59, 60, "out", "out+", None),
    (60, 64, "full", "full", None),
]
# the words: (beat from, beat to, big line, small line)
WORDS = [
    (1.0, 7.6, "A DRUM THAT DRONES", "turn up SUSTAIN, patch the LFO in"),
    (8.0, 15.6, "FOUR LOOPERS. NO GRID.", "play it in - it stays where you played it"),
    (16.0, 23.6, "LOOPS THAT DRIFT", "4, 3, 5 and 2 beats, running against each other"),
    (24.0, 31.6, "PATCH EVERYTHING", "alligator clips, brass and nickel posts"),
    (32.0, 39.6, "WIRRWARR", "a shift register that forgets - and an echo that sings"),
    (40.0, 43.8, "EVERY KNOB ITS OWN", "rendered, worn, dusty, lit by a lamp"),
    (44.0, 47.9, "IN THE SPIRIT OF THE", "SOMA LABORATORY PULSAR-23"),
    (48.2, 53.6, "PILSNER-23", None),
]

def framing(name, t):
    """a framing, the '+' ones drifted in a little (t 0..1 across the shot)"""
    if name.endswith("+"):
        x, y, w, h = FR[name[:-1]]
        k = 0.06
        return (x + w * k * 0.5, y + h * k * 0.35, w * (1 - k), h * (1 - k))
    return FR[name]

def ease(t): return t * t * (3 - 2 * t)

# ------------------------------------------------------------------------------------------------ the meters
meters = []
with open(os.path.join(FILM, "meters.csv")) as f:
    for row in csv.DictReader(f):
        meters.append([float(row["v1"]), float(row["v2"]), float(row["v3"]), float(row["v4"])])  # the shapers' levels
N = len(meters)
kick = np.zeros(N)
for i in range(1, N):
    rise = meters[i][0] - meters[i - 1][0]
    kick[i] = max(kick[i - 1] * 0.72, min(1.0, rise * 3.0) if rise > 0.05 else 0.0)

fbig = {s: ImageFont.truetype(BIG, s) for s in (64, 92, 120, 190)}
fsub = {s: ImageFont.truetype(SUB, s) for s in (30, 36, 40)}

cache = {}
def src(i):
    i = max(0, min(N - 1, i))
    if i not in cache:
        if len(cache) > 6:
            cache.pop(next(iter(cache)))
        cache[i] = Image.open(os.path.join(FILM, "f%05d.jpg" % i)).convert("RGB")
    return cache[i]

def shot_at(beat):
    for s in SHOTS:
        if s[0] <= beat < s[1]:
            return s
    return SHOTS[-1]

def text_layer(img, beat):
    d = ImageDraw.Draw(img)
    for (b0, b1, big, small) in WORDS:
        if not (b0 <= beat < b1):
            continue
        t_in = min(1.0, (beat - b0) / 0.35)
        t_out = min(1.0, (b1 - beat) / 0.3)
        a = ease(max(0.0, min(t_in, t_out)))
        if big == "PILSNER-23":
            # the name, huge, centred; a red rule under it
            f = fbig[190]
            tw = d.textlength(big, font=f)
            x, y = (W - tw) / 2, H / 2 - 150
            d.text((x + 6, y + 8), big, font=f, fill=(0, 0, 0, int(160 * a)))
            d.text((x, y), big, font=f, fill=(255, 255, 255, int(255 * a)))
            d.rectangle((x, y + 236, x + tw * ease(min(1, (beat - b0) / 1.0)), y + 248), fill=RED + (int(255 * a),))
            continue
        f = fbig[92] if len(big) > 14 else fbig[120]
        x = 96 - 40 * (1 - a)
        y = H - 300
        tw = d.textlength(big, font=f)
        # a dark band behind it (read on the light panel), the words, the red bar
        d.rectangle((0, y - 30, x + tw + 60, y + (f.size + 70 if small else f.size + 20)), fill=(10, 10, 12, int(170 * a)))
        d.rectangle((x - 30, y, x - 20, y + f.size), fill=RED + (int(255 * a),))
        d.text((x, y - f.size * 0.12), big, font=f, fill=(255, 255, 255, int(255 * a)))
        if small:
            d.text((x + 2, y + f.size + 6), small, font=fsub[36], fill=(220, 220, 220, int(235 * a)))

def end_card(img, beat):
    """the last bar: the name, the formats, the maker (over the whole panel, darkened)"""
    t = (beat - 60.0) / 4.0
    a = ease(min(1.0, t / 0.25))
    dark = Image.new("RGBA", (W, H), (6, 6, 8, int(175 * a)))
    img.alpha_composite(dark)
    d = ImageDraw.Draw(img)
    f = fbig[190]
    s = "PILSNER-23"
    tw = d.textlength(s, font=f)
    d.text(((W - tw) / 2, 300), s, font=f, fill=(255, 255, 255, int(255 * a)))
    d.rectangle(((W - tw) / 2, 545, (W - tw) / 2 + tw * a, 557), fill=RED + (int(255 * a),))
    for k, (line, fs, col) in enumerate([("FREE  ·  VST3  ·  AU  ·  LV2  ·  STANDALONE", fsub[40], (255, 255, 255)),
                                         ("WINDOWS  ·  MAC  ·  LINUX", fsub[36], (210, 210, 210)),
                                         ("swtdr34mz-afk.github.io", fsub[36], RED)]):
        aa = ease(max(0.0, min(1.0, (t - 0.12 - 0.08 * k) / 0.2)))
        lw = d.textlength(line, font=fs)
        d.text(((W - lw) / 2, 600 + 58 * k), line, font=fs, fill=col + (int(255 * aa),))

def frame(i):
    beat = i / FPB
    s = shot_at(beat)
    b0, b1, fa, fb, _ = s
    t = (beat - b0) / max(1e-6, b1 - b0)
    x0, y0, w0, h0 = framing(fa, 0)
    x1, y1, w1, h1 = framing(fb, 1)
    if fa != fb and fa + "+" != fb:
        e = ease(t)
    else:
        e = t
    x, y, w, h = x0 + (x1 - x0) * e, y0 + (y1 - y0) * e, w0 + (w1 - w0) * e, h0 + (h1 - h0) * e
    # the kick drum shakes the frame a little (more after the drop)
    k = kick[min(i, N - 1)] * (0.035 if beat >= 48 else 0.018)
    cx, cy = x + w / 2, y + h / 2
    w, h = w * (1 - k), h * (1 - k)
    x, y = cx - w / 2, cy - h / 2
    im = src(i).crop((int(x * SRC), int(y * SRC), int((x + w) * SRC), int((y + h) * SRC))).resize((W, H), Image.LANCZOS)
    a = np.asarray(im).astype(np.float32)
    # the grade: a touch of contrast, the corners darker
    a = (a - 128.0) * 1.06 + 126.0
    yy, xx = np.ogrid[:H, :W]
    vig = 1.0 - 0.28 * (((xx - W / 2) / (W / 2)) ** 2 + ((yy - H / 2) / (H / 2)) ** 2) ** 1.4
    a *= vig[..., None]
    # the cut: an RGB split for two frames
    since = (beat - b0) * FPB
    if since < 2 and b0 > 0:
        sh = int(18 - 8 * since)
        a[:, :, 0] = np.roll(a[:, :, 0], sh, axis=1)
        a[:, :, 2] = np.roll(a[:, :, 2], -sh, axis=1)
    # the intro out of black; the drop's white flash
    if beat < 1.0:
        a *= ease(beat)
    if 48.0 <= beat < 48.6:
        f = 1.0 - (beat - 48.0) / 0.6
        a = a + (255.0 - a) * f * 0.9
    im = Image.fromarray(np.clip(a, 0, 255).astype(np.uint8)).convert("RGBA")
    layer = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    text_layer(layer, beat)
    im.alpha_composite(layer)
    if beat >= 60.0:
        end_card(im, beat)
    if beat > 63.0:
        fade = 1.0 - (beat - 63.0)
        im = Image.blend(Image.new("RGBA", (W, H), (0, 0, 0, 255)), im, max(0.0, fade))
    return im.convert("RGB")

if STILLS:
    for i in STILLS:
        frame(i).save("still_%05d.jpg" % i, quality=90)
    sys.exit(0)

# ------------------------------------------------------------------------------------------------ render
total = N
sec = int(round(FPB * 8))
parts = []
for p, s0 in enumerate(range(0, total, sec)):
    s1 = min(total, s0 + sec)
    name = "part%02d.mp4" % p
    tmp = "part%02d.tmp.mp4" % p
    cmd = ["ffmpeg", "-loglevel", "error", "-y", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", "%dx%d" % (W, H), "-r", str(FPS),
           "-i", "-", "-c:v", "libx264", "-preset", "veryfast", "-crf", "17", "-pix_fmt", "yuv420p", tmp]
    pr = subprocess.Popen(cmd, stdin=subprocess.PIPE)
    for i in range(s0, s1):
        pr.stdin.write(frame(i).tobytes())
    pr.stdin.close()
    if pr.wait() == 0:
        os.replace(tmp, name)
    parts.append(name)
    print("section", p, s0, s1, flush=True)
with open("parts.txt", "w") as f:
    for n in parts:
        f.write("file '%s'\n" % n)
subprocess.run(["ffmpeg", "-loglevel", "error", "-y", "-f", "concat", "-safe", "0", "-i", "parts.txt", "-c", "copy", "video.mp4"], check=True)
# the sound: the groove a little under, the drop pushed up into a soft limit
import wave
wf = wave.open(os.path.join(FILM, "audio.wav"))
sr, n = wf.getframerate(), wf.getnframes()
raw = np.frombuffer(wf.readframes(n), dtype=np.uint8).reshape(-1, 3)
x = (raw[:, 0].astype(np.int32) | (raw[:, 1].astype(np.int32) << 8) | (raw[:, 2].astype(np.int32) << 16))
x = np.where(x >= 2 ** 23, x - 2 ** 24, x).astype(np.float64) / 2 ** 23
x = x.reshape(-1, 2)
tb = np.arange(len(x)) / sr * BPM / 60.0                       # the beat of each sample
g = np.where(tb < 48.0, 0.86, 1.25)
ramp = (tb > 47.0) & (tb < 48.0)
g[ramp] = 0.86 + (1.0 - 0.86) * (tb[ramp] - 47.0)               # (a short lift into the drop)
y = 0.97 * np.tanh(x * g[:, None] / 0.97)
pcm = (np.clip(y, -1, 1) * 32767).astype(np.int16)
with wave.open("mix.wav", "wb") as o:
    o.setnchannels(2); o.setsampwidth(2); o.setframerate(sr); o.writeframes(pcm.tobytes())
subprocess.run(["ffmpeg", "-loglevel", "error", "-y", "-i", "video.mp4", "-i", "mix.wav", "-map", "0:v", "-map", "1:a",
                "-c:v", "copy", "-c:a", "aac", "-b:a", "256k", "-af", "afade=t=out:st=29.0:d=1.0", "-shortest", OUT], check=True)
print("done", OUT)
