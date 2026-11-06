# Ikony noční obrany pro menu Stavět a HUD (styl make_ui_icons.py): build_agile, build_heavy, build_light, build_depot, chitin.
# Spuštění: python Tools/make_tower_icons.py
import os
_src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "make_ui_icons.py"), encoding="utf-8").read().split("# ---------------- nástroje")[0]
exec(compile(_src, "icon_helpers", "exec"))


def agile(d):
    poly(d, [(28, 118), (100, 118), (90, 96), (38, 96)], STEEL_D)
    rrect(d, (44, 54, 84, 100), 6, ORANGE)
    for y in (64, 80):
        rrect(d, (44, y, 84, y + 7), 2, WHITE, False)
    rrect(d, (30, 30, 82, 58), 8, STEEL)
    for y in (36, 48):
        rrect(d, (78, y, 118, y + 8), 3, STEEL_D)
        rrect(d, (112, y - 2, 124, y + 10), 3, ORANGE)
    poly(d, [(30, 8), (62, 8), (54, 30), (38, 30)], SAND)
    rrect(d, (58, 32, 68, 40), 2, CYAN, False)
save(single(agile), "build_agile")


def heavy(d):
    poly(d, [(8, 120), (92, 120), (80, 80), (20, 80)], STEEL)
    rrect(d, (22, 92, 78, 100), 2, ORANGE, False)
    rrect(d, (14, 44, 78, 82), 8, STEEL_D)
    poly(d, [(70, 46), (82, 46), (86, 80), (74, 80)], ORANGE)
    rrect(d, (78, 54, 116, 70), 4, DARK)
    rrect(d, (108, 48, 124, 76), 3, STEEL)
    for k in range(3):
        rrect(d, (20 + 16 * k, 34, 34 + 16 * k, 44), 2, (214, 92, 52))
save(single(heavy), "build_heavy")


def light(d):
    poly(d, [(70, 54), (126, 24), (126, 96)], (250, 236, 170, 120), False)
    line(d, [(64, 66), (24, 120)], ORANGE, 7)
    line(d, [(64, 66), (64, 122)], ORANGE, 7)
    line(d, [(64, 66), (104, 120)], ORANGE, 7)
    rrect(d, (24, 30, 74, 76), 12, STEEL)
    rrect(d, (66, 26, 80, 80), 5, DARK)
    ell(d, (68, 32, 80, 74), YELLOW, False)
    for x in (30, 38, 46):
        line(d, [(x, 34), (x, 72)], STEEL_D, 3)
save(single(light), "build_light")


def depot(d):
    rrect(d, (6, 108, 122, 120), 3, DARK)
    rrect(d, (10, 54, 74, 110), 6, STEEL)
    rrect(d, (10, 54, 74, 62), 3, ORANGE)
    rrect(d, (22, 74, 62, 98), 4, DARK)
    poly(d, [(14, 34), (70, 34), (54, 54), (30, 54)], SAND)
    rrect(d, (80, 18, 118, 110), 12, WHITE)
    rrect(d, (94, 40, 104, 96), 3, CYAN, False)
    for y in (40, 70, 96):
        line(d, [(81, y), (117, y)], ORANGE, 4)
    poly(d, [(80, 20), (99, 4), (118, 20)], STEEL)
save(single(depot), "build_depot")


def chitin(d):
    poly(d, [(20, 92), (40, 40), (78, 18), (110, 30), (96, 74), (54, 106)], (60, 40, 78))
    poly(d, [(40, 40), (78, 18), (110, 30), (70, 46)], (98, 70, 122), False)
    line(d, [(36, 88), (62, 60), (98, 40)], CYAN, 4)
    poly(d, [(54, 106), (96, 74), (108, 112)], (44, 30, 58))
save(single(chitin), "chitin")
print("TOWER_ICONS_OK")
