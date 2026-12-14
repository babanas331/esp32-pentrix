"""Pentrix kutu (deneme): govde + on plaka. Birim: mm.
Eksenler: x = genislik, y = yukseklik, z = derinlik (z=0 arka duvar disi, z=D on acik yuz).
Degerleri asagidan degistirip tekrar calistirabilirsin."""
import numpy as np
import trimesh
from trimesh.transformations import translation_matrix as T

# ---- OLCULER (mm) ----
W, H, D = 70.0, 160.0, 60.0   # dis olculer: genislik, yukseklik, derinlik
WALL = 2.5                     # duvar kalinligi
PLATE = 3.0                    # on plaka kalinligi
TOL = 0.4                      # genel tolerans

# vida direkleri (kose)
POST = 7.0
POST_H = 10.0
SCREW_PILOT = 2.6              # govdede kilavuz delik (M3 icin kendinden vidalama)
SCREW_CLEAR = 3.4              # plakada gecis deligi
PX, PY = W / 2 - 6.0, H / 2 - 6.0

# ekran (2.0" ST7789 240x320): kart ~35.5 x 52.5, cam ~30.6 x 40.8
DISP_PCB = (39.0, 64.0)   # fotoyla olculdu: kart ~38.5 x 63, pinler ust kisa kenarda
DISP_WIN = (33.0, 44.0)
DISP_CY = 45.0
POCKET_DEPTH = 1.8

# on plaka delikleri
ENC_D, ENC_Y = 8.0, 5.0                # KY-040 mil deligi
IR_TX_D, IR_TX_X = 5.5, 24.0           # IR verici LED
IR_RX_D, IR_RX_X = 6.5, -24.0          # IR alici (VS1838B)

# alt duvar delikleri (x, z-konumu = arka duvardan uzaklik)
# ESP32 tabanda (arka duvar ustunde) yatar, sol duvara dayali: USB-C'ler taban hizasinda
USB = dict(w=24.0, h=7.0, x=-19.5, z=8.0)             # ESP32 iki USB-C yan yana (tek yuva)
CHG = dict(w=12.0, h=7.0, x=22.0, z=8.0)              # TP4056 sarj USB (tabanda yatar)
SD = dict(w=14.0, h=4.0, x=-20.0, z=26.0)             # micro SD yuvasi
ANT_NRF = dict(d=8.0, x=14.0, z=24.0)                 # NRF24 SMA anten
ANT_CC = dict(d=8.0, x=26.0, z=24.0)                  # CC1101 SMA anten
# sag duvar: acma-kapama anahtari
SWITCH = dict(w=10.0, h=5.0, y=-60.0, z=D - 18.0)


def box(sx, sy, sz, cx, cy, cz):
    m = trimesh.creation.box(extents=[sx, sy, sz])
    m.apply_transform(T([cx, cy, cz]))
    return m


def cyl_z(d, length, cx, cy, cz):
    m = trimesh.creation.cylinder(radius=d / 2, height=length, sections=48)
    m.apply_transform(T([cx, cy, cz]))
    return m


def cyl_y(d, length, cx, cy, cz):
    m = trimesh.creation.cylinder(radius=d / 2, height=length, sections=48)
    m.apply_transform(trimesh.transformations.rotation_matrix(np.pi / 2, [1, 0, 0]))
    m.apply_transform(T([cx, cy, cz]))
    return m


def diff(a, *others):
    for o in others:
        a = trimesh.boolean.difference([a, o], engine="manifold")
    return a


def union(*parts):
    return trimesh.boolean.union(list(parts), engine="manifold")


# ================= GOVDE =================
body = box(W, H, D, 0, 0, D / 2)
inner = box(W - 2 * WALL, H - 2 * WALL, D, 0, 0, WALL + D / 2)  # on yuz acik
body = diff(body, inner)

