"""Pentrix kutu: ekran cercevesi (PROTOTIP). Birim: mm.
Ekran on plakanin DISINA bantla yapistirilmisti; bu cerceve ekranin ustune oturur,
alt koselerdeki 2 vidayla (mevcut vida delikleri) sikilir, ustte encoder burcu icin delik var.
Olculer FOTOGRAFTAN tahmin (kumpasla olculmedi) -> once bunu bas, dene, sonra duzelt.
Eksenler: u = yatay (0 = plaka ortasi), v = plakanin ALT kenarindan (ekran tarafi) yukari mesafe, w = kalinlik (0 = plakaya degen yuz)."""
import os
import numpy as np
import trimesh

W = 70.0                # plaka genisligi
V_TOP = 62.4            # cerceve ust kenari: kullanici ust cubugun dis yarisini kesti (beyaza boyadi)
ENC_HOLE = False
PCB_T = 1.6             # kart kalinligi
GLASS_T = 2.65          # LCD cam paneli kalinligi (ureticilerin cizimi: 35.8x52.1x2.65; 1.95 diyen de var -> buyugu alindi)
SKIN = 1.2              # on yuz: camin kenarini bastirir
T = PCB_T + GLASS_T + 0.2 + SKIN    # toplam ~5.65

# ekran karti (2.0" ST7789, kart ~38.5 x 63)
PCB_W, PCB_V0, PCB_V1 = 37.1, -1.0, 64.5     # kullanici: ekran plakanin alt ucuna (encoder'dan en uzak) dayali; cep alttan acik      # cep: yatay genislik, alt/ust kenar (v)
POCKET = PCB_T + 0.2                          # kart cebi derinligi
# cam (beyaz kenar dahil) penceresi
# kullanicinin modulu: GMT020-02 (robo90). Urun fotosu oranlarina gore cam paneli ~35.8 x 52.1 x 2.65 (flex kivrimi alt uctta)
GL_W, GL_V0, GL_V1 = 36.6, 3.9, 58.0          # cam paneli cebi (+0.8 bosluk)
WIN_W, WIN_V0, WIN_V1 = 33.0, 9.7, 55.7       # gorunen pencere: aktif alan 30.6 x 40.8 + pay, beyaz kenarli bolgeye ortali (fotodan)
# kartin ustundeki pin/lehim seridi icin ekstra oyuk
HDR_W, HDR_V0, HDR_V1, HDR_D = 30.0, 57.5, 64.5, 2.6

# vidalar (kutu_olustur.py: PX = 29, PY: kenardan 6 mm)
SCREW_U, SCREW_V = 29.0, 6.0
SCREW_CLEAR, HEAD_D = 3.6, 7.0
UNDER_HEAD = 1.8       # vida basinin altinda kalan et -> vida bu kadar uzun olmali

# encoder (kutu_olustur.py: ekran merkezinden 40 mm yukarida; fotoyla ~v 72-75)
ENC_V, ENC_D = 75.0, 9.0     # kutu tasarimi: plaka y=5 -> v=75     # burc M7 + beyaz sargi icin bol delik


def box(u0, u1, v0, v1, w0, w1):
    m = trimesh.creation.box(extents=[u1 - u0, v1 - v0, w1 - w0])
    m.apply_translation([(u0 + u1) / 2, (v0 + v1) / 2, (w0 + w1) / 2])
    return m


def cyl(d, u, v, w0, w1):
    m = trimesh.creation.cylinder(radius=d / 2, height=w1 - w0, sections=64)
    m.apply_translation([u, v, (w0 + w1) / 2])
    return m


# v3 (kullanici): cam tutulmasin, sadece kartin ALT ve UST uclari bastirilsin; yanlar bos kalsin.
# Iki cubuk (alt + ust) + onlari birlestiren iki ince ray. Raylar on yuz seviyesinde (baskida tablaya yatar), plakaya degmez.
BAR_T = PCB_T + 0.2 + 1.4          # cubuk kalinligi 3.2 (kart cebi 1.8 + 1.4 et)
RAIL_U0, RAIL_U1 = PCB_W / 2, 26.0   # v4: raylar karta kadar dolu ve plakaya oturur (fotoda yan bosluk + havada ray vardi)
RAIL_T = None
BOT_V1 = 11.0                      # alt cubugun ust kenari (vidalar v=6)
TOP_V0 = GL_V1                     # ust cubuk camin bittigi yerden baslar
T = BAR_T
parts = [box(-W / 2, W / 2, 0, BOT_V1, 0, T),                 # alt cubuk (tam genislik, vidali)
         box(-RAIL_U1, RAIL_U1, TOP_V0, V_TOP, 0, T)]          # ust cubuk
for s in (-1, 1):
    parts.append(box(min(s * RAIL_U0, s * RAIL_U1), max(s * RAIL_U0, s * RAIL_U1), 0, V_TOP, 0, T))   # yan raylar (tam kalinlik)
body = trimesh.boolean.union(parts, engine="manifold")
# v5 (kullanici): tek seviye -> her yer kartin ustundeki alcak kisim kadar (1.7 mm). Plaka tarafindan PCB_T-0.1 kadar kesilir;
# cerceve kartin uzerine oturur, sadece vida altinda pul (ara parca) kalir ki vida sikinca egilmesin.
FLAT_W0 = PCB_T - 0.1
cutter = box(-W, W, -5, V_TOP + 5, -1, FLAT_W0)
spacers = [cyl(8.0, s * SCREW_U, SCREW_V, 0, FLAT_W0 + 0.01) for s in (-1, 1)]
body = trimesh.boolean.difference([body, cutter], engine="manifold")
body = trimesh.boolean.union([body] + spacers, engine="manifold")
cuts = [
    box(-PCB_W / 2, PCB_W / 2, PCB_V0, PCB_V1, -1, PCB_T - 0.1),       # kart cebi: 0.1 mm sikistirir (bosluk olursa kart oynar)
    box(-GL_W / 2, GL_W / 2, GL_V0, GL_V1, -1, T + 1),                 # cam bolgesi tamamen acik
    box(-HDR_W / 2, HDR_W / 2, HDR_V0, HDR_V1, -1, T + 1),             # pin seridi: tamamen acik (pin boyu ne olursa olsun)
]
for s in (-1, 1):
    cuts.append(cyl(SCREW_CLEAR, s * SCREW_U, SCREW_V, -1, T + 1))
    cuts.append(cyl(HEAD_D, s * SCREW_U, SCREW_V, UNDER_HEAD, T + 1))   # vida basi yuvasi
# kablo yolu yok: kablolar plakanin icinden gidiyor
frame = trimesh.boolean.difference([body] + cuts, engine="manifold")
print("watertight:", frame.is_watertight, "| olcu:", np.round(frame.extents, 1),
      "| ~gram (tam dolu):", round(frame.volume / 1000 * 1.24, 1))

# basim: on yuz (w=T) tablada -> cepler yukari bakar, destek yok
pm = frame.copy()
pm.apply_transform(trimesh.transformations.rotation_matrix(np.pi, [0, 1, 0]))
pm.apply_translation(-pm.bounds[0])
out = os.path.dirname(os.path.abspath(__file__))
pm.export(os.path.join(out, "pentrix_ekran_cerceve.stl"))
print("alt cubugun karta bastigi boy mm:", round(GL_V0 - max(PCB_V0, 0), 1), "| ust cubugun karta bastigi boy mm:", round(PCB_V1 - TOP_V0, 1))
