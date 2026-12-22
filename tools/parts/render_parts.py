#!/usr/bin/env python3
"""PILSNER-23's parts as real objects: modelled here, lit by one lamp at the upper left, rendered with Blender's Cycles.
   pip install bpy pillow numpy;  python3 render_parts.py OUTDIR [white|black|pin|toggle|plate|led|clip ...]
   (the black knobs: PPU=3.8)
   then: python3 pack_parts.py OUTDIR ../../res/parts
   Lengths are panel units (the panel is 1600 x 1080). The camera looks straight down from the middle of the panel: what
   stands up leans outwards, more towards the edges, as in a photograph - so white knobs and pins come in a grid of
   5 x 3 views (left..right, top..bottom). The lamp stays where it is when a knob turns: the black knobs are rendered at
   31 angles. The shadow is in each picture's alpha and has died away before the picture's edge."""
import bpy, math, sys, os, random
from mathutils import Vector
OUT = sys.argv[1]; WHAT = sys.argv[2:] or ["white", "black", "pin", "toggle", "plate", "led", "clip"]
PPU = float(os.environ.get("PPU", "4.5")); SAMPLES = int(os.environ.get("SAMPLES", "64")); ONLY = os.environ.get("ONLY", "")
os.makedirs(OUT, exist_ok=True)
PANEL = (0.52, 0.66, 0.56)

def reset(seed=1):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    s = bpy.context.scene
    s.render.engine = "CYCLES"; s.cycles.device = "CPU"; s.cycles.samples = SAMPLES; s.cycles.seed = seed
    s.cycles.use_denoising = True; s.cycles.denoiser = "OPENIMAGEDENOISE"
    s.cycles.max_bounces = 6; s.render.film_transparent = True
    s.view_settings.view_transform = "Standard"
    s.render.image_settings.file_format = "PNG"; s.render.image_settings.color_mode = "RGBA"
    w = bpy.data.worlds.new("w"); s.world = w; w.use_nodes = True
    nt = w.node_tree; bg = nt.nodes["Background"]; bg.inputs[1].default_value = 1.0
    # the room: dark overhead (what flat tops mirror), bright walls, a dark floor line and two darker corners (what chrome mirrors)
    t = nt.nodes.new("ShaderNodeTexCoord"); x = nt.nodes.new("ShaderNodeSeparateXYZ"); r = nt.nodes.new("ShaderNodeValToRGB"); nt.links.new(t.outputs["Generated"], x.inputs[0])
    n = nt.nodes.new("ShaderNodeTexNoise"); n.inputs["Scale"].default_value = 1.7; n.inputs["Detail"].default_value = 1; nt.links.new(t.outputs["Generated"], n.inputs["Vector"])
    m = nt.nodes.new("ShaderNodeMath"); m.operation = "MULTIPLY_ADD"; m.inputs[1].default_value = 0.55; nt.links.new(n.outputs[0], m.inputs[0]); nt.links.new(x.outputs[2], m.inputs[2])
    e = r.color_ramp.elements; e[0].position = 0.22; e[0].color = (0.10, 0.10, 0.11, 1); e[1].position = 1.0; e[1].color = (0.16, 0.165, 0.18, 1)
    for q, v in ((0.36, 0.50), (0.62, 0.95), (0.80, 0.42)): k = e.new(q); k.color = (v * 0.95, v * 0.98, v, 1)
    nt.links.new(m.outputs[0], r.inputs[0]); nt.links.new(r.outputs[0], bg.inputs[0])
    def area(loc, size, power, col=(1, 1, 1), sy=None, shadow=True):
        l = bpy.data.lights.new("a", "AREA"); l.energy = power; l.size = size; l.color = col; l.use_shadow = shadow
        if sy: l.shape = "RECTANGLE"; l.size_y = sy
        o = bpy.data.objects.new("a", l); s.collection.objects.link(o); o.location = loc
        o.rotation_euler = (Vector((0, 0, 0)) - Vector(loc)).to_track_quat("-Z", "Y").to_euler()
    area((-230, 260, 400), 170, 2.35e6, (1.0, 0.985, 0.96))            # the lamp: upper left, a softbox
    area((230, -300, 300), 90, 3.6e5, (0.95, 0.97, 1.0), 260, False)  # the window behind: a second, weaker glint, no second shadow
    return s

