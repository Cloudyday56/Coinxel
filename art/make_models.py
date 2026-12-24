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


def lamp(m, x, y):
    for level in range(9):
        m.box((x, y, 0.2 + level * 0.4), (0.3, 0.3, 0.4), "2A2740", bevel=0.03)
    for dx in (-0.22, 0.22):
        for dy in (-0.22, 0.22):
            for dz in (0, 0.42):
                m.box((x + dx, y + dy, 4.0 + dz), (0.42, 0.42, 0.42), "FFE27A" if dz == 0 else "FFD04A", bevel=0.04)
    m.box((x, y, 4.75), (1.1, 1.1, 0.2), "2A2740", bevel=0.05)


def market_night():
    """A lantern-lit exchange kiosk for the night square. Front faces -Y."""
    random.seed(11)
    m = Model()
    for i in range(9):                                   # counter of dark stone
        x = (i - 4) * 0.4
        m.box((x, -0.6, 0.2), (0.4, 0.4, 0.4), random.choice(("34314F", "3B3859")), bevel=0.035)
        m.box((x, -0.6, 0.6), (0.4, 0.4, 0.4), "FFD36B" if i % 2 else "4A466B", bevel=0.035)   # lit panels
        m.box((x, -0.62, 0.9), (0.4, 0.62, 0.2), "C9C9D6", bevel=0.03)
    for x in (-1.75, 1.75):                              # red lacquer posts
        for y in (-0.8, 0.75):
            for level in range(9):
                m.box((x, y, 0.15 + level * 0.3), (0.24, 0.24, 0.3), "B93A55", bevel=0.025)
            m.box((x * 1.16, y * 1.25, 2.25), (0.34, 0.34, 0.42), "FFE27A", bevel=0.05)        # lantern
            m.box((x * 1.16, y * 1.25, 2.52), (0.42, 0.42, 0.1), "2A2740", bevel=0.02)

    def roof(z, half_x, half_y, color, trim):
        """One flat tier of small tiles with a gold rim."""
        step = 0.4
        nx, ny = round(half_x / step), round(half_y / step)
        for i in range(-nx, nx + 1):
            for j in range(-ny, ny + 1):
                rim = abs(i) == nx or abs(j) == ny
                corner = abs(i) == nx and abs(j) == ny
                m.box((i * step, j * step, z + (0.14 if corner else 0)), (step, step, 0.2),
                      trim if rim else color, bevel=0.03)

    roof(2.85, 2.4, 1.6, "2F8F9D", "E8B84A")             # pagoda roof
    roof(3.05, 1.6, 0.8, "37A0AE", "2F8F9D")
    roof(3.45, 1.2, 0.8, "7B4FA8", "E8B84A")
    roof(3.65, 0.4, 0.4, "8C5CBB", "7B4FA8")
    m.box((0, 0, 3.98), (0.3, 0.3, 0.45), "FFD04A", bevel=0.05)

    for i in range(13):                                  # a glowing price board at the back
        x = (i - 6) * 0.22
        m.box((x, 0.75, 1.75), (0.22, 0.16, 1.1), "171530", bevel=0.015)
        height = (2, 3, 2, 4, 3, 5, 4, 6, 5, 4, 6, 7, 8)[i]
        for level in range(height):
            rising = i == 0 or height >= (2, 3, 2, 4, 3, 5, 4, 6, 5, 4, 6, 7, 8)[i - 1]
            m.box((x, 0.64, 1.3 + level * 0.115), (0.15, 0.08, 0.1),
                  "57E08A" if rising else "FF6B7D", bevel=0.01)
    for seed, (x, z) in enumerate(((-1.1, 0.35), (-0.4, 0.35), (1.1, 0.35))):
        wooden_crate(m, (x, 0.25, z), seed)
    m.export("market_night")


def floor_night():
    """A cobbled square at night with glowing lamps."""
    random.seed(9)
    m = Model()
    cobble = ("4A4E72", "43476A", "52567C", "3D4162")
    colors = {"open": cobble, "market": ("6A5E86", "74688F"), "you": ("2F6F86", "357A91"),
              "sam": ("6B4592", "764F9D")}
    tiles(m, lambda x, y: random.choice(colors[zone(x, y)]))
    # Blender (-x,+y) and (+x,-y) are the far and near corners of the overview.
    for x, y in ((-8.5, 8.5), (-8.5, -0.0), (0.0, 8.5), (-8.5, -8.5), (8.5, 8.5)):
        lamp(m, x, y)
    for x, y in ((-7, 7), (-8, 6), (-6, 8)):
        for level in range(3):
            m.box((x, y, 0.3 + level * 0.3), (0.7, 0.7, 0.3), ("8A5A3C", "9A6744", "8A5A3C")[level], bevel=0.05)
    edge = HALF + 1                                  # smooth stone border
    for i in range(-edge, edge + 1):
        for x, y in ((i, -edge), (i, edge), (-edge, i), (edge, i)):
            m.box((x, y, -0.4), (1, 1, 1.2), "8C8C92", bevel=0.05)
            m.box((x, y, 0.24), (0.84, 0.84, 0.1), random.choice(("C4C4C8", "BCBCC0", "CACACE")), bevel=0.02)
    m.export("floor_night")


# Name models after "--" to rebuild only those.
builders = {"island": island, "market": market, "coin": coin, "crate": crate,
            "coin_voxel": voxel_coin, "crate_voxel": voxel_crate, "market_voxel": voxel_market, "market_night": market_night,
            "floor_board": floor_board, "floor_night": floor_night}
wanted = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else list(builders)
for name in wanted:
    builders[name]()
print("MODELS DONE")
