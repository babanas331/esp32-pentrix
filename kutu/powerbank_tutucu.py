"""Pentrix kutu icin powerbank tutucu (v2: cep yok, aralikli 3 durdurucu). Birim: mm.
Kutu eksenleri (kutu STL'iyle ayni): x = genislik, y = yukseklik (y=-80 delikli ust yuz), z = derinlik (z=0 arka duvar disi).
Tutucu kutunun ARKASINA asilir: ust-arka kenara kanca, SD deligine kucuk dil, altta raf + 3 durdurucu.
Degerleri asagidan degistirip tekrar calistirabilirsin."""
import os
import numpy as np
import trimesh

# ---- POWERBANK (varsayilan: 10000 mAh ince tip ~68 x 135 x 15) ----
BANK_T = 16.5        # raf derinligi: ilk baskida 11 mm'ydi, powerbank sigmadi -> kullanici "1.5 kati disari" dedi (11 x 1.5)
STOP_H = 8.0         # durdurucu yuksekligi (raftan yukari)
STOP_X = [(-29.0, -21.0), (-4.0, 4.0), (21.0, 29.0)]   # durdurucularin duz ust kismi (sol, orta, sag)

# ---- TUTUCU ----
HX = 41.0            # plaka yarim genislik (yan durdurucular arasi ic genislik = 2*(HX-SIDE) = 77 mm; 72 mm'lik ilk baski olmadi, powerbank daha genis)
POST_L = 10.0        # yan durdurucu uzunlugu (arka plakadan one dogru)
POST_H = 12.0        # yan durdurucu yuksekligi (raftan yukari)
SIDE = 2.5           # durdurucu kalinligi
SPINE = 3.0          # arka plaka kalinligi
GAP = 0.6            # kutu arka duvari ile plaka arasi bosluk (bant payi)
SHELF = 3.0          # raf kalinligi
TOP_T = 2.6          # ust kanca plakasi kalinligi
TOP_CLR = 0.4        # kanca plakasi ile kutu ustu arasi bosluk
LIP_Z = 3.5          # kanca kutu ustune kac mm biner (USB deligi z=4.5'te basliyor)
Y_BOT = 66.0         # rafin alt yuzu (kutu alt ucu y=80)

# kafes (hafifletme): elmas bosluklar
A = 15.0             # elmasin yari kosegeni
ROWS = [(-55.0, (-20.0, 20.0)), (-33.0, (0.0,)), (-11.0, (-20.0, 20.0)), (11.0, (0.0,)), (33.0, (-20.0, 20.0))]

# ---- KUTUDAKI SD DELIGI (kutu_olustur.py: SD) ----
SD_X, SD_Z, SD_W, SD_H = -20.0, 26.0, 14.0, 4.0
TAB_CLR = 0.25       # dil ile delik arasi bosluk (her yan)
WALL = 2.5           # kutu duvari
TAB_LEN = WALL + 0.9


