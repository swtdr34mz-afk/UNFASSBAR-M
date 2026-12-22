#!/usr/bin/env python3
"""UNFASSBAR M photographed from straight above: the whole instrument as one 3D scene, rendered with Blender's Cycles.
     um_render --bake tools/parts/layout          (the print and every part's place, from the plugin's own layout)
     pip install bpy opencv-python-headless
     python3 tools/parts/render_panel.py panel|faders|glass_panel|glass_faders|sprites [res/baked]        PPU=2 SAMPLES=128
   Powder-coated folded steel with its silkscreen, turned and blasted aluminium caps (black, silver, wine red), silicone
   keys in their cut-outs, windows of black glass, slots; one big softbox at the upper left, a strip at the right. Lengths
   are panel units (the instrument is 440 mm wide: 1 mm is about 4.8); y runs up here, down in the plugin."""
import bpy, json, math, os, random, sys
import numpy as np, cv2
from mathutils import Vector
HERE = os.path.dirname(os.path.abspath(__file__)); WHAT = sys.argv[1]
OUT = sys.argv[2] if len(sys.argv) > 2 else os.path.join(HERE, "../../res/baked")
PPU = float(os.environ.get("PPU", "2")); SAMPLES = int(os.environ.get("SAMPLES", "128")); CROP = os.environ.get("CROP")
os.makedirs(OUT, exist_ok=True)
HEIGHT = {"big": 50, "small": 58, "silver": 58, "cutoff": 54, "ring": 26, "red": 62}

# ------------------------------------------------------------------------------------------------- the studio
def scene(w, h):
    bpy.ops.wm.read_factory_settings(use_empty=True); s = bpy.context.scene
    s.render.engine = "CYCLES"; s.cycles.device = "CPU"; s.cycles.samples = SAMPLES; s.cycles.use_adaptive_sampling = True; s.cycles.adaptive_threshold = 0.012
    s.cycles.use_denoising = True; s.cycles.denoiser = "OPENIMAGEDENOISE"; s.cycles.denoising_input_passes = "RGB_ALBEDO_NORMAL"; s.cycles.denoising_prefilter = "ACCURATE"
    s.cycles.max_bounces = 6; s.cycles.caustics_reflective = False; s.cycles.caustics_refractive = False
    s.view_settings.view_transform = "Standard"; s.view_settings.exposure = float(os.environ.get("EXPOSURE", "0"))
    s.render.image_settings.file_format = "PNG"; s.render.image_settings.color_mode = "RGBA"
    wd = bpy.data.worlds.new("w"); s.world = wd; wd.use_nodes = True; b = wd.node_tree.nodes["Background"]
    b.inputs[0].default_value = (0.86, 0.92, 1.0, 1); b.inputs[1].default_value = 0.30
    k = w / 2100.0
    def area(loc, sx, sy, power, col, aim=(0, 0, 0)):
        l = bpy.data.lights.new("a", "AREA"); l.shape = "RECTANGLE"; l.size = sx * k; l.size_y = sy * k; l.energy = power * k * k; l.color = col
        o = bpy.data.objects.new("a", l); s.collection.objects.link(o); p = Vector((loc[0] * k + w / 2, loc[1] * k - h / 2, loc[2] * k)); o.location = p
        o.rotation_euler = (Vector((aim[0] * k + w / 2, aim[1] * k - h / 2, 0)) - p).to_track_quat("-Z", "Y").to_euler()
    area((-1550, 1650, 2500), 1750, 1750, 1.02e8, (1.0, 0.985, 0.955), (0, 0, 0))        # the softbox
    area((2300, -500, 900), 260, 1900, 1.5e7, (0.88, 0.94, 1.0), (200, 0, 0))              # a strip at the right: a second, thin edge
    return s

def camera(s, x, y, w, h, ppu):
    c = bpy.data.cameras.new("c"); c.type = "ORTHO"; c.clip_end = 9000; c.sensor_fit = "HORIZONTAL"; c.ortho_scale = w
    o = bpy.data.objects.new("c", c); s.collection.objects.link(o); s.camera = o; o.location = (x + w / 2, -(y + h / 2), 3000)
    s.render.resolution_x = round(w * ppu); s.render.resolution_y = round(h * ppu); s.render.resolution_percentage = 100

