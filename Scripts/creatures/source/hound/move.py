"""The Hound's movements, at 30 frames a second, worked out from a few rules: where each claw stands, where the body is, and how the face opens.
Inside Blender: move.py  -> made/hound_moves.blend with the actions Idle, Walk, Run, Attack, Death and Reveal (and one claw-slip check each)."""
import sys, os, time; HERE = os.path.dirname(os.path.abspath(__file__)); sys.path[:0] = [HERE, os.path.dirname(HERE)]
import bpy, math, numpy as np, body
from mathutils import Matrix, Vector, Euler, Quaternion
J = {k: Vector(v) for k, v in body.J.items()}; MADE = os.path.join(HERE, "made"); FPS = 30
ease = lambda t: (lambda x: x * x * (3 - 2 * x))(min(max(t, 0.0), 1.0)); sin, cos, pi = math.sin, math.cos, math.pi


def keys(t, *pairs):
    """A value that passes smoothly through (time, value) pairs."""
    if t <= pairs[0][0]: return pairs[0][1]
    for (a, x), (b, y) in zip(pairs, pairs[1:]):
        if t <= b: return x + (y - x) * ease((t - a) / (b - a))
    return pairs[-1][1]


class Pose:
    """Everything that can be set for one frame. Angles in degrees, places in metres, as differences from the rest."""
    def __init__(s):
        s.pelvis = [0, 0, 0]; s.pelvis_turn = [0, 0, 0]                          # roll, pitch (+ nose down), yaw
        s.spine = [[0, 0, 0] for _ in range(3)]; s.neck = [[0, 0, 0] for _ in range(2)]; s.head = [0, 0, 0]; s.face = [0, 0]
        s.hand = [[0, 0, 0], [0, 0, 0]]; s.hand_pitch = [0, 0]; s.claw = [0, 0]; s.shoulder = [[0, 0, 0], [0, 0, 0]]; s.elbow = [[0, 0, 0], [0, 0, 0]]
        s.foot = [0, 0, 0]; s.foot_pitch = 0; s.toes = 0


def turn(r, p, y): return Euler((math.radians(r), math.radians(p), math.radians(y)), "XYZ").to_matrix().to_4x4()


