# Blender: ZÁSOBOVACÍ RAKETA firmy (SM_Supply_Rocket: přistávací modul na čtyřech nohách, motor dole, maják nahoře),
# bedna se zásobami SM_Supply_Crate a její víko SM_Supply_Lid. PS1 textury zapečené jako vrak. Metry, origin na zemi.
import os, math, random
_src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "make_crew_blender.py"), encoding="utf-8").read().split("PREV = os.environ")[0]
exec(compile(_src, "crew_helpers", "exec"))
_dig = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "make_dig_blender.py"), encoding="utf-8").read().split("# ---------------- MAGNET")[0]
exec(compile(_dig.split("random.seed(211)")[1], "dig_helpers", "exec"))

def rocket():
    cone((0, 0, 0.75), 0.55, 0.32, 0.6, "dark", 10)                     # tryska
    cyl((0, 0, 2.0), 1.0, 2.0, "white", 12)                             # tělo
    for z in (1.2, 2.8): cyl((0, 0, z), 1.03, 0.14, "orange", 12)
    cone((0, 0, 3.6), 1.0, 0.25, 1.2, "white", 12)                      # špička
    cyl((0, 0, 4.3), 0.12, 0.3, "dark", 8)                              # maják (světlo dodá hra)
    for k in range(4):                                                  # nohy
        a = k / 4 * 2 * math.pi + math.pi / 4
        pipe((math.cos(a) * 0.9, math.sin(a) * 0.9, 1.4), (math.cos(a) * 1.9, math.sin(a) * 1.9, 0.1), 0.07, "grey")
        cyl((math.cos(a) * 1.9, math.sin(a) * 1.9, 0.04), 0.25, 0.08, "dark", 8)
    box((1.0, 0, 2.0), (0.06, 0.9, 1.1), "grey")                        # dvířka nákladu
    for k in range(3): box((1.03, -0.3 + k * 0.3, 2.45), (0.02, 0.2, 0.06), "orange")
    box((1.03, 0, 1.6), (0.02, 0.5, 0.12), "dark")                      # LUNAR DUST CO. štítek
def crate():
    box((0, 0, 0.4), (1.2, 0.8, 0.8), "orange")
    for x in (-0.5, 0.5): box((x, 0, 0.4), (0.08, 0.84, 0.84), "dark")
    box((0.61, 0, 0.45), (0.02, 0.5, 0.25), "white"); box((0.62, 0.15, 0.45), (0.02, 0.1, 0.1), "blue")
def lid():
    box((0, 0, 0.84), (1.24, 0.84, 0.08), "grey")
    for x in (-0.4, 0.0, 0.4): box((x, 0, 0.89), (0.06, 0.86, 0.03), "dark")

for nm, fn, res in (("Supply_Rocket", rocket, 256), ("Supply_Crate", crate, 64), ("Supply_Lid", lid, 32)):
    reset(); fn(); bake_export(nm, res)