def camera(s, w, h, tx=0.0, ty=0.0, ppu=None):
    """from above; tx, ty: how far (radians) what stands up leans to the right / up"""
    c = bpy.data.cameras.new("c"); c.type = "ORTHO"; c.clip_end = 5000; c.sensor_fit = "HORIZONTAL"; c.ortho_scale = max(w, h) if h > w else w
    if h > w: c.sensor_fit = "VERTICAL"
    o = bpy.data.objects.new("c", c); s.collection.objects.link(o); s.camera = o
    d = Vector((-math.tan(tx), -math.tan(ty), 1)).normalized(); o.location = d * 1000
    z = d; x = Vector((0, 1, 0)).cross(z).normalized(); y = z.cross(x)
    from mathutils import Matrix
    o.rotation_mode = "QUATERNION"; o.rotation_quaternion = Matrix((x, y, z)).transposed().to_quaternion()
    p = ppu or PPU
    s.render.resolution_x = round(w * p); s.render.resolution_y = round(h * p); s.render.resolution_percentage = 100

def mat(name, col, rough, metal=0.0, spec=0.5, bump=0.0, bscale=3.0, aniso=0.0, emit=None, power=0.0, trans=0.0, rvar=0.0, stretch=(1, 1, 1)):
    m = bpy.data.materials.new(name); m.use_nodes = True; nt = m.node_tree; p = nt.nodes["Principled BSDF"]
    p.inputs["Base Color"].default_value = (*col, 1); p.inputs["Roughness"].default_value = rough; p.inputs["Metallic"].default_value = metal
    p.inputs["Specular IOR Level"].default_value = spec; p.inputs["Anisotropic"].default_value = aniso
    p.inputs["Transmission Weight"].default_value = trans
    if emit: p.inputs["Emission Color"].default_value = (*emit, 1); p.inputs["Emission Strength"].default_value = power
    if bump or rvar:
        t = nt.nodes.new("ShaderNodeTexCoord"); mp = nt.nodes.new("ShaderNodeMapping"); mp.inputs["Scale"].default_value = stretch
        nt.links.new(t.outputs["Object"], mp.inputs[0])
        n = nt.nodes.new("ShaderNodeTexNoise"); n.inputs["Scale"].default_value = bscale; n.inputs["Detail"].default_value = 6
        nt.links.new(mp.outputs[0], n.inputs["Vector"])
        if bump:
            b = nt.nodes.new("ShaderNodeBump"); b.inputs["Strength"].default_value = bump; b.inputs["Distance"].default_value = 0.25
            nt.links.new(n.outputs[0], b.inputs["Height"]); nt.links.new(b.outputs[0], p.inputs["Normal"])
        if rvar:
            n2 = nt.nodes.new("ShaderNodeTexNoise"); n2.inputs["Scale"].default_value = 0.06; n2.inputs["Detail"].default_value = 3
            nt.links.new(mp.outputs[0], n2.inputs["Vector"])
            r = nt.nodes.new("ShaderNodeMapRange"); r.inputs[3].default_value = rough - rvar; r.inputs[4].default_value = rough + rvar; r.inputs[1].default_value = 0.3; r.inputs[2].default_value = 0.7
            nt.links.new(n2.outputs[0], r.inputs[0]); nt.links.new(r.outputs[0], p.inputs["Roughness"])
    return m
