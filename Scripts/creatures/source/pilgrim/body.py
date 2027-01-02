"""The Pilgrim: a starved, tall body the Veil rebuilt from people. Metres; x forward, y left, z up, feet at 0.
Everything is measured and sculpted here; nothing is taken from a ready-made model."""
import numpy as np
from sdf import Field, curve, profile, noise

V = lambda *a: np.array(a, float)
# joints of the left side; the skeleton uses the same numbers
J = dict(pelvis=V(-.020, 0, .985), spine1=V(.000, 0, 1.085), spine2=V(-.006, 0, 1.200), spine3=V(-.022, 0, 1.335), neck1=V(.000, 0, 1.515), neck2=V(.062, 0, 1.600), head=V(.112, 0, 1.685), head_end=V(.150, 0, 1.870),
         jaw=V(.128, 0, 1.690), jaw_end=V(.222, 0, 1.628),
         clavicle=V(.040, .030, 1.500), arm=V(.010, .190, 1.478), elbow=V(-.004, .392, 1.222), hand=V(.052, .574, .962), hand_end=V(.072, .632, .864),
         hip=V(-.012, .098, .965), knee=V(.088, .128, .575), hock=V(-.128, .136, .292), ball=V(-.022, .146, .046), toe=V(.150, .150, .016),
         sarm=V(.056, .112, 1.372), selbow=V(.112, .166, 1.168), shand=V(.176, .036, 1.252), shand_end=V(.204, .010, 1.420))


def unit(v): return v / np.linalg.norm(v)


def mix(a, b, t): return a + (b - a) * t


# ------------------------------------------------------------------ hand
def hand_frame():
    along = unit(J["hand_end"] - J["hand"]); across = V(1, 0, 0) - along * along[0]; across = unit(across)
    return along, across, unit(np.cross(along, across))      # forward along the fingers, towards the index finger, out of the back of the hand


def fingers():
    """Joints of every finger of the left hand: long, slightly bent, four and a thumb."""
    w = J["hand"]; a, c, n = hand_frame(); out = {}
    if n @ V(0, 1, .6) < 0: n = -n
    for name, off, fan, size in (("index", .031, 7, .97), ("middle", .010, 2, 1.06), ("ring", -.011, -3, 1.0), ("pinky", -.030, -9, .82)):
        d = unit(a * np.cos(np.radians(fan)) + c * np.sin(np.radians(fan)))
        k = w + a * .100 * (.96 + .04 * size) + c * off + n * .004
        p = [k]; bend = 12
        for l in (.060, .046, .036):
            p.append(p[-1] + unit(d * np.cos(np.radians(bend)) - n * np.sin(np.radians(bend))) * l * size); bend += 17
        out[name] = np.array(p)
    k = w + a * .026 + c * .030 - n * .006; p = [k]; d = unit(a * .74 + c * .62 - n * .25)
    for l, e in ((.046, 0), (.040, .18), (.032, .32)): p.append(p[-1] + unit(d - c * e - n * e * .4) * l)
    out["thumb"] = np.array(p)
    return out, a, c, n


def small_fingers():
    out = {}
    for name, x, z, l, lean in (("index", .176, 1.322, .84, -.03), ("middle", .189, 1.326, .93, .00), ("ring", .202, 1.322, .88, .03), ("pinky", .214, 1.312, .70, .07)):
        out[name] = np.array([(x + lean * s * l, .0098 - .0012 * (s / .1), z + s * l) for s in (0, .038, .066, .090)])
    out["thumb"] = np.array([(.168, .015, 1.276), (.158, .0125, 1.306), (.156, .0105, 1.334)])
    return out


def toes():
    b = J["ball"]; out = {}
    for name, yaw, l, off in (("outer", 15, .150, .026), ("middle", 1, .178, .003), ("inner", -12, .146, -.021)):
        d = V(np.cos(np.radians(yaw)), np.sin(np.radians(yaw)), 0); s = b + V(.012, off, -.004)
        out[name] = np.array([s, s + d * l * .40 + V(0, 0, .002), s + d * l * .74 - V(0, 0, .014), s + d * l - V(0, 0, .024)])
    s = b + V(-.016, -.014, .004); out["spur"] = np.array([s, s + V(-.040, -.012, -.010), s + V(-.072, -.020, -.030)])
    return out