# ----------------------------------------------------------------------------------------------- materials
class Mat:
    def __init__(self, name, col, rough, metal=0.0, spec=0.5):
        self.m = bpy.data.materials.new(name); self.m.use_nodes = True; self.t = self.m.node_tree; self.p = self.t.nodes["Principled BSDF"]
        i = self.p.inputs; i["Base Color"].default_value = (*col, 1); i["Roughness"].default_value = rough; i["Metallic"].default_value = metal; i["Specular IOR Level"].default_value = spec
        self.co = self.n("ShaderNodeTexCoord").outputs["Object"]
    def n(self, k, **a):
        n = self.t.nodes.new(k)
        for x, v in a.items(): setattr(n, x, v)
        return n
    def l(self, a, b): self.t.links.new(a, b)
    def off(self):
        """the object's own place in every noise: no two parts alike"""
        r = self.n("ShaderNodeObjectInfo").outputs["Random"]; c = self.n("ShaderNodeCombineXYZ"); m = self.n("ShaderNodeVectorMath", operation="ADD")
        for i, k in enumerate((913.0, 377.0, 141.0)):
            q = self.n("ShaderNodeMath", operation="MULTIPLY"); q.inputs[1].default_value = k; self.l(r, q.inputs[0]); self.l(q.outputs[0], c.inputs[i])
        self.l(self.co, m.inputs[0]); self.l(c.outputs[0], m.inputs[1]); self.co = m.outputs[0]; return self
    def noise(self, scale, detail=2.0, rough=0.5, stretch=None):
        n = self.n("ShaderNodeTexNoise"); n.inputs["Scale"].default_value = scale; n.inputs["Detail"].default_value = detail; n.inputs["Roughness"].default_value = rough
        v = self.co
        if stretch: m = self.n("ShaderNodeMapping"); m.inputs["Scale"].default_value = stretch; self.l(v, m.inputs[0]); v = m.outputs[0]
        self.l(v, n.inputs["Vector"]); return n.outputs[0]
    def rng(self, x, a, b, c, d):
        m = self.n("ShaderNodeMapRange"); 
        for i, v in enumerate((a, b, c, d)): m.inputs[i + 1].default_value = v
        self.l(x, m.inputs[0]); return m.outputs[0]
    def mul(self, a, b):
        m = self.n("ShaderNodeMath", operation="MULTIPLY"); self.l(a, m.inputs[0])
        if isinstance(b, float): m.inputs[1].default_value = b
        else: self.l(b, m.inputs[1])
        return m.outputs[0]
    def bump(self, h, strength, dist, prev=None):
        b = self.n("ShaderNodeBump"); b.inputs["Strength"].default_value = strength; b.inputs["Distance"].default_value = dist; self.l(h, b.inputs["Height"])
        if prev: self.l(prev, b.inputs["Normal"])
        self.l(b.outputs[0], self.p.inputs["Normal"]); return b.outputs[0]
    def shade(self, col, k):
        """the colour times a factor"""
        m = self.n("ShaderNodeMix"); m.data_type = "RGBA"; m.blend_type = "MULTIPLY"; m.inputs[0].default_value = 1.0
        if isinstance(col, tuple): m.inputs[6].default_value = (*col, 1)
        else: self.l(col, m.inputs[6])
        self.l(k, m.inputs[7]); self.l(m.outputs[2], self.p.inputs["Base Color"]); return m.outputs[2]
    def over(self, col, f, top):
        m = self.n("ShaderNodeMix"); m.data_type = "RGBA"; self.l(f, m.inputs[0]); self.l(col, m.inputs[6]); m.inputs[7].default_value = (*top, 1); self.l(m.outputs[2], self.p.inputs["Base Color"]); return m.outputs[2]

def cap_mat(name, col, rough, metal, grain, sparkle, spec=0.5, dust=True):
    """a cap's blasted, anodised top: an even fine grain, a thumb's polish somewhere, a mote or two"""
    m = Mat(name, col, rough, metal, spec).off()
    g = m.noise(0.80, 2.0, 0.70); thumb = m.noise(0.022, 1.5)
    c = m.shade(col, m.mul(m.rng(g, 0.33, 0.67, 1.0 - 1.7 * sparkle, 1.0 + 1.9 * sparkle), m.rng(thumb, 0.35, 0.65, 0.965, 1.03)))
    if dust:
        v = m.n("ShaderNodeTexVoronoi"); v.inputs["Scale"].default_value = 0.11; m.l(m.co, v.inputs["Vector"])
        s = m.n("ShaderNodeSeparateColor"); m.l(v.outputs["Color"], s.inputs[0])
        f = m.mul(m.rng(v.outputs["Distance"], 0.035, 0.060, 1.0, 0.0), m.rng(s.outputs[0], 0.72, 0.74, 0.0, 0.50)); m.over(c, f, (0.42, 0.41, 0.38))
    m.l(m.rng(thumb, 0.35, 0.65, rough - 0.025, rough + 0.02), m.p.inputs["Roughness"])
    m.bump(g, grain * 1.6, 0.35); return m.m

