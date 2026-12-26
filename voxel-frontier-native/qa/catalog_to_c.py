"""Compile an authoritative Go catalog export, without needing Go at runtime."""
import json
import sys

src = json.load(open(sys.argv[1], encoding="utf-8"))
print("/* Generated from the browser build's Go catalog. Edit the authority, not this table. */")
print("static const VFRecipe web_recipes[]={")
for r in src["Recipes"]:
    cost = sorted(r["cost"].items())
    assert 0 < len(cost) <= 8
    stations = {"hand": 0, "workbench": 1}
    print(' {"%s",%d,%d,%d,{%s}},' % (
        r["id"], r["n"], stations[r["station"]], len(cost),
        ",".join('{"%s",%d,0}' % (name, n) for name, n in cost)
    ))
print("};")
print("typedef struct {const char *id; int life,tier;double damage,speed;} WebTool;")
print("static const WebTool web_tools[]={")
for name, spec in sorted(src["Items"].items()):
    if spec["Life"] > 0:
        print(' {"%s",%d,%d,%.10g,%.10g},' % (
            name, spec["Life"], spec["Tier"], spec["Damage"], spec["Speed"]))
print("};")
