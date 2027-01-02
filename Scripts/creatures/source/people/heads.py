"""Our own people: every head is the same set of anatomical points, moved by what makes a person. Eyes are open and real balls behind real lids."""
import sys, os; HERE = os.path.dirname(os.path.abspath(__file__)); sys.path[:0] = [HERE, os.path.dirname(HERE)]
import numpy as np, face
from face import POINTS, EYE, BALL, MIDDLE
from sdf import Field, curve, profile
REAL = 0.0121                                                                          # an eye is 24 mm across


def moved(**m):
    """Changes the large form. Each rule pulls the points near a place: (centre, reach, shift)."""
    p = POINTS.copy(); g = lambda c, r: np.exp(-((p - (c[0], abs(c[1]), c[2])) ** 2).sum(1) / r ** 2)[:, None]
    wide, long_, deep = m.get("wide", 1), m.get("long", 1), m.get("deep", 1); low = p[:, 2] < 0
    for c, r, s in m.get("pull", ()): p = p + g(c, r) * np.array(s)
    p[:, 1] *= wide; p[:, 0] = (p[:, 0] - MIDDLE[0]) * deep + MIDDLE[0]; p[low, 2] *= long_; return p


WHO = dict(
    Lucian=dict(points=moved(wide=1.02, long=1.05, pull=(((-0.060, 0.049, -0.088), 0.030, (0.000, 0.0085, -0.0045)), ((-0.003, 0, -0.098), 0.022, (0.0050, 0, -0.0040)), ((-0.012, 0.018, -0.103), 0.016, (0.0020, 0.0050, -0.0010)), ((-0.033, 0.050, -0.050), 0.018, (-0.0015, -0.0055, 0)),
                                                       ((-0.0055, 0.025, 0.019), 0.018, (0.0042, 0, -0.0026)), ((0, 0, 0.018), 0.014, (0.0026, 0, 0)), ((-0.040, 0.060, -0.022), 0.018, (0.0010, 0.0035, 0)), ((-0.016, 0.0, 0.075), 0.03, (-0.0060, 0, 0)))),
                nose=1.14, nose_wide=1.10, lips=0.74, age=0.78, open=0.84, hood=0.9, tilt=0.0002, mouth=1.06, beard=0.5),
    Maya=dict(points=moved(wide=0.950, long=0.960, deep=0.975, pull=(((-0.0160, 0.0160, 0.000), 0.013, (0.0024, 0, 0)), ((-0.0150, 0.0200, -0.020), 0.016, (0.0016, 0, 0)), ((-0.088, 0.058, -0.070), 0.034, (0.000, -0.0060, 0.0050)), ((-0.050, 0.0635, -0.020), 0.022, (0.0010, 0.0010, 0)), ((-0.070, 0.050, -0.086), 0.045, (0.000, -0.0042, 0.0042)), ((-0.003, 0, -0.100), 0.024, (-0.0008, 0, 0.0030)), ((-0.014, 0.022, -0.104), 0.022, (0, -0.0036, 0.0022)), ((-0.0055, 0.025, 0.019), 0.022, (-0.0030, 0, 0.0016)),
                                                                     ((0, 0, 0.020), 0.020, (-0.0030, 0, 0)), ((-0.030, 0.050, -0.026), 0.018, (0.0018, 0.0014, 0.0016)), ((-0.018, 0.037, -0.050), 0.022, (0.0018, 0.0006, 0)), ((-0.016, 0, 0.070), 0.035, (0.0040, 0, 0)))),
              nose=0.80, nose_wide=0.74, nose_up=0.0030, mouth_up=0.0012, lips=1.10, age=0.10, open=1.16, hood=0.20, tilt=0.0011, mouth=0.94, beard=0),
    Ivo=dict(points=moved(wide=0.97, long=1.0, deep=0.99, pull=(((-0.070, 0.050, -0.086), 0.040, (0.000, -0.0030, 0.0010)), ((-0.0055, 0.025, 0.019), 0.020, (-0.0016, 0, 0.0010)), ((-0.018, 0.037, -0.050), 0.022, (0.0010, 0, 0)))),
             nose=0.98, nose_wide=0.94, lips=0.98, age=0.12, open=1.06, hood=0.35, tilt=0.0004, mouth=1.0, beard=0.15),
    Sael=dict(points=moved(wide=0.985, long=1.045, pull=(((-0.033, 0.050, -0.050), 0.022, (-0.0030, -0.0085, 0)), ((-0.018, 0.037, -0.050), 0.020, (-0.0035, -0.0015, 0)), ((-0.050, 0.060, 0.025), 0.022, (0, -0.0040, 0)), ((-0.030, 0.050, -0.026), 0.016, (0.0016, 0.0024, 0)), ((-0.0055, 0.025, 0.019), 0.018, (0.0022, 0, -0.0016)))),
              nose=1.20, nose_wide=0.98, lips=0.62, age=1.0, open=0.80, hood=1.0, tilt=-0.0004, mouth=1.04, beard=0.3),
    Survivor=dict(points=moved(wide=0.945, long=0.985, deep=0.975, pull=(((-0.070, 0.050, -0.086), 0.042, (0.000, -0.0030, 0.0024)), ((-0.033, 0.050, -0.050), 0.022, (-0.0026, -0.0070, 0)), ((-0.018, 0.037, -0.050), 0.018, (-0.0026, -0.0010, 0)), ((-0.030, 0.050, -0.026), 0.016, (0.0014, 0.0020, 0.0006)), ((-0.0055, 0.025, 0.019), 0.020, (-0.0016, 0, 0)), ((-0.003, 0, -0.100), 0.020, (0.0016, 0, 0.0010)))),
                  nose=1.00, nose_wide=0.90, lips=0.56, age=1.0, open=0.80, hood=1.0, tilt=-0.0003, mouth=0.94, beard=0),
    WalkerMan=dict(points=moved(wide=1.0, long=1.0, pull=(((-0.030, 0.050, -0.026), 0.018, (0.0012, 0.0022, 0.0004)), ((0.0, 0.010, -0.066), 0.016, (0.0026, 0, 0)), ((-0.0055, 0.025, 0.019), 0.018, (0.0012, 0, 0)), ((-0.040, 0.050, -0.070), 0.022, (0, 0.0016, 0)))),
                   nose=0.92, nose_wide=1.30, lips=1.14, age=0.58, open=0.92, hood=0.6, tilt=0.0002, mouth=1.08, beard=0.7),
    WalkerWoman=dict(points=moved(wide=0.985, long=0.955, deep=0.965, pull=(((-0.070, 0.050, -0.086), 0.042, (0.000, -0.0030, 0.0030)), ((-0.030, 0.050, -0.026), 0.020, (0.0020, 0.0026, 0.0006)), ((0, 0, 0.012), 0.018, (-0.0030, 0, 0)), ((-0.0055, 0.025, 0.019), 0.022, (-0.0024, 0, 0.0010)), ((-0.014, 0.022, -0.104), 0.022, (0, -0.0024, 0.0016)))),
                     nose=0.80, nose_wide=0.94, nose_up=0.0020, lips=0.96, age=0.40, open=0.90, hood=0.85, tilt=0.0015, mouth=0.96, beard=0))


