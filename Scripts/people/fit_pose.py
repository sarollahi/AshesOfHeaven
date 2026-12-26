"""Moves a MakeHuman body into the pose and proportions of the game's skeleton.

All points are in the engine's own space: centimetres, +Y forward, +X the body's left, Z up. Both
skeletons stand with lowered arms, so little has to turn; what turns takes its share of the flesh
with it by the same skin weights the engine uses later.
"""
import numpy as np

SIDES = ("_l", "_r")
FINGERS = ("index", "middle", "ring", "pinky", "thumb")
# Which joint a bone points at. The rest have none and follow their parent.
NEXT = {"clavicle": "upperarm", "upperarm": "lowerarm", "lowerarm": "hand", "thigh": "calf", "calf": "foot", "foot": "ball"}
SPINE = ("spine_01", "spine_02", "spine_03", "spine_04", "spine_05")


def unit(v):
    return v / max(np.linalg.norm(v), 1e-9)


def turn(a, b):
    """The smallest rotation that takes direction a to direction b."""
    a, b = unit(a), unit(b)
    axis, cosine = np.cross(a, b), float(np.dot(a, b))
    k = np.array(((0, -axis[2], axis[1]), (axis[2], 0, -axis[0]), (-axis[1], axis[0], 0)))
    return np.eye(3) + k + k @ k / (1 + cosine)


def frame(along, side):
    """Three perpendicular directions, the first along the bone."""
    x = unit(along)
    y = unit(side - x * np.dot(side, x))
    return np.stack((x, y, np.cross(x, y)), 1)


def stretch(direction, along, across):
    d = unit(direction)
    return np.eye(3) * across + np.outer(d, d) * (along - across)


def smooth(t):
    t = np.clip(t, 0, 1)
    return t * t * (3 - 2 * t)


