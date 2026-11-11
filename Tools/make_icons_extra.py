# Ikony přidané po make_ui_icons.py (stejný styl a pomocné funkce): veh_harvester (sběrač TS-9), ach_mycel (skrytý konec Rozpuštěn).
# Spuštění: python Tools/make_icons_extra.py
import os
_src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "make_ui_icons.py"), encoding="utf-8").read().split("# ---------------- nástroje")[0]
exec(compile(_src, "icons_helpers", "exec"))


def harvester(d):
    rrect(d, (6, 78, 104, 112), 14, DARK)                 # pás
    for x in (22, 40, 58, 76, 92): ell(d, (x - 8, 87, x + 8, 103), STEEL, False)
    rrect(d, (10, 66, 100, 80), 4, ORANGE)                # blatník
    rrect(d, (14, 26, 56, 68), 5, WHITE)                  # zásobník
    rrect(d, (14, 38, 56, 43), 0, ORANGE, False)
    rrect(d, (14, 52, 56, 57), 0, ORANGE, False)
    rrect(d, (54, 32, 92, 68), 5, WHITE)                  # kabina
    rrect(d, (70, 38, 88, 54), 3, CYAN, False)
    rrect(d, (52, 26, 94, 33), 3, ORANGE)                 # střecha
    rrect(d, (60, 18, 68, 26), 2, ORANGE)                 # maják
    rrect(d, (96, 70, 124, 100), 5, ORANGE)               # kryt válce
    for y in (74, 82, 90): line(d, [(100, y + 6), (106, y)], DARK, 3)
    line(d, [(100, 70), (84, 50), (60, 28)], STEEL, 5)    # sací potrubí


def mycel(d):
    rrect(d, (8, 8, 120, 120), 16, (16, 30, 22))          # tmavě zelené pozadí
    for i, (cx, cy, r) in enumerate(((40, 70, 22), (86, 60, 28), (64, 92, 16))):
        rrect(d, (cx - r * 0.35, cy, cx + r * 0.35, cy + r * 1.3), 6, (230, 225, 205))      # třeň
        ell(d, (cx - r, cy - r * 0.8, cx + r, cy + r * 0.5), (70, 190, 90))                 # klobouk
        for k in range(3): ell(d, (cx - r * 0.6 + k * r * 0.45, cy - r * 0.45, cx - r * 0.6 + k * r * 0.45 + 6, cy - r * 0.45 + 6), (190, 255, 200), False)
    for k in range(9):                                     # vlákna podhoubí
        x = 14 + k * 12
        line(d, [(x, 120), (x + 6, 108), (x - 2, 98)], (120, 220, 140), 2)


def tapes(d):
    rrect(d, (8, 8, 120, 120), 16, (14, 22, 40))           # tmavě modré pozadí
    for i in range(3):                                        # tři kazety vějířem
        o = i * 14
        rrect(d, (14 + o, 34 + o, 98 + o, 88 + o), 6, (30, 30, 34))
        rrect(d, (22 + o, 40 + o, 90 + o, 62 + o), 3, (240, 228, 196), False)
        ell(d, (34 + o, 66 + o, 46 + o, 78 + o), (90, 140, 255), False)
        ell(d, (66 + o, 66 + o, 78 + o, 78 + o), (90, 140, 255), False)
    for k in range(18):                                       # modré flitry
        x, y = 16 + (k * 37) % 96, 14 + (k * 53) % 20
        rrect(d, (x, y, x + 4, y + 4), 1, (120, 170, 255), False)


save(single(harvester), "veh_harvester")
save(single(tapes), "ach_tapes")
save(single(mycel), "ach_mycel")
print("ICONS_OK")