def edge_mat(name, col, bare, rough, metal, worn):
    """the chamfer: the anodising rubbed through to the bright metal here and there"""
    m = Mat(name, col, rough, metal).off(); n = m.noise(0.16, 5.0, 0.7); f = m.rng(n, worn, worn + 0.05, 0.0, 1.0)
    k = m.n("ShaderNodeMix"); k.data_type = "RGBA"; m.l(f, k.inputs[0]); k.inputs[6].default_value = (*col, 1); k.inputs[7].default_value = (*bare, 1); m.l(k.outputs[2], m.p.inputs["Base Color"])
    m.l(m.rng(f, 0, 1, metal, 1.0), m.p.inputs["Metallic"]); return m.m

def steel(print_png, w, h):
    """the powder coat: its colour and the silkscreen from the plugin, a fine orange peel, a few facets that glint; smoother and rougher patches"""
    m = Mat("steel", (1, 1, 1), 0.46, 0.0, 0.5); mp = m.n("ShaderNodeMapping"); mp.inputs["Scale"].default_value = (1 / w, 1 / h, 1); mp.inputs["Location"].default_value = (0, 1, 0)
    m.l(m.co, mp.inputs[0]); i = m.n("ShaderNodeTexImage"); i.image = bpy.data.images.load(print_png); i.interpolation = "Cubic"; i.extension = "EXTEND"; m.l(mp.outputs[0], i.inputs[0])
    g = m.noise(0.88, 3.0, 0.60); f = m.noise(1.5, 1.0)
    m.shade(i.outputs[0], m.mul(m.rng(g, 0.25, 0.75, 0.88, 1.12), m.rng(f, 0.70, 0.80, 1.0, 1.28)))
    m.l(m.rng(m.noise(0.0042, 3.0, 0.6), 0.35, 0.65, 0.40, 0.52), m.p.inputs["Roughness"])
    m.bump(g, 0.27, 0.50); return m.m

# ------------------------------------------------------------------------------------------------- shapes
def mesh(s, name, v, f, mats, mi=None, smooth=True, angle=40):
    me = bpy.data.meshes.new(name); me.from_pydata(v, [], f)
    for m in mats: me.materials.append(m)
    for i, p in enumerate(me.polygons): p.use_smooth = smooth; p.material_index = mi[i] if mi else 0
    me.update(); o = bpy.data.objects.new(name, me); s.collection.objects.link(o)
    if smooth: me.set_sharp_from_angle(angle=math.radians(angle))
    return o

def lathe(s, prof, mats, at, seg=192):
    v, f, mi = [], [], []
    for r, z, _ in prof: v += [(r * math.cos(2 * math.pi * i / seg), r * math.sin(2 * math.pi * i / seg), z) for i in range(seg)]
    for k in range(len(prof) - 1):
        for i in range(seg): j = (i + 1) % seg; f.append((k * seg + i, k * seg + j, (k + 1) * seg + j, (k + 1) * seg + i)); mi.append(prof[k][2])
    o = mesh(s, "l", v, f, mats, mi); o.location = at; return o

def ring_of(w, h, r, n=10):
    """a rounded rectangle's outline"""
    r = max(min(r, w / 2 - 0.01, h / 2 - 0.01), 0.01); p = []
    for cx, cy, a0 in ((w / 2 - r, h / 2 - r, 0), (-w / 2 + r, h / 2 - r, 90), (-w / 2 + r, -h / 2 + r, 180), (w / 2 - r, -h / 2 + r, 270)):
        p += [(cx + r * math.cos(math.radians(a0 + 90 * i / n)), cy + r * math.sin(math.radians(a0 + 90 * i / n))) for i in range(n + 1)]
    return p