# ------------------------------------------------------------------ flesh
def thorax(z):
    """Middle and half widths (x, y) of the rib cage at height z."""
    return (np.interp(z, (1.16, 1.26, 1.36, 1.46, 1.53), (.010, .000, -.010, .002, .014)),
            np.interp(z, (1.14, 1.22, 1.32, 1.42, 1.50, 1.54), (.084, .104, .117, .106, .068, .045)),
            np.interp(z, (1.14, 1.22, 1.32, 1.42, 1.50, 1.54), (.108, .134, .149, .138, .092, .056)))


def torso(f):
    zs = np.linspace(1.15, 1.50, 9)
    f.tube([(thorax(z)[0], 0, z) for z in zs], [thorax(z)[2] * .945 for z in zs], .03, flat=((1, 0, 0), 1.27), mirror=False)
    f.tube(curve(((.006, 0, 1.18), (.004, 0, 1.09), (-.010, 0, 1.00)), 8), profile((.088, .061, .060, .088), 8), .05, flat=((1, 0, 0), 1.12), mirror=False)
    f.egg((-.016, 0, .975), (.080, .112, .070), .05)
    f.egg((.118, 0, 1.165), (.062, .070, .078), .045, carve=True)                                                # the hollow under the ribs
    # ribs: from the spine round the side, falling, then rising to the breastbone
    for i in range(10):
        z0 = 1.498 - i * .0315; last = np.interp(i, (0, 5, 6, 9), (22, 26, 34, 92)); path = []
        for a in np.linspace(168, last, 15):
            r = np.radians(a); s = (168 - a) / 146; z = z0 - .088 * np.sin(s * 2.05) * (1 + .03 * i) + .020 * max(s - .75, 0) / .25
            cx, b, w = thorax(z); path.append((cx + b * np.cos(r) * 1.005, w * np.sin(r) * 1.005, z))
        f.tube(path, profile((.0062, .0084, .0088, .0080, .0070), 15), .011)
    f.tube(curve(((.082, 0, 1.475), (.106, 0, 1.40), (.116, 0, 1.305), (.108, 0, 1.245)), 10), profile((.014, .013, .012, .006), 10), .014, flat=((1, 0, 0), 1.5), mirror=False)
    f.tube(curve(((.084, .010, 1.488), (.072, .070, 1.510), (.030, .130, 1.522), (.004, .186, 1.515)), 12), profile((.0125, .0095, .0090, .0115), 12), .012)      # collarbone
    # spine: every vertebra stands out
    back = curve(((-.098, 0, 1.02), (-.070, 0, 1.11), (-.088, 0, 1.22), (-.126, 0, 1.34), (-.112, 0, 1.46), (-.058, 0, 1.56), (.004, 0, 1.635)), 23)
    for i, p in enumerate(back): f.egg(p, (.0165, .0095, .0105), .012); f.egg(p + (.012, .018, -.002), (.010, .013, .007), .012)
    f.bundle(((-.072, .030, 1.02), (-.058, .034, 1.12), (-.092, .038, 1.26), (-.112, .040, 1.40), (-.070, .034, 1.54)), (.008, .013, .016, .014, .006), (.008, .011, .012, .010, .006), 4, .010, .3, 3)
    f.tube(curve(((-.108, .055, 1.50), (-.128, .070, 1.43), (-.122, .078, 1.345)), 8), profile((.010, .009, .007), 8), .018)                                    # shoulder blade, inner edge
    f.egg((-.092, .098, 1.430), (.010, .046, .070), .016); [f.bundle(((-.114, .062 + .004 * i, 1.455 - .030 * i), (-.088, .118, 1.452 - .018 * i), (-.020, .184, 1.466 - .006 * i)), (.004, .0090, .002), (.0028, .0058, .0030), 4, .006, .4, 160 + i) for i in range(4)];          # a flat bone under thin muscles
    f.tube(((-.112, .058, 1.475), (-.060, .140, 1.512), (-.012, .186, 1.515)), (.008, .009, .011), .014)
    # muscles of the trunk
    f.bundle(((-.052, .026, 1.556), (-.046, .082, 1.535), (-.014, .134, 1.524), (.000, .178, 1.515)), (.004, .013, .011, .002), (.0036, .0082, .0078, .0030), 6, .010, .45, 9)             # from the neck out to the shoulder
    f.bundle(((-.104, .060, 1.478), (-.080, .112, 1.462), (-.030, .168, 1.470), (-.004, .196, 1.466)), (.003, .018, .012, .002), (.0032, .0092, .0078, .0030), 6, .010, .45, 10)          # over the shoulder blade to the arm
    for s in range(3): f.bundle(((.094 - s * .006, .018, 1.43 - s * .045), (.078, .095, 1.448 - s * .020), (.030, .176, 1.452 - s * .006)), (.006, .014, .008), (.004, .0078, .004), 4, .007, .4, 11 + s)
    f.bundle(((-.060, .088, 1.17), (-.066, .128, 1.28), (-.040, .164, 1.39), (-.008, .186, 1.438)), (.016, .020, .014, .006), (.005, .0085, .008, .004), 7, .009, .35, 21)
    for i in range(5): f.bundle(((.040 - i * .017, .116 + i * .004, 1.272 - i * .008), (.010 - i * .018, .134, 1.335), (-.040 - i * .008, .120, 1.392)), (.003, .006, .003), (.003, .0062, .003), 3, .007, .3, 31 + i)  # saw-teeth on the ribs
    f.bundle(((.088, .022, 1.245), (.052, .024, 1.13), (.050, .018, 1.00)), (.005, .009, .005), (.006, .0085, .006), 4, .010, .2, 41)
    for i in range(4): f.bundle(((.046 - i * .030, .098 - i * .004, 1.205), (.030 - i * .024, .084, 1.125), (.040 - i * .034, .104, 1.045)), (.004, .007, .004), (.004, .0066, .004), 3, .010, .5, 45 + i)
    f.tube(curve(((-.082, .040, 1.055), (-.044, .108, 1.078), (.010, .130, 1.064), (.050, .116, 1.018)), 12), profile((.012, .0125, .0120, .012), 12), .018)      # hip bone
    f.bundle(((-.078, .034, 1.052), (-.074, .088, .985), (-.024, .128, .880)), (.008, .019, .005), (.0045, .0098, .0042), 9, .008, .5, 51); f.bundle(((-.068, .020, 1.012), (-.066, .062, .945), (-.030, .108, .850)), (.006, .016, .004), (.0042, .0090, .0040), 7, .008, .5, 52)          # starved: single strands, no cushion