def turned(name, col):
    """an end faced on the lathe: rings so fine that the light fans out over it"""
    m = mat(name, col, 0.30, 1.0, aniso=0.85); nt = m.node_tree; p = nt.nodes["Principled BSDF"]
    g = nt.nodes.new("ShaderNodeTangent"); g.direction_type = "RADIAL"; g.axis = "Z"; nt.links.new(g.outputs[0], p.inputs["Tangent"])
    t = nt.nodes.new("ShaderNodeTexCoord"); w = nt.nodes.new("ShaderNodeTexWave"); w.wave_type = "RINGS"; w.rings_direction = "Z"; w.inputs["Scale"].default_value = 1.1; w.inputs["Distortion"].default_value = 0.6
    nt.links.new(t.outputs["Object"], w.inputs["Vector"]); b = nt.nodes.new("ShaderNodeBump"); b.inputs["Strength"].default_value = 0.0; b.inputs["Distance"].default_value = 0.1
    nt.links.new(w.outputs[1], b.inputs["Height"]); nt.links.new(b.outputs[0], p.inputs["Normal"]); return m
def lathe(s, prof, mats, seg=256, name="l"):
    """prof: [(r, z, material of the ring up to the next point)]"""
    v, f, mi = [], [], []
    for r, z, _ in prof:
        for i in range(seg):
            a = 2 * math.pi * i / seg; v.append((r * math.cos(a), r * math.sin(a), z))
    for k in range(len(prof) - 1):
        for i in range(seg):
            j = (i + 1) % seg; f.append((k * seg + i, k * seg + j, (k + 1) * seg + j, (k + 1) * seg + i)); mi.append(prof[k][2])
    me = bpy.data.meshes.new(name); me.from_pydata(v, [], f)
    for m in mats: me.materials.append(m)
    for i, p in enumerate(me.polygons): p.material_index = mi[i]; p.use_smooth = True
    me.update(); o = bpy.data.objects.new(name, me); s.collection.objects.link(o)
    try: me.set_sharp_from_angle(angle=math.radians(24))
    except Exception: pass
    return o

def catcher(s):
    bpy.ops.mesh.primitive_plane_add(size=1600); o = bpy.context.object; o.is_shadow_catcher = True
    o.data.materials.append(mat("panel", PANEL, 0.6)); return o

def render(s, name):
    if ONLY and name not in ONLY.split(","): return
    f = os.path.join(OUT, name + ".png"); s.render.filepath = f; bpy.ops.render.render(write_still=True)
    import numpy as np
    from PIL import Image
    a = np.asarray(Image.open(f).convert("RGBA")).astype(np.float32).copy(); h, w = a.shape[:2]; m = 0.13
    ex = np.clip(np.minimum(np.arange(w), w - 1 - np.arange(w)) / (m * w), 0, 1); ey = np.clip(np.minimum(np.arange(h), h - 1 - np.arange(h)) / (m * h), 0, 1)
    e = ex[None, :] * ey[:, None]; e = e * e * (3 - 2 * e); al = a[..., 3] / 255
    al = np.where(al < 0.97, np.clip((al - 0.015) / 0.985, 0, 1) * e, al); a[..., 3] = al * 255; a[al <= 0] = 0
    Image.fromarray(np.clip(a + 0.5, 0, 255).astype(np.uint8)).save(f)

def rmesh(s, rings, mats, mi_of, smooth=30, name="m"):
    """rings of points (all the same count), bottom to top, the last one closed"""
    n = len(rings[0]); v = [p for r in rings for p in r]; f = []; mi = []
    for k in range(len(rings) - 1):
        for i in range(n):
            j = (i + 1) % n; f.append((k * n + i, k * n + j, (k + 1) * n + j, (k + 1) * n + i)); mi.append(mi_of(k))
    f.append(tuple((len(rings) - 1) * n + i for i in range(n))); mi.append(mi_of(len(rings) - 1))
    me = bpy.data.meshes.new(name); me.from_pydata(v, [], f)
    for m in mats: me.materials.append(m)
    for i, p in enumerate(me.polygons): p.material_index = mi[i]; p.use_smooth = True
    me.update(); o = bpy.data.objects.new(name, me); s.collection.objects.link(o)
    try: me.set_sharp_from_angle(angle=math.radians(smooth))
    except Exception: pass
    return o