def loaf(s, w, h, r, prof, mats, at, angle=40):
    """a rounded rectangle's body: prof [(inset, z, material)] from the foot to the top, closed on top"""
    v, f, mi, N = [], [], [], None
    for ins, z, _ in prof: q = ring_of(w - 2 * ins, h - 2 * ins, r - ins if r - ins > 0.3 else 0.3); N = len(q); v += [(x, y, z) for x, y in q]
    for k in range(len(prof) - 1):
        for i in range(N): j = (i + 1) % N; f.append((k * N + i, k * N + j, (k + 1) * N + j, (k + 1) * N + i)); mi.append(prof[k][2])
    k = len(prof) - 1; f.append(tuple(k * N + i for i in range(N))); mi.append(prof[k][2])
    o = mesh(s, "b", v, f, mats, mi, angle=angle); o.location = at; return o

def cutter(s, w, h, r, at, depth=30):
    N = len(ring_of(w, h, r)); q = ring_of(w, h, r); v = [(x, y, -depth) for x, y in q] + [(x, y, 5) for x, y in q]
    f = [(i, (i + 1) % N, N + (i + 1) % N, N + i) for i in range(N)] + [tuple(range(N - 1, -1, -1)), tuple(range(N, 2 * N))]
    return [(x + at[0], y + at[1], z) for x, y, z in v], f

def plate(s, w, h, m, cuts):
    """the folded steel, its edges bent down, everything cut out of it"""
    e, R = 5.0, 16.0; prof = [(0, -40, 0)] + [(R - R * math.cos(math.radians(a)) , -R + R * math.sin(math.radians(a)), 0) for a in range(0, 91, 10)]
    o = loaf(s, w - 2 * e, h - 2 * e, 18, prof, [m], (0, 0, 0), 60); o.data.transform(__import__("mathutils").Matrix.Translation((w / 2, -h / 2, 0)))
    n = len(o.data.vertices); N = n // len(prof); bm = o.data; # (a floor, so that the cut is clean)
    import bmesh; b = bmesh.new(); b.from_mesh(bm); b.verts.ensure_lookup_table(); b.faces.new([b.verts[i] for i in range(N - 1, -1, -1)]); b.normal_update(); b.to_mesh(bm); b.free()
    if cuts:
        V, F = [], []
        for v, f in cuts: k = len(V); V += v; F += [tuple(i + k for i in q) for q in f]
        c = mesh(s, "cut", V, F, [m], smooth=False); c.hide_render = True
        d = o.modifiers.new("cut", "BOOLEAN"); d.object = c; d.operation = "DIFFERENCE"; d.solver = "EXACT"
    return o

# ------------------------------------------------------------------------------------------------- the parts
def materials():
    M = {}
    M["black"] = [cap_mat("black", (0.0072, 0.0072, 0.0080), 0.36, 0.0, 0.10, 0.22, 0.55), Mat("blackwall", (0.007, 0.007, 0.008), 0.34).m, edge_mat("blackedge", (0.17, 0.17, 0.18), (0.62, 0.62, 0.63), 0.24, 0.75, 0.68)]
    M["silver"] = [cap_mat("silver", (0.60, 0.605, 0.615), 0.44, 0.92, 0.20, 0.10), Mat("silverwall", (0.62, 0.62, 0.63), 0.36, 1.0).m, edge_mat("silveredge", (0.86, 0.86, 0.87), (0.95, 0.95, 0.95), 0.22, 1.0, 0.7)]
    M["red"] = [cap_mat("red", (0.40, 0.012, 0.030), 0.40, 0.88, 0.14, 0.14), Mat("redwall", (0.40, 0.010, 0.026), 0.32, 1.0).m, edge_mat("rededge", (0.78, 0.075, 0.10), (0.93, 0.80, 0.80), 0.20, 1.0, 0.70)]
    r = Mat("rubber", (0.0125, 0.0125, 0.0135), 0.55, 0.0, 0.42).off(); g = r.noise(0.9, 3.0); wear = r.noise(0.05, 2.0); r.shade((0.0135, 0.0135, 0.0145), r.mul(r.rng(g, 0.3, 0.7, 0.85, 1.15), r.rng(wear, 0.35, 0.65, 0.85, 1.35)))
    r.l(r.rng(wear, 0.35, 0.65, 0.57, 0.48), r.p.inputs["Roughness"]); r.bump(g, 0.10, 0.3); M["rubber"] = r.m
    g = Mat("glass", (0.0010, 0.0010, 0.0013), 0.11, 0.0, 0.085); g.l(g.rng(g.noise(0.009, 3.0, 0.6), 0.3, 0.7, 0.095, 0.135), g.p.inputs["Roughness"]); g.bump(g.noise(0.005, 1.0), 0.10, 2.2); M["glass"] = g.m; M["bezel"] = Mat("bezel", (0.006, 0.006, 0.0065), 0.38).m; M["dark"] = Mat("dark", (0.002, 0.002, 0.002), 0.9, 0.0, 0.1).m
    l = Mat("lens", (0.10, 0.008, 0.008), 0.08, 0.0, 0.6); M["lens"] = l.m; M["chrome"] = Mat("chrome", (0.55, 0.55, 0.57), 0.2, 1.0).m
    return M

