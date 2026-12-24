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

    def _add(self, bm, color, position):
        bm.transform(Matrix.Translation(Vector(position)))
        temp = bpy.data.meshes.new("temp")
        bm.to_mesh(temp)
        bm.free()
        self.parts.setdefault(color, bmesh.new()).from_mesh(temp)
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
        for index, (color, bm) in enumerate(self.parts.items()):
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


def exchange_island():
    """The studio's island: you and Sam in opposite corners, the market between."""
    random.seed(5)
    m = Model()

    def cube(x, y, z, shades):
        m.box((x, y, z), (1, 1, 1), random.choice(shades), bevel=0.07)

    grass = ("78C454", "6DB84B", "83CD5E", "74BF50")
    yours = ("E3BE7E", "D9B272", "EBC98C")
    sams = ("C9AEE0", "BEA2D8", "D4BCE8")
    paving = ("B9B6C4", "ACA9B8", "C5C2CF")
    dirt = ("9A6A45", "8C5F3E", "A5744D")
    stone = ("8A8580", "7C7772", "96918B")
    for x in range(-5, 6):
        for y in range(-5, 6):
            edge = max(abs(x), abs(y))
            if abs(x) <= 2 and abs(y) <= 1:
                top = paving
            elif x <= 0 and y <= 0:
                top = yours
            elif x >= 0 and y >= 0:
                top = sams
            else:
                top = grass
            cube(x, y, -0.5, top)
            cube(x, y, -1.5, dirt)
            if edge <= 4 and random.random() < 0.9:
                cube(x, y, -2.5, dirt if edge > 2 else stone)
            if edge <= 2 or (edge == 3 and random.random() < 0.4):
                cube(x, y, -3.5, stone)
    m.export("exchange")


def market():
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
    for x, z in ((-1.0, 0.33), (-0.3, 0.33), (-0.65, 0.99), (1.0, 0.33)):   # stock behind
        m.box((x, 0.35, z), (0.62, 0.62, 0.62), "4C8EE0", bevel=0.05)
        m.box((x, 0.35, z), (0.66, 0.2, 0.2), "CFE4FF", bevel=0.015)
        m.box((x, 0.35, z), (0.2, 0.66, 0.2), "CFE4FF", bevel=0.015)
    m.export("market")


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


# Name models after "--" to rebuild only those.
builders = {"island": island, "exchange": exchange_island, "market": market,
            "coin": coin, "crate": crate}
wanted = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else list(builders)
for name in wanted:
    builders[name]()
print("MODELS DONE")
