"""Pentrix kutu icin KY-040 (EC11, 6 mm D-mil) encoder kolu. Birim: mm.
Kutuya sigma: encoder deligi y=5'te; ekran penceresinin alt kenari y=23 (18 mm yukarida),
IR delikleri x=+-24 (kenarlari 20.75 mm'de). Kol yaricapi 15 -> ikisine de en az 3 mm bosluk.
Mil kisa olabilir: kol alcak (9 mm) ve mil deligi ustten acik (uzun mil olursa disari cikar, kol yine dibe oturur).
Ters basilir (ust yuz tablada) -> destek gerekmez."""
import os
import numpy as np
import trimesh

D_KNOB = 20.0      # kol capi (v2: ekran plakanin DISINDA, encoder'in ~11.5 mm altinda kart kenari -> 30 mm ekrani kapatiyordu)
H = 12.0           # kol yuksekligi (kullanicinin begendigi makerworld 889946 kolu 13 mm -> 1 mm kisa)
TOP_WALL = 1.5     # ust kapali: mil deligi tavani
SHAFT_D = 6.25     # mil deligi (6 mm mil + bosluk)
FLAT = 4.65        # D duz kisim: delik merkezinden duza kadar = FLAT - SHAFT_D/2 ... (6 mm milde duz-karsi kenar 4.5)
D_LEN = 7.0        # ustten D seklindeki kisim (milin duz kesigi genelde ustte)
RECESS_D = 12.0    # altta burc/somun icin oyuk (M7 burc)
RECESS_H = 2.0
RIBS = 18          # tutus girintileri
RIB_D = 1.4

def cyl(d, h, z0, sections=96):
    m = trimesh.creation.cylinder(radius=d / 2, height=h, sections=sections)
    m.apply_translation([0, 0, z0 + h / 2])
    return m

# govde (z=0 alt yuz = plakaya bakan yuz, z=H ust yuz)
body = cyl(D_KNOB, H, 0)
cuts = []
# kenar girintileri
for i in range(RIBS):
    a = 2 * np.pi * i / RIBS
    c = cyl(RIB_D * 2, H + 2, -1, sections=24)
    c.apply_translation([np.cos(a) * (D_KNOB / 2 + 0.3), np.sin(a) * (D_KNOB / 2 + 0.3), 0])
    cuts.append(c)
# alt oyuk (burc/somun)
cuts.append(cyl(RECESS_D, RECESS_H + 0.01, -0.01))
# yuvarlak mil deligi (tam boy, ustten acik)
round_part = cyl(SHAFT_D, H - TOP_WALL + 1, -1)   # kor delik, ustu kapali
# D bolgesi: ustteki D_LEN mm'de duz kenar ekle (yuvarlak deligin bir yanini doldur)
flat_off = FLAT - SHAFT_D / 2          # merkezden duz yuzeye uzaklik
fill = trimesh.creation.box(extents=[SHAFT_D, SHAFT_D, D_LEN])
fill.apply_translation([flat_off + SHAFT_D / 2, 0, H - TOP_WALL - D_LEN / 2])
hole = trimesh.boolean.difference([round_part, fill], engine="manifold")
cuts.append(hole)
# ust yuzde yon cizgisi (duz kenarin tersi yonde degil, ayni yonde: duz kenar = isaret)
mark = trimesh.creation.box(extents=[D_KNOB / 2 - 5.0, 1.2, 0.8])
mark.apply_translation([4.5 + (D_KNOB / 2 - 5.0) / 2, 0, H - 0.4 + 0.01])
cuts.append(mark)

knob = trimesh.boolean.difference([body] + cuts, engine="manifold")
print("watertight:", knob.is_watertight, "| olcu:", np.round(knob.extents, 2), "| ~gram:", round(knob.volume / 1000 * 1.24, 1))

# ters cevir (ust yuz tablaya)
pm = knob.copy()
pm.apply_transform(trimesh.transformations.rotation_matrix(np.pi, [1, 0, 0]))
pm.apply_translation(-pm.bounds[0])
out = os.path.dirname(os.path.abspath(__file__))
pm.export(os.path.join(out, "pentrix_encoder_kol.stl"))

# kutuya sigma kontrolu (kutu_olustur.py degerleri)
r = D_KNOB / 2
print("ekran penceresine bosluk mm:", round((45 - 44 / 2) - 5 - r, 2))
print("IR deliklerine bosluk mm:", round(min(24 - 5.5 / 2, 24 - 6.5 / 2) - r, 2))
