"""Builds the game's models and exports them to assets/models as .glb files.

Run from the project folder:
  "D:\\Blender Foundation\\Blender 5.3\\blender.exe" --background --factory-startup --python art/make_models.py

Blender is Z-up. The exporter converts to raylib's Y-up, so Blender's -Y is raylib's +Z.
"""
import math
import random
import sys
from pathlib import Path

import bmesh
import bpy
from mathutils import Matrix, Vector

OUT = Path(__file__).resolve().parent.parent / "assets" / "models"


class Model:
    """Collects geometry into one mesh per color, to keep draw calls low."""

    def __init__(self, smooth=False):
        bpy.ops.wm.read_factory_settings(use_empty=True)
        self.smooth = smooth
        self.parts = {}
        self.counts = {}

    def _add(self, bm, color, position):
        bm.transform(Matrix.Translation(Vector(position)))
        temp = bpy.data.meshes.new("temp")
        bm.to_mesh(temp)
        bm.free()
        # raylib indexes a mesh with 16 bits, so split large colors into several.
        count = self.counts.get(color, 0)
        self.counts[color] = count + 1
        self.parts.setdefault((color, count // 500), bmesh.new()).from_mesh(temp)
        bpy.data.meshes.remove(temp)

    def box(self, position, size, color, bevel):
        bm = bmesh.new()
        bmesh.ops.create_cube(bm, size=1.0)
        bmesh.ops.scale(bm, vec=size, verts=bm.verts)
        bmesh.ops.bevel(bm, geom=bm.edges[:], offset=bevel, segments=1,
                        affect="EDGES", profile=0.5)
        self._add(bm, color, position)

    def disc(self, position, radius, height, color, bevel=0.0):
        bm = bmesh.new()
        bmesh.ops.create_cone(bm, cap_ends=True, segments=28, radius1=radius,
                              radius2=radius, depth=height)
        if bevel > 0:
            rims = [e for e in bm.edges if e.calc_face_angle(0) > math.radians(50)]
            bmesh.ops.bevel(bm, geom=rims, offset=bevel, segments=3,
                            affect="EDGES", profile=0.5)
        self._add(bm, color, position)

    def export(self, name):
        for index, ((color, _), bm) in enumerate(self.parts.items()):
            mesh = bpy.data.meshes.new(f"part{index}")
            bm.to_mesh(mesh)
            bm.free()
            if self.smooth:
                mesh.shade_smooth()
                mesh.set_sharp_from_angle(angle=math.radians(40))
            material = bpy.data.materials.new(f"color{index}")
            material.use_nodes = True
            # raylib uses these numbers as they are, so write screen (sRGB) values.
            rgba = [int(color[i:i + 2], 16) / 255 for i in (0, 2, 4)] + [1.0]
            material.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = rgba
            mesh.materials.append(material)
            bpy.context.collection.objects.link(bpy.data.objects.new(mesh.name, mesh))
        OUT.mkdir(parents=True, exist_ok=True)
        bpy.ops.export_scene.gltf(filepath=str(OUT / f"{name}.glb"), export_format="GLB")


def island():
    """A square floating platform of small cubes. Its top is at height 0."""
    random.seed(3)
    m = Model()

    def cube(x, y, z, shades):
        m.box((x, y, z), (1, 1, 1), random.choice(shades), bevel=0.07)

    grass = ("78C454", "6DB84B", "83CD5E", "74BF50")
    planks = ("E3BE7E", "D9B272", "EBC98C")     # your side
    paving = ("B9B6C4", "ACA9B8", "C5C2CF")     # the market's side
    dirt = ("9A6A45", "8C5F3E", "A5744D")
    stone = ("8A8580", "7C7772", "96918B")
    for x in range(-5, 6):
        for y in range(-5, 6):
            edge = max(abs(x), abs(y))
            yours = x <= 0 and y <= 0 and not (x == 0 and y == 0)
            market = x >= 0 and y >= 0 and not (x == 0 and y == 0)
            cube(x, y, -0.5, planks if yours else paving if market else grass)
            cube(x, y, -1.5, dirt)
            if edge <= 4 and random.random() < 0.9:
                cube(x, y, -2.5, dirt if edge > 2 else stone)
            if edge <= 2 or (edge == 3 and random.random() < 0.4):
                cube(x, y, -3.5, stone)
    m.export("island")


def market(crates=None, name="market"):
    """A market stall. Its front faces -Y and it stands on height 0."""
    random.seed(4)
    m = Model()
    wood = ("B9774A", "AD6C41", "C48254")
    for i in range(9):                       # counter
        x = (i - 4) * 0.4
        for level in range(2):
            m.box((x, -0.6, 0.2 + level * 0.4), (0.4, 0.4, 0.4), random.choice(wood), bevel=0.035)
        m.box((x, -0.62, 0.88), (0.4, 0.6, 0.16), "F2D9A6", bevel=0.03)
    for x in (-1.75, 1.75):                  # posts
        for y in (-0.8, 0.75):
            for level in range(8):
                m.box((x, y, 0.15 + level * 0.3), (0.24, 0.24, 0.3), random.choice(wood), bevel=0.025)
            if crates:
                # The awning slopes up to the back, so each post is extended to meet it.
                top = 2.45 if y < 0 else 2.85
                z = 2.4
                while top - z > 0.01:
                    height = top - z if top - z < 0.4 else 0.3
                    m.box((x, y, z + height / 2), (0.24, 0.24, height), random.choice(wood), bevel=0.015)
                    z += height
    for column in range(10):                 # striped awning, higher at the back
        color = "F0636E" if column % 2 == 0 else "FFF4E0"
        x = (column - 4.5) * 0.4
        for row in range(6):
            m.box((x, -1.1 + row * 0.4, 2.45 + row * 0.1), (0.4, 0.4, 0.2), color, bevel=0.03)
        m.box((x, -1.33, 2.25), (0.4, 0.1, 0.22), color, bevel=0.02)   # hanging trim
    stock = ((-1.0, 0.33), (-0.3, 0.33), (-0.65, 0.99), (1.0, 0.33))
    if crates:                              # the voxel stall uses wooden boxes
        for seed, (x, z) in enumerate(stock):
            crates(m, (x, 0.45, z + 0.02), seed)
        stock = ()
    for x, z in stock:
        m.box((x, 0.35, z), (0.62, 0.62, 0.62), "4C8EE0", bevel=0.05)
        m.box((x, 0.35, z), (0.66, 0.2, 0.2), "CFE4FF", bevel=0.015)
        m.box((x, 0.35, z), (0.2, 0.66, 0.2), "CFE4FF", bevel=0.015)
    m.export(name)


def coin():
    """A rounded gold coin, centered on the origin."""
    m = Model(smooth=True)
    m.disc((0, 0, 0), 0.38, 0.14, "FFD34D", bevel=0.045)
    m.disc((0, 0, 0.068), 0.21, 0.016, "F2B52E")
    m.disc((0, 0, -0.068), 0.21, 0.016, "F2B52E")
    m.export("coin")


def crate():
    """One share: a blue crate, centered on the origin."""
    m = Model()
    m.box((0, 0, 0), (0.68, 0.68, 0.68), "4C8EE0", bevel=0.06)
    m.box((0, 0, 0), (0.72, 0.22, 0.22), "CFE4FF", bevel=0.015)
    m.box((0, 0, 0), (0.22, 0.72, 0.22), "CFE4FF", bevel=0.015)
    m.box((0, 0, 0), (0.22, 0.22, 0.72), "CFE4FF", bevel=0.015)
    m.export("crate")


# ------------------------------------------------------------ voxel pieces
def voxel_coin():
    """A blocky coin. A mountain holds thousands, so it is only a few plain boxes:
    a stepped circle built from strips, with a raised darker middle."""
    m = Model()
    size = 0.095

    def plain(position, dims, color):
        bm = bmesh.new()
        bmesh.ops.create_cube(bm, size=1.0)
        bmesh.ops.scale(bm, vec=dims, verts=bm.verts)
        m._add(bm, color, position)

    for row, width in enumerate((4, 6, 8, 8, 8, 8, 6, 4)):      # cubes across each row
        y = (row - 3.5) * size
        plain((0, y, 0), (width * size, size, 0.12), "FFD136")
    plain((0, 0, 0), (4 * size, 4 * size, 0.135), "F0AC1F")
    plain((0, 0, 0), (1 * size, 2 * size, 0.15), "FFD136")
    m.export("coin_voxel")

def wooden_crate(m, center, seed):
    """A blue wooden box: darker frame, plank faces and a diagonal brace."""
    random.seed(seed)
    size, count = 0.115, 6
    frame = "2C5FA8"
    planks = ("4E93E0", "5CA0EA")
    brace = "8FC2F5"
    last = count - 1
    for i in range(count):
        for j in range(count):
            for k in range(count):
                edges = sum(v in (0, last) for v in (i, j, k))
                if edges == 0:
                    continue                       # hidden inside
                if edges >= 2:
                    color = frame
                else:
                    u, v = [a for a, b in zip((i, j, k), (i, j, k)) if b not in (0, last)][:2]
                    color = brace if u == v else planks[k % 2]
                offset = [(a - last / 2) * size for a in (i, j, k)]
                m.box(tuple(c + o for c, o in zip(center, offset)), (size, size, size), color, bevel=0.012)


def voxel_crate():
    m = Model()
    wooden_crate(m, (0, 0, 0), 7)
    m.export("crate_voxel")


def crate_owed():
    """A share you owe: only the edges of a crate, in red."""
    m = Model()
    size, count = 0.115, 6
    last = count - 1
    for i in range(count):
        for j in range(count):
            for k in range(count):
                edges = sum(v in (0, last) for v in (i, j, k))
                if edges < 2:
                    continue
                offset = tuple((a - last / 2) * size for a in (i, j, k))
                m.box(offset, (size, size, size), "B8283F" if edges == 3 else "F0556A", bevel=0.012)
    m.export("crate_owed")


def vault():
    """The lender's strongroom: steel cubes, gold corners, a door facing -Y."""
    random.seed(12)
    m = Model()
    step = 0.4
    for i in range(7):
        for j in range(6):
            for k in range(5):
                if 0 < i < 6 and 0 < j < 5 and k < 4:
                    continue                                   # hidden inside
                edges = (i in (0, 6)) + (j in (0, 5)) + (k in (0, 4))
                color = "E8B84A" if edges >= 2 else random.choice(("5B6178", "656B83"))
                m.box(((i - 3) * step, (j - 2.5) * step, 0.2 + k * step), (step, step, step), color, bevel=0.035)
    for i in range(-1, 2):                                     # the door
        for k in range(3):
            m.box((i * step, -1.2, 0.5 + k * step), (step, 0.14, step), "C9CDD8", bevel=0.035)
    for dx, dz in ((-1, 0), (1, 0), (0, -1), (0, 1), (0, 0)):   # its wheel
        m.box((dx * 0.18, -1.33, 0.9 + dz * 0.18), (0.18, 0.14, 0.18), "E8B84A", bevel=0.025)
    m.export("vault")


def voxel_market():
    market(crates=wooden_crate, name="market_voxel")


# ------------------------------------------------------------ floors, 19 x 19
HALF = 9


def tiles(m, pick):
    for x in range(-HALF, HALF + 1):
        for y in range(-HALF, HALF + 1):
            m.box((x, y, -0.5), (1, 1, 1), pick(x, y), bevel=0.06)


def zone(x, y):
    """Which part of the floor a tile is. 'you' and 'sam' are opposite corners."""
    if abs(x) <= 2 and abs(y) <= 2:
        return "market"
    if -8 <= x <= -1 and -8 <= y <= -1:
        return "you"
    if 1 <= x <= 8 and 1 <= y <= 8:
        return "sam"
    return "open"


def floor_board():
    """A giant toy game board with a wooden border."""
    random.seed(8)
    m = Model()
    shades = {
        "open": (("F6E7C8", "EFDDB8"), ("EBD6AC", "E5CE9F")),
        "you": (("A9D3F5", "9CC9EF"), ("93C1EA", "89B9E4")),
        "sam": (("D9C2EE", "CFB5E8"), ("C6A9E2", "BD9EDC")),
        "market": (("F4B6A6", "EFA895"), ("E99B87", "E5907B")),
    }
    tiles(m, lambda x, y: random.choice(shades[zone(x, y)][(x + y) % 2]))
    wood = ("B9774A", "AD6C41", "C48254")
    edge = HALF + 1
    for i in range(-edge, edge + 1):
        for x, y in ((i, -edge), (i, edge), (-edge, i), (edge, i)):
            m.box((x, y, -0.35), (1, 1, 1.3), random.choice(wood), bevel=0.08)
    m.export("floor_board")


def bollard(m, x, y, glow):
    """A short light post, low enough never to hide the piles behind it."""
    m.box((x, y, 0.12), (0.55, 0.55, 0.24), "2A3042", bevel=0.04)
    m.box((x, y, 0.49), (0.26, 0.26, 0.5), "3A4154", bevel=0.03)
    m.box((x, y, 0.86), (0.36, 0.36, 0.24), glow, bevel=0.04)
    m.box((x, y, 1.02), (0.44, 0.44, 0.08), "D8DEE9", bevel=0.02)


def candles(m, face, mirror):
    """A candlestick chart of little boxes on one face of the screen."""
    closes = (3, 4, 3, 5, 6, 5, 4, 6, 7, 6, 8, 9, 8, 10)
    step, unit = 0.3, 0.14
    before = 2
    for i, close in enumerate(closes):
        x = (i - (len(closes) - 1) / 2) * step * mirror
        color = "3DDC84" if close >= before else "FF5C74"
        low, high = sorted((before, close))
        m.box((x, face, 1.42 + (low + high) / 2 * unit), (0.17, 0.06, max(high - low, 1) * unit),
              color, bevel=0.01)
        m.box((x, face, 1.42 + (low + high) / 2 * unit), (0.045, 0.04, (high - low + 1.4) * unit),
              color, bevel=0.0)
        before = close


def market_night():
    """A modern exchange desk under a big double-sided screen. Front faces -Y."""
    random.seed(11)
    m = Model()
    for i in range(12):                                  # low platform
        for j in range(7):
            x, y = (i - 5.5) * 0.4, (j - 3) * 0.4
            rim = i in (0, 11) or j in (0, 6)
            m.box((x, y, 0.06), (0.4, 0.4, 0.12), "3A4154" if rim else random.choice(("252B3D", "2A3145")),
                  bevel=0.02)
    for i in range(10):                                  # counter
        x = (i - 4.5) * 0.4
        m.box((x, -0.6, 0.32), (0.4, 0.4, 0.4), "2B3040", bevel=0.03)
        m.box((x, -0.6, 0.6), (0.4, 0.4, 0.16), "D9AE55", bevel=0.02)          # brass strip
        m.box((x, -0.62, 0.8), (0.4, 0.6, 0.24), "D8DEE9", bevel=0.03)
    for x in (-2.3, 2.3):                                # screen supports
        for level in range(9):
            m.box((x, 0.55, 0.28 + level * 0.32), (0.3, 0.34, 0.32), "3A4154", bevel=0.03)
        m.box((x, 0.55, 3.22), (0.36, 0.4, 0.24), "D9AE55", bevel=0.03)
    for i in range(14):                                  # screen and its frame
        for k in range(7):
            x, z = (i - 6.5) * 0.31, 1.3 + k * 0.31
            frame = i in (0, 13) or k in (0, 6)
            m.box((x, 0.55, z), (0.31, 0.24 if frame else 0.16, 0.31), "5A637A" if frame else "0E121C",
                  bevel=0.015)
    candles(m, 0.44, 1)
    candles(m, 0.66, -1)                                 # reads left to right from behind too
    for side in (-1, 1):                                 # server stacks with blinking lights
        for level in range(3):
            z = 0.32 + level * 0.4
            m.box((side * 1.85, 0.05, z), (0.55, 0.55, 0.38), "333A4E", bevel=0.03)
            for n, light in enumerate(random.sample(("3DDC84", "FFC857", "4FE3FF", "FF5C74"), 3)):
                m.box((side * 1.85 + (n - 1) * 0.14, -0.23, z), (0.08, 0.04, 0.08), light, bevel=0.0)
    m.export("market_night")


def floor_night():
    """A cobbled square at night, with a low light at each corner."""
    random.seed(9)
    m = Model()
    cobble = ("4A4E72", "43476A", "52567C", "3D4162")
    colors = {"open": cobble, "market": ("6A5E86", "74688F"), "you": ("2E7050", "357C59"),
              "sam": ("A45A26", "B0652D")}
    tiles(m, lambda x, y: random.choice(colors[zone(x, y)]))
    edge = HALF + 1                                      # smooth stone border
    for i in range(-edge, edge + 1):
        for x, y in ((i, -edge), (i, edge), (-edge, i), (edge, i)):
            m.box((x, y, -0.4), (1, 1, 1.2), "8C8C92", bevel=0.05)
            m.box((x, y, 0.24), (0.84, 0.84, 0.1), random.choice(("C4C4C8", "BCBCC0", "CACACE")), bevel=0.02)
    for x in (-10, 10):
        for y in (-10, 10):
            bollard(m, x, y, "6FE39A" if x == y == -10 else "FF9D4D" if x == y == 10 else "FFC857")
    m.export("floor_night")


# Name models after "--" to rebuild only those.
builders = {"island": island, "market": market, "coin": coin, "crate": crate,
            "coin_voxel": voxel_coin, "crate_voxel": voxel_crate, "market_voxel": voxel_market, "market_night": market_night,
            "floor_board": floor_board, "floor_night": floor_night,
            "crate_owed": crate_owed, "vault": vault}
wanted = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else list(builders)
for name in wanted:
    builders[name]()
print("MODELS DONE")