VIEWS = [(ix, iy) for iy in range(3) for ix in range(5)]
def lean(ix, iy, k): return (ix - 2) / 2 * k, (1 - iy) * k * 0.72

def white(ix, iy):
    """black satin plastic: a skirt, a softly waved grip above it, let into its top a white disc (its pointer is drawn on it)"""
    R, sd = 31.0, 100 + ix + 5 * iy; rnd = random.Random(sd)
    s = reset(sd); catcher(s)
    blk = mat("blk", (0.0085, 0.0088, 0.0092), 0.46, 0.0, 0.5, bump=0.05, bscale=1.6, rvar=0.08)
    grip = mat("grip", (0.0075, 0.0078, 0.0080), 0.36, 0.0, 0.5, bump=0.03, bscale=1.2, rvar=0.08)
    wht = mat("wht", (0.70, 0.70, 0.685), 0.42, 0.0, 0.5, bump=0.05, bscale=0.8, rvar=0.06)
    lathe(s, [(R, 0.6, 0), (R, 4.0, 0), (R - 0.5, 5.2, 0), (R - 1.5, 5.8, 0), (R * 0.8, 6.6, 0), (R * 0.6, 6.8, 0), (0.001, 6.8, 0)], [blk])
    n = 288; ph = rnd.random() * 6.28; rings = []
    for z, r, w in [(6.0, 0.815, 1), (8.0, 0.80, 1), (20.0, 0.715, 1), (22.2, 0.70, 0.9), (23.2, 0.675, 0.6), (23.6, 0.64, 0.2), (23.6, 0.555, 0)]:
        ring = []
        for i in range(n):
            a = 2 * math.pi * i / n; k = r * R - w * 0.95 * (0.5 - 0.5 * math.cos(12 * a + ph)) ** 2
            ring.append((k * math.cos(a), k * math.sin(a), z))
        rings.append(ring)
    rmesh(s, rings, [grip], lambda k: 0, 40)
    lathe(s, [(R * 0.553, 23.2, 0), (R * 0.553, 24.3, 0), (R * 0.540, 24.7, 0), (R * 0.52, 24.8, 0), (0.001, 24.9, 0)], [wht])
    camera(s, 108, 108, *lean(ix, iy, 0.15)); render(s, f"white{ix}{iy}")

def black(i):
    """a glossy black pointer knob: a domed base, a raised bar across it, a white line let into the bar"""
    R = 35.0; s = reset(300); catcher(s); ang = math.radians(150 - 10 * i)          # (0: pointing up)
    g = mat("g", (0.0045, 0.0045, 0.005), 0.13, 0.0, 0.55, bump=0.012, bscale=0.35, rvar=0.05)
    t = mat("t", (0.0065, 0.0065, 0.007), 0.27, 0.0, 0.5, bump=0.03, bscale=1.0, rvar=0.07, stretch=(1, 0.25, 1))
    wh = mat("wh", (0.86, 0.86, 0.84), 0.4)
    objs = [lathe(s, [(R, 0.6, 0), (R, 5.0, 0), (R - 0.4, 6.4, 0), (R - 1.6, 7.6, 0), (R * 0.85, 9.6, 0), (R * 0.6, 12.0, 0), (R * 0.3, 13.2, 0), (0.001, 13.6, 0)], [g])]
    def outline(hw, r, z, n=40):
        """the bar's outline: straight sides, its ends arcs of the base's circle; rounded corners"""
        pts = []; a0 = math.asin(hw / r); c = 0.07
        for sg in (1, -1):
            for k in range(n + 1):
                a = -a0 + 2 * a0 * k / n; e = min(k, n - k) / n; rr = r - (1.4 * max(0, 1 - e / c) ** 2)
                pts.append((sg * -math.sin(a) * rr, sg * math.cos(a) * rr, z))
        return pts
    objs.append(rmesh(s, [outline(17.0, R - 0.2, 5.5), outline(15.6, R - 1.0, 19.0), outline(15.0, R - 1.5, 20.4), outline(13.8, R - 2.8, 21.0), outline(9, R - 7, 21.25)], [g, t], lambda k: 1 if k >= 3 else 0, 28))
    bpy.ops.mesh.primitive_cube_add(size=1, location=(0, 21.0, 20.9)); l = bpy.context.object; l.scale = (2.5, 21.0, 0.9); l.data.materials.append(wh)
    bpy.ops.mesh.primitive_cube_add(size=1, location=(0, 32.6, 15.5)); l2 = bpy.context.object; l2.scale = (2.5, 1.6, 11.0); l2.data.materials.append(wh)
    e = bpy.data.objects.new("e", None); s.collection.objects.link(e)
    for o in objs + [l, l2]: o.parent = e
    e.rotation_euler[2] = ang
    camera(s, 116, 116, 0.0, 0.0); render(s, f"black{i:02d}")