def neck(f):
    f.tube(curve(((-.012, 0, 1.49), (.030, 0, 1.565), (.078, 0, 1.63), (.104, 0, 1.70)), 9), profile((.050, .040, .037, .042), 9), .022, mirror=False)
    f.tube(curve(((.086, 0, 1.49), (.098, 0, 1.555), (.128, 0, 1.625)), 12), profile((.0135, .0145, .0135), 12), .012, mirror=False)
    for p in curve(((.097, 0, 1.495), (.110, 0, 1.555), (.138, 0, 1.615)), 11): f.tube((p + (-.012, .011, 0), p + (.0015, .004, 0), p + (.002, 0, 0)), .0036, .003)   # rings of the windpipe
    f.bundle(((.078, .012, 1.490), (.088, .040, 1.585), (.088, .058, 1.690)), (.004, .0095, .006), (.005, .0078, .005), 4, .006, .5, 61)
    f.bundle(((.026, .070, 1.515), (.046, .060, 1.60), (.072, .060, 1.700)), (.006, .010, .006), (.004, .0066, .004), 4, .006, .5, 62)
    f.bundle(((-.052, .020, 1.545), (-.030, .085, 1.535), (-.008, .165, 1.520)), (.012, .018, .006), (.006, .0105, .005), 6, .010, .4, 63)
    f.bundle(((-.044, .016, 1.52), (.000, .034, 1.62), (.040, .040, 1.735)), (.008, .013, .010), (.006, .0085, .006), 5, .008, .3, 64)
    for a, b, c, e in (((.096, .052, 1.668), (.060, .084, 1.590), (.026, .096, 1.536), (.018, .100, 1.512)), ((.066, .060, 1.690), (.014, .086, 1.605), (-.026, .104, 1.548), (-.034, .112, 1.526)), ((.150, .034, 1.640), (.118, .050, 1.562), (.076, .056, 1.516), (.062, .058, 1.498))):
        f.tube(curve((a, b, c, e), 15), profile((.0060, .0046, .0044, .0050, .0040), 15), .007)                              # cords that left the neck and grew into the collar