class Fit:
    """source: {bone: (head, tail)} of the person; target: {bone: joint} of the game's skeleton."""

    def __init__(self, source, target):
        s = {b: (np.array(h, float), np.array(t, float)) for b, (h, t) in source.items()}
        g = {b: np.array(p, float) for b, p in target.items()}
        self.game = g
        hips = (s["thigh_l"][0] + s["thigh_r"][0]) / 2
        game_hips = (g["thigh_l"] + g["thigh_r"]) / 2
        neck, game_neck = s["neck_01"][0], g["neck_01"]
        # One size for flesh everywhere: the person as tall as the skeleton.
        ground = min(s["ball_l"][0][2], s["ball_r"][0][2])
        self.size = size = (g["head"][2] - g["ball_l"][2]) / (s["head"][0][2] - ground)
        self.moves = {}

        def trunk(p):
            t = (p[2] - hips[2]) / (neck[2] - hips[2])
            lean = (game_hips[1] - hips[1] * size) * (1 - t) + (game_neck[1] - neck[1] * size) * t
            return np.array((p[0] * size, p[1] * size + lean, game_hips[2] + t * (game_neck[2] - game_hips[2])))

        def place(bone, turned, along, head_at, direction=None):
            d = s[bone][1] - s[bone][0] if direction is None else direction
            self.moves[bone] = (s[bone][0], turned @ stretch(d, along, size), np.asarray(head_at, float))

        upright = np.eye(3)
        for bone in ("pelvis", "spine_01", "spine_02", "spine_03"):
            a, b = s[bone]
            if bone == "spine_03":
                b = neck
            A, B = trunk(a), trunk(b)
            place(bone, turn(b - a, B - A), np.linalg.norm(B - A) / np.linalg.norm(b - a), A, b - a)
        a, b = neck, s["head"][0]
        place("neck_01", turn(b - a, g["head"] - game_neck), np.linalg.norm(g["head"] - game_neck) / np.linalg.norm(b - a), game_neck, b - a)
        place("head", upright, size, g["head"])
        self.twist = {}
        for side in SIDES:
            for chain in (("clavicle", "upperarm", "lowerarm"), ("thigh", "calf")):
                before = upright
                for name in chain:
                    a, b = s[name + side][0], s[NEXT[name] + side][0]
                    A, B = g[name + side], g[NEXT[name] + side]
                    before = turn(before @ (b - a), B - A) @ before
                    place(name + side, before, np.linalg.norm(B - A) / np.linalg.norm(b - a), A, b - a)
                    self.twist[name + side] = before
            a, b, A, B = s["foot" + side][0], s["ball" + side][0], g["foot" + side], g["ball" + side]
            up = np.array((0.0, 0.0, 1.0))
            foot = frame(B - A, up) @ frame(b - a, up).T
            place("foot" + side, foot, np.linalg.norm(B - A) / np.linalg.norm(b - a), A, b - a)
            forward = s["ball" + side][1] - b
            flat = np.array((B[0] - A[0], B[1] - A[1], 0.0))
            place("ball" + side, frame(flat, up) @ frame(np.array((forward[0], forward[1], 0.0)), up).T, size, B, forward)

            def knuckles(k):
                return k("index_01" + side) - k("pinky_01" + side)
            across, game_across = knuckles(lambda n: s[n][0]), knuckles(lambda n: g[n])
            a, b, A, B = s["hand" + side][0], s["middle_01" + side][0], g["hand" + side], g["middle_01" + side]
            hand = frame(B - A, game_across) @ frame(b - a, across).T
            place("hand" + side, hand, np.linalg.norm(B - A) / np.linalg.norm(b - a), A, b - a)
            for finger in FINGERS:
                last = hand
                for number in (1, 2, 3):
                    bone = "%s_%02d%s" % (finger, number, side)
                    if number < 3:
                        after = "%s_%02d%s" % (finger, number + 1, side)
                        b, B = s[after][0], g[after]
                        a, A = s[bone][0], g[bone]
                        last = turn(last @ (b - a), B - A) @ last
                        along = np.linalg.norm(B - A) / np.linalg.norm(b - a)
                    else:
                        a, b, A, along = s[bone][0], s[bone][1], g[bone], size
                    place(bone, last, along, A, b - a)
        self.hand = {side: self.moves["hand" + side][1] for side in SIDES}
        self.source = s

    def carry(self, points, weights):
        """Moves points; returns them with the turn of each, for what is bound to them."""
        moved, turned = np.zeros_like(points), np.zeros((len(points), 3, 3))
        total = np.zeros(len(points))
        for bone, w in weights.items():
            if bone not in self.moves:
                continue
            a, m, A = self.moves[bone]
            near = np.nonzero(w > 0)[0]
            if not len(near):
                continue
            share = w[near]
            total[near] += share
            moved[near] += share[:, None] * (A + (points[near] - a) @ m.T)
            turned[near] += share[:, None, None] * m
        total = np.maximum(total, 1e-9)
        return moved / total[:, None], turned / total[:, None, None]

    def engine_weights(self, points, weights, most=4):
        """The person's bones as the game's: the trunk is shared among five bones and the neck among two."""
        g, out = self.game, {}
        z = points[:, 2]
        for bone, w in weights.items():
            if bone not in self.moves or bone in ("spine_01", "spine_02", "spine_03", "neck_01"):
                continue
            out[bone] = out.get(bone, 0) + w
        trunk = sum(weights.get(b, np.zeros(len(points))) for b in ("spine_01", "spine_02", "spine_03"))
        above = [np.ones(len(points))]
        for lower, bone, reach in zip(SPINE, SPINE[1:], (4.0, 4.0, 5.0, 9.0)):
            above.append(smooth((z - g[bone][2] + reach) / (2 * reach)))
        above.append(np.zeros(len(points)))
        for k, bone in enumerate(SPINE):
            out[bone] = trunk * np.clip(above[k] - above[k + 1], 0, 1)
        neck = weights.get("neck_01", np.zeros(len(points)))
        upper = smooth((z - g["neck_02"][2] + 3.0) / 6.0)
        out["neck_01"], out["neck_02"] = neck * (1 - upper), neck * upper
        names = sorted(out)
        table = np.stack([out[b] for b in names], 1)
        order = np.argsort(-table, 1)[:, :most]
        share = np.take_along_axis(table, order, 1)
        share /= np.maximum(share.sum(1, keepdims=True), 1e-9)
        return names, order.astype(np.uint8), share


def normals(points, faces):
    """Smooth normals; faces are triangles that wind counter-clockwise seen from outside, in a right-handed space."""
    a, b, c = points[faces[:, 0]], points[faces[:, 1]], points[faces[:, 2]]
    face = np.cross(b - a, c - a)
    out = np.zeros_like(points)
    for corner in range(3):
        np.add.at(out, faces[:, corner], face)
    return out / np.maximum(np.linalg.norm(out, axis=1, keepdims=True), 1e-9)