def pin(ix, iy):
    """a steel stud in a dark sleeve, thread cut into it, its end faced; clips bite into it"""
    s = reset(500 + ix + 5 * iy); 
    catcher(s)
    st = mat("st", (0.66, 0.655, 0.64), 0.30, 0.9, bump=0.05, bscale=1.5); end = turned("end", (0.78, 0.775, 0.76))
    dk = mat("dk", (0.004, 0.0045, 0.0045), 0.55); rim = mat("rim", (0.30, 0.34, 0.33), 0.25, 0.7)
    lathe(s, [(8.7, 0.05, 0), (8.6, 0.7, 0), (8.0, 0.9, 0), (7.3, 0.5, 1), (6.9, 0.15, 1), (0.001, 0.12, 1)], [rim, dk], 96)
    prof = [(4.5, 0.1, 0)]; z = 1.0
    while z < 24.0: prof += [(4.8, z, 0), (4.8, z + 0.3, 0), (4.25, z + 0.9, 0)]; z += 1.6
    prof += [(4.75, 24.6, 0), (4.7, 25.6, 1), (4.1, 26.3, 1), (1.6, 26.35, 1), (1.3, 25.9, 1), (0.001, 25.8, 1)]
    lathe(s, prof, [st, end], 96)
    camera(s, 56, 56, *lean(ix, iy, 0.42), ppu=7); render(s, f"pin{ix}{iy}")

def toggle(pos, var):
    """a bat-handle toggle, thrown left / middle / right: its washer, its round slotted nut, the threaded bushing, the chromed bat"""
    s = reset(700 + pos * 3 + var); catcher(s); rnd = random.Random(var)
    ni = mat("ni", (0.80, 0.76, 0.69), 0.36, 1.0, bump=0.04, bscale=1.2, rvar=0.06); cr = mat("cr", (0.80, 0.80, 0.80), 0.08, 1.0)
    br = mat("br", (0.62, 0.58, 0.51), 0.36, 1.0); dk = mat("dk", (0.02, 0.018, 0.015), 0.5)
    lathe(s, [(14.0, 0.1, 0), (14.0, 1.0, 0), (13.6, 1.4, 0), (11.0, 1.5, 0)], [br], 128)
    n = 180; rings = []; a0 = var * 1.9 + 0.2
    def nut(r, z):
        out = []
        for i in range(n):
            a = 2 * math.pi * i / n; d = min(abs((a - a0 + math.pi) % (2 * math.pi) - math.pi), abs((a - a0) % (2 * math.pi) - math.pi)); k = r - (2.2 if d < 0.13 else 0)
            out.append((k * math.cos(a), k * math.sin(a), z))
        return out
    o = rmesh(s, [nut(12.4, 1.3), nut(12.4, 5.2), nut(11.8, 5.9), nut(9.3, 6.0)], [ni], lambda k: 0, 30)
    prof = [(8.9, 5.5, 0)]; z = 6.0
    while z < 9.0: prof += [(8.9, z, 0), (8.4, z + 0.4, 0)]; z += 0.8
    prof += [(8.6, 9.4, 0), (7.9, 9.9, 0), (6.6, 9.9, 0), (6.0, 8.8, 1), (5.5, 7.6, 1), (0.001, 7.4, 1)]
    lathe(s, prof, [br, dk], 96)
    b = lathe(s, [(2.5, 0, 0), (2.6, 6, 0), (3.0, 14, 0), (3.9, 22, 0), (4.6, 27, 0), (4.8, 29.5, 0), (4.6, 31.5, 0), (3.8, 33.3, 0), (2.4, 34.5, 0), (0.001, 35.0, 0)], [cr], 96)
    b.location = (0, 0, 4.0); t = (pos - 1) * math.radians(27) + math.radians((rnd.random() - 0.5) * 3); b.rotation_euler = (math.radians(6), t, 0)
    camera(s, 84, 72, 0, 0, ppu=6); render(s, f"toggle{pos}{var}")