ARC = lambda a, rx, ry, z: V(.160 + rx * np.cos(np.radians(a)), ry * np.sin(np.radians(a)), z)


def skull(f):
    f.egg((.128, 0, 1.772), (.096, .070, .084), .03); f.egg((.060, 0, 1.785), (.080, .056, .062), .05)
    f.egg((.186, 0, 1.706), (.046, .042, .040), .03)
    f.tube(curve(((.112, .060, 1.716), (.150, .060, 1.710), (.190, .042, 1.708)), 8), profile((.008, .011, .009), 8), .014)            # cheekbone
    f.egg((.120, .030, 1.700), (.040, .026, .040), .03)
    f.tube([ARC(a, .061, .036, 1.682) for a in np.linspace(0, 88, 10)], .0085, .012)                                     # upper gum
    f.tube(curve(((.214, .006, 1.700), (.226, .010, 1.716)), 2), (.0055, .0040), .003, carve=True)                              # where a nose was
    f.bundle(((.136, .061, 1.712), (.128, .058, 1.680), (.124, .050, 1.652)), (.005, .010, .007), (.003, .0056, .003), 6, .005, .5, 71)


def jaw(f):
    f.tube(curve(((.112, .057, 1.708), (.112, .056, 1.672), (.132, .050, 1.646), (.176, .032, 1.630), (.212, .012, 1.622), (.216, 0, 1.621)), 14), profile((.009, .010, .0105, .0098, .0115, .0125), 14), .014)
    f.egg((.216, 0, 1.619), (.014, .018, .012), .012)
    f.tube([ARC(a, .058, .033, 1.643) for a in np.linspace(0, 84, 10)], .0075, .010)                                     # lower gum
    f.egg((.166, 0, 1.632), (.042, .024, .008), .012)
    f.bundle(((.198, .008, 1.616), (.160, .020, 1.612), (.120, .030, 1.606)), (.004, .008, .006), (.003, .0052, .003), 4, .006, .3, 75)


def head(f):
    skull(f)
    f.tube([ARC(a, .070, .045, 1.6615) for a in np.linspace(0, 96, 12)], profile((.0098, .0098, .0085, .005), 12), .005, carve=True)
    f.egg((.168, 0, 1.662), (.044, .023, .012), .004, carve=True)                                                   # the mouth is open inside
    jaw(f)
    for a, lean in ((66, .004), (77, -.003), (86, .002), (94, .003)):                                                  # skin that tore into strings at the corners
        p, q = ARC(a, .066, .043, 1.681), ARC(a - 4, .064, .041, 1.642); f.tube(curve((p, mix(p, q, .5) + (lean, .001, 0), q), 7), profile((.0038, .0016, .0036), 7), .004)


def arm(f):
    s, e, w = J["arm"], J["elbow"], J["hand"]; d = unit(e - s); g = unit(w - e); out = unit(np.cross(d, V(1, 0, 0))); out = out if out[1] > 0 else -out
    f.egg(s, (.032, .032, .032), .03); f.tube((s, mix(s, e, .5), e), (.022, .0165, .0200), .02)
    f.bundle((V(.083, .036, 1.497), V(.066, .084, 1.507), V(.046, .134, 1.512), s + V(.034, .030, .016), mix(s, e, .48) + V(.010, .012, .0), mix(s, e, .58) + V(.004, .010, .0)), (.0008, .0040, .0115, .019, .006, .001), (.0020, .0038, .0062, .0110, .0046, .0024), 6, .009, .5, 81)          # every one of them starts deep under the collar
    f.bundle((V(-.112, .058, 1.462), V(-.090, .100, 1.482), V(-.048, .146, 1.506), s + V(-.030, .036, .014), mix(s, e, .46) + V(-.008, .014, 0), mix(s, e, .56) + V(-.004, .012, 0)), (.0008, .0045, .0115, .019, .006, .001), (.0020, .0038, .0062, .0110, .0046, .0024), 6, .009, .5, 82)
    f.bundle((V(-.034, .066, 1.536), V(-.004, .118, 1.526), s + V(-.002, -.016, .038), s + V(.000, .042, .024), mix(s, e, .50) + V(0, .018, .004), mix(s, e, .60) + V(0, .014, .002)), (.0008, .0045, .0095, .016, .006, .001), (.0020, .0040, .0060, .0100, .0046, .0024), 5, .009, .4, 83)
    f.bundle((s + V(.026, .010, -.020), mix(s, e, .58) + V(.026, 0, 0), e + V(.014, 0, -.004)), (.006, .0155, .0012), (.005, .0088, .0026), 6, .007, .5, 84)
    f.bundle((s + V(-.028, .004, -.026), mix(s, e, .45) + V(-.026, 0, 0), e + V(-.018, .004, .014)), (.007, .0170, .004), (.005, .0092, .004), 7, .007, .4, 85)
    f.egg(e + V(-.018, .006, .002), (.014, .015, .018), .010); f.egg(e + V(.004, -.020, 0), (.011, .010, .012), .010); f.egg(e + V(.004, .020, .006), (.011, .010, .012), .010)
    a, c, n = hand_frame()
    f.tube((e, mix(e, w, .5) + n * .004, w), (.0165, .0140, .0120), .014); f.tube((e - c * .016, mix(e, w, .5) - c * .019, w - c * .015), (.0110, .0085, .0088), .010)
    for i, (ang, R, seed) in enumerate(((20, .016, 91), (110, .014, 92), (200, .017, 93), (290, .014, 94))):
        o = c * np.cos(np.radians(ang)) + n * np.sin(np.radians(ang))
        f.bundle((e + o * .014 - g * .012, mix(e, w, .28) + o * .020, mix(e, w, .66) + o * .013, w + o * .010), (.006, .0125, .006, .0022), (.0040, .0078, .0044, .0024), 5, .006, .5, seed)
    f.egg(w - c * .016 + n * .006, (.009, .009, .011), .008)