def rims(a, m):
    """Upper and lower edge of the eye's opening, in height, for an angle round the ball (degrees)."""
    t = np.clip((a + 1) / 65.0, -1.15, 1.15); o = m["open"]; lean = m["tilt"] * t; return 0.0052 * o * (1 - np.abs(t + 0.10) ** 2.3) - 0.0004 + lean, -0.0040 * o * (1 - np.abs(t - 0.10) ** 2.0) - 0.0006 + lean


def eyes(f, m):
    f.egg(EYE, (BALL, BALL * 1.07, BALL * 0.98), 0.0080); on = face.on_ball
    t = np.linspace(-1, 1, 22); f.tube(on(-66, 82, 0.0046 - 0.0010 * m["hood"], -0.0042 + 0.0006 * m["hood"], 0.0012 + 0.0003 * m["hood"] + 0.0034 * t ** 4, 22), profile((0.0002, 0.0008, 0.0010, 0.0008, 0.0002), 22), 0.0026, carve=True)                 # the fold of the lid
    if m["hood"] > 0.5: f.tube(on(-30, 84, 0.0092, -0.0015, 0.0030), profile((0.0010, 0.0024, 0.0030, 0.0016), 14), 0.008)
    a = m["age"]; f.tube(on(-52, 52, -0.0122, 0.0028, 0.0020), profile((0.0002, 0.0004 + 0.0026 * a, 0.0002), 14), 0.0030 + 0.0070 * a); a > 0.25 and f.tube(curve(((-0.0135, 0.0165, -0.0115), (-0.0125, 0.0270, -0.0200), (-0.0175, 0.0390, -0.0190)), 9), profile((0.0005, 0.0003 + 0.0017 * a, 0.0002), 9), 0.0028 + 0.0072 * a, carve=True)
    f.egg((-0.0150, 0.0160, -0.0010), (0.0022, 0.0020, 0.0024), 0.0045, carve=True)
    s = f.box(EYE - 0.020, EYE + 0.020); x, y, z = f.at(s); dx, dy, dz = x - EYE[0], y - EYE[1], z - EYE[2]; ang = np.degrees(np.arctan2(dy, np.maximum(dx, 1e-5))); up, lo = rims(ang, m)
    gap = np.maximum(np.maximum(dz - up, lo - dz) * 0.9, np.abs(ang + 1) * 0.00021 - 65 * 0.00021); gap = np.maximum(gap, 0.0005 - dx); ball = np.sqrt(dx * dx + dy * dy + dz * dz) - (REAL + 0.00022)
    hole = np.minimum(ball, gap); k = 0.0009; h = f.d[s]; c = -hole; w = np.maximum(k - np.abs(h - c), 0) / k; f.d[s] = np.maximum(h, c) + w * w * k * 0.25
    f.egg((-0.0188, 0.0178, -0.0014), (0.0034, 0.0034, 0.0030), 0.0016); f.egg((-0.0166, 0.0196, -0.0016), (0.0019, 0.0017, 0.0016), 0.0012)                                                                                             # the small red corner