class Body:
    """Puts a Pose on the bones. All turns are about the world's axes through each joint; limbs reach by two-bone geometry."""
    def __init__(s, rig):
        s.rig = rig; s.rest = {b.name: b.matrix_local.copy() for b in rig.data.bones}; s.up = {b.name: b.parent.name if b.parent else None for b in rig.data.bones}; s.order = [b.name for b in rig.data.bones]

    def about(s, point, m): return Matrix.Translation(point) @ m @ Matrix.Translation(-point)

    def reach(s, root, end, pole, a, b):
        """The middle joint of a limb whose two parts are a and b long."""
        d = end - root; n = min(max(d.length, abs(a - b) + 1e-4), (a + b) * 0.9995); u = d.normalized(); x = (a * a - b * b + n * n) / (2 * n); h = math.sqrt(max(a * a - x * x, 0)); q = pole - root; q = (q - u * q.dot(u)).normalized(); return root + u * x + q * h, root + u * n

    def swing(s, a0, b0, a1, b1, pole0, pole1):
        """The movement that carries the bone a0-b0 to a1-b1 and keeps its bending side."""
        def frame(a, b, p): y = (b - a).normalized(); z = (p - a); z = (z - y * z.dot(y)).normalized(); x = y.cross(z); m = Matrix((x, y, z)).transposed().to_4x4(); m.translation = a; return m
        return frame(a1, b1, pole1) @ frame(a0, b0, pole0).inverted()

    def put(s, p):
        M = {"root": Matrix()}; c = s.rest
        M["pelvis"] = Matrix.Translation(Vector(p.pelvis)) @ s.about(J["pelvis"], turn(*p.pelvis_turn))
        for i, n in enumerate(("spine_01", "spine_02", "spine_03")): M[n] = M[("pelvis", "spine_01", "spine_02")[i]] @ s.about(c[n].translation, turn(*p.spine[i]))
        for i, n in enumerate(("neck_01", "neck_02")): M[n] = M[("spine_03", "neck_01")[i]] @ s.about(c[n].translation, turn(*p.neck[i]))
        M["head"] = M["neck_02"] @ s.about(c["head"].translation, turn(*p.head))
        for i, n in enumerate(("_l", "_r")):
            sign = 1 if i == 0 else -1; m1 = lambda v: Vector((v[0], v[1] * sign, v[2])); h = c["face" + n]; axis = (h.to_3x3() @ Vector((0, 1, 0))).normalized()
            M["face" + n] = M["head"] @ s.about(h.translation, Matrix.Rotation(math.radians(p.face[i]) * sign, 4, axis))
            S, E, W, K = (m1(J[k]) for k in ("shoulder", "elbow", "wrist", "palm"))
            M["clavicle" + n] = M["spine_03"] @ Matrix.Translation(Vector(p.shoulder[i])); S1 = M["clavicle" + n] @ S
            grip = Matrix.Translation(Vector(p.hand[i])) @ s.about(K - Vector((0, 0, K.z)), turn(0, p.hand_pitch[i], 0)); W1 = grip @ W; pole = M["spine_03"] @ (E + Vector((-0.25, 0.10 * sign, 0.35))) + Vector(p.elbow[i])
            E1, W2 = s.reach(S1, W1, pole, (E - S).length, (W - E).length); pole0 = E + Vector((-0.25, 0.10 * sign, 0.35))
            M["upperarm" + n] = s.swing(S, E, S1, E1, W, W2); M["lowerarm" + n] = s.swing(E, W, E1, W2, S, S1); M["hand" + n] = Matrix.Translation(W2 - W1) @ grip
            for k in range(4): b = c[f"claw_{k + 1}{n}"]; side = (b.to_3x3() @ Vector((0, 1, 0))).cross(Vector((0, 0, 1))).normalized(); M[f"claw_{k + 1}{n}"] = M["hand" + n] @ s.about(b.translation, Matrix.Rotation(math.radians(-p.claw[i]), 4, side))
        H, N, C, B = (Vector((J[k].x, 0, J[k].z)) for k in ("hip", "knee", "hock", "ball")); H1 = M["pelvis"] @ H; foot = Matrix.Translation(Vector(p.foot)) @ s.about(B - Vector((0, 0, B.z)), turn(0, p.foot_pitch, 0)); C1 = foot @ C
        N1, C2 = s.reach(H1, C1, H1 + Vector((1.2, 0, -0.35)), (N - H).length, (C - N).length); M["thigh"] = s.swing(H, N, H1, N1, C, C2); M["calf"] = s.swing(N, C, N1, C2, H, H1); M["foot"] = Matrix.Translation(C2 - C1) @ foot
        M["toes"] = M["foot"] @ s.about(c["toes"].translation, turn(0, p.toes, 0)); return M

    def key(s, M, frame):
        for n in s.order:
            b = s.rig.pose.bones[n]; world = M[n] @ s.rest[n]; up = s.up[n]; local = s.rest[n].inverted() @ (s.rest[up] @ (M[up] @ s.rest[up]).inverted() if up else Matrix()) @ world
            at, q, _ = local.decompose(); b.rotation_mode = "QUATERNION"
            if s.last.get(n) and s.last[n].dot(q) < 0: q.negate()
            s.last[n] = q.copy(); b.location, b.rotation_quaternion = at, q; b.keyframe_insert("rotation_quaternion", frame=frame)
            if up is None or at.length > 1e-5 or n in ("pelvis", "clavicle_l", "clavicle_r"): b.keyframe_insert("location", frame=frame)

    def clip(s, name, seconds, rule):
        n = round(seconds * FPS); a = bpy.data.actions.new(name); a.use_fake_user = True; s.rig.animation_data_create(); s.rig.animation_data.action = a; s.last = {}; low = 9
        for f in range(n + 1):
            p = rule(f / FPS, f / n)
            for _ in range(2):                                                    # no claw goes into the ground
                M = s.put(p)
                for i, (sd, m) in enumerate((("_l", 1), ("_r", -1))): p.hand[i][2] += max(0, -min((M[f"claw_{k + 1}{sd}"] @ Vector((tip[0], tip[1] * m, tip[2]))).z for k, (_, tip) in enumerate(body.CLAWS)))
                p.foot[2] += max(0, -min((M["toes"] @ Vector(c)).z for _, _, c in body.HIND))
            M = s.put(p); s.key(M, f + 1)
            for sd, m in (("_l", 1), ("_r", -1)):
                for k, (_, tip) in enumerate(body.CLAWS): low = min(low, (M[f"claw_{k + 1}{sd}"] @ Vector((tip[0], tip[1] * m, tip[2]))).z)
        print("MOVE", name, n + 1, "pictures, lowest claw", round(low * 1000), "mm", flush=True); return a