def box(x0, x1, y0, y1, z0, z1):
    m = trimesh.creation.box(extents=[x1 - x0, y1 - y0, z1 - z0])
    m.apply_translation([(x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2])
    return m


Z_BACK = -(GAP + SPINE)
Z_FRONT_IN = Z_BACK - BANK_T
Z_FRONT_OUT = Z_FRONT_IN - SIDE
Y_TOP = -80.0 - TOP_CLR - TOP_T
Y_PLATE_BOT = -80.0 - TOP_CLR
Y_SHELF_TOP = Y_BOT - SHELF

# arka plaka (kafesli)
plate = box(-HX, HX, Y_TOP, Y_BOT, Z_BACK, -GAP)
cuts = []
for yc, xs in ROWS:
    for xc in xs:
        pts = []
        for z in (Z_BACK - 1, -GAP + 1):
            pts += [[xc - A, yc, z], [xc + A, yc, z], [xc, yc - A, z], [xc, yc + A, z]]
        cuts.append(trimesh.convex.convex_hull(np.array(pts)))
plate = trimesh.boolean.difference([plate] + cuts, engine="manifold")

parts = [plate]
parts.append(box(-HX, HX, Y_TOP, Y_PLATE_BOT, Z_BACK, LIP_Z))               # ust kanca
parts.append(box(-5.5, 2.5, Y_TOP, Y_PLATE_BOT, LIP_Z - 0.1, 14.3))         # ileri kol (USB'nin yaninda)
parts.append(box(-HX, 2.5, Y_TOP, Y_PLATE_BOT, 14.0, 28.5))                 # yan kol (USB'nin ustunden gecmez)
parts.append(box(-HX, HX, Y_SHELF_TOP, Y_BOT, Z_FRONT_OUT, -GAP))           # raf
# TABAN BAGLANTISI: yan kol kulesi havada kaliyordu (v3 baskisi burada kopti). Tablada yatan 7 mm'lik bant kuleyi kancaya baglar (USB kablosu x>-31.5'te, bant x<-34)
parts.append(box(-HX, -34.0, Y_TOP, Y_PLATE_BOT, LIP_Z - 0.1, 28.5))

# 3 durdurucu: alt-sol kenari 45 derece egimli (destek gerekmesin)
for x0, x1 in STOP_X:
    pts = []
    for z in (Z_FRONT_OUT, Z_FRONT_IN):
        pts += [[x0 - STOP_H - 0.5, Y_SHELF_TOP + 0.5, z], [x1, Y_SHELF_TOP + 0.5, z],
                [x0, Y_SHELF_TOP - STOP_H, z], [x1, Y_SHELF_TOP - STOP_H, z]]
    parts.append(trimesh.convex.convex_hull(np.array(pts)))

# SOL TAM YAN DUVAR: basim sirasinda yan yatar; bu duvar tabla ile temas alanini buyutur (onceki baski 3 mm'lik kenar uzerinde durup devrildi)
LEFT_WALL = True
if LEFT_WALL:
    parts.append(box(-HX, -HX + SIDE, Y_TOP, Y_BOT, Z_FRONT_OUT, -GAP))

# 2 yan durdurucu (sag-sol kaymasin): rafin iki ucunda, arka plakaya bitisik kisa duvarlar
parts.append(box(-HX, -HX + SIDE, Y_SHELF_TOP - POST_H, Y_BOT, Z_BACK - POST_L, -GAP))
parts.append(box(HX - SIDE, HX, Y_SHELF_TOP - POST_H, Y_BOT, Z_BACK - POST_L, -GAP))

# SD dili (ucu hafif konik)
tx0, tx1 = SD_X - SD_W / 2 + TAB_CLR, SD_X + SD_W / 2 - TAB_CLR
tz0, tz1 = SD_Z - SD_H / 2 + TAB_CLR, SD_Z + SD_H / 2 - TAB_CLR
y_base, y_mid, y_tip = Y_PLATE_BOT - 0.6, -80.0 + WALL, -80.0 + TAB_LEN
c = 0.4
pts = []
for y, k in ((y_base, 0.0), (y_mid, 0.0), (y_tip, c)):
    for x in (tx0 + k, tx1 - k):
        for z in (tz0 + k, tz1 - k):
            pts.append([x, y, z])
parts.append(trimesh.convex.convex_hull(np.array(pts)))

holder = trimesh.boolean.union(parts, engine="manifold")
print("tutucu watertight:", holder.is_watertight, "| olculer mm:", np.round(holder.extents, 1),
      "| hacim cm3:", round(holder.volume / 1000, 1), "| ~gram (PLA tam dolu):", round(holder.volume / 1000 * 1.24))

out = os.path.dirname(os.path.abspath(__file__))

# kutu ile carpisma kontrolu (kutu STL'i ayni eksenlerde)
body_path = os.path.join(out, "pentrix_kutu_govde.stl")
if os.path.exists(body_path):
    body = trimesh.load(body_path)
    inter = trimesh.boolean.intersection([holder, body], engine="manifold")
    print("kutu ile ortusen hacim mm3:", round(inter.volume, 3))

# basim yonu: yan yatar (x ekseni yukari) -> destek gerekmez
pm = holder.copy()
R = np.array([[0, 1, 0, 0], [0, 0, 1, 0], [1, 0, 0, 0], [0, 0, 0, 1]], float)  # (x,y,z)->(y,z,x), yansima yok
pm.apply_transform(R)
pm.apply_translation(-pm.bounds[0])
pm.export(os.path.join(out, "pentrix_powerbank_tutucu.stl"))
holder.export(os.path.join(out, "pentrix_powerbank_tutucu_kullanim_yonu.stl"))
print("basim yonu olculeri (X,Y,Z mm):", np.round(pm.extents, 1))

# tabla ile temas alani (Z=0'daki alt yuzler)
_n = pm.face_normals
_c = pm.triangles_center
print("tabla temas alani mm2:", round(pm.area_faces[(_n[:, 2] < -0.99) & (_c[:, 2] < 0.05)].sum(), 1))

# destek analizi: 45 dereceden dik asagi bakan yuzler (z>0.3)
n = pm.face_normals
cen = pm.triangles_center
area = pm.area_faces
bad = (n[:, 2] < -0.72) & (cen[:, 2] > 0.3)
print("asagi bakan (>44 derece) yuz alani mm2:", round(area[bad].sum(), 1))
if bad.any():
    from scipy.sparse.csgraph import connected_components
    from scipy.sparse import coo_matrix
    idx = np.where(bad)[0]
    adj = pm.face_adjacency
    mask = bad[adj[:, 0]] & bad[adj[:, 1]]
    pos = {f: i for i, f in enumerate(idx)}
    r = [pos[a] for a, b in adj[mask]]
    cc = [pos[b] for a, b in adj[mask]]
    g = coo_matrix((np.ones(len(r)), (r, cc)), shape=(len(idx), len(idx)))
    k, lab = connected_components(g, directed=False)
    for i in range(k):
        f = idx[lab == i]
        if area[f].sum() < 2:
            continue
        b = pm.triangles[f].reshape(-1, 3)
        print("  bolge: alan", round(area[f].sum(), 1), "mm2 | X", np.round(b[:, 0].min(), 1), np.round(b[:, 0].max(), 1),
              "Y", np.round(b[:, 1].min(), 1), np.round(b[:, 1].max(), 1), "Z", np.round(b[:, 2].min(), 1))