def knob(s, M, kind, x, y, R):
    H = HEIGHT[kind]; m = M["silver" if kind in ("silver", "cutoff") else "red" if kind == "red" else "black"]; c = 2.0 if R < 40 else 2.8
    arc = [(R - c + c * math.cos(math.radians(a)), H - c + c * math.sin(math.radians(a)), 2) for a in range(0, 90, 15)]
    if kind == "ring":      # a black collar, bored out: the red cap turns in it
        ri = 52.5; inner = [(ri + c - c * math.cos(math.radians(a)), H - c + c * math.sin(math.radians(a)), 2) for a in range(90, -1, -15)]
        prof = [(R * 0.96, 0, 1), (R * 0.96, 2.0, 1), (R, 2.6, 1)] + arc + [(R - c, H, 0), (ri + c, H, 0)] + inner[1:] + [(ri, 0.5, 1)]
    else:                   # the top: turned very slightly hollow
        prof = [(R * 0.80, 0, 1), (R * 0.80, 5.0, 1), (R * 0.985, 5.6, 1), (R, 6.6, 1)] + arc + [(R - c, H, 0), *[(R * q, H - 0.026 * R * (1 - (q / 0.94) ** 2), 0) for q in (0.86, 0.75, 0.62, 0.48, 0.34, 0.20, 0.08)], (0.001, H - 0.026 * R, 0)]
    lathe(s, prof, m, (x, -y, 0), 256 if R > 40 else 192)

def key(s, M, x, y, w, h, z=0):
    a = random.uniform(-0.45, 0.45); o = loaf(s, w - 0.6, h - 0.6, 5.6, [(0, -9, 0), (0, 5.2, 0), (0.25, 6.2, 0), (0.9, 7.2, 0), (1.9, 7.9, 0), (3.2, 8.2, 0), (4.6, 8.3, 0)], [M["rubber"]], (x + w / 2 + random.uniform(-0.25, 0.25), -(y + h / 2) + random.uniform(-0.25, 0.25), z + random.uniform(-0.35, 0.35)), 60)
    o.rotation_euler = (math.radians(random.uniform(-0.5, 0.5)), math.radians(random.uniform(-0.35, 0.35)), math.radians(a))

def led(s, M, at, on=False):
    lens = M["lens"]
    if on:
        q = Mat("lit", (1.0, 0.12, 0.06), 0.15); q.p.inputs["Emission Color"].default_value = (1.0, 0.10, 0.035, 1); q.p.inputs["Emission Strength"].default_value = 1.6; lens = q.m
    lathe(s, [(6.4, 0.0, 0), (6.4, 0.9, 0), (6.0, 1.2, 0), (5.2, 1.2, 0), (5.0, 0.5, 0)], [M["bezel"]], at, 96)
    lathe(s, [(4.9, 0.2, 0)] + [(4.9 * math.cos(math.radians(a)), 0.6 + 3.2 * math.sin(math.radians(a)), 0) for a in range(0, 86, 8)] + [(0.001, 3.8, 0)], [lens], at, 96)