def plate(var):
    """a touch plate: a steel button turned on the lathe, its rim knurled"""
    s = reset(800 + var); catcher(s); R = 24.0; kn = mat("kn", (0.52, 0.51, 0.50), 0.32, 1.0)
    top = turned("top", (0.60, 0.59, 0.575)); top.node_tree.nodes["Principled BSDF"].inputs["Roughness"].default_value = 0.34 + 0.02 * var
    n = 360; rings = []
    for z, r, w in [(0.8, 1, 1), (4.6, 1, 1), (5.4, 0.975, 0.5), (5.8, 0.95, 0)]:
        rings.append([((R * r - w * 0.55 * (i % 4 in (0, 1))) * math.cos(2 * math.pi * i / n), (R * r - w * 0.55 * (i % 4 in (0, 1))) * math.sin(2 * math.pi * i / n), z) for i in range(n)])
    rmesh(s, rings, [kn], lambda k: 0, 40)
    o = lathe(s, [(R * 0.95, 5.75, 0), (R * 0.93, 5.95, 0), (R * 0.5, 5.9, 0), (0.05, 5.85, 0)], [top], 360); o.rotation_euler[2] = var * 2.1
    camera(s, 84, 84); render(s, f"plate{var}")

def led(name, col):
    """a clear 5 mm LED in its hole: the two leads and the cup show through the lens; lit, the cup glows"""
    s = reset(900); catcher(s)
    dk = mat("dk", (0.010, 0.011, 0.012), 0.4); lathe(s, [(8.6, 0.05, 0), (8.2, 0.5, 0), (7.6, 0.25, 0), (0.001, 0.2, 0)], [dk], 96)
    gl = mat("gl", (0.92, 0.95, 0.97) if not col else tuple(0.55 + 0.45 * c for c in col), 0.03, 0.0, 0.5, trans=1.0)
    lathe(s, [(7.3, 0.4, 0), (7.3, 3.0, 0)] + [(7.3 * math.cos(a * math.pi / 32), 3.0 + 5.2 * math.sin(a * math.pi / 32), 0) for a in range(1, 16)] + [(0.001, 8.2, 0)], [gl], 96)
    m = mat("m", (0.7, 0.7, 0.7), 0.25, 1.0)
    for x, y, w, h in ((0, 3.0, 1.6, 3.2), (0, -3.2, 1.2, 2.6)):
        bpy.ops.mesh.primitive_cube_add(size=1, location=(x, y, 1.6)); q = bpy.context.object; q.scale = (w, h, 1.0); q.data.materials.append(m)
    lathe(s, [(2.3, 0.6, 0), (2.3, 2.2, 0), (1.5, 1.5, 0), (0.001, 1.4, 0)], [m], 48)
    if col:
        lathe(s, [(1.5, 1.6, 0), (1.1, 2.4, 0), (0.001, 2.6, 0)], [mat("c", (1, 1, 1), 0.5, emit=tuple(0.35 + 0.65 * c for c in col), power=9.0)], 48)
        lathe(s, [(6.6, 0.45, 0), (0.001, 0.46, 0)], [mat("h", (0, 0, 0), 0.5, emit=col, power=0.6)], 48)
    camera(s, 40, 40, 0, 0, ppu=8); render(s, name)