def finger(f, p, r, k=.004):
    """Bones with thick joints, and the cord on top of them."""
    for a, b, ra, rb in zip(p, p[1:], r, r[1:]): f.tube((a, mix(a, b, .5), b), (ra, min(ra, rb) * .80, rb), k)
    for q, s in zip(p[:-1], r): f.egg(q, (s * 1.12,) * 3, k)


def hands(f):
    fs, a, c, n = fingers(); w = J["hand"]
    f.egg(w + a * .010, (.020, .016, .020), .012)
    for name, p in fs.items():
        if name == "thumb": finger(f, p, (.0140, .0108, .0092, .0062), .007); f.tube((w + a * .006 + c * .012, p[0]), (.014, .0155), .012); continue
        base = w + a * .016 + c * {"index": .016, "middle": .006, "ring": -.005, "pinky": -.015}[name]
        f.tube((base, mix(base, p[0], .55), p[0]), (.0092, .0078, .0104), .008)
        finger(f, p, {"pinky": (.0092, .0078, .0070, .0050)}.get(name, (.0104, .0088, .0078, .0056)))
        f.tube(curve((mix(w, base, .3) + n * .011, mix(base, p[0], .6) + n * .0105, p[0] + n * .0108, mix(p[0], p[1], .6) + n * .006), 10), profile((.0030, .0026, .0028, .0014), 10), .004)   # sinews
    f.egg(w + a * .056 - n * .004, (.030, .024, .036), .016)
    f.egg(w + a * .068 - n * .020, (.022, .017, .028), .014, carve=True)                                             # hollow palm


def small_arms(f):
    s, e, w = J["sarm"], J["selbow"], J["shand"]
    f.egg(s, (.024, .022, .024), .022); f.tube((s, mix(s, e, .45), e), (.0170, .0118, .0135), .014)
    f.bundle((s + V(.004, .012, .006), mix(s, e, .5) + V(.006, .006, 0), e + V(.002, 0, .010)), (.005, .0085, .003), (.0035, .0056, .003), 5, .005, .5, 101)
    f.egg(e + V(-.004, .006, -.006), (.0120, .0110, .0120), .008)
    f.tube((e, mix(e, w, .5), w), (.0108, .0088, .0080), .010); f.tube((e + V(0, .004, -.008), mix(e, w, .5) + V(.004, .004, -.008), w + V(.006, .002, -.007)), (.0070, .0052, .0056), .007)
    f.bundle((e + V(.004, .002, .006), mix(e, w, .35) + V(.002, .004, .007), w + V(0, .002, .004)), (.004, .0072, .002), (.003, .0048, .002), 5, .005, .5, 102)
    f.egg((.189, .0150, 1.292), (.0255, .0085, .036), .010); f.egg(w + V(.006, -.010, .012), (.0130, .0095, .0140), .010)
    fs = small_fingers()
    for name, p in fs.items():
        finger(f, p, (.0074, .0060, .0053, .0040) if name != "thumb" else (.0082, .0066, .0048), .003)
        if name != "thumb": f.tube(curve((w + V(.010, .004, .010), mix(w, p[0], .6) + V(0, .006, 0), p[0] + V(0, .0068, 0)), 7), profile((.0020, .0019, .0018), 7), .003)