def dusty(png, w, h, seed, parts):
    """the print with a few weeks on it: motes (more of them along the parts, where no cloth gets to), fine hairs and lint,
    each with its breath of shadow; none across the lettering"""
    im = cv2.imread(png, cv2.IMREAD_COLOR); k = im.shape[1] / w; r = random.Random(seed); H, W = im.shape[:2]
    lay = np.zeros((H, W), np.uint8); shade = np.zeros((H, W), np.uint8); white = cv2.dilate((im.min(axis=2) > 120).astype(np.uint8), np.ones((55, 55), np.uint8))      # (well clear of the lettering: beside a word it would read as a bracket)
    def mote(x, y, big=1.0):
        z = (0.20 + 0.62 * r.random() ** 3) * big; q = (int(x * k * 8), int(y * k * 8)); R = max(5, int(z * k * 8))
        cv2.circle(shade, (q[0] + int(3.2 * k), q[1] + int(3.6 * k)), R, 90, -1, cv2.LINE_AA, 3); cv2.circle(lay, q, R, int(70 + 120 * r.random()), -1, cv2.LINE_AA, 3)
    for _ in range(int(w * h / 1700)): mote(r.random() * w, r.random() * h)
    for t, x, y, pw, ph in parts:                                     # along the foot of the parts
        if t == "slot": continue
        for _ in range(int((pw + ph) / 11)):
            d = 1.5 + 9 * r.random() ** 2
            if t in HEIGHT: a = r.random() * 6.283; mote(x + pw / 2 + math.cos(a) * (pw / 2 + d), y + ph / 2 + math.sin(a) * (ph / 2 + d), 0.8)
            else:
                e = r.randrange(4); u = r.random(); mote(x + u * pw if e < 2 else (x - d if e == 2 else x + pw + d), (y - d if e == 0 else y + ph + d) if e < 2 else y + u * ph, 0.8)
    n = 0
    for _ in range(600):                                              # hairs, lint: a long one now and then, most of them short and curled
        if n >= int(w * h / 62000): break
        x, y, a, c = r.random() * w, r.random() * h, r.random() * 6.283, r.uniform(-0.10, 0.10) * (1.0 if r.random() < 0.7 else 2.4); p = []
        for _ in range(int(r.choice((8, 10, 13, 16, 22, 34)) * r.uniform(0.8, 1.2))): p.append((x, y)); x += math.cos(a) * 1.7; y += math.sin(a) * 1.7; a += c; c += r.uniform(-0.045, 0.045)
        if any(not (24 < u < w - 24 and 24 < v < h - 24) or white[int(v * k), int(u * k)] for u, v in p): continue
        if any(x0 - 2 < u < x0 + pw + 2 and y0 - 2 < v < y0 + ph + 2 for u, v in p for _, x0, y0, pw, ph in parts): continue
        q = np.array([(u * k * 8, v * k * 8) for u, v in p], np.int32); n += 1; th = 1 if r.random() < 0.55 else 2
        cv2.polylines(shade, [q + int(5 * k)], False, 110, th + 1, cv2.LINE_AA, 3); cv2.polylines(lay, [q], False, int(105 + 85 * r.random()), th, cv2.LINE_AA, 3)
    shade = cv2.GaussianBlur(shade, (0, 0), 0.35 * k)
    im = cv2.subtract(im, cv2.multiply(im, cv2.merge([shade] * 3), scale=0.55 / 255))
    a = cv2.merge([lay] * 3); im = cv2.add(cv2.subtract(im, cv2.multiply(im, a, scale=0.88 / 255)), cv2.multiply(np.full_like(im, 186), a, scale=0.88 / 255))
    f = "/tmp/um_print_%s.png" % name_of(png); cv2.imwrite(f, im); return f
def name_of(png): return os.path.basename(png).split("_")[0]

def tune(im):
    """the two colours laid on the studio photographs of such an instrument: a colder, quieter blue, a wine red"""
    f = cv2.cvtColor(im.astype(np.float32) / 255, cv2.COLOR_BGR2HSV); H, S, V = f[..., 0], f[..., 1], f[..., 2]
    ramp = lambda x, a, b: np.clip((x - a) / (b - a), 0, 1)
    bl = ramp(H, 195, 208) * ramp(-H, -262, -248) * ramp(S, 0.25, 0.50); H -= 8.5 * bl; S *= 1 - 0.15 * bl; V *= 1 - 0.04 * bl
    d = np.minimum(H, 360 - H); rd = ramp(-d, -34, -20) * ramp(S, 0.35, 0.60); H[:] = (H - 1.5 * rd) % 360; S *= 1 - 0.07 * rd; V *= 1 - 0.10 * rd
    return np.clip(cv2.cvtColor(f, cv2.COLOR_HSV2BGR) * 255 + 0.5, 0, 255).astype(np.uint8)

