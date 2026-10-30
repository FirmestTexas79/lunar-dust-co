# Blender: Lenka Blue, PS1 postava ve tajném sklepě. Kvádry potažené jedním atlasem 128x128 (Art/T_Lenka.png z make_lenka_atlas.py).
# Pomocné funkce (tbox, B, export) z make_elon_blender.py. 1 jednotka = 1 m, kouká k +X, Unreal Y = -Blender y.
#   SM_Lenka_Body   boty, nohy, sukně; origin na zemi
#   SM_Lenka_Torso  trup s límcem a ruce; origin v pasu (z 0,94 nad zemí): při dýchání se mírně zvětšuje
#   SM_Lenka_Head   hlava s dlouhými vlasy; origin v krku (z 1,34 nad zemí): kolem něj se otáčí
# Spuštění: blender -b --python make_lenka_blender.py   (LUNAR_OUT = složka pro FBX, výchozí ../Art)
import os
_src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "make_elon_blender.py"), encoding="utf-8").read().split("# ---------- tělo")[0]
exec(compile(_src, "elon_helpers", "exec"))
FACE_UP, FACE_JAW = (0, 0, 40, 51), (0, 51, 40, 64)
SIDE, BACK, HAIR_TOP, HAIRL = (40, 0, 72, 51), (72, 0, 112, 48), (112, 0, 128, 16), (112, 16, 128, 64)
TORSO_F, TORSO_B, SKIRT = (0, 64, 40, 112), (40, 64, 80, 112), (80, 64, 128, 112)
ARM, LEG, SHOE, COLLAR, MOUTH, SKIN = (0, 112, 16, 128), (16, 112, 32, 128), (32, 112, 48, 128), (48, 112, 64, 128), (64, 112, 80, 128), (80, 112, 96, 128)

reset()
for y in (-0.075, 0.075):
    tbox(*B(0.04, y, 0.035, 0.24, 0.09, 0.07), SHOE)                         # boty
    tbox(*B(0.0, y, 0.295, 0.10, 0.10, 0.45), LEG)                           # nohy
tbox(*B(0.0, 0.0, 0.73, 0.24, 0.36, 0.42), SKIRT)                            # sukně (šaty od pasu ke kolenům)
export("SM_Lenka_Body")

reset()
tbox(*B(0.0, 0.0, 0.18, 0.20, 0.30, 0.36), TORSO_F, TORSO_B, TORSO_B, TORSO_B, TORSO_B)   # trup šatů
tbox(*B(0.0, 0.0, 0.41, 0.13, 0.13, 0.10), COLLAR)                           # stojáček
for y in (-0.19, 0.19):
    tbox(*B(0.01, y, 0.03, 0.08, 0.075, 0.62), ARM)                          # ruce visí dolů, na předloktí černé rukavice
export("SM_Lenka_Torso")

reset()
D_, W_, J0, J1, TOP = 0.22, 0.22, 0.04, 0.11, 0.38                           # hloubka, šířka, dno čelisti, hrana čelisti, temeno
tbox((-D_ / 2, -W_ / 2, J1), (D_ / 2, W_ / 2, TOP), FACE_UP, BACK, SIDE, HAIR_TOP, MOUTH)       # lebka s obličejem
tbox((-D_ / 2, -W_ / 2 + 0.005, J0), (D_ / 2, W_ / 2 - 0.005, J1), FACE_JAW, BACK, SKIN, SKIN, SKIN)  # brada
tbox(*B(-0.005, 0.0, TOP + 0.01, 0.24, 0.24, 0.02), HAIR_TOP)               # objem vlasů na temeni
tbox(*B(-0.13, 0.0, 0.02, 0.08, 0.31, 0.68), BACK, BACK, HAIRL, HAIR_TOP, HAIRL)  # dlouhé vlasy vzadu
for y in (-0.145, 0.145):
    tbox(*B(0.02, y, 0.0, 0.15, 0.07, 0.64), HAIRL, HAIRL, HAIRL, HAIR_TOP, HAIRL)   # prameny po stranách obličeje přes ramena
export("SM_Lenka_Head")
