"""The three shelves with their gadgets, rendered in Blender 5.x (Cycles).

    blender -b -P tools/render_shelf.py -- [--shelf 0] [--draft]

Writes tools/chassis/shelf_<n>.png and shelf_<n>.json (where every gadget is, in screen pixels). Needs the gear kit in the
handbook (../GreasyCratez-Handbook/shared/gear3d). The normal build never runs Blender: the pictures are checked in.
"""
import json
import math
import sys
from pathlib import Path

import bpy
from mathutils import Matrix, Vector

TOOLS = Path(__file__).resolve().parent
sys.path[:0] = [str(TOOLS), str(TOOLS.parents[1] / "GreasyCratez-Handbook/shared/gear3d")]
import kit as K  # noqa: E402
import panel_geom as G  # noqa: E402
import shelf_models as M  # noqa: E402

ARGS = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
DRAFT = "--draft" in ARGS
WANT = [int(b) for a, b in zip(ARGS, ARGS[1:]) if a == "--shelf"] or [0, 1, 2]
x0, y0, x1, y1 = G.SHELF
W, H = x1 - x0, y1 - y0
U = 44.0                          # pixels per unit
ROW, EDGE = G.SHELF_ROW / U, G.SHELF_EDGE / U
SLOT = G.SLOT_W / U
DEEP = 3.4
PITCH = math.radians(7)


def fit(objs, w, h, big=1.0):
    """scale a model to its place, stand it on the shelf"""
    bpy.context.view_layer.update()
    dg = bpy.context.evaluated_depsgraph_get()
    pts = [o.matrix_world @ Vector(c) for o in objs if o.type in ("MESH", "CURVE", "FONT") and not o.hide_render for c in o.evaluated_get(dg).bound_box]
    lo = [min(p[i] for p in pts) for i in range(3)]
    hi = [max(p[i] for p in pts) for i in range(3)]
    s = big * min(w / (hi[0] - lo[0]), h / (hi[2] - lo[2]), 2.9 / (hi[1] - lo[1]))
    return Matrix.Scale(s, 4) @ Matrix.Translation((-(lo[0] + hi[0]) / 2, -(lo[1] + hi[1]) / 2, -lo[2])), s * (hi[0] - lo[0]), s * (hi[2] - lo[2])


def shelf(n):
    K.reset()
    s = bpy.context.scene
    K.CLOTH = .6
    wood, back = K.wood("walnut", "x", rough=.42, size=17.0), K.wood("walnut", "x", rough=.6, size=17.0, tint=(214, 190, 164))
    wide = W / U / 2
    for r in range(2):
        z = (1 - r) * ROW
        K.box(-wide - 2, 0, z - EDGE, wide + 2, DEEP, z, wood, .05, 4, "Board")
    K.box(-wide - 2, DEEP, -2, wide + 2, DEEP + .3, 3 * ROW, back, 0, name="Back")
    K.box(-wide - 2, .15, 2 * ROW - EDGE, wide + 2, DEEP, 2 * ROW + .6, wood, .04, name="Top")
    where = []
    for k in range(16):
        r, c = k // 8, k % 8
        with K.made() as q:
            M.BUILD[n * 16 + k]()
        yaw = [-9, 7, -6, 10, -8, 6, -10, 8][(c + 3 * r) % 8]
        K.place(q.objs, Matrix.Rotation(math.radians(yaw), 4, "Z"))
        m, w, h = fit(q.objs, SLOT * .86, (ROW - EDGE) * .85)
        x, z = -wide + (G.SHELF_PAD + G.SLOT_W * (c + .5)) / U, (1 - r) * ROW
        K.place(q.objs, Matrix.Translation((x, 1.75, z)) @ m)
        for o in q.objs:
            if o.type == "LIGHT":
                o.data.energy *= .1
        where.append([round(w * U), round(h * U)])
        print("made", M.BUILD[n * 16 + k].__name__, where[-1], flush=True)
    K.world(.55)
    K.gpu(s, 48 if DRAFT else 220)
    K.lamp("Key", (-9, -16, ROW * 2 + 9), (0, 1.5, ROW), 2600, (1.0, .93, .82), 12, 7)
    K.lamp("Fill", (14, -18, ROW + 3), (0, 1.5, ROW), 1100, (.90, .95, 1.0), 12, 8)
    for r in range(2):                                                   # a warm strip under each board, as in a shop window
        K.lamp("Strip", (0, .5, (2 - r) * ROW - EDGE - .08), (0, 2.6, (1 - r) * ROW), 420, (1.0, .84, .60), 2 * wide, .15)
    cam = K.link(bpy.data.objects.new("Camera", bpy.data.cameras.new("Camera")))
    cam.data.type, cam.data.ortho_scale, cam.data.clip_end = "ORTHO", W / U, 300
    mid = 2 * ROW - EDGE - H / U / 2
    cam.location = (0, -60 * math.cos(PITCH), mid + 60 * math.sin(PITCH))
    cam.rotation_euler = (math.pi / 2 - PITCH, 0, 0)
    s.camera = cam
    s.render.resolution_x, s.render.resolution_y, s.render.resolution_percentage = W, H, 100 if DRAFT else 200
    s.view_settings.view_transform, s.view_settings.look, s.view_settings.exposure = "AgX", "AgX - Medium High Contrast", .35
    s.render.image_settings.file_format, s.render.image_settings.color_mode, s.render.image_settings.quality = "PNG" if DRAFT else "JPEG", "RGB", 94
    s.render.filepath = str(TOOLS / "chassis" / (("draft_shelf_%d.png" if DRAFT else "shelf_%d.jpg") % n))
    bpy.ops.render.render(write_still=True)


for n in WANT:
    shelf(n)