def idle(t, u):
    """It stands nearly still and listens. Then the head jerks, and the face almost opens."""
    p = Pose(); w = 2 * pi * u; breath = sin(2 * w); p.pelvis = [0.012 * sin(w), 0.016 * sin(w), -0.035 + 0.006 * breath]; p.pelvis_turn = [1.5 * sin(w), -1 + 0.8 * breath, 0]
    p.spine = [[0, 2, 0], [0, 1.6 * breath, 1.5 * sin(w)], [0, -2.2 * breath - 1, 0]]; p.neck = [[0, 7 + 1.5 * breath, 4 * sin(w)], [0, 5, 6 * sin(w + 0.4)]]; look = keys(t, (0, 0), (0.55, 0), (0.66, 1), (1.55, 1), (1.64, -0.75), (2.75, -0.6), (3.6, 0), (4, 0))
    shake = (sin(t * 71) + sin(t * 97)) * 0.5 * keys(t, (1.9, 0), (2.05, 1), (2.45, 1), (2.6, 0)); p.head = [27 * look + 2.5 * shake, -7 + 3 * abs(look), 9 * look + 2 * shake]; gap = keys(t, (1.95, 0), (2.10, 9), (2.22, 4), (2.34, 13), (2.6, 0)); p.face = [gap + 1.2 * shake, gap - 1.2 * shake]
    for i in (0, 1): p.shoulder[i] = [0, 0, 0.006 * breath]; tap = keys(t, (2.9 + i * 0.18, 0), (2.97 + i * 0.18, 1), (3.10 + i * 0.18, 0)); p.claw[i] = -26 * tap
    return p


def stride(q, stand, reach, lift, back=0.0):
    """One claw's way: on the ground it goes back evenly, in the air it swings forward. q 0..1, stand = share on the ground."""
    q %= 1
    if q < stand: return reach * (0.5 - q / stand) + back, 0.0, 0.0
    v = (q - stand) / (1 - stand); return reach * (-0.5 + ease(v)) + back, lift * sin(pi * v) ** 0.9, sin(pi * v)


def walk(t, u):
    """Hunting: the chest hangs between the arms, every claw is set down with care, the face stays still and level."""
    p = Pose(); w = 2 * pi * u; a = [stride(u + d, 0.66, 0.50, 0.17, 0.02) for d in (0.0, 0.5)]; h = [stride(u * 2 + 0.30, 0.55, 0.208, 0.10, 0.02)][0]
    for i in (0, 1): x, z, v = a[i]; p.hand[i] = [x, (0.02 - 0.05 * v) * (1, -1)[i], z]; p.hand_pitch[i] = 38 * v; p.claw[i] = 34 * v; p.shoulder[i] = [0.035 * x / 0.25, 0, 0.022 * (1 - v)]; p.elbow[i] = [0, 0, 0.12 * v]
    p.foot = [h[0], 0, h[1]]; p.foot_pitch = 34 * h[2] + 8; p.toes = -14 * h[2]; side = sin(w + 0.35)
    p.pelvis = [0, 0.018 * side, -0.085 + 0.012 * cos(4 * pi * u + 1)]; p.pelvis_turn = [3.0 * side, 1.5 * sin(4 * pi * u), 3 * side]; p.spine = [[2 * side, 2, 2 * side], [-3 * side, 1, -4 * side], [-5 * side, 2 + 1.2 * sin(4 * pi * u), -4 * side]]
    p.neck = [[2 * side, 9, 2 * side], [2 * side, 5, 2 * side]]; p.head = [1.5 * side, -17 - 1.2 * sin(4 * pi * u), 1.5 * side]; return p


