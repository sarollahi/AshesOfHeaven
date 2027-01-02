"""Inside Blender: mesh.py -- <Name> <head|suit|plates>"""
import sys, os, time; HERE = os.path.dirname(os.path.abspath(__file__)); sys.path[:0] = [HERE, os.path.dirname(HERE)]
import numpy as np, look, tomesh, person
from made import load, MADE, BUILD, eye_place
name, part = sys.argv[sys.argv.index("--") + 1:][:2]; t = time.time(); look.empty(); f = load(f"{name}_{part}"); j = person.joints(BUILD[name][0])
if part == "head": o = tomesh.light(part, f, 46000, lazy=0.1, good=lambda p: p[:, 2] > -0.238)
elif part == "suit": o = tomesh.light(part, f, 42000, lazy=0.1, good=lambda p: p[:, 2] < j["neck_01"][2] - 0.008)
else: o = tomesh.light(part, f, 42000, lazy=0.15)
tomesh.flatten(o); print("MESH", name, part, *tomesh.write(o, os.path.join(MADE, f"{name}_{part}_mesh.npz")), round(time.time() - t, 1), "s", flush=True)