def leg(f):
    h, k, a, b = (J[i] for i in ("hip", "knee", "hock", "ball"))
    f.egg(h + V(0, .018, .004), (.044, .040, .050), .04); f.tube(curve((h, mix(h, k, .5) + V(.006, .004, 0), k), 8), profile((.040, .030, .028), 8), .03)
    for i, (x, y, s) in enumerate(((.040, -.020, 111), (.050, .004, 112), (.036, .030, 113))):
        f.bundle((h + V(x - .006, y, .02), mix(h, k, .45) + V(x + .004, y, 0), k + V(.027, y * .45, .050), k + V(.034, y * .22, .012)), (.010, .0185, .0060, .0015), (.0065, .0112, .0056, .0026), 6, .008, .45, s)
    for y, s in ((-.018, 115), (.022, 116)):
        f.bundle((h + V(-.044, y, -.02), mix(h, k, .48) + V(-.038, y, 0), k + V(-.030, y * 1.1, .018), k + V(-.016, y * 1.15, -.040)), (.012, .0190, .0060, .0015), (.007, .0112, .0054, .0026), 6, .008, .4, s)
    f.bundle((h + V(.006, -.060, -.02), mix(h, k, .42) + V(.002, -.040, 0), k + V(.006, -.030, .03), k + V(.010, -.026, -.030)), (.012, .0180, .0055, .0015), (.007, .0110, .0050, .0026), 6, .010, .4, 118)
    f.egg(k + V(.022, 0, .004), (.019, .022, .026), .010)
    for y in (-.022, .022): f.egg(k + V(-.002, y, -.004), (.019, .013, .022), .012)
    f.tube((k + V(.026, 0, -.024), mix(k, a, .25) + V(.022, 0, 0)), (.0062, .0074), .008)                              # cord under the kneecap
    f.tube((k + V(.006, -.003, -.02), mix(k, a, .5) + V(.014, -.003, .006), a + V(.010, -.002, .010)), (.0190, .0140, .0140), .014)
    for y, s in ((-.014, 121), (.014, 122)):
        f.bundle((k + V(-.020, y * 1.2, .010), mix(k, a, .32) + V(-.030, y * 1.15, -.010), mix(k, a, .74) + V(-.026, y * .5, -.012), a + V(-.030, 0, .010)), (.008, .0165, .0070, .003), (.0060, .0100, .0054, .0036), 7, .007, .35, s)
    f.bundle((k + V(.006, .022, -.012), mix(k, a, .35) + V(.014, .020, 0), a + V(.014, .012, .02)), (.005, .0100, .003), (.004, .0066, .003), 5, .006, .4, 124)
    f.tube(curve((mix(k, a, .60) + V(-.030, 0, -.016), mix(k, a, .82) + V(-.036, 0, -.012), a + V(-.030, 0, -.002)), 8), profile((.0060, .0070, .0094), 8), .006)
    f.egg(a + V(-.022, 0, -.004), (.018, .016, .021), .012); f.egg(a, (.021, .023, .023), .012)
    f.tube((a, mix(a, b, .5), b), (.0175, .0138, .0190), .014)
    for y in (-.011, .000, .011): f.tube(curve((a + V(.018, y * .7, .006), mix(a, b, .5) + V(.0150, y, .004), b + V(.018, y * 1.5, .014)), 9), profile((.0042, .0038, .0046), 9), .005)
    f.tube(curve((a + V(-.030, 0, -.014), mix(a, b, .5) + V(-.0165, 0, 0), b + V(-.018, 0, .010)), 9), profile((.0066, .0046, .0060), 9), .006)
    for name, p in toes().items():
        r = (.0170, .0135, .0118, .0070) if name != "spur" else (.0120, .0092, .0050)
        finger(f, p, r, .008)
        if name != "spur":
            f.egg(p[1] - V(0, 0, .009), (.018, .013, .008), .008); f.egg(p[2] - V(0, 0, .005), (.016, .012, .008), .008)
            f.tube(curve((mix(p[0], p[1], -.1) + V(0, 0, .015), p[1] + V(0, 0, .0128), p[2] + V(0, 0, .0105)), 8), profile((.0036, .0032, .0018), 8), .004)
    f.egg(b + V(-.002, 0, -.018), (.030, .034, .022), .016)