def run(t, u):
    """Bounding: both arms strike down almost together and pull the ground back, the single hind leg swings through between them and throws the body forward."""
    p = Pose(); w = 2 * pi * u; flex = sin(w - 0.5)
    for i, d in enumerate((0.03, -0.06)): x, z, v = stride(u + d, 0.36, 0.98, 0.34, 0.12); p.hand[i] = [x, (0.03 - 0.08 * v) * (1, -1)[i], z]; p.hand_pitch[i] = 62 * v ** 1.4 * (1 if (u + d) % 1 < 0.75 else 0.45); p.claw[i] = 46 * v; p.shoulder[i] = [0.055 * x / 0.5, 0, 0.018]; p.elbow[i] = [-0.1 * v, 0, 0.16 * v]
    x, z, v = stride(u + 0.50, 0.34, 0.86, 0.19, 0.16); p.foot = [x, 0, z]; p.foot_pitch = 54 * v + 14; p.toes = -26 * v
    p.pelvis = [0.03 * sin(w), 0, -0.065 + 0.062 * cos(2 * pi * (u - 0.84))]; p.pelvis_turn = [1.5 * sin(w), 13 * flex, 0]; p.spine = [[0, 9 * flex, 0], [0, -10 * flex, 2 * sin(w)], [0, -13 * flex + 2, 0]]; p.neck = [[0, 6 * flex + 11, 0], [0, 5 * flex + 7, 0]]; p.head = [3 * sin(w), -13 - 8 * flex, 0]
    g = 11 + 5 * sin(2 * w); p.face = [g, g]; return p


def attack(t, u):
    """It draws back, the face opens, and only then it strikes."""
    p = Pose(); back = keys(t, (0, 0), (0.34, 1), (0.50, 1), (0.63, 0), (1.3, 0)); go = keys(t, (0.48, 0), (0.64, 1), (0.82, 1), (1.3, 0)); shake = (sin(t * 83) + sin(t * 61)) * 0.5
    p.pelvis = [-0.16 * back + 0.24 * go, 0, -0.10 * back - 0.02 * go]; p.pelvis_turn = [0, -17 * back + 9 * go, 0]; p.spine = [[0, -7 * back + 4 * go, 0], [0, -9 * back + 5 * go, 0], [0, -10 * back + 9 * go, 0]]; p.neck = [[0, -12 * back + 12 * go, 0], [0, -10 * back + 2 * go, 0]]
    p.head = [3 * shake * back, 17 * back - 50 * go, 2 * shake * back]; f = keys(t, (0.10, 0), (0.20, 14), (0.27, 10), (0.44, 74), (0.64, 80), (0.71, 6), (0.80, 20), (0.88, 4), (1.15, 0)); p.face = [f + 2.5 * shake * back, f - 2.5 * shake * back]
    for i, d in enumerate((0.0, 0.05)):
        s = (1, -1)[i]; up = keys(t, (0.10 + d, 0), (0.40 + d, 1), (0.50 + d, 1), (0.62 + d, 0)); hit = keys(t, (0.50 + d, 0), (0.62 + d, 1), (0.84, 1), (1.05, 0.5), (1.27, 0)); arc = keys(t, (0.84 + d, 0), (1.03 + d, 1), (1.24 + d, 0))
        p.hand[i] = [0.16 * up + 0.50 * hit, (0.10 * up - 0.19 * hit) * s, 0.56 * up + 0.10 * arc + 0.02 * hit]; p.hand_pitch[i] = -48 * up + 16 * hit * (1 - arc); p.claw[i] = -22 * up + 8 * hit; p.elbow[i] = [0, 0.05 * s * up, 0.20 * up]; p.shoulder[i] = [0.05 * hit - 0.02 * up, 0, 0.03 * up]
    return p