def lamp_over(s, win):
    """a second softbox, straight over the display's upper left: seen from above it is mirrored where it hangs - sharp-ish
    in the glass, and as a broad sheen in the coat, the caps and the keys around it. It only shows in reflections."""
    x, y, w, h = win; g = float(os.environ.get("LAMP", "1"))
    lit = bpy.data.collections.new("lit")                             # (not on the bare aluminium: it would burn out)
    for o in s.collection.objects:
        if o.type == "MESH" and not any(m and m.name.startswith("silver") for m in o.data.materials): lit.objects.link(o)
    for dx, dy, sx, sy, z, power in ((0.215, 0.10, 0.185 * w, 2.5 * h, 620, 0.80), (0.21, -0.15, 0.10 * w, 1.7 * h, 620.5, 0.50), (0.385, 0.10, 0.030 * w, 2.3 * h, 620, 0.80)):
        l = bpy.data.lights.new("lamp", "AREA"); l.shape = "RECTANGLE"; l.size = sx; l.size_y = sy; l.color = (0.93, 0.96, 1.0); l.energy = g * power * 21.0 * sx * sy; l.spread = math.radians(150)
        o = bpy.data.objects.new("lamp", l); s.collection.objects.link(o); o.location = (x + dx * w, -(y + dy * h), z); o.rotation_euler = (0, 0, math.radians(-27)); o.visible_diffuse = False; o.visible_camera = False; o.light_linking.receiver_collection = lit

def page(name, glass=False):
    L = json.load(open(os.path.join(HERE, "layout", name + ".json"))); w, h = L["w"], L["h"]; random.seed(20 if name == "panel" else 21)
    s = scene(w, h); M = materials(); cuts = []
    bpy.ops.mesh.primitive_plane_add(size=6000, location=(w / 2, -h / 2, -41)); bpy.context.object.data.materials.append(M["dark"])
    bpy.ops.mesh.primitive_plane_add(size=1, location=(w / 2, -h / 2, -14)); o = bpy.context.object; o.scale = (w - 60, h - 60, 1); o.data.materials.append(M["dark"])
    for t, x, y, pw, ph in L["parts"]:
        c = (x + pw / 2, -(y + ph / 2))
        if t in HEIGHT: knob(s, M, t, x + pw / 2, y + ph / 2, pw / 2)
        elif t == "key": key(s, M, x, y, pw, ph); cuts.append(cutter(s, pw + 3.6, ph + 3.6, 7.2, c))
        elif t == "led": led(s, M, (c[0], c[1], 0))
        elif t == "slot": cuts.append(cutter(s, 7.0, ph, 3.4, c))
        elif t == "window":
            big = ph > 80; cuts.append(cutter(s, pw, ph, 6 if big else 4, c))
            loaf(s, pw + 4, ph + 4, 5, [(0, -8, 0), (0, -2.2, 0)], [M["bezel"]], (c[0], c[1], 0)); b = 8.5 if big else 2.5
            loaf(s, pw - 2 * b, ph - 2 * b, 3, [(0, -2.3, 0), (0, -2.0, 0), (0.3, -1.9, 0)], [M["glass"]], (c[0], c[1], 0))
    plate(s, w, h, steel(dusty(os.path.join(HERE, "layout", name + "_print.png"), w, h, 5, L["parts"]), w, h), cuts)
    win = max((p[1:] for p in L["parts"] if p[0] == "window"), key=lambda q: q[2] * q[3]); lamp_over(s, win)
    if glass:                                                         # what the display's glass throws back, alone: laid over the lit screen by the plugin
        ix, iy = (10, 9) if name == "panel" else (9, 8); gw, gh = win[2] - 2 * ix, win[3] - 2 * iy; camera(s, win[0] + ix, win[1] + iy, gw, gh, 2.0)
        f = "/tmp/um_glass_%s.png" % name; s.render.filepath = f; s.render.image_settings.color_depth = "16"; bpy.ops.render.render(write_still=True)
        a = cv2.imread(f, cv2.IMREAD_UNCHANGED)[..., :3].astype(np.float32) / 65535; v = a.max(axis=2); v = np.clip(v - np.percentile(v, 3), 0, 1); q = np.dstack([a / np.maximum(a.max(axis=2, keepdims=True), 1e-4) * 255, v * 255])
        q[..., 3] += np.random.default_rng(3).uniform(-0.5, 0.5, v.shape)      # (no steps in the fade)
        cv2.imwrite(os.path.join(OUT, "glass_%s.png" % name), np.clip(q + 0.5, 0, 255).astype(np.uint8)); print("glass", name, v.max(), v.mean()); return
    if CROP: x, y, cw, ch = map(float, CROP.split(",")); camera(s, x, y, cw, ch, PPU)
    else: camera(s, 0, 0, w, h, PPU)
    f = "/tmp/um_%s.png" % name; s.render.filepath = f; bpy.ops.render.render(write_still=True)
    # the print of the photograph: the blacks set, a gentle S in the contrast, a breath more colour
    x = np.arange(256) / 255.0; y = np.clip((x - 0.022) / 0.978, 0, 1); y = 0.62 * y + 0.38 * y * y * (3 - 2 * y)
    im = cv2.LUT(cv2.imread(f, cv2.IMREAD_COLOR), np.clip(y * 255 + 0.5, 0, 255).astype(np.uint8))
    hs = cv2.cvtColor(im, cv2.COLOR_BGR2HSV); hs[..., 1] = cv2.LUT(hs[..., 1], np.clip(np.arange(256) * 1.06, 0, 255).astype(np.uint8)); im = cv2.cvtColor(hs, cv2.COLOR_HSV2BGR)
    im = tune(im)
    cv2.imwrite(f, im)
    if CROP or os.environ.get("DRAFT"): print("draft:", f, im.shape); return
    cv2.imwrite(os.path.join(OUT, name + ".jpg"), im, [cv2.IMWRITE_JPEG_QUALITY, 93])