def slope(f, p):
    """Distance and outward direction of the skin at a point."""
    i = np.clip(np.round((p - f.low) / f.h).astype(int), 1, f.n - 2); d = f.d; x, y, z = i
    return d[x, y, z], unit(V(d[x + 1, y, z] - d[x - 1, y, z], d[x, y + 1, z] - d[x, y - 1, z], d[x, y, z + 1] - d[x, y, z - 1]) + 1e-9)


def onto(f, p, times=6):
    for _ in range(times): d, g = slope(f, p); p = p - g * np.clip(d, -.02, .02)
    return p


def seams(f):
    """Where the body was put together: a stitched ring round each human shoulder, a long seam down the belly, old cuts."""
    out = []; s = J["sarm"]; ax = unit(J["selbow"] - s); u = unit(np.cross(ax, V(0, 0, 1))); v = np.cross(ax, u); o = s + ax * .010
    ring = [onto(f, o + (u * np.cos(a) + v * np.sin(a)) * .030) for a in np.linspace(0, 2 * np.pi, 34)]; ring = np.array([p for p in ring if p[1] > .03]); out.append((ring, .0024, 1))
    out.append((np.array([onto(f, V(.13, .0105 + .004 * np.sin(z * 90), z)) for z in np.linspace(1.215, 1.015, 40)]), .0024, 1))
    s1, e, w, h, k, a = (J[i] for i in ("arm", "elbow", "hand", "hip", "knee", "hock"))
    for p0, p1, off, wide, stitched in ((mix(s1, e, .30), mix(s1, e, .72), V(.05, .01, .02), .0017, 0), (mix(e, w, .12), mix(e, w, .50), V(.05, -.02, 0), .0019, 1), (mix(h, k, .25), mix(h, k, .70), V(-.03, .07, 0), .0021, 1), (mix(k, a, .15), mix(k, a, .55), V(-.01, .06, 0), .0017, 0), (V(.06, .05, 1.43), V(.02, .12, 1.36), V(.06, .03, 0), .0016, 0)):
        n = 26; out.append((np.array([onto(f, mix(p0, p1, t) + off * (1 + .25 * np.sin(t * 5))) for t in np.linspace(0, 1, n)]), wide, stitched))
    for line, wide, stitched in out:
        m = len(line) * 2; L = curve(line, m); G = np.array([slope(f, p)[1] for p in L]); f.tube(L + G * wide * .15, profile((wide * .8, wide * 1.9, wide * 1.9, wide * .8), m), .004, mirror=False); f.tube(L + G * wide * 1.15, profile((wide * .2, wide * .72, wide * .72, wide * .2), m), .0016, mirror=False, carve=True)
        if stitched:
            T = np.gradient(L, axis=0); far = np.concatenate(([0], np.cumsum(np.linalg.norm(np.diff(L, axis=0), axis=1))))
            for d in np.arange(.005, far[-1] - .003, .0082):
                i = int(np.searchsorted(far, d)); i = min(i, m - 1); side = unit(np.cross(T[i], G[i])); q = [onto(f, L[i] + side * x + unit(T[i]) * x * .25, 4) + G[i] * y for x, y in ((-.0066, -.0006), (-.0045, .0012), (0, .0021), (.0045, .0012), (.0066, -.0006))]; f.tube(curve(q, 9), .00095, .0006, mirror=False)
    return out


