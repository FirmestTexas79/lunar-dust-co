# Hrubý model ekonomiky THE LAST SWEEP: kdy si hráč co koupí a za jak dlouho uklidí celý Měsíc (konec hry).
# Čísla jsou opsaná z LunarTools.h a LunarRobots.h (při změně je přepiš i tady).
# Předpoklady (odhad, kalibrovat playtestem podle „VYSÁVÁŠ x kg/s“ v HUDu):
#   hráč jde dopředu 4,5 m/s a vysává s účinností 55 % (kartáček ~0,08 kg/s), 1 kg prachu = 5 m2 (62 152 kg na celém Měsíci),
#   cesta k přijímači a zpět 8 s + 2x vzdálenost od základny / 5 m/s (nejvýš 60 m, dál kontejnery a vozidlo),
#   v noci (75 z 240 s) vysává jen na 35 %, robot uklízí 60 % svého záběru, za hotový sektor odměna 50-1000 kr.
#   Hráč kupuje v pořadí PLAN, jakmile má na další věc peníze; od vozidla ke každé věci přikoupí i robota, nakonec už jen roboty.
# Spuštění: python3 Tools/economy_sim.py
import math

R, TOTAL, KG_M2, KR_KG = 150.0, 62152.0, 0.2, 10.0
SECT_KG = TOTAL / 2000
DAY, NIGHT, WALK, EFF = 240.0, 75.0, 450.0, 0.55
# LunarTools.h: název, šířka cm, kontejner kg, cena, první vylepšení (další x2)
TOOLS = [("Kartáček", 15, 5, 0, 70), ("Kartáč", 30, 12, 100, 120), ("Smetáček", 50, 25, 250, 300),
         ("Koště", 80, 45, 650, 650), ("Široké koště", 140, 90, 3000, 1600), ("Vysavač", 240, 160, 6000, 3000)]
TOOL_W, TOOL_C = 0.25, 1.4                       # vylepšení nástroje: +25 % šířky, x1,4 kontejner (3 úrovně)
CAP_MUL = 1.25
def cap_cost(l): return round(180 * 2.5 ** l)    # společný kontejner: x1,25 všem nástrojům (8 úrovní)
VEH_PRICE, VEH_W, VEH_S, VEH_KG = 1200, 160, 750, 100
VEH_UP = (800, 1100, 1000)                       # zásobník x2, motor +130 cm/s, sání +50 cm; ceny x2 na úroveň
ROBOT_BASE, ROBOT_KG_S = 2500, 180 * 280 / 1e4 * KG_M2 * 0.6   # LunarRobots.h: záběr 180 cm, 280 cm/s

PLAN = [("up", 0), ("tool", 1), ("up", 1), ("cap", 0), ("tool", 2), ("up", 2), ("up", 2), ("cap", 0), ("tool", 3), ("up", 3),
        ("cap", 0), ("veh", 0), ("up", 3), ("vup", 2), ("tool", 4), ("vup", 1), ("up", 4), ("cap", 0), ("vup", 0), ("tool", 5),
        ("up", 5), ("vup", 2), ("up", 5), ("vup", 1), ("cap", 0), ("up", 5), ("vup", 2)]


def robot_price(n): return round(ROBOT_BASE * 1.07 ** n / 50) * 50   # každý další robot o 7 % dražší

def theta(c): return math.acos(max(-1.0, 1 - 2 * min(c, TOTAL) / TOTAL))

def main():
    t = cr = c = 0.0
    own, lv, cap, veh, vup, rob = {0}, [0] * 6, 0, False, [0, 0, 0], 0
    def rate():
        r = theta(c) * R; o = 8 + 2 * min(r, 60) / 5.0; best = 0.0
        for i in own:
            k = TOOLS[i][2] * TOOL_C ** lv[i] * CAP_MUL ** cap
            s = TOOLS[i][1] * (1 + TOOL_W * lv[i]) * WALK / 1e4 * KG_M2 * EFF
            best = max(best, k / (k / s + o))
        if veh:
            w, sp, k = VEH_W + 50 * vup[2], VEH_S + 130 * vup[1], VEH_KG * 2 ** vup[0]
            s = w * sp / 1e4 * KG_M2 * 0.5; best = max(best, k / (k / s + 10 + 2 * r / (sp / 100)))
        return best
    def price(kind, i):
        return {"tool": lambda: TOOLS[i][3], "up": lambda: TOOLS[i][4] * 2 ** lv[i], "cap": lambda: cap_cost(cap),
                "veh": lambda: VEH_PRICE, "vup": lambda: VEH_UP[i] * 2 ** vup[i]}[kind]()
    step = 0; want_robot = False
    while c < TOTAL * 0.99 and t < 6 * 3600:
        night = (t % DAY) >= DAY - NIGHT
        g = min(rate() * (0.35 if night else 1.0) + rob * ROBOT_KG_S, TOTAL - c)
        cr += g * (KR_KG + (50 + 950 * theta(c) / math.pi) / SECT_KG); c += g; t += 1
        if step < len(PLAN):
            kind, i = PLAN[step]; p = price(kind, i)
            if veh and want_robot and cr >= robot_price(rob):
                cr -= robot_price(rob); rob += 1; want_robot = False
                print("%5.1f min  %6d kr  robot č. %-23d uklizeno %4.1f %%" % (t / 60, robot_price(rob - 1), rob, 100 * c / TOTAL))
            elif cr >= p:
                want_robot = True
                cr -= p; step += 1
                if kind == "tool": own.add(i); n = "koupit " + TOOLS[i][0]
                elif kind == "up": lv[i] += 1; n = "%s úroveň %d" % (TOOLS[i][0], lv[i])
                elif kind == "cap": cap += 1; n = "společný kontejner úroveň %d" % cap
                elif kind == "veh": veh = True; n = "vozidlo"
                else: vup[i] += 1; n = "vozidlo %s %d" % (("zásobník", "motor", "sání")[i], vup[i])
                print("%5.1f min  %6d kr  %-32s %.2f kg/s  uklizeno %4.1f %%" % (t / 60, p, n, rate(), 100 * c / TOTAL))
        elif cr >= robot_price(rob):
            cr -= robot_price(rob); rob += 1
            if rob % 5 == 0: print("%5.1f min  %6d kr  robot č. %-23d uklizeno %4.1f %%" % (t / 60, robot_price(rob - 1), rob, 100 * c / TOTAL))
    print("KONEC: celý Měsíc uklizený za %.0f min, robotů %d" % (t / 60, rob))

main()
