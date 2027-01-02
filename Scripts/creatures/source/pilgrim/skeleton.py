"""Bones of the Pilgrim: name -> (parent, head, tail). Right side is the mirror of the left."""
import numpy as np
from body import J, V, unit, mix, fingers, small_fingers, toes, hand_frame
STRIPS = {"front": (0, .50), "front_l": (30, .40), "side_l": (88, .34), "back_l": (148, .52), "back": (180, .46), "front_r": (-30, .36), "side_r": (-88, .38), "back_r": (-148, .48)}
BLADES = (((-.104, .020, 1.505), (-.172, .027, 2.060)), ((-.098, .056, 1.508), (-.170, .090, 1.985)), ((-.084, .088, 1.506), (-.160, .160, 1.880)), ((-.064, .112, 1.502), (-.144, .224, 1.760)), ((-.040, .126, 1.498), (-.120, .268, 1.640)))


def build():
    B = {"root": (None, V(0, 0, 0), V(0, 0, .15))}
    def add(n, p, a, b): B[n] = (p, np.array(a, float), np.array(b, float))
    add("pelvis", "root", J["pelvis"], J["spine1"]); add("spine1", "pelvis", J["spine1"], J["spine2"]); add("spine2", "spine1", J["spine2"], J["spine3"]); add("spine3", "spine2", J["spine3"], J["neck1"]); add("neck1", "spine3", J["neck1"], J["neck2"]); add("neck2", "neck1", J["neck2"], J["head"]); add("head", "neck2", J["head"], J["head_end"]); add("jaw", "head", J["jaw"], J["jaw_end"])
    fs, *_ = fingers()
    for s, k in (("l", 1), ("r", -1)):
        m = V(1, k, 1); g = lambda n: J[n] * m; side = lambda n, p, a, b: add(f"{n}_{s}", p if p in B else f"{p}_{s}", a, b)
        side("clavicle", "spine3", g("clavicle"), g("arm")); side("upperarm", "clavicle", g("arm"), g("elbow")); side("forearm", "upperarm", g("elbow"), g("hand")); side("hand", "forearm", g("hand"), g("hand_end"))
        for n, p in fs.items():
            for i in range(3): side(f"{n}{i + 1}", "hand" if i == 0 else f"{n}{i}", p[i] * m, p[i + 1] * m)
        side("smallarm", "spine3", g("sarm"), g("selbow")); side("smallforearm", "smallarm", g("selbow"), g("shand")); side("smallhand", "smallforearm", g("shand"), V(.196, .012, 1.322) * m)
        for n, p in small_fingers().items(): side(f"small_{n}", "smallhand", p[0] * m, p[-1] * m)
        side("thigh", "pelvis", g("hip"), g("knee")); side("calf", "thigh", g("knee"), g("hock")); side("foot", "calf", g("hock"), g("ball")); side("toe", "foot", g("ball"), g("toe"))
        for n, p in toes().items():
            if n != "spur": side(f"toe_{n}", "toe", p[1] * m, p[3] * m)
        for i, (a, b) in enumerate(BLADES): side(f"blade{i + 1}", "spine3", V(*a) * m, V(*b) * m)
    for n, (ang, l) in STRIPS.items():
        a = np.radians(ang); top = V(-.014 + .100 * np.cos(a), .134 * np.sin(a), 1.040); out = V(np.cos(a), np.sin(a), 0) * .010
        for i in range(4): add(f"cloth_{n}{i + 1}", "pelvis" if i == 0 else f"cloth_{n}{i}", top + out * i * .6 - V(0, 0, l * i / 4), top + out * (i + 1) * .6 - V(0, 0, l * (i + 1) / 4))
    return B


B = build(); NAMES = list(B); PARENT = np.array([-1 if B[n][0] is None else NAMES.index(B[n][0]) for n in NAMES]); HEAD = np.array([B[n][1] for n in NAMES]); TAIL = np.array([B[n][2] for n in NAMES]); I = {n: i for i, n in enumerate(NAMES)}
