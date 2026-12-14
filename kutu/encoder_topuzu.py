# -*- coding: utf-8 -*-
"""KY-040 encoder icin topuz (knob). Mil: 6mm D-tipi (bir yani duz kesilmis).
Olculer mm. Gerekirse SHAFT_D / FLAT_CUT / GUIDE toleranslarini ayarla."""
import numpy as np
import trimesh
from trimesh.transformations import translation_matrix as T
import os

# ---- OLCULER ----
OUTER_D = 18.0       # topuzun dis capi
HEIGHT = 16.0        # topuzun yuksekligi
SHAFT_D = 6.3        # mil capi + toleransi (gercek mil 6.0mm, 0.3mm bosluk)
SHAFT_DEPTH = 10.0    # milin topuza girecegi derinlik
FLAT_REMOVE = 1.5     # D-kesiginin merkeze olan mesafesi (milin duz tarafi icin)
GRIP_COUNT = 30       # parmak tutuşu icin disi sayisi
GRIP_DEPTH = 0.5
TOP_INDICATOR_W = 2.0  # ust yuzde yon gostergesi (cizgi) genisligi

def cyl(d, h, cx=0, cy=0, cz=0, sections=96):
    m = trimesh.creation.cylinder(radius=d / 2, height=h, sections=sections)
    m.apply_transform(T([cx, cy, cz]))
    return m

def diff(a, *others):
    for o in others:
        a = trimesh.boolean.difference([a, o], engine="manifold")
    return a

def union(*parts):
    return trimesh.boolean.union(list(parts), engine="manifold")

# govde: disi kanallarla (knurl) tutus kolaylastirilmis silindir
body = cyl(OUTER_D, HEIGHT, cz=HEIGHT / 2)

grips = []
groove_r = OUTER_D / 2 - GRIP_DEPTH / 2  # oluk merkezinin yarıçapı (yüzeye yakın, sığ kesim için)
groove_d = 1.4  # oluk genişliği (kucuk = ince knurling)
for i in range(GRIP_COUNT):
    ang = 2 * np.pi * i / GRIP_COUNT
    gx = groove_r * np.cos(ang)
    gy = groove_r * np.sin(ang)
    g = cyl(groove_d, HEIGHT + 2, cx=gx, cy=gy, cz=HEIGHT / 2)
    grips.append(g)
body = diff(body, *grips)

# mil deligi (D-tipi): yuvarlak delik + bir tarafi duz kesilmis (delik icinde kalir)
shaft_hole = cyl(SHAFT_D, SHAFT_DEPTH + 1, cz=SHAFT_DEPTH / 2 - 0.5)
flat_box = trimesh.creation.box(extents=[SHAFT_D, SHAFT_D, SHAFT_DEPTH + 2])
# kutuyu deligin sag kenarina, merkezden FLAT_REMOVE kadar icine tasiyoruz (disari tasmaz)
flat_box.apply_transform(T([SHAFT_D / 2 + (SHAFT_D / 2 - FLAT_REMOVE), 0, SHAFT_DEPTH / 2 - 0.5]))
body = diff(body, shaft_hole)
body = diff(body, flat_box)

# ust yuzde yon cizgisi (kucuk oyuk) - encoderin nereye baktigini gormek icin
indicator = trimesh.creation.box(extents=[TOP_INDICATOR_W, OUTER_D / 2 + 1, 1.2])
indicator.apply_transform(T([0, OUTER_D / 4, HEIGHT - 0.6]))
body = diff(body, indicator)

print("topuz suya dayanikli:", body.is_watertight, "| olculer mm:", np.round(body.extents, 1))

out = os.path.dirname(os.path.abspath(__file__))
path = os.path.join(out, "pentrix_encoder_topuzu.stl")
body.export(path)
print("yazildi:", path)
