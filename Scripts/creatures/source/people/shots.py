"""Where the camera stands for a person's photos: shots.py <Name> -> one line for each: name, eye, aim, lens, light."""
import sys, os; HERE = os.path.dirname(os.path.abspath(__file__)); sys.path[:0] = [HERE, os.path.dirname(HERE)]
import numpy as np, person; from made import BUILD, eye_place
O = np.array(eye_place(person.joints(BUILD[sys.argv[1]][0]))); p = lambda *v: ",".join(f"{x:.3f}" for x in v)
for what, eye, at, lens, light in (("face", O + (0.80, 0.34, 0.02), O + (-0.05, 0.03, -0.015), 100, "dark"), ("light", O + (1.15, -0.45, 0.02), O + (-0.05, 0, -0.03), 100, "test"), ("bust", O + (1.5, 0.7, -0.10), O + (-0.05, 0, -0.16), 70, "dark"), ("whole", (4.9, 1.9, 1.15), (0.02, 0, 0.92), 50, "dark")):
    print(what, p(*eye), p(*at), lens, light)