def post_hull(sx, sy):
    """Vida diregi: ustte kare, asagi dogru 45 derece koseye iner (destek gerekmez)."""
    cx, cy = sx * PX, sy * PY
    pts = []
    for dx in (-POST / 2, POST / 2):
        for dy in (-POST / 2, POST / 2):
            for z in (D - POST_H, D):
                pts.append([cx + dx, cy + dy, z])
    pts.append([sx * (W / 2 - WALL), sy * (H / 2 - WALL), D - POST_H - 10.0])
    return trimesh.convex.convex_hull(np.array(pts))


posts = []
holes = []
for sx in (-1, 1):
    for sy in (-1, 1):
        posts.append(post_hull(sx, sy))
        holes.append(cyl_z(SCREW_PILOT, POST_H + 2, sx * PX, sy * PY, D - POST_H / 2 + 1))
body = union(body, *posts)
body = diff(body, *holes)

# alt duvar (y = -H/2) delikleri
by = -H / 2 + WALL / 2
cuts = [
    box(USB["w"], WALL + 2, USB["h"], USB["x"], by, USB["z"]),
    box(CHG["w"], WALL + 2, CHG["h"], CHG["x"], by, CHG["z"]),
    box(SD["w"], WALL + 2, SD["h"], SD["x"], by, SD["z"]),
    cyl_y(ANT_NRF["d"], WALL + 2, ANT_NRF["x"], by, ANT_NRF["z"]),
    cyl_y(ANT_CC["d"], WALL + 2, ANT_CC["x"], by, ANT_CC["z"]),
    # sag duvar anahtar deligi
    box(WALL + 2, SWITCH["h"], SWITCH["w"], W / 2 - WALL / 2, SWITCH["y"], SWITCH["z"]),
]
body = diff(body, *cuts)

# ================= ON PLAKA =================
# z=0 yuz = dis (on) yuz, z=PLATE yuz = ic yuz
plate = box(W, H, PLATE, 0, 0, PLATE / 2)
plate_cuts = []
for sx in (-1, 1):
    for sy in (-1, 1):
        plate_cuts.append(cyl_z(SCREW_CLEAR, PLATE + 2, sx * PX, sy * PY, PLATE / 2))
# ekran penceresi (tam gecis)
plate_cuts.append(box(DISP_WIN[0], DISP_WIN[1], PLATE + 2, 0, DISP_CY, PLATE / 2))
# ekran karti cebi (ic yuzden)
plate_cuts.append(box(DISP_PCB[0], DISP_PCB[1], POCKET_DEPTH + 0.5, 0, DISP_CY, PLATE - POCKET_DEPTH / 2 + 0.25))
# kablo gecis yuvasi: cebin alt seridi (pin tarafi) tam gecis acik, yanlarda destek rayi kalir
SLOT_W = 26.0
slot_y0 = DISP_CY - DISP_PCB[1] / 2 - 1.0
slot_y1 = DISP_CY - DISP_WIN[1] / 2 + 1.0
plate_cuts.append(box(SLOT_W, slot_y1 - slot_y0, PLATE + 2, 0, (slot_y0 + slot_y1) / 2, PLATE / 2))
# encoder, IR delikleri
plate_cuts.append(cyl_z(ENC_D, PLATE + 2, 0, ENC_Y, PLATE / 2))
plate_cuts.append(cyl_z(IR_TX_D, PLATE + 2, IR_TX_X, ENC_Y, PLATE / 2))
plate_cuts.append(cyl_z(IR_RX_D, PLATE + 2, IR_RX_X, ENC_Y, PLATE / 2))
plate = diff(plate, *plate_cuts)

# kontrol
for name, m in (("govde", body), ("on_plaka", plate)):
    print(name, "suya dayanikli (watertight):", m.is_watertight, "| olculer mm:", np.round(m.extents, 1),
          "| hacim cm3:", round(m.volume / 1000, 1))

import os
out = os.path.dirname(os.path.abspath(__file__))
body.export(os.path.join(out, "pentrix_kutu_govde.stl"))
plate.export(os.path.join(out, "pentrix_kutu_on_plaka.stl"))
print("STL dosyalari yazildi:", out)