def veins(f):
    """Thin lines that wander over the skin where it is tight over muscle."""
    rng = np.random.default_rng(7)
    grad = lambda p: slope(f, p)
    s, e, w = J["arm"], J["elbow"], J["hand"]; h, k, a = J["hip"], J["knee"], J["hock"]; n = 0
    for p0, p1, r0, many, size in ((mix(s, e, .15), mix(e, w, -.05), .05, 5, .0021), (mix(e, w, .05), mix(e, w, 1.25), .04, 6, .0020), (mix(h, k, .15), mix(h, k, .95), .08, 6, .0023), (mix(k, a, .1), mix(k, a, 1.0), .05, 6, .0022),
                                   (V(.0, .08, 1.04), V(.05, .05, 1.24), .10, 4, .0018), (V(.05, .05, 1.53), V(.10, .05, 1.66), .05, 3, .0018), (V(.06, .10, 1.36), V(.11, .16, 1.18), .03, 3, .0014)):
        for _ in range(many):
            t = unit(p1 - p0); o = np.cross(t, rng.normal(size=3)); o = unit(o); p = p0 + o * r0; go = t.copy(); line = []
            for _ in range(int(np.linalg.norm(p1 - p0) / .006)):
                for _ in range(3): d, g = grad(p); p = p - g * min(max(d, -.02), .02)
                line.append(p.copy()); go = unit(go * .80 + t * .22 + rng.normal(size=3) * .20); go = unit(go - g * (go @ g)); p = p + go * .006
                if p[1] < 0: break
            if len(line) > 6: f.tube(curve(line[::2], len(line)), profile((size * .5, size, size * .9, size * .4), len(line)) - .0002, .0026, mirror=False); n += 1
    return n


COLLAR = curve(((.070, 0, 1.485), (.050, .090, 1.506), (-.030, .118, 1.528), (-.085, .060, 1.545), (-.098, 0, 1.55)), 14), profile((.020, .024, .030, .034, .036), 14)
RIM = lambda x: 1.500 + np.clip((.07 - x) * .16, 0, .04)          # the collar is open below this height


def grown(f):
    """Where the body runs into the collar, its skin has crept over the edge: a ragged scar, as when a tree swallows a fence."""
    s, d = f.tube_of(*COLLAR, .03, ((0, 0, 1), .85)); x, y, z = f.at(s); have = f.d[s]; X, Y, Z = np.broadcast_arrays(x, y, z); most = lambda a, b, k: np.maximum(a, b) + np.maximum(k - np.abs(a - b), 0) ** 2 / (4 * k)
    shell = most(d, RIM(x) - z, .003); creep = .0065 + .0050 * noise(X, Y, Z, .013, 17) + .0025 * noise(X, Y, Z, .005, 18); f.join(s, most(have - creep, np.abs(shell) - .0034, .004).astype(np.float32), .007)


def flesh(h=.004):
    f = Field((-.200, 0, -.020), (.265, .735, 1.895), h, reach=.052)
    for part in (torso, neck, head, arm, hands, small_arms, leg, grown): part(f)
    f.seams = seams(f); smooth = f.d.copy(); veins(f); smooth -= f.d; f.vein = smooth.astype(np.float16); del smooth
    f.rough(.050, .0016, 1, .007); f.rough(.016, .0009, 2, .007); f.rough(.0065, .0005, 3, .007)
    return f


def face(h=.0011):
    """Neck and head once more, much finer. The mask hides everything above the cheeks."""
    f = Field((-.085, 0, 1.560), (.262, .135, 1.770), h, reach=.052); neck(f); head(f)
    lines = [((.196, .046, 1.690), (.176, .056, 1.668), (.160, .056, 1.640)), ((.206, .040, 1.688), (.196, .046, 1.664), (.184, .042, 1.636)), ((.150, .064, 1.700), (.140, .062, 1.676), (.134, .056, 1.650)), ((.220, .020, 1.634), (.205, .030, 1.630), (.180, .038, 1.638)), ((.226, .006, 1.640), (.222, .018, 1.645), (.212, .028, 1.645))]
    for l in lines: L = curve([onto(f, V(*p)) for p in l], 12); G = np.array([slope(f, p)[1] for p in L]); f.tube(L + G * .0009, profile((.0002, .0013, .0002), 12), .0022, mirror=False, carve=True)          # drawn skin
    for z in np.linspace(1.575, 1.630, 7):                                                                                   # creases across the throat
        L = np.array([onto(f, V(.075 + .07 * np.cos(a) + (z - 1.6) * .6, .07 * np.sin(a), z + .004 * np.sin(a * 3 + z * 300))) for a in np.linspace(.15, 1.6, 20)]); G = np.array([slope(f, p)[1] for p in L]); f.tube(L + G * .0008, profile((.0002, .0012, .0002), 20), .0024, mirror=False, carve=True)
    f.rough(.050, .0016, 1, .005); f.rough(.016, .0009, 2, .005); f.rough(.0065, .0005, 3, .005); f.rough(.0032, .00022, 4, .004)
    return f