def death(t, u):
    """A jerk, one arm gives way, it falls on its side; last of all the face falls open and lies still."""
    p = Pose(); jolt = keys(t, (0, 0), (0.10, 1), (0.30, 0.3), (0.5, 0)); d = keys(t, (0.22, 0), (0.78, 1)); d *= d; hop = 0.025 * max(0, sin(pi * (t - 0.80) / 0.24)) if 0.80 < t < 1.04 else 0; rest = keys(t, (0.78, 0), (1.35, 1)); twitch = sin(t * 58) * keys(t, (1.30, 0), (1.36, 1), (1.48, 0), (1.72, 0), (1.76, 0.7), (1.84, 0))
    p.pelvis = [-0.06 * jolt + 0.02 * d, -0.13 * d, -0.065 * jolt - 0.46 * d + hop]; p.pelvis_turn = [62 * d, -7 * jolt + 3 * d, 9 * d]; p.spine = [[7 * d, -6 * jolt + 3 * d, 4 * d], [7 * d, -7 * jolt + 4 * d, 5 * d], [7 * d, -8 * jolt + 6 * d, 6 * d]]
    p.neck = [[-4 * d, -22 * jolt + 9 * d, 12 * d], [-8 * d, -18 * jolt + 13 * d, 13 * d]]; p.head = [-12 * d + 3 * twitch, 16 * jolt + 10 * d, 8 * d]; f = 34 * jolt + keys(t, (0.62, 0), (0.84, 22), (1.00, 14), (1.75, 46)); p.face = [f + 2 * twitch, f * 0.72]
    p.hand[0] = [0.10 * jolt + 0.13 * d, 0.09 * d, 0.16 * jolt + 0.035 * d + hop]; p.hand[1] = [-0.30 * d, 0.17 * d, 0.03 * sin(pi * min(d, 1)) + 0.02 * d]; p.hand_pitch = [-20 * jolt + 24 * d, 42 * d]; p.claw = [24 * jolt + 36 * rest + 8 * twitch, 42 * rest]
    p.elbow = [[0, 0.5 * d, -0.55 * d], [0, -0.35 * d, -0.9 * d]]; p.foot = [-0.12 * d, 0.12 * d, 0.03 * d]; p.foot_pitch = 22 * d + 10 * jolt; p.toes = -16 * rest + 6 * twitch; return p


def reveal(t, u):
    """For scenes: it sits turned away like somebody who does not answer. Slowly the closed face comes round; it listens, and then it opens."""
    p = Pose(); breath = sin(2 * pi * t / 2.5) * keys(t, (0, 1), (2.9, 1), (3.1, 0), (5, 0)); away = keys(t, (0, 1), (1.3, 1), (2.7, 0), (5, 0)); start = keys(t, (1.20, 0), (1.27, 1), (1.45, 0.3), (1.7, 0)); wide = keys(t, (3.45, 0), (3.95, 1), (5, 1)); shake = (sin(t * 75) + sin(t * 101)) * 0.5 * keys(t, (3.05, 0), (3.20, 0.5), (3.45, 1), (4.1, 0.55), (5, 0.45))
    p.pelvis = [-0.05 * away + 0.07 * wide, 0, -0.10 + 0.006 * breath + 0.05 * wide]; p.pelvis_turn = [0, 3 * away - 4 * wide, 0]; p.spine = [[0, 3, -4 * away], [0, 2 + 1.5 * breath, -6 * away], [0, 3 * away - 2 * breath - 4 * wide, -8 * away]]
    p.neck = [[0, 9 * away - 3 * start + 7 - 5 * wide, -17 * away], [0, 6 * away + 5, -17 * away]]; tilt = keys(t, (2.2, 0), (2.95, 1), (3.35, 1), (3.6, 0)); p.head = [-20 * tilt + 3 * shake, 15 * away - 9 * start - 6 - 5 * wide, -22 * away + 7 * tilt + 2 * shake]
    f = keys(t, (3.05, 0), (3.18, 11), (3.32, 5), (3.72, 62), (4.0, 76), (4.5, 70), (5, 74)); p.face = [f + 2 * shake, f - 2 * shake]
    for i in (0, 1): p.shoulder[i] = [0, 0, 0.006 * breath + 0.02 * away]; tap = keys(t, (2.75 + i * 0.16, 0), (2.82 + i * 0.16, 1), (2.95 + i * 0.16, 0)); p.claw[i] = -26 * tap - 10 * wide; p.hand[i] = [0.02, 0.07 * (1, -1)[i], 0]; p.elbow[i] = [-0.05, (1.15 - 0.85 * wide) * (1, -1)[i], -0.30 * (1 - wide)]
    return p


CLIPS = dict(Idle=(4.0, idle), Walk=(1.4, walk), Run=(0.6, run), Attack=(1.3, attack), Death=(2.0, death), Reveal=(5.0, reveal))
if __name__ == "__main__":
    t0 = time.time(); bpy.ops.wm.open_mainfile(filepath=os.path.join(MADE, "hound.blend")); b = Body(bpy.data.objects["Hound"]); bpy.context.scene.render.fps = FPS
    for n, (s, r) in CLIPS.items(): b.clip(n, s, r)
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(MADE, "hound_moves.blend")); print("MOVE done", round(time.time() - t0, 1), "s", flush=True)