def sprite(name, size, build):
    s = scene(2100, 1320); M = materials(); s.render.film_transparent = True
    bpy.ops.mesh.primitive_plane_add(size=1600, location=(1050, -660, 0)); o = bpy.context.object; o.is_shadow_catcher = True; o.data.materials.append(Mat("p", (0.02, 0.02, 0.022), 0.5).m)
    build(s, M, (1050, -660, 0)); camera(s, 1050 - size / 2, 660 - size / 2, size, size, PPU * 2.5)
    f = os.path.join(OUT, name + ".png"); s.render.filepath = f; bpy.ops.render.render(write_still=True)
    a = cv2.imread(f, cv2.IMREAD_UNCHANGED).astype(np.float32); n = a.shape[0]; q = np.clip(np.minimum(np.arange(n) + .5, n - .5 - np.arange(n)) / (0.12 * n), 0, 1); e = q[None] * q[:, None]; e = e * e * (3 - 2 * e)
    al = a[..., 3] / 255; al = np.where(al < 0.97, np.clip((al - 0.02) / 0.98, 0, 1) * e, al); a[..., 3] = al * 255; a[al <= 0] = 0; cv2.imwrite(f, np.clip(a + .5, 0, 255).astype(np.uint8))

def fader_cap(s, M, at):
    """a slider's cap: ribbed black plastic, a white line across its waist"""
    u = random.uniform; w, h = 34 + u(-0.5, 0.5), 21 + u(-0.4, 0.4)
    b = loaf(s, w, h, 2.4, [(0, 4, 0), (0, 15, 0), (0.5, 16.6, 0), (1.4, 17.4, 0), (2.6, 17.7, 0)], [M["rubber"]], at, 50); b.name = "cap%f" % u(0, 1); b.rotation_euler = (0, 0, math.radians(u(-0.9, 0.9)))
    wl = Mat("line", (0.80, 0.80, 0.80), 0.5).m
    for k, z in ((-6.6, 1.2), (-4.0, 0.7), (4.0, 0.7), (6.6, 1.2)): loaf(s, w - 5, 1.15, 0.5, [(0, 17, 0), (0, 17.7 + z, 0), (0.3, 18.0 + z, 0)], [M["rubber"]], (at[0], at[1] + k, 0))
    loaf(s, w - 3.0, 1.7, 0.3, [(0, 17, 0), (0, 17.85, 0)], [wl], at)

if WHAT == "sprites":
    sprite("led0", 30, lambda s, M, a: led(s, M, a)); sprite("led1", 30, lambda s, M, a: led(s, M, a, True))
    for i in range(4): random.seed(70 + i); sprite("cap%d" % i, 96, fader_cap)
elif WHAT.startswith("glass_"): page(WHAT[6:], True)
else: page(WHAT)