def shifted(f, by, do):
    """Builds a feature a little further along, because this person's face is there."""
    low, axes = f.low, f.axes; f.low = low - np.array(by); f.axes = [a - np.float32(s) for a, s in zip(axes, by)]; do(); f.low, f.axes = low, axes


def places(m):
    """How far this person's eyes, nose and mouth lie from the common place."""
    near = lambda c: m["points"][np.argmin(np.linalg.norm(POINTS - np.array(c), axis=1))] - POINTS[np.argmin(np.linalg.norm(POINTS - np.array(c), axis=1))]; e = near((-0.0195, 0.032, 0)); e[2] = 0
    return dict(eye=e, nose=near((-0.005, 0, -0.015)) * (1, 0, 1) + (0, 0, m.get("nose_up", 0)), mouth=near((0.002, 0, -0.065)) * (1, 0, 1) + (0, 0, m.get("mouth_up", 0)), ear=near((-0.085, 0.062, -0.040)) * (0, 1, 0))


def head(name, h=0.0009, speaks=False):
    m = dict(face.CALM, **WHO[name]); m["at"] = places(m); f = Field((-0.200, 0, -0.140), (0.034, 0.100, 0.126), h, 0.024); x, y, z = f.at((slice(None),) * 3); f.d[:] = face.Form(m["points"]).distance(x, y, z)
    for n, do in (("eye", lambda: eyes(f, m)), ("nose", lambda: face.nose(f, m)), ("mouth", lambda: face.mouth(f, m)), ("ear", lambda: face.ear(f))): shifted(f, m["at"][n], do)
    if speaks: import act; act.Lips(m).open(f)
    return f, m


def balls(f, at=(0, 0, 0)):
    """Puts the eyes into the picture (for a first look only)."""
    E = EYE + np.array(at); s = f.box(E - 0.013, E + 0.015); x, y, z = f.at(s); d = np.sqrt((x - E[0]) ** 2 + (y - E[1]) ** 2 + (z - E[2]) ** 2) - REAL; c = np.sqrt((x - E[0] - 0.0052) ** 2 + (y - E[1]) ** 2 + (z - E[2]) ** 2) - 0.0079; f.d[s] = np.minimum(f.d[s], np.minimum(d, c))