def clip(i, w):
    """a crocodile clip on a pin (at the picture's middle), its soft boot lying along angle i * 15 degrees; the boot white (w) or
       black: between the two lies every colour"""
    s = reset(1000)
    st = mat("st", (0.72, 0.71, 0.69), 0.22, 1.0, bump=0.05, bscale=1.0)
    bo = mat("bo", (0.80, 0.80, 0.80) if w else (0.0, 0.0, 0.0), 0.32, 0.0, 0.45, bump=0.02, bscale=0.6)
    e = bpy.data.objects.new("e", None); s.collection.objects.link(e)
    prof = [(3.0, 3.6), (4.2, 4.6), (6.5, 5.4), (11, 6.1), (17, 6.0), (23, 5.0), (28, 3.7), (32, 3.1), (37, 2.8), (41, 2.6), (42, 2.0)]
    n = 72; rings = []
    for x, r in prof: rings.append([(x, r * math.cos(2 * math.pi * k / n), 26 + r * 0.85 * math.sin(2 * math.pi * k / n) * (1.0)) for k in range(n)])
    o = rmesh(s, rings, [bo], lambda k: 0, 50); o.parent = e
    sub = o.modifiers.new("s", "SUBSURF"); sub.render_levels = 2; sub.levels = 1
    for sg in (1, -1):
        v = []; pts = [(6, 0.6), (-5.5, 0.6), (-5.5, 1.5), (-4.6, 0.8), (-3.6, 1.7), (-2.6, 0.9)]
        ol = [(7, 4.0), (0, 3.7), (-6.0, 2.6), (-6.4, 0.5), (-5.0, 1.0), (-4.4, 0.35), (-3.2, 1.0), (-2.6, 0.45), (-1.4, 1.1), (0, 1.4), (7, 1.4)]
        m = len(ol); v = [(x, sg * y, 24.0) for x, y in ol] + [(x, sg * y * 0.96, 28.6) for x, y in ol]
        f = [tuple(range(m)), tuple(range(2 * m - 1, m - 1, -1))] + [(k, (k + 1) % m, m + (k + 1) % m, m + k) for k in range(m)]
        me = bpy.data.meshes.new("j"); me.from_pydata(v, [], f); me.materials.append(st); j = bpy.data.objects.new("j", me); s.collection.objects.link(j); j.parent = e
        b = j.modifiers.new("b", "BEVEL"); b.width = 0.35; b.segments = 3
    e.rotation_euler[2] = -math.radians(15 * i)
    camera(s, 100, 100, 0, 0, ppu=4.5); render(s, f"clip{i:02d}{'w' if w else 'k'}")

if "white" in WHAT:
    for v in VIEWS: white(*v)
if "pin" in WHAT:
    for v in VIEWS: pin(*v)
if "toggle" in WHAT:
    for p in range(3):
        for v in range(2): toggle(p, v)
if "plate" in WHAT:
    for v in range(3): plate(v)
if "led" in WHAT:
    led("led0", None); led("led1", (1.0, 0.22, 0.01)); led("led2", (0.03, 1.0, 0.12)); led("led3", (1.0, 0.04, 0.02))
if "clip" in WHAT:
    for i in range(24): clip(i, 0); clip(i, 1)
if "black" in WHAT:
    for i in range(31): black(i)
