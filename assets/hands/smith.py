# The smith: the hand on the right that holds the Frame, built from scrap. Run with
#   blender -b -P assets/hands/smith.py -- [--frame frame.obj] [--draft]
# --frame is the Frame he holds, in centimetres and in the scene's axes. It isn't in this repo. Without it he holds the plain
# glasses the engine draws itself (DuneStandIn.cpp). --draft is quicker and coarser in the texture. Comes out:
# resources/objects/Site/duneSmith.obj and duneHands.smith.txt, resources/textures/Site/duneSmith.png (color),
# duneSmithNormal.png (OpenGL way up), duneSmithSurface.png (red occlusion, green roughness, blue metal).
# The texture has to repeat sideways: cables run around it.
# Centimetres in the scene's own axes: x right, y up, z towards you, the Frame's middle at the origin.
import bpy, math, os, sys, time
import numpy as np
from mathutils.bvhtree import BVHTree

HERE = os.path.dirname(os.path.abspath(__file__))
S = 1.35  # The workshop: everything is built this much larger than life, and shrunk to life size on the way out
A = np.array


def unit(v):
    v = np.asarray(v, float)
    return v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-9)


def turn(axis, a):
    x, y, z = unit(axis)
    c, s = math.cos(a), math.sin(a)
    C = 1 - c
    return A([[c + x * x * C, x * y * C - z * s, x * z * C + y * s], [y * x * C + z * s, c + y * y * C, y * z * C - x * s],
              [z * x * C - y * s, z * y * C + x * s, c + z * z * C]])


def smooth(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def blend(a, b, k):
    h = np.maximum(k - np.abs(a - b), 0) / k
    return np.minimum(a, b) - h * h * (k * .25)


# ---- The Frame: how far a place is from it, in real centimetres, and less than 0 inside

def standIn(P):
    """The engine's own plain glasses, from DuneStandIn.cpp, as far as this hand gets to them: rim, end and temple on the right"""
    def both(a, b, r):  # Inside both, with a round edge where they meet
        a, b = a + r, b + r
        return np.hypot(np.maximum(a, 0), np.maximum(b, 0)) + np.minimum(np.maximum(a, b), 0) - r

    def box(x, y, w, h, r):
        return both(np.abs(x) - w, np.abs(y) - h, r)
    x, y, back = P[..., 0], P[..., 1], -P[..., 2]
    u, v = np.abs(x - 3.42) / (1 + .05 * (y + .12)) / 2.38, np.abs(y + .12) / 2.06
    far = np.maximum((u ** 2.25 + v ** 2.25) ** (1 / 2.25), 1e-3)
    hole = (far - 1) / np.maximum(np.hypot(u ** 1.25 / 2.38, v ** 1.25 / 2.06) / far ** 1.25, .2)
    flat = blend(hole - .33 - .14 * smooth(-1.2, 1.7, y), box(x - 6.2, y - 1.12, .9, .56, .3), .6)
    front = both(np.maximum(flat, -hole), np.abs(back - .22 - .011 * x * x) - .22, .16)
    corner = np.maximum(box(x - 6.82, y - 1.12, .26, .54, .17), np.maximum(.45 - back, back - .69))
    temple = np.maximum(box(x - 6.88 + .035 * np.maximum(back - 2, 0), y - 1.12, .2, .52 - .12 * smooth(0, 6, back), .15), .72 - back)
    return np.minimum(blend(front, corner, .22), temple)


class Glasses:
    """The same for a model. Its largest part has to be closed, that one says what is inside"""
    def __init__(self, path):
        V, parts, part = [], {}, ''
        for line in open(path):
            k = line.split()
            if k and k[0] == 'v':
                V.append([float(x) for x in k[1:4]])
            elif k and k[0] == 'usemtl':
                part = k[1]
            elif k and k[0] == 'f':
                c = [int(x.split('/')[0]) - 1 for x in k[1:]]
                parts.setdefault(part, []).extend((c[0], a, b) for a, b in zip(c[1:], c[2:]))
        wide = np.ptp(V, 0)
        assert 12 < wide[0] < 17 and wide[0] > wide[1], '--frame has to be in centimetres, as wide as glasses, x to the right and y up'
        body = max(parts.values(), key=len)
        self.all = BVHTree.FromPolygons(V, [f for fs in parts.values() for f in fs])
        self.body = BVHTree.FromPolygons(V, body)
        T = A(V)[A(body)]
        self.out = np.cross(T[:, 1] - T[:, 0], T[:, 2] - T[:, 0])
        self.ways = unit(A([(.9, .3, .2), (.3, .9, -.1), (.4, -.2, .9)]))

    def inside(self, p):
        """On the way out of it you leave it once more than you enter it. Three ways, in case one goes along an edge"""
        votes = 0
        for d in self.ways:
            q, n = A(p), 0
            while True:
                hit, _, i, _ = self.body.ray_cast(q.tolist(), d.tolist())
                if hit is None:
                    break
                n += 1 if self.out[i] @ d > 0 else -1
                q = A(hit) + d * 1e-4
            votes += n > 0
        return votes > 1

    def __call__(self, P):
        P = np.asarray(P, float)
        out = []
        for p in P.reshape(-1, 3):
            d = self.all.find_nearest(p.tolist())[3]
            out.append(-d if d < .4 and self.inside(p) else d)  # No part of glasses is thicker than twice that
        return A(out).reshape(P.shape[:-1])


frameAt = Glasses(sys.argv[sys.argv.index('--frame') + 1]) if '--frame' in sys.argv else standIn


def outOf(P):
    """The shortest way out of the Frame, or away from it"""
    return unit(np.stack([frameAt(P + e) - frameAt(P - e) for e in np.eye(3) * .02], -1))


# ---- The pose: a real hand first. Columns of a frame are along the bone, to the thumb's side, and out of the back

KNUCKLE = {'index': (8.9, 2.75, .30), 'middle': (9.1, .65, .62), 'ring': (8.55, -1.35, .42), 'little': (7.65, -3.15, -.10)}
BONES = {'index': (4.3, 2.6, 2.3), 'middle': (4.8, 3.0, 2.4), 'ring': (4.4, 2.8, 2.35), 'little': (3.5, 2.1, 2.1)}
GIRTH = {'index': (1.0, .92, .84, .74), 'middle': (1.02, .94, .85, .75), 'ring': (.97, .89, .80, .71), 'little': (.86, .78, .71, .63), 'thumb': (1.25, 1.12, 1.02, .88)}
FINGERS = ['index', 'middle', 'ring', 'little']


def bend(F, a, side=0.):
    F = F @ turn((0, 0, 1), side)
    return F @ turn((0, 1, 0), a)


def finger(W, H, name, mcp, side, pip, dip):
    p = W + H @ (A(KNUCKLE[name]) * S)
    out = []
    F = H
    for L, a, s in zip(BONES[name], (mcp, pip, dip), (side, 0, 0)):
        F = bend(F, a, s)
        q = p + F[:, 0] * L * S
        out.append((p, q, F))
        p = q
    return out


def thumb(W, H, az, el, twist, mcp, ip):
    p = W + H @ (A((2.0, 2.3, -.9)) * S)
    F = H @ turn((0, 0, 1), az) @ turn((0, 1, 0), el) @ turn((1, 0, 0), twist)
    out = []
    for L, a in zip((4.7, 3.5, 2.9), (0, mcp, ip)):
        F = bend(F, a)
        q = p + F[:, 0] * L * S
        out.append((p, q, F))
        p = q
    return out


def touch(seg, r, a):
    """Where a fingertip presses, and which way: on its round end, `a` from the flat of the pad towards the very tip"""
    p, q, F = seg
    n = -F[:, 2] * math.cos(a) + F[:, 0] * math.sin(a)
    return q - F[:, 0] * r + n * r, n


def base():
    f = unit(A((-.54, .84, -.11)))
    y = A((-.34, -.09, .94))
    y = unit(y - f * (y @ f))
    return np.stack([f, y, np.cross(f, y)], 1)


# He holds the Frame as you hold up your own glasses to look through them: the first finger presses on the hinge from above, the thumb from
# below, nearly level, and the other three are raised out of the way. Nothing of him is in front of a lens.
# Wrist, three turns of the hand, the first finger (at the knuckle, sideways, at the middle joint), the thumb: where to start, and how stiff each is
D = math.pi / 180
REST = A([25.9, -1.25, -1., 2.7 * D, 6.4 * D, 1.6 * D, 57.5 * D, -15.5 * D, 39 * D, 8 * D, 56 * D, 202 * D, 8 * D, 3 * D])
LOOSE = A([.3, .3, .3, 14, 14, 14, 3, 9, 4, 2, 2, 1.5, 4, 5])


def posed(p):
    H = base() @ turn((1, 0, 0), p[3]) @ turn((0, 1, 0), p[4]) @ turn((0, 0, 1), p[5])
    W = p[:3]
    return W, H, finger(W, H, 'index', p[6], p[7], p[8], 4 * D), thumb(W, H, *p[9:14])


# Where the two pads touch the Frame, in real centimetres, and which way they press: both on the hinge, just behind the front
GRIP = {'index': (A((6.55, 1.53, -1.65)), A((-.15, -.97, .10))), 'thumb': (A((6.80, .49, -1.55)), A((0., .97, -.20)))}
DEEP = .09  # So far a fingertip goes into the Frame, in real centimetres. The leather gives that much (`yieldTo`)


def solve(aim, p):
    """The most comfortable pose that has both pads at their places"""
    def miss(p):
        W, H, i, t = posed(p)
        r = [(p - REST) * LOOSE * .35]
        for seg, rad, a, k in ((i[2], .74 * S, .7, 'index'), (t[2], .94 * S, .2, 'thumb')):
            c, n = touch(seg, rad, a)
            r += [(c - aim[k] * S) * 12, (n - GRIP[k][1]) * 1.2]
        return np.concatenate(r)
    lam = 1e-2
    e = miss(p)
    for _ in range(200):
        J = np.stack([(miss(p + h) - e) / 1e-5 for h in np.eye(len(p)) * 1e-5], 1)
        q = p - np.linalg.solve(J.T @ J + lam * np.eye(len(p)), J.T @ e)
        g = miss(q)
        if g @ g < e @ e:
            done = e @ e - g @ g < 1e-9 * (e @ e)
            p, e, lam = q, g, lam * .5
            if done:
                break
        else:
            lam *= 4
            if lam > 1e9:
                break
    return p


def tip(seg, g):
    """Places on the leather of a finger's last bone, in real centimetres"""
    p, q, F = seg
    L = np.linalg.norm(q - p) / S - g[3]
    a = np.linspace(0, 2 * math.pi, 33)[:-1]
    round_ = F[:, 1] * np.cos(a)[:, None] + F[:, 2] * np.sin(a)[:, None]
    rows = [(x, g[2] + (g[3] - g[2]) * x / L, 1, 0) for x in np.linspace(0, L, 14)] + [(L, g[3], math.cos(b), math.sin(b)) for b in np.linspace(.12, 1.5, 10)]
    return np.concatenate([p / S + F[:, 0] * x + (round_ * c + F[:, 0] * s) * r for x, r, c, s in rows])


def landing(at, n):
    """The place on the Frame nearest to `at` that faces a finger pressing along `n`"""
    a = unit(np.cross(n, (1, 0, 0)))
    k = np.arange(-.6, .61, .05)
    P = at - n * .6 + (k[:, None, None] * a + k[None, :, None] * np.cross(n, a)).reshape(-1, 3)
    for _ in range(25):  # From a grid in front of it straight on, until they arrive
        P += n * np.minimum(frameAt(P), .1)[:, None]
    P = P[np.abs(frameAt(P)) < .005]
    P = P[outOf(P) @ n < -.95]
    return P[np.linalg.norm(P - at, axis=1).argmin()]


def hold():
    """Moves both fingertips until they touch the Frame at those places, as deep as leather gives and no deeper. So other glasses fit too"""
    aim = {k: v[0] for k, v in GRIP.items()}
    to = {k: landing(*v) for k, v in GRIP.items()}
    p = REST
    for _ in range(40):
        p = solve(aim, p)
        far = 0
        for k, seg in zip(('index', 'thumb'), posed(p)[2:]):
            n = GRIP[k][1]
            P = tip(seg[2], GIRTH[k])
            d = frameAt(P)
            w = np.exp((d.min() - d) / .03)  # The deeper in the Frame, the more a place counts
            off = to[k] - w @ P / w.sum()
            off += n * (d.min() + DEEP - off @ n)  # Along `n` it's only about how deep
            aim[k] = aim[k] + off * .6
            far = max(far, np.abs(off).max())
        if far < .004:
            break
    return p


POSE = hold()
W, H, iSeg, tSeg = posed(POSE)
# The raised ones hang in a loose arc, each higher than the one in front of it: you see them from the thumb's side and can count three
SEG = {'index': iSeg, 'thumb': tSeg, 'middle': finger(W, H, 'middle', 33 * D, -5 * D, 27 * D, 12 * D),
       'ring': finger(W, H, 'ring', 16 * D, -6 * D, 22 * D, 14 * D), 'little': finger(W, H, 'little', -11 * D, -7 * D, 21 * D, 10 * D)}
ARMDIR = unit(A((.95, -.24, .28)))  # The forearm, out of the picture: a little down, and a little towards you
aX = -ARMDIR
aZ = H[:, 2] - aX * (H[:, 2] @ aX)
aZ = unit(aZ)
ARM = np.stack([aX, np.cross(aZ, aX), aZ], 1)
ARMLEN = 64.
ELBOW = 38.


# ---- The flesh and the glove, as a distance

def cone(P, a, b, ra, rb):
    a, b = np.asarray(a, np.float32), np.asarray(b, np.float32)
    d = b - a
    q = P - a
    t = np.clip(q @ d / (d @ d), 0, 1)
    q = q - t[..., None] * d
    return np.sqrt(np.einsum('...i,...i', q, q)) - (ra + (rb - ra) * t)


def hand(x, y, z):
    return W + H @ (A((x, y, z)) * S)


def arm(s, y=0., z=0.):
    return W + ARM @ A((-s, y, z))


def glove(P):
    P = np.asarray(P, np.float32)
    f4 = lambda x: np.asarray(x, np.float32)
    palm = None
    for k in FINGERS:
        x, y, z = KNUCKLE[k]
        d = cone(P, hand(.6, y * .42, .1), hand(x - .3, y, z - .25), 1.35 * S, 1.02 * S)
        palm = d if palm is None else blend(palm, d, .7 * S)
    palm = blend(palm, cone(P, hand(1.2, 1.5, -1.0), SEG['thumb'][0][1], 1.55 * S, 1.2 * S), .7 * S)
    palm = blend(palm, cone(P, hand(1.2, -1.8, -.8), hand(6.2, -2.7, -.8), 1.35 * S, 1.05 * S), .6 * S)
    for s, x, y, r in ((.72, 6.9, 2.3, .72), (.45, 5.2, 1.9, .95), (.2, 3.4, 1.6, 1.15)):  # The web of the thumb
        palm = blend(palm, cone(P, SEG['thumb'][0][0] * (1 - s) + SEG['thumb'][0][1] * s, hand(x, y, -.6), r * S, r * S), 1. * S)
    for y in (1.15, -1.15):
        palm = blend(palm, cone(P, hand(.6, y, 0), arm(6, y * 1.35, 0), 1.55 * S, 1.6 * S), .7 * S)
    sleeve = None
    for y in (1.3, -1.3):
        d = cone(P, arm(5, y * 1.35, 0), arm(ELBOW - 9, y * 1.75, 0), 1.6 * S, 2.45 * S)
        d = blend(d, cone(P, arm(ELBOW - 9, y * 1.75, 0), arm(ELBOW, y * 1.7, 0), 2.45 * S, 2.3 * S), 1.)
        d = blend(d, cone(P, arm(ELBOW, y * 1.7, 0), arm(ARMLEN + .4, y * 1.8, 0), 2.3 * S, 2.9 * S), 1.)
        sleeve = d if sleeve is None else blend(sleeve, d, .8 * S)
    q = (P - f4(W)) @ f4(ARM)
    turnAt = np.arctan2(q[..., 1], q[..., 2]) / (2 * math.pi)
    lap = (-q[..., 0] / 2.7 + turnAt) % 1.
    sleeve = sleeve - .15 * lap * smooth(1., .8, lap) * smooth(-5, -8, q[..., 0])
    palm = blend(palm, sleeve, .4)
    digits = None
    for k in FINGERS + ['thumb']:
        g = A(GIRTH[k]) * S
        d = None
        for i, (p, q, F) in enumerate(SEG[k]):
            if k == 'thumb' and i == 0:
                continue
            end = q - F[:, 0] * g[i + 1] if i == 2 else q
            c = cone(P, p, end, g[i], g[i + 1])
            # Leather gathers in the bend
            t = (P - f4(p)) @ f4(F[:, 0])
            u = (P - f4(p)) @ f4(F[:, 2])
            c = c + .055 * np.cos(t * 8.5) * np.exp(-(t / 1.1) ** 2) * smooth(.6, -.4, u)
            # and is rounder on the inside of it, the more it is bent
            bent = i and math.acos(min(F[:, 0] @ SEG[k][i - 1][2][:, 0], 1)) / D
            d = c if d is None else blend(d, c, .25 + .55 * min(bent / 35, 1) * smooth(.3, -.7, u))
        d = blend(d, palm, {'index': .95, 'thumb': .9}.get(k, .5) * S)
        digits = d if digits is None else np.minimum(digits, d)
    return digits


def around(q, lo, step, d):
    """Between the points of a grid"""
    n = A(d.shape)
    g = np.clip((np.asarray(q) - lo) / step, 0, n - 1.001)
    i = g.astype(int)
    f = g - i
    r = 0
    for a in (0, 1):
        for b in (0, 1):
            for c in (0, 1):
                r = r + d[i[..., 0] + a, i[..., 1] + b, i[..., 2] + c] * np.abs(1 - a - f[..., 0]) * np.abs(1 - b - f[..., 1]) * np.abs(1 - c - f[..., 2])
    return r


def sheet(lo, n, step):
    """The glove's distance on a grid, exact only near its surface"""
    wide = step * 4
    m = np.ceil((n - 1) * step / wide).astype(int) + 2
    at = lambda k, st: (lo + np.stack(np.meshgrid(*[np.arange(j) for j in k], indexing='ij'), -1) * st).astype(np.float32)
    rough = glove(at(m, wide).reshape(-1, 3)).reshape(m)
    out = np.empty(n, np.float32)
    P = at(n, step)
    for i in range(n[0]):
        d = around(P[i], lo, wide, rough).astype(np.float32)
        near = np.abs(d) < wide * 1.2
        if near.any():
            d[near] = glove(P[i][near])
        out[i] = d
    return out


def kept(name, make, *key):
    """What takes long and didn't change is kept in the temporary folder"""
    import hashlib, inspect, tempfile, pickle
    text = open(__file__).read()
    text = text[text.index('# ---- The pose'):text.index('def kept(')] + text[text.index('def nets('):text.index('# ---- Parts')] + str(key) + str(POSE.round(6).tolist())
    path = os.path.join(tempfile.gettempdir(), f'smith-{name}-{hashlib.md5(text.encode()).hexdigest()[:10]}.pickle')
    if not os.path.exists(path):
        pickle.dump(make(), open(path, 'wb'))
    return pickle.load(open(path, 'rb'))


def yieldTo():
    """Leather gives where it presses on the Frame, and sheet metal was bent until it didn't touch"""
    for p in PARTS:
        near = np.nonzero((p.V[:, 0] < 9.6 * S) & (np.abs(p.V[:, 1]) < 4 * S))[0]
        if not len(near):
            continue
        P = p.V[near] / S
        room = .012 if p.look == 'glove' else .025
        for _ in range(6):
            d = frameAt(P)
            m = d < room
            if not m.any():
                break
            P[m] += outOf(P[m]) * (room - d[m])[:, None]
        p.V[near] = P * S


class Field:
    """The glove's distance on a grid, for cables to lie on"""
    def __init__(self, step=.3):
        pts = [q for s in SEG.values() for seg in s for q in seg[:2]] + [arm(0), arm(ARMLEN + 3)]
        self.lo = np.min(pts, 0) - 5.5
        self.step = step
        n = np.ceil((np.max(pts, 0) + 5.5 - self.lo) / step).astype(int) + 1
        self.n = n
        self.d = kept('field', lambda: sheet(self.lo, n, step), step)

    def __call__(self, P):
        return around(P, self.lo, self.step, self.d)

    def slope(self, P, h=.15):
        return unit(np.stack([self(P + e) - self(P - e) for e in np.eye(3) * h], -1))


def nets(d, lo, step):
    """Surface nets: one point in every cell the surface goes through"""
    s = d < 0
    n = A(d.shape)
    total, count = np.zeros((*(n - 1), 3)), np.zeros(n - 1)
    ii = np.stack(np.meshgrid(*[np.arange(k - 1) for k in n], indexing='ij'), -1)
    corners = [A(((c >> 2) & 1, (c >> 1) & 1, c & 1)) for c in range(8)]
    val = [d[c[0]:n[0] - 1 + c[0], c[1]:n[1] - 1 + c[1], c[2]:n[2] - 1 + c[2]] for c in corners]
    for a in range(8):
        for b in range(a + 1, 8):
            if abs(corners[a] - corners[b]).sum() != 1:
                continue
            cross = (val[a] < 0) != (val[b] < 0)
            t = np.where(cross, val[a] / np.where(cross, val[a] - val[b], 1), 0)
            total += (corners[a] + t[..., None] * (corners[b] - corners[a])) * cross[..., None]
            count += cross
    live = count > 0
    index = np.full(live.shape, -1)
    index[live] = np.arange(live.sum())
    V = lo + (ii[live] + total[live] / count[live][:, None]) * step
    F = []
    for ax in range(3):
        b, c = (ax + 1) % 3, (ax + 2) % 3
        lowS = [slice(1, -1)] * 3
        lowS[ax] = slice(0, -1)
        hiS = list(lowS)
        hiS[ax] = slice(1, None)
        a0, a1 = s[tuple(lowS)], s[tuple(hiS)]
        for flag, order in ((a0 & ~a1, 1), (~a0 & a1, -1)):
            i = np.argwhere(flag) + 1
            i[:, ax] -= 1
            quad = []
            for db, dc in ((1, 1), (0, 1), (0, 0), (1, 0)):
                j = i.copy()
                j[:, b] -= db
                j[:, c] -= dc
                quad.append(index[j[:, 0], j[:, 1], j[:, 2]])
            F.append(np.stack(quad[::order], 1))
    return V, np.concatenate(F)


# ---- Parts

PARTS = []


class Part:
    """Triangles with their normals and places on the texture. `local` is in centimetres on the part's own sheet, or
    (along the strip, across it 0..1) when `strip` names one of the texture's strips"""
    def __init__(self, group, look, V, N, F, local, strip=None, name='', edge=None, tone=0.):
        self.look, self.strip, self.name, self.tone = look, strip, name, tone
        self.V, self.N, self.local = np.asarray(V, float), unit(N), np.asarray(local, float)
        self.F = np.asarray(F, int)
        self.G = [group] * len(self.F) if isinstance(group, str) else list(group)
        self.edge = np.full(len(self.V), 9.) if edge is None else np.asarray(edge, float)
        a, b, c = (self.V[self.F[:, i]] for i in range(3))
        n = np.cross(b - a, c - a)
        size = np.linalg.norm(n, axis=1)
        ok = size > 1e-7
        self.F, self.G, n = self.F[ok], [g for g, k in zip(self.G, ok) if k], n[ok]
        flip = (n * self.N[self.F].sum(1)).sum(1) < 0
        self.F[flip] = self.F[flip][:, ::-1]
        PARTS.append(self)


def quads(q, V):
    q = np.asarray(q)
    d1 = np.linalg.norm(V[q[:, 0]] - V[q[:, 2]], axis=1)
    d2 = np.linalg.norm(V[q[:, 1]] - V[q[:, 3]], axis=1)
    a = np.where((d1 <= d2)[:, None], q[:, [0, 1, 2]], q[:, [0, 1, 3]])
    b = np.where((d1 <= d2)[:, None], q[:, [0, 2, 3]], q[:, [1, 2, 3]])
    return np.stack([a, b], 1).reshape(-1, 3)


RNG = np.random.default_rng(7)


def hash3(i, seed=0):
    i = i.astype(np.int64)
    i = np.atleast_1d(i)
    h = (i[..., 0] * 374761393 + i[..., 1] * 668265263 + i[..., 2] * 2147483647 + seed * 1274126177) & 0xffffffff
    h = ((h ^ (h >> 13)) * 1274126177) & 0xffffffff
    h = ((h ^ (h >> 16)) * 2246822519) & 0xffffffff
    return (h ^ (h >> 15)) / 4294967296.


def noise(P, seed=0):
    P = np.asarray(P, float)
    i = np.floor(P)
    f = P - i
    f = f * f * f * (f * (f * 6 - 15) + 10)
    r = 0
    for a in (0, 1):
        for b in (0, 1):
            for c in (0, 1):
                r = r + hash3(i + A((a, b, c)), seed) * np.abs(1 - a - f[..., 0]) * np.abs(1 - b - f[..., 1]) * np.abs(1 - c - f[..., 2])
    return r


def fbm(P, seed=0, n=4):
    r, k, t = 0, 1., 0
    for i in range(n):
        r = r + k * noise(np.asarray(P) * 2 ** i, seed + i * 17)
        t += k
        k *= .5
    return r / t


class Plate:
    """A piece of sheet metal. surf(u, v) gives its outside; it gets a thickness, a rounded rim, dents and curled edges"""
    count = 0

    def __init__(self, surf, nu, nv, thick=.15, look='steel', group='plate', rim='edge', corner=9., curl=(0, 0, 0, 0), dents=(), rough=.05,
                 snip=.05, inside=None, tone=None, name='', back=.3, bevel=None):
        Plate.count += 1
        seed = Plate.count
        u, v = np.meshgrid(np.linspace(-1, 1, nu + 1), np.linspace(-1, 1, nv + 1), indexing='ij')
        m = np.maximum(np.maximum(abs(u), abs(v)), 1e-6)
        k = np.where(m < 1e-5, 1, np.maximum(abs(u / m) ** corner + abs(v / m) ** corner, 1e-9) ** (-1 / corner))
        u, v = u * k, v * k
        P = surf((u + 1) / 2, (v + 1) / 2)
        N = self.normal(P, inside)
        # Cut by hand: the outline isn't straight
        rimAt = np.maximum(abs(u), abs(v)) ** 6
        mid = P[nu // 2, nv // 2]
        P = P + (P - mid) * (rimAt * (noise(P * 1.1 + seed * 3.7, seed) - .5) * snip * 2)[..., None]
        h = (fbm(P * .55 + seed * 5.1, seed, 3) - .5) * rough * 2.2
        for amp, s in zip(curl, (-u, u, -v, v)):
            h = h + amp * np.clip((s - .62) / .38, 0, 1) ** 2
        for du, dv, depth, r in dents:
            c = surf(A([[du]]), A([[dv]]))[0, 0]
            q = np.linalg.norm(P - c, axis=-1) / r
            h = h - depth * np.exp(-q * q * 1.6) + depth * .25 * np.exp(-(q - 1.25) ** 2 * 6)
        P = P + N * h[..., None]
        N = self.normal(P, inside)
        self.P, self.N, self.nu, self.nv = P, N, nu, nv
        b = bevel or thick * .42
        # Around the rim
        loop = [(i, 0) for i in range(nu)] + [(nu, j) for j in range(nv)] + [(i, nv) for i in range(nu, 0, -1)] + [(0, j) for j in range(nv, 0, -1)]
        I, J = A(loop).T
        R = P[I, J]
        RN = N[I, J]
        T = np.roll(R, -1, 0) - np.roll(R, 1, 0)
        O = np.cross(T, RN)
        O = unit(O)
        inw = P[np.clip(I, 1, nu - 1), np.clip(J, 1, nv - 1)] - R
        O[(O * inw).sum(1) > 0] *= -1
        # Local places, flat
        L = np.zeros((nu + 1, nv + 1, 2))
        du = np.linalg.norm(np.diff(P, axis=0), axis=-1).mean(1)
        L[..., 0] = np.concatenate([[0], np.cumsum(du)])[:, None]
        dv = np.linalg.norm(np.diff(P, axis=1), axis=-1)
        c = np.concatenate([np.zeros((nu + 1, 1)), np.cumsum(dv, 1)], 1)
        L[..., 1] = c - c[:, [nv // 2]]
        LR = L[I, J]
        LO = LR - L[np.clip(I, 1, nu - 1), np.clip(J, 1, nv - 1)]
        LO = unit(LO)
        n = len(loop)
        G = (nu + 1) * (nv + 1)
        flat = lambda i, j: i * (nv + 1) + j
        Q = np.linalg.norm
        eg = np.min([Q(P - P[[0]], axis=-1), Q(P - P[[-1]], axis=-1), Q(P - P[:, [0]], axis=-1), Q(P - P[:, [-1]], axis=-1)], 0)
        V = [P.reshape(-1, 3), R + O * b - RN * b, R + O * b - RN * (thick - b)]
        NN = [N.reshape(-1, 3), unit(O + RN * .35), unit(O - RN * .35)]
        LL = [L.reshape(-1, 2), LR + LO * b * 1.3, LR + LO * (b * 1.3 + thick - 2 * b)]
        E = [eg.reshape(-1), np.zeros(n), np.zeros(n)]
        body = [(flat(i, j), flat(i + 1, j), flat(i + 1, j + 1), flat(i, j + 1)) for i in range(nu) for j in range(nv)]
        a = A([flat(i, j) for i, j in loop])
        r1, r2 = G + np.arange(n), G + n + np.arange(n)
        ro = lambda x: np.roll(x, -1)
        rim1 = np.stack([a, ro(a), ro(r1), r1], 1)
        rim2 = np.stack([r1, ro(r1), ro(r2), r2], 1)
        V = np.concatenate(V)
        f0, f1, f2 = quads(body, V), quads(rim1, V), quads(rim2, V)
        tone = RNG.uniform(-1, 1) if tone is None else tone
        self.part = Part([group] * len(f0) + [rim] * (len(f1) + len(f2)), look, V, np.concatenate(NN), np.concatenate([f0, f1, f2]),
                         np.concatenate(LL), name=name, edge=np.concatenate(E), tone=tone)
        # The inside, its own piece on the texture and small there. Same rim, and as few points within as keep it inside
        for few in (3, 2, 1):
            iv, inn, il, tri = self.lining(P, N, L, thick, loop, R, RN, O, LR, LO, b, few)
            C = A(iv)[A(tri)]
            q = np.concatenate([C.mean(1), (C[:, 0] + C[:, 1]) / 2, (C[:, 1] + C[:, 2]) / 2, (C[:, 0] + C[:, 2]) / 2])
            pp, nn = P.reshape(-1, 3), N.reshape(-1, 3)
            i = np.argmin(((q[:, None] - pp[None]) ** 2).sum(2), 1)
            if few == 1 or ((q - pp[i]) * nn[i]).sum(1).max() < -thick * .45:
                break
        ip = Part(group, look, A(iv), inn, A(tri), A(il), name=name + ' inside', edge=np.full(len(iv), 9.), tone=tone)
        ip.shrink = back

    def lining(self, P, N, L, thick, loop, R, RN, O, LR, LO, b, few):
        nu, nv = self.nu, self.nv
        keepI = [0] + list(range(few, nu - few // 2, few)) + [nu]
        keepJ = [0] + list(range(few, nv - few // 2, few)) + [nv]
        inner = P - N * thick
        iv = [*(R + O * b - RN * (thick - b))]
        inn = [*(-RN)]
        il = [*LR]
        at = {(i, j): k for k, (i, j) in enumerate(loop)}
        for i in keepI[1:-1]:
            for j in keepJ[1:-1]:
                at[i, j] = len(iv)
                iv.append(inner[i, j]); inn.append(-N[i, j]); il.append(L[i, j])
        tri = []
        for i0, i1 in zip(keepI, keepI[1:]):
            for j0, j1 in zip(keepJ, keepJ[1:]):
                ring = []
                ring += [(i, j0) for i in (range(i0, i1) if j0 == 0 else (i0,))]
                ring += [(i1, j) for j in (range(j0, j1) if i1 == nu else (j0,))]
                ring += [(i, j1) for i in (range(i1, i0, -1) if j1 == nv else (i1,))]
                ring += [(i0, j) for j in (range(j1, j0, -1) if i0 == 0 else (j1,))]
                pts = [at[x] for x in ring]
                # Fan from a corner that isn't on a straight run
                best = max(range(len(pts)), key=lambda s: min([1e9] + [np.linalg.norm(np.cross(A(iv[pts[(s + t) % len(pts)]]) - iv[pts[s]], A(iv[pts[(s + t + 1) % len(pts)]]) - iv[pts[s]])) for t in range(1, len(pts) - 1)]))
                pts = pts[best:] + pts[:best]
                tri += [(pts[0], pts[t], pts[t + 1]) for t in range(1, len(pts) - 1)]
        return iv, inn, il, tri

    @staticmethod
    def normal(P, inside):
        a = np.gradient(P, axis=0)
        b = np.gradient(P, axis=1)
        N = unit(np.cross(a, b))
        c = P.reshape(-1, 3).mean(0) if inside is None else np.asarray(inside)
        i, j = N.shape[0] // 2, N.shape[1] // 2
        s = (N[i, j] * (P[i, j] - c)).sum()
        return N if s > 0 else -N

    def at(self, u, v, lift=0.):
        x, y = u * self.nu, v * self.nv
        i, j = min(int(x), self.nu - 1), min(int(y), self.nv - 1)
        f, g = x - i, y - j
        mix = lambda M: (M[i, j] * (1 - f) + M[i + 1, j] * f) * (1 - g) + (M[i, j + 1] * (1 - f) + M[i + 1, j + 1] * f) * g
        n = unit(mix(self.N))
        return mix(self.P) + n * lift, n


def frame(n, hint=None):
    n = unit(n)
    h = A((.3, 1, .2)) if hint is None else np.asarray(hint, float)
    t = h - n * (h @ n)
    if np.linalg.norm(t) < 1e-3:
        t = np.cross(n, (1, 0, 0))
    t = unit(t)
    return t, np.cross(n, t), n


def lathe(profile, sides, p, n, group='bolt', strip='steel', hint=None, soft=False, name='', squash=1., run=None):
    """profile: (radius, height) from the bottom up. Flat rings unless soft"""
    t, b, n = frame(n, hint)
    a = np.arange(sides + 1) / sides * 2 * math.pi
    c = np.cos(a)[:, None] * t + np.sin(a)[:, None] * b * squash
    V, N, L, F = [], [], [], []
    prof = A(profile, )
    d = np.diff(prof, axis=0)
    segN = unit(np.stack([d[:, 1], -d[:, 0]], 1))
    segN *= 1.
    if soft:
        pn = np.concatenate([segN[:1], unit(segN[1:] + segN[:-1]), segN[-1:]])
    length = np.concatenate([[0], np.cumsum(np.linalg.norm(d, axis=1))])
    for i in range(len(d)):
        k = sum(len(x) for x in V)
        for e in (0, 1):
            nn = pn[i + e] if soft else segN[i]
            V.append(p + c * prof[i + e, 0] + n * prof[i + e, 1])
            N.append(c * nn[0] + n * nn[1])
            L.append(np.stack([np.full(sides + 1, (run or 1) * length[i + e] / 25), a / (2 * math.pi)], 1))
        for s in range(sides):
            F.append((k + s, k + s + 1, k + sides + 2 + s, k + sides + 1 + s))
    V = np.concatenate(V)
    F = quads(F, V)
    if prof[0, 0] > 0:  # Closed below too: some are seen from behind
        k = len(V)
        V = np.concatenate([V, V[:sides]])
        N.append(np.tile(-n, (sides, 1)))
        L.append(L[0][:sides])
        F = np.concatenate([F, [(k, k + i, k + i + 1) for i in range(1, sides - 1)]])
    return Part(group, strip, V, np.concatenate(N), F, np.concatenate(L), strip=strip, name=name)


def rivet(p, n, r=.26, strip='steel'):
    lathe([(r * 1.02, -.07), (r, .05 * r), (r * .78, .45 * r), (0, .72 * r)], 7, p, n, strip=strip, soft=True, name='rivet')


def hexbolt(p, n, r=.30, washer=True, strip='zinc', h=.62, tip=True):
    z = 0
    tip = tip and p[0] < FAR
    if washer and p[0] < FAR:
        lathe([(r * 1.55, -.05), (r * 1.55, .07), (r * .8, .09)], 8, p, n, strip='steel', name='washer')
        z = .09
    lathe([(r * 1.08, z - .05), (r * 1.08, z + r * h), (r * .86, z + r * (h + .16)), (0 if not tip else r * .5, z + r * (h + .16))], 6, p, n, strip=strip,
          hint=RNG.normal(size=3), name='nut')
    if tip:
        lathe([(r * .5, z + r * h), (r * .5, z + r * (h + .5)), (0, z + r * (h + .6))], 5, p, n, strip='dark', name='thread')


def slotted(p, n, r=.27, strip='brass'):
    """A round head with a slot: two halves on a disc"""
    if p[0] > FAR:
        return rivet(p, n, r, strip)
    t, b, n = frame(n, RNG.normal(size=3))
    lathe([(r, -.06), (r, r * .22), (0, r * .22)], 8, p, n, strip='dark', name='screw')
    for s in (1, -1):
        a = np.linspace(.22, math.pi - .22, 6)
        rim = np.stack([np.cos(a), np.sin(a) * s], 1)
        low = p + (rim[:, :1] * t + rim[:, 1:] * b) * r * 1.0 + n * r * .15
        up = p + (rim[:, :1] * t * .9 + (rim[:, 1:] * .84 + .035 * s) * b) * r + n * r * .52
        V = np.concatenate([low, up, up, up[[0, -1]], low[[0, -1]]])
        N = np.concatenate([rim[:, :1] * t + rim[:, 1:] * b + n * .3] * 2 + [np.tile(n, (6, 1))] + [np.tile(-b * s, (4, 1))])
        F = [(i, i + 1, 7 + i, 6 + i) for i in range(5)] + [(12, 13, 14, 15), (12, 15, 16, 17), (18, 19, 21, 20)]
        Part('bolt', strip, V, N, quads(F, V), np.stack([V @ t / 25, (V @ b) % 1 * .5 + .25], 1), strip=strip, name='screw head')


def bead(path, normal, w=.25, h=.10, step=.42):
    """A weld laid by somebody in a hurry: overlapping puddles, never quite the same"""
    path = np.asarray(path, float)
    s = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(path, axis=0), axis=1))])
    n = max(int(s[-1] / step), 4)
    t = np.linspace(0, s[-1], n * 2 + 1)
    P = np.stack([np.interp(t, s, path[:, k]) for k in range(3)], 1)
    Nn = np.asarray(normal, float)
    Nn = np.stack([np.interp(t, s, Nn[:, k]) for k in range(3)], 1) if Nn.ndim == 2 else np.tile(Nn, (len(P), 1))
    T = unit(np.gradient(P, axis=0))
    B = unit(np.cross(Nn, T))
    V, N, L = [], [], []
    a = np.linspace(0, math.pi, 6)
    size = noise(np.stack([t * 2.1, t * 0 + n, t * 0], 1), 77) * .7 + .65
    for i in range(len(P)):
        k = size[i] * (1.1 if i % 2 else .86) * (1. if 1 < i < len(P) - 2 else .75 if 0 < i < len(P) - 1 else .15)
        off = B[i] * (noise(A([t[i] * 1.7, 3., n]), 78) - .5) * .16
        for x in a:
            V.append(P[i] + off + B[i] * math.cos(x) * w * (.75 + .25 * k) + Nn[i] * (math.sin(x) * h * k * 1.3 - .06) + T[i] * math.sin(x) * .09)
            N.append(B[i] * math.cos(x) + Nn[i] * (math.sin(x) + .2) )
            L.append((t[i] / 25, x / math.pi))
        WELDS.append(P[i])
    m = len(a)
    F = [(i * m + j, i * m + j + 1, (i + 1) * m + j + 1, (i + 1) * m + j) for i in range(len(P) - 1) for j in range(m - 1)]
    F += [((i + 1) * m, i * m, i * m + m - 1, (i + 1) * m + m - 1) for i in range(len(P) - 1)]
    V = A(V)
    F = np.concatenate([quads(F, V), [(0, j, j + 1) for j in range(1, m - 1)], [(len(V) - m, len(V) - m + j, len(V) - m + j + 1) for j in range(1, m - 1)]])
    Part('edge', 'weld', V, A(N), F, A(L), strip='weld', name='weld')


WELDS = []


FAR = 39 * S  # Further right than this only a very wide picture shows a little of the arm. Bolts and cables are simpler there


def tube(path, r, strip, group='cable', sides=7, caps=(True, True), bendy=.09, name='', start=0.):
    """Round, with rings only where it bends"""
    P = np.asarray(path, float)
    rad = np.broadcast_to(np.asarray(r, float), (len(P),)).copy()
    T = unit(np.gradient(P, axis=0))
    keep = [0]
    for i in range(1, len(P) - 1):
        k = keep[-1]
        far = np.linalg.norm(P[i + 1] - P[k])
        if math.acos(np.clip(T[i + 1] @ T[k], -1, 1)) > bendy * (1.8 if P[i, 0] < 28 * S else 2.8 if P[i, 0] < FAR else 4) or far > (5 if P[i, 0] < FAR else 8) or abs(rad[i + 1] - rad[k]) > .12 * rad[k]:
            keep.append(i)
    keep.append(len(P) - 1)
    s = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=1))])[keep]
    P, T, rad = P[keep], T[keep], rad[keep]
    u = frame(T[0])[0]
    V, N, L = [], [], []
    a = np.arange(sides + 1) / sides * 2 * math.pi
    for i in range(len(P)):
        u = unit(u - T[i] * (u @ T[i]))
        w = np.cross(T[i], u)
        c = np.cos(a)[:, None] * u + np.sin(a)[:, None] * w
        V.append(P[i] + c * rad[i]); N.append(c)
        L.append(np.stack([np.full(sides + 1, start + s[i] / 25), a / (2 * math.pi)], 1))
    m = sides + 1
    F = [(i * m + j, i * m + j + 1, (i + 1) * m + j + 1, (i + 1) * m + j) for i in range(len(P) - 1) for j in range(sides)]
    k = len(P) * m
    F2 = []
    for end, on in ((0, caps[0]), (len(P) - 1, caps[1])):
        if not on:
            continue
        V.append(V[end][:-1].copy()); N.append(np.tile(T[end] * (1 if end else -1), (sides, 1))); L.append(np.stack([np.full(sides, start), np.linspace(0, .9, sides)], 1))
        F2 += [(k, k + j, k + j + 1) for j in range(1, sides - 1)]
        k += sides
    V = np.concatenate(V)
    F = quads(F, V)
    if F2:
        F = np.concatenate([F, F2])
    return Part(group, strip, V, np.concatenate(N), F, np.concatenate(L), strip=strip, name=name)


def curve(points, n=24):
    """Through the points, smoothly (Catmull-Rom)"""
    p = A(points, float) if not isinstance(points, np.ndarray) else points
    p = np.concatenate([[2 * p[0] - p[1]], p, [2 * p[-1] - p[-2]]])
    out = []
    for i in range(1, len(p) - 2):
        t = np.linspace(0, 1, n, endpoint=i == len(p) - 3)[:, None]
        a, b, c, d = p[i - 1:i + 3]
        out.append(.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t ** 3))
    return np.concatenate(out)


# ---- The build

def makeGlove(target=7500, step=.24):
    lo, n = FIELD.lo, np.ceil((FIELD.n - 1) * FIELD.step / step).astype(int)
    V, F = kept('nets', lambda: nets(sheet(lo, n, step), lo, step), step)
    N = unit(FIELD.slope(V, .2))
    # Hidden: metal close above the leather
    seen = A([1. if Rope.solid.ray_cast((v + e * .02).tolist(), e.tolist(), .75)[0] is None else 0. for v, e in zip(V, N)])
    me = bpy.data.meshes.new('glove')
    me.from_pydata(V.tolist(), [], F.tolist())
    ob = bpy.data.objects.new('glove', me)
    bpy.context.scene.collection.objects.link(ob)
    bpy.context.view_layer.objects.active = ob
    g = ob.vertex_groups.new(name='hidden')
    g.add([int(i) for i in np.nonzero(seen < .5)[0]], 1., 'REPLACE')
    for k, where in ((.35, seen > .5), (.10, (seen > .5) & (V[:, 0] < 17.5 * S) & (V[:, 2] > -2.2 * S)), (.85, (seen > .5) & (V[:, 0] > 30 * S))):
        g.add([int(i) for i in np.nonzero(where)[0]], k, 'REPLACE')
    m = ob.modifiers.new('d', 'DECIMATE')
    m.ratio = target / (len(F) * 2)
    m.use_collapse_triangulate = True
    m.vertex_group = 'hidden'
    m.vertex_group_factor = .004
    ev = ob.evaluated_get(bpy.context.evaluated_depsgraph_get()).to_mesh()
    V = A([v.co for v in ev.vertices])
    F = A([p.vertices[:] for p in ev.polygons])
    bpy.data.objects.remove(ob)
    N = unit(np.stack([glove(V + e) - glove(V - e) for e in np.eye(3) * .12], -1).astype(float))
    V = V - N * glove(V)[:, None] * .9
    p = Part('leather', 'glove', V, N, F, np.zeros((len(V), 2)), name='glove')
    seen = A([Rope.solid.ray_cast((v + e * .02).tolist(), e.tolist(), .75)[0] is None for v, e in zip(V, N)])
    p.hidden = ~seen[p.F].any(1)
    print('glove', len(p.F), 'hidden', p.hidden.sum())


def onSheet(o, G, x0, x1, y0, y1, off, order=2, taper=(0, 0), skew=0., high=7., lift=.93):
    """A sheet laid on the glove from the side G's third column points to: bent like metal, not like skin. Centimetres from o.
    The edges y0 and y1 are straight, or given at even steps from x0 to x1"""
    edge = lambda e, u: np.interp(u, np.linspace(0, 1, np.size(e)), np.atleast_1d(e))

    def place(u, v):
        t = 2 * v - 1
        lo, hi = edge(y0, u), edge(y1, u)
        return x0 + (x1 - x0) * u + skew * t, (lo + hi) / 2 + (hi - lo) / 2 * (1 + taper[0] * (1 - u) + taper[1] * u) * t
    x, y = place(*np.meshgrid(np.linspace(0, 1, 14), np.linspace(0, 1, 14), indexing='ij'))
    q = o + np.stack([x, y, np.full_like(x, high)], -1) @ G.T
    for _ in range(50):
        q = q - G[:, 2] * np.maximum(FIELD(q) - off, -.2)[..., None] * .9
    z = (q - o) @ G[:, 2]
    good = z > -.8
    terms = lambda x, y: np.stack([(x / 5) ** i * (y / 5) ** j for i in range(order + 1) for j in range(order + 1 - i)], -1)
    co = np.linalg.lstsq(terms(x, y)[good], z[good], rcond=None)[0]
    up = np.quantile((z - terms(x, y) @ co)[good], lift)

    def surf(u, v):
        X, Y = place(u, v)
        return o + np.stack([X, Y, terms(X, Y) @ co + up], -1) @ G.T
    return surf


def onHand(x0, x1, y0, y1, off, skew=0., **kw):
    """The same on the back of the hand, in the hand's own (life size) places"""
    return onSheet(W, H, x0 * S, x1 * S, A(y0) * S, A(y1) * S, off, skew=skew * S, **kw)


def onSide(x0, x1, y0, y1, off, **kw):
    """The same on the side you see, between the first finger and the thumb: y runs from the back of the hand to its palm"""
    return onSheet(W, np.stack([H[:, 0], -H[:, 2], H[:, 1]], 1), x0 * S, x1 * S, A(y0) * S, A(y1) * S, off, **kw)


def onBone(name, i, s0, s1, a0, a1, off, boxy=2.4, flare=(0, 0), lean=0.):
    """Around a finger's bone, from s0 to s1 along it (0..1), angles from the back towards the thumb's side"""
    p, q, F = SEG[name][i]
    L = np.linalg.norm(q - p)
    g0, g1 = GIRTH[name][i] * S, GIRTH[name][i + 1] * S

    def surf(u, v):
        s = s0 + (s1 - s0) * u
        a = (a0 + (a1 - a0) * v) * D
        r = g0 + (g1 - g0) * s + off + flare[0] * (1 - u) ** 2 + flare[1] * u ** 2
        k = (abs(np.cos(a)) ** boxy + abs(np.sin(a)) ** boxy) ** (-1 / boxy)
        r = (r * k)[..., None]
        return p + F[:, 0] * ((s + lean * np.sin(a)) * L)[..., None] + F[:, 2] * r * np.cos(a)[..., None] + F[:, 1] * r * np.sin(a)[..., None]
    surf.inside = (p + q) / 2
    return surf


def onJoint(name, i, a0, a1, b0, b1, off, boxy=2.2, peak=0., flat=.9, roll=0.):
    """Over the joint before bone i: a0..a1 along the finger, b0..b1 across it, in degrees. `roll` slides all of it around the finger"""
    if i == 0:
        p, _, G = SEG[name][0]
        F0 = H
    else:
        p, _, G = SEG[name][i]
        F0 = SEG[name][i - 1][2]
    z = unit(F0[:, 2] + G[:, 2])
    y = unit(F0[:, 1] + G[:, 1])
    y = unit(y - z * (y @ z))
    x = np.cross(y, z)
    y, z = turn(x, -roll * D) @ y, turn(x, -roll * D) @ z
    g = GIRTH[name][i] * S + off

    def surf(u, v):
        a = (a0 + (a1 - a0) * u) * D
        b = (b0 + (b1 - b0) * v) * D
        k = (abs(np.cos(b)) ** boxy + abs(np.sin(b)) ** boxy) ** (-1 / boxy) * (g + peak * np.cos(np.clip(b * 1.3, -1.57, 1.57)) ** 2 * np.cos(a) ** 2)
        side = np.sin(b) * k * flat
        up = np.cos(b) * k
        return p + y * side[..., None] + z * (up * np.cos(a))[..., None] + x * (up * np.sin(a) + 0 * side)[..., None]
    surf.inside = p
    return surf


def onArm(s0, s1, a0, a1, off, flare=(0, 0), wave=0.):
    def surf(u, v):
        s = s0 + (s1 - s0) * u
        a = (a0 + (a1 - a0) * v) * D
        o = W + ARM[:, 0] * -s[..., None]
        d = ARM[:, 2] * np.cos(a)[..., None] + ARM[:, 1] * np.sin(a)[..., None]
        r = np.full(s.shape, 11.)
        for _ in range(60):
            r = r - np.maximum(FIELD(o + d * r[..., None]) - .02, 0) * .7
        # As metal or thick leather would lie there: the same all along, only wider
        r = r + off + flare[0] * (1 - u) ** 2 + flare[1] * u ** 2 + wave * np.sin(a * 5 + 1) * (u ** 2)
        return o + d * r[..., None]
    surf.inside = arm((s0 + s1) / 2)
    return surf


def armAt(s, a, off):
    f = onArm(s, s + .01, a, a + .01, off)
    p = f(A([[0.]]), A([[0.]]))[0, 0]
    return p, unit(p - arm(s))


def ribbon(path, across, width, lift=0.):
    """A strap along a path"""
    P = np.asarray(path, float)
    s = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=1))])
    s /= s[-1]
    c = np.asarray(across, float)

    def surf(u, v):
        q = np.stack([np.interp(v, s, P[:, k]) for k in range(3)], -1)
        w = c if c.ndim == 1 else np.stack([np.interp(v, s, c[:, k]) for k in range(3)], -1)
        return q + w * ((u - .5) * width)[..., None]
    return surf


def bar(a, b, n, w=.55, t=.14, over=.3, look='steel', group='plate', bolts=True, **kw):
    """A flat link between two pivots"""
    a, b, n = A(a, float), A(b, float), unit(n)
    d = unit(b - a)
    c = unit(np.cross(n, d))
    L = np.linalg.norm(b - a) + 2 * over
    ref = (a + b) / 2 - n
    p = Plate(lambda u, v: a + d * ((u * L - over))[..., None] + c * ((v - .5) * w)[..., None], 6, 2, t, look=look, group=group, corner=3.2, rough=.02, snip=.0, inside=ref, **kw)
    if bolts:
        slotted(a, n, .21)
        rivet(b, n, .2)
    return p


def piston(a, b, n, r=.27, part=.56):
    """A thin cylinder and its rod, an eye at each end"""
    a, b = A(a, float), A(b, float)
    d = unit(b - a)
    L = np.linalg.norm(b - a)
    e = .32
    lathe([(0, e), (r * .55, e), (r * .55, e + .12), (r, e + .14), (r, L * part - .35), (r * 1.16, L * part - .33), (r * 1.16, L * part - .08), (r * .8, L * part),
           (.115, L * part), (.115, L - e)], 9, a, d, group='bolt', strip='steel', name='piston')
    lathe([(.115, L - e - .55), (.2, L - e - .5), (.2, L - e - .15), (.115, L - e)], 6, a, d, strip='zinc', name='lock nut')
    for p, s in ((a, 1), (b, -1)):
        lathe([(.3, -.13), (.33, -.07), (.33, .07), (.3, .13), (0, .13)], 9, p, n, strip='dark', name='eye')
        lathe([(0, -.13), (.3, -.13)], 9, p, n, strip='dark', name='eye')
        slotted(p + n * .1, n, .19, strip='zinc')
        tube([p + d * s * .2, p + d * s * (e + .1)], .13, 'dark', group='bolt', sides=6, name='neck')


def saddle(p, along, n, width, r, foot=.45, thick=.11, high=None, look='zinc', bolts=('hex', 'slot')):
    """A clamp over a bundle, screwed down at both sides"""
    n = unit(n)
    along = unit(along - n * (along @ n))
    c = np.cross(n, along)
    high = high or r * 1.0
    a = np.linspace(math.pi, 0, 7)
    path = [p - c * (r + foot) + n * .1, p - c * (r + .1) + n * .1] + [p + c * r * math.copysign(abs(math.cos(x)) ** .36, math.cos(x)) + n * (.12 + math.sin(x) ** .36 * high * 1.35) for x in a[1:-1]] + [p + c * (r + .1) + n * .1, p + c * (r + foot) + n * .1]
    Plate(ribbon(path, along, width), 1, 11, thick, look=look, corner=7, rough=.02, snip=.02, inside=p - n * 2, name='clamp')
    for s, k in zip((-1, 1), bolts):
        q = p + c * s * (r + foot * .62) + n * .12
        hexbolt(q, n, .17, washer=False) if k == 'hex' else slotted(q, n, .19)


class Rope:
    """Cables: held at their pins, stiff, heavy, and lying on what is under them"""
    laid = []
    solid = None

    @staticmethod
    def run(pins, slack=.06, r=.2, ends=(None, None), step=.42, stiff=.35, weight=.012, rounds=150, lift=1., clear=0., wobble=.25, over=False):
        pins = [A(p, float) for p in pins]
        k = len(pins) - 1
        slack = [slack] * k if np.isscalar(slack) else slack
        pts, rest, held = [pins[0]], [], [0]
        for a, b, s in zip(pins, pins[1:], slack):
            L = np.linalg.norm(b - a) * (1 + s)
            n = max(int(round(L / step)), 3)
            m = (a + b) / 2
            up = FIELD.slope(m[None])[0]
            bow = math.sqrt(max(s, .001)) * np.linalg.norm(b - a) * .55
            side = unit(RNG.normal(size=3)) * wobble
            for i in range(1, n + 1):
                t = i / n
                pts.append(a + (b - a) * t + (unit(up * lift + side)) * bow * math.sin(math.pi * t))
                rest.append(L / n)
            held.append(len(pts) - 1)
        P = A(pts)
        rest = A(rest)
        w = np.ones(len(P))
        w[held] = 0
        for end, i, j in ((ends[0], 0, 1), (ends[1], -1, -2)):
            if end is not None:
                P[j] = P[i] + unit(end) * step
                w[j] = 0
        fixed = P[w == 0].copy()
        old = P.copy()
        others = np.concatenate([q for q, _ in Rope.laid]) if Rope.laid else np.zeros((0, 3))
        orad = np.concatenate([np.full(len(q), x) for q, x in Rope.laid]) if Rope.laid else np.zeros(0)
        if len(others):
            near = ((others > P.min(0) - 2) & (others < P.max(0) + 2)).all(1)
            others, orad = others[near], orad[near]
        for it in range(rounds):
            v = (P - old) * .9
            old = P.copy()
            P = P + v
            P[:, 1] -= weight
            for _ in range(4):
                mid = (P[:-2] + P[2:]) / 2
                P[1:-1] += (mid - P[1:-1]) * (stiff * w[1:-1])[:, None]
                for o in (0, 1):
                    d = P[o + 1::2] - P[o:-1:2]
                    L = np.linalg.norm(d, axis=1)
                    wa, wb = w[o:-1:2], w[o + 1::2]
                    f = ((L - rest[o::2]) / np.maximum(L * np.maximum(wa + wb, 1), 1e-6))[:, None] * d
                    P[o:-1:2] += f * wa[:, None]
                    P[o + 1::2] -= f * wb[:, None]
            gap = FIELD(P) - r * 1.02 - clear
            hit = (gap < 0) & (w > 0)
            if hit.any():
                P[hit] -= FIELD.slope(P[hit]) * gap[hit][:, None]
            if it % 4 == 0 and Rope.solid:
                free = np.nonzero(w)[0]
                g = FIELD.slope(P[free])
                hits = [Rope.solid.find_nearest(x, r + .9) for x in P[free].tolist()]
                for i, g, (q, _, _, dist) in zip(free, g, hits):
                    if q is None:
                        continue
                    out = P[i] - A(q)
                    under = out @ g < 0
                    if dist < r * 1.05 or (under and dist < .5):
                        P[i] = A(q) + (g if under or dist < 1e-3 else out / dist) * r * 1.06
            if len(others) and it % 15 == 0:
                near = np.argpartition(((P[:, None] - others[None]) ** 2).sum(2), min(14, len(others) - 1), axis=1)[:, :14]
            if len(others) and it % 2 == 0:
                d = P[:, None] - others[near]
                L = np.linalg.norm(d, axis=2)
                push = np.maximum(r + orad[near] - L, 0) * .5
                P += (d / np.maximum(L, 1e-3)[..., None] * push[..., None]).sum(1).clip(-.2, .2) * w[:, None]
            if over and (it % 4 == 2 or it == rounds - 1):
                free = np.nonzero(w)[0]
                for i, g in zip(free, FIELD.slope(P[free])):  # Up onto the metal they would be under
                    q = Rope.solid.ray_cast((P[i] + g * 1.2).tolist(), (-g).tolist(), 1.2 + r * 1.05)[0]
                    if q is not None:
                        P[i] = A(q) + g * r * 1.06
            P[w == 0] = fixed
        # Finer, and round
        Rope.laid.append((P, r))
        return curve(P, 3)


def splay(p, d, r, n=8, long=1.3, sheath=True, wire=.05):
    """A bare end: strands of copper, spread by whoever stripped it"""
    d = unit(d)
    t, b, _ = frame(d)
    if sheath:
        lathe([(r * 1.0, -.15), (r * 1.12, .0), (r * 1.05, .08), (r * .7, .08), (0, .05)], 8, p, d, group='cable', strip='black', name='sheath')
    for i in range(n):
        a = i * 2.39996 + RNG.uniform(-.3, .3)
        k = math.sqrt((i + .5) / n)
        o = t * math.cos(a) + b * math.sin(a)
        L = long * RNG.uniform(.6, 1.15)
        open_ = (.12 + .75 * k ** 1.5) * RNG.uniform(.6, 1.3)
        side = np.cross(d, o) * RNG.uniform(-.25, .25)
        s = np.linspace(0, 1, 5)[:, None]
        path = p + o * r * .62 * k + d * L * s * (1 - .12 * s) + (o * open_ + side) * L * s ** 1.8 - A((0, .12, 0)) * L * s ** 3
        tube(path, np.linspace(wire * 1.15, wire * .7, 5), 'copper' if RNG.random() > .3 else 'burnt', group='copper', sides=3, bendy=.10, caps=(False, False), name='strand')


SPARKS = []


def spark(p, d):
    SPARKS.append((A(p, float), unit(d)))


def pack(radii, places):
    """Cables side by side and on top of each other in a clamp: (sideways, up) of each, pressed together from about these places"""
    r = A(radii)
    q = A(places, float)
    for _ in range(2400):
        q[:, 0] *= .997
        q[:, 1] -= .004
        d = q[:, None] - q[None]
        L = np.linalg.norm(d, axis=2) + np.eye(len(r))
        push = np.maximum(r[:, None] + r[None] + .012 - L, 0) * (1 - np.eye(len(r)))
        q += (d / L[..., None] * push[..., None] * .5).sum(1)
        q[:, 1] = np.maximum(q[:, 1], r)
    q[:, 0] -= ((q[:, 0] + r).max() + (q[:, 0] - r).min()) / 2
    return q


def loom(stops, places, loose=.2):
    """A bundle from stop to stop (place, way out, how tight). Every cable keeps its place in it, and where nothing holds them they part a little"""
    P, N = (curve(A([s[k] for s in stops]), 4) for k in (0, 1))
    hold = np.interp(np.linspace(0, 1, len(P)), np.linspace(0, 1, len(stops)), [s[2] for s in stops])
    s = np.cumsum(np.linalg.norm(np.diff(P, axis=0, prepend=P[:1]), axis=1))
    T = unit(np.gradient(P, axis=0))
    N = unit(N - T * (N * T).sum(1)[:, None])
    c = np.cross(T, N)
    k = 1 + loose * (1 - hold)
    way = lambda i, j: (noise(np.stack([s * .16, s * 0 + i * 3.7, s * 0 + j * 5.3], 1), 90) - .5) * .1 * (1 - hold)
    return [P + c * (x * k + way(i, 0))[:, None] + N * (y * k + way(i, 1))[:, None] for i, (x, y) in enumerate(places)]


class Station:
    """A place where a bundle is held down"""
    def __init__(self, p, along, n, offs):
        self.p, self.n = A(p, float), unit(n)
        self.along = unit(along - self.n * (A(along) @ self.n))
        self.c = np.cross(self.n, self.along)
        self.offs = offs

    def pin(self, i):
        x, y = self.offs[i]
        return self.p + self.c * x + self.n * y

    def clamp(self, r, width=.7, **kw):
        r = A(r) if np.ndim(r) else np.full(len(self.offs), r)
        w = (np.abs(self.offs[:, 0]) + r).max() + .07
        h = (self.offs[:, 1] + r).max() + .07
        saddle(self.p, self.along, self.n, width, w, high=h / 1.35, **kw)


def box(c, x, y, z, a, b, h, group, strip, foot=0.):
    """A block on a board: middle of its foot, axes, half sizes"""
    V, N, L, F = [], [], [], []
    def face(o, u, v, n):
        k = len(V)
        for s, t in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
            V.append(o + u * s + v * t); N.append(n); L.append(((o + u * s) @ unit(u) / 25 + .1 * s, .5 + .4 * t))
        F.append((k, k + 1, k + 2, k + 3))
    face(c + z * h, x * a, y * b, z)
    face(c - z * foot, x * a, y * b, -z)
    for d, e, p, q in ((x, y, a, b), (y, x, b, a)):
        for s in (1, -1):
            face(c + d * s * p + z * (h - foot) / 2, e * q, z * (h + foot) / 2, d * s)
    V = A(V)
    Part(group, strip, V, A(N), quads(F, V), A(L), strip=strip, name='block')


def chip(c, x, y, z, a, b, legs, h=.16):
    box(c + z * .06, x, y, z, a, b, h, 'board', 'dark')
    lathe([(.05, h + .062), (0, h + .062)], 5, c + x * (a - .12) - y * (b - .12), z, group='board', strip='grey', name='dot')
    for s in (1, -1):
        for i in range(legs):
            o = c + x * a * (-1 + (2 * i + 1) / legs) * .92 + y * s * (b + .05)
            box(o, x, y, z, .035, .07, .12, 'bolt', 'zinc')


def board(p, x, n, a=2.0, b=1.35):
    x = unit(x - n * (x @ n))
    y = np.cross(n, x)
    pl = Plate(lambda u, v: p + x * ((2 * u - 1) * a)[..., None] + y * ((2 * v - 1) * b)[..., None], 2, 2, .13, look='pcb', group='board', rim='board', corner=14, rough=0, snip=0, inside=p - n, name='board')
    for i, (s, t) in enumerate(((-1, -1), (1, -1), (1, 1), (-1, 1))):
        q = p + x * s * (a - .22) + y * t * (b - .22)
        if i != 2:  # One screw is lost
            slotted(q, n, .15)
        lathe([(.12, -.75), (.12, -.1)], 6, q, n, strip='brass', name='standoff')
    z = n
    chip(p - x * .55 + y * .1, x, y, z, .82, .36, 7)
    chip(p + x * .95 - y * .55, x, y, z, .38, .28, 4)
    # Capacitors, one of them leaning
    for q, r, h, tilt in ((p + x * 1.0 + y * .55, .27, .85, .0), (p + x * .38 + y * .86, .2, .6, .35), (p - x * 1.45 - y * .55, .2, .55, -.12)):
        d = unit(z + x * tilt)
        lathe([(r, 0), (r, h * .9), (r * .9, h), (r * .8, h * .97), (0, h * .97)], 9, q, d, group='board', strip='blue' if r > .22 else 'black', name='capacitor')
    # Resistors, a trimmer, a connector
    for q, d in ((p - x * .5 - y * .62, x), (p - x * .25 - y * .9, x), (p + x * .15 - y * .55, y)):
        lathe([(0, -.24), (.07, -.24), (.09, -.18), (.065, -.08), (.065, .08), (.09, .18), (.07, .24), (0, .24)], 6, q + z * .13, d, group='board', strip='ochre', soft=True, name='resistor')
        tube([q - d * .4 - z * .02, q - d * .36 + z * .12, q + d * .36 + z * .12, q + d * .4 - z * .02], .028, 'zinc', group='bolt', sides=4, caps=(False, False), name='leg')
    box(p - x * 1.55 + y * .5, x, y, z, .2, .5, .38, 'board', 'grey')
    for q in (p + x * 1.62 - y * .05, p + x * 1.62 - y * .05 - y * .32):
        lathe([(.1, 0), (.1, .12), (.07, .2), (0, .22)], 7, q, z, group='glow', strip='glow', soft=True, name='lamp')
    return pl, x, y


def solenoid(p, d, n, r=.36, L=1.5):
    """A little electric muscle: wire on a spool, a rod in it, two feet"""
    o = p + n * (r + .06)
    lathe([(0, -L / 2 - .1), (r * 1.12, -L / 2 - .1), (r * 1.12, -L / 2 + .02), (r * .9, -L / 2 + .02)], 9, o, d, strip='dark', name='spool')
    lathe([(r * .94, -L / 2), (r * .97, 0), (r * .94, L / 2)], 9, o, d, group='copper', strip='winding', soft=True, run=8, name='winding')
    lathe([(r * .9, L / 2 - .02), (r * 1.12, L / 2 - .02), (r * 1.12, L / 2 + .1), (.11, L / 2 + .1), (.11, L / 2 + .75), (.17, L / 2 + .75), (.17, L / 2 + .95), (0, L / 2 + .95)], 9, o, d, strip='steel', name='spool')
    lathe([(.10, -r - .3), (.10, .13), (0, .13)], 6, o + d * (L / 2 + .85), n, strip='dark', name='pin')
    return o - d * (L / 2 + .1), d


def thimble(name, a0, a1, off, start=.3, top=78, look='steel', nu=8, nv=8, **kw):
    p, q, F = SEG[name][2]
    L = np.linalg.norm(q - p)
    g0, g1 = GIRTH[name][2] * S, GIRTH[name][3] * S
    C = q - F[:, 0] * g1
    flat = L - g1 - start * L
    arc = (g1 + off) * top * D

    def surf(u, v):
        a = (a0 + (a1 - a0) * v) * D
        s = u * (flat + arc)
        t = np.clip((s - flat) / (g1 + off), 0, None)
        r = np.where(s < flat, g0 + (g1 - g0) * (start + s / L) + off, (g1 + off) * np.cos(t))
        x = np.where(s < flat, s - flat, (g1 + off) * np.sin(t))
        return C + F[:, 0] * x[..., None] + (F[:, 2] * np.cos(a)[..., None] + F[:, 1] * np.sin(a)[..., None]) * r[..., None]
    return Plate(surf, nu, nv, look=look, inside=C - F[:, 0] * .5, name='thimble ' + name, **kw)


def bone(name, i, s0, s1, a0, a1, off, nu=5, nv=11, **kw):
    f = onBone(name, i, s0, s1, a0, a1, off, **{k: kw.pop(k) for k in ('boxy', 'flare', 'lean') if k in kw})
    return Plate(f, nu, nv, inside=f.inside, name=f'plate {name}', **kw)


def joint(name, i, a0, a1, b0, b1, off, nu=4, nv=10, **kw):
    f = onJoint(name, i, a0, a1, b0, b1, off, **{k: kw.pop(k) for k in ('boxy', 'peak', 'flat', 'roll') if k in kw})
    return Plate(f, nu, nv, inside=f.inside, name=f'joint {name}', **kw)


def facing(name, i):
    """The angle around a bone that looks at you, in degrees"""
    F = SEG[name][i][2]
    return math.atan2(F[2, 1], F[2, 2]) / D


def buckle(p, along, n, w=1.25):
    along = unit(along - n * (along @ n))
    c = np.cross(n, along)
    k = [(0, -.5), (.42, -.5), (.5, -.42), (.5, .42), (.42, .5), (-.42, .5), (-.5, .42), (-.5, -.42), (-.42, -.5), (0, -.5)]
    tube([p + n * .24 + along * x * 1.1 + c * y * (w + .42) for x, y in k], .1, 'brass', group='bolt', sides=5, caps=(False, False), bendy=.01, name='buckle')
    tube([p + n * .24 - along * .5, p + n * .34 + along * .1, p + n * .30 + along * .62], .06, 'steel', group='bolt', sides=5, name='prong')


def lug(p, d, n, r):
    """The ring at a cable's end, under a bolt"""
    d = unit(d - n * (d @ n))
    lathe([(.36, -.05), (.36, .06), (0, .06)], 9, p, n, strip='zinc', name='lug')
    tube([p + d * .2 + n * .05, p + d * .95 + n * (.06 + r * .5)], r * .9, 'zinc', group='bolt', sides=6, name='lug')
    hexbolt(p + n * .05, n, .2, washer=False)
    return p + d * .9 + n * (.06 + r * .5)


def side(name, i, s, off, roll=0.):
    """The pivot at the side of a joint, s=1 on the thumb's side"""
    p, _, F = SEG[name][i]
    G = SEG[name][i - 1][2] if i else F
    y = turn(F[:, 0] + G[:, 0], -roll * D) @ unit(F[:, 1] + G[:, 1])
    return p + y * s * (GIRTH[name][i] * S * .9 + off), y * s


def hermite(p0, d0, p1, d1, n=26, wave=0., seed=0):
    p0, d0, p1, d1 = (A(x, float) for x in (p0, d0, p1, d1))
    t = np.linspace(0, 1, n)[:, None]
    P = (2 * t ** 3 - 3 * t ** 2 + 1) * p0 + (t ** 3 - 2 * t ** 2 + t) * d0 + (-2 * t ** 3 + 3 * t ** 2) * p1 + (t ** 3 - t ** 2) * d1
    if wave:
        q = t * np.linalg.norm(p1 - p0) * .24 + seed * 9.7
        P = P + (np.stack([noise(np.concatenate([q, q * 0 + k, q * 0], 1), seed) - .5 for k in range(3)], 1) * 2 * wave) * np.sin(t * math.pi) 
    return P


def helix(c, d, r, wire, turns, L, hint=None, sides=5, per=10, strip='copper', group='copper'):
    t, b, d = frame(d, hint)
    a = np.linspace(0, turns * 2 * math.pi, int(turns * per) + 1)
    k = a / a[-1]
    rr = r * (1 + .035 * np.sin(a * .37 + 1))
    P = c + d * ((k - .5) * L)[:, None] + t * (np.cos(a) * rr)[:, None] + b * (np.sin(a) * rr)[:, None]
    tube(P, wire, strip, group=group, sides=sides, bendy=.01, name='coil')
    return P


def build():
    global FIELD
    FIELD = Field()
    hx, hy, hz = H.T

    # -- Fingers. Every one was made on another evening. You look at them from the thumb's side, so their plates reach further down there,
    # and less far on the side where the next finger is close
    joint('index', 0, 14, 44, -42, 84, .24, look='blued', nu=3)
    k = joint('index', 0, -46, 24, -42, 88, .34, peak=.25, look='steel', nu=8, nv=13, dents=[(.6, .62, .13, .6), (.35, .3, .08, .4)], curl=(0, .08, 0, 0))
    bone('index', 0, .26, .88, -30, 112, .13, look='steel', boxy=3., curl=(0, .10, 0, .06), dents=[(.6, .7, .09, .55)])
    joint('index', 1, 6, 40, -72, 80, .22, look='blued', nu=3)
    joint('index', 1, -36, 18, -78, 88, .33, peak=.10, look='zinc', dents=[(.5, .4, .06, .5)])
    bone('index', 1, .30, .86, -66, 116, .12, look='rusty', boxy=3.6, curl=(.05, 0, 0, 0))
    joint('index', 2, -30, 26, -74, 84, .22, look='steel', nu=3)
    thimble('index', -74, 112, .13, look='steel', top=62, dents=[(.55, .6, .06, .45)])

    joint('middle', 0, 12, 42, -58, 60, .25, look='steel', nu=3)
    joint('middle', 0, -42, 22, -58, 60, .35, peak=.16, look='rusty', nu=7, nv=12, boxy=2.8, dents=[(.4, .5, .12, .7)])
    bone('middle', 0, .24, .86, -64, 110, .13, look='zinc', boxy=2.2, curl=(0, .12, 0, 0))
    joint('middle', 1, -34, 30, -76, 88, .30, peak=.2, look='steel', nu=5)
    bone('middle', 1, .26, .9, -66, 112, .12, look='steel', boxy=2.6)
    joint('middle', 2, -26, 28, -74, 82, .22, look='blued', nu=3)
    thimble('middle', -84, 112, .15, look='brassy', top=66, start=.24)

    joint('ring', 0, -44, 26, -58, 50, .33, peak=.2, look='steel', nu=6)
    bone('ring', 0, .22, .48, -66, 68, .13, look='brassy', boxy=2., nu=3)  # Two rings sawn off a pipe
    bone('ring', 0, .56, .84, -66, 72, .14, look='brassy', boxy=2., nu=3, lean=.03)
    joint('ring', 1, -36, 26, -78, 84, .27, look='rusty', nu=4)
    joint('ring', 2, -26, 24, -76, 80, .2, look='steel', nu=3)
    thimble('ring', -86, 104, .13, look='zinc', start=.34, top=70)

    joint('little', 0, -46, 26, -84, 58, .32, peak=.12, look='zinc', nu=5)
    bone('little', 0, .22, .84, -80, 52, .13, look='paint', boxy=3.2)
    joint('little', 1, -34, 28, -76, 82, .25, look='steel', nu=4)
    bone('little', 1, .28, .84, -74, 96, .12, look='steel')
    thimble('little', -92, 102, .12, look='steel', start=.2)

    # The thumb lies on its back: its nail looks down, and you see its other side. What covers it slid round to there
    t = facing('thumb', 1) * .5
    joint('thumb', 1, -25, 30, -85, 85, .60, peak=.12, look='steel', nu=5, roll=t)
    bone('thumb', 1, .30, .86, t - 84, t + 92, .25, look='rusty', boxy=2.6, nu=5, curl=(0, .1, 0, 0), dents=[(.5, .4, .08, .6)])
    joint('thumb', 2, -36, 30, -85, 85, .26, look='zinc', nu=4, peak=.08, roll=t)
    thimble('thumb', t - 80, t + 108, .14, look='steel', start=.3, top=76, dents=[(.5, .4, .08, .6)])
    # Over the ball of the thumb, a lid from something else
    o, q, F = SEG['thumb'][0]
    x = F[:, 0]
    n = A((.05, -.55, .85))
    n = unit(n - x * (n @ x))
    G = np.stack([x, np.cross(n, x), n], 1)
    f = onSheet((o + q) / 2, G, -2.5, 2.2, -1.85, 1.9, .13, taper=(.12, -.14))
    ball = Plate(f, 9, 9, .16, look='paint', inside=(o + q) / 2 - n * 2, corner=5, curl=(.16, .05, .1, .12), dents=[(.35, .6, .16, .9), (.75, .3, .08, .5)], rough=.10, name='ball')
    for u, v, k in ((.12, .5, 'hex'), (.88, .2, 'rivet'), (.88, .8, 'rivet')):
        q, n = ball.at(u, v)
        hexbolt(q, n, .27) if k == 'hex' else rivet(q, n)

    # Pivots and links
    for name, i, s, off, kind in (('index', 1, 1, .42, 'hex'), ('index', 0, 1, .42, 'hex'), ('index', 2, 1, .30, 'rivet'), ('middle', 1, 1, .36, 'hex'), ('middle', 1, -1, .36, 'rivet'), ('middle', 2, 1, .36, 'rivet'),
                                  ('ring', 1, -1, .32, 'hex'), ('ring', 1, 1, .3, 'rivet'), ('little', 1, -1, .3, 'hex'), ('little', 0, -1, .4, 'hex'), ('thumb', 1, 1, .36, 'hex'), ('thumb', 1, -1, .36, 'hex'),
                                  ('thumb', 2, 1, .32, 'rivet'), ('thumb', 2, -1, .32, 'hex')):
        q, n = side(name, i, s, off, t if name == 'thumb' else 0)
        hexbolt(q, n, .26) if kind == 'hex' else rivet(q, n, .24)
    a, n = side('index', 0, 1, .62)
    b, n2 = side('index', 1, 1, .62)
    bar(a, b, n + n2, w=.5, look='blued')
    a, n = side('middle', 1, 1, .56)
    b, n2 = side('middle', 2, 1, .52)
    bar(a, b, n + n2, w=.34, t=.1, over=.2, look='steel')

    # -- The back of the hand: one good plate, one from a tin box, bolted and stitched together
    f = onHand(1.8, 7.9, (-.15, -.3, -.3), (2.95, 3.05, 3.15, 3.4, 3.65), .14)
    big = Plate(f, 12, 9, .17, look='steel', inside=hand(4.5, 1.5, -1), dents=[(.75, .3, .13, .9), (.3, .7, .1, .7)], curl=(.12, .05, 0, 0), rough=.10, name='back')
    f = onHand(2.3, 7.4, -4.1, .25, .34, taper=(-.16, 0), skew=.25)
    tin = Plate(f, 10, 9, .13, look='paint', inside=hand(4.5, -2, -1), dents=[(.3, .3, .16, .8), (.8, .6, .1, .6)], curl=(.05, .1, .3, 0), rough=.12, corner=6, name='back')
    for u0, u1 in ((.06, .42), (.62, .9)):
        us = np.linspace(u0, u1, 9)
        q = [tin.at(u, .985) for u in us]
        bead([x[0] - x[1] * .1 for x in q], A([x[1] for x in q]))
    for u, v, k in ((.12, .12, 'hex'), (.5, .08, 'rivet'), (.88, .14, 'hex'), (.9, .5, 'slot'), (.1, .5, 'rivet'), (.5, .9, 'slot')):
        q, n = tin.at(u, v)
        {'hex': hexbolt, 'rivet': rivet, 'slot': slotted}[k](q, n)
    for u, v, k in ((.1, .88, 'hex'), (.93, .35, 'rivet')):
        q, n = big.at(u, v)
        {'hex': hexbolt, 'rivet': rivet, 'slot': slotted}[k](q, n)
    # and the side you see: a gusset between the first finger and the thumb, cut to the back's edge and welded to it
    flat = onSide(1.8, 7.9, -.93, (.05, .3, 1.0, 1.95, 1.9, 1.1, .5), .20)
    edge = big.P[:, -1]
    us = np.linspace(-1, 1, len(edge))
    us = us * (abs(us) ** 7 + 1) ** (-1 / 7) / 2 + .5
    meet = lambda u: np.stack([np.interp(u, us, edge[:, k]) for k in range(3)], -1)
    f = lambda u, v: flat(u, v) + (meet(u) - flat(u, v * 0)) * ((1 - v) ** 2)[..., None]
    web = Plate(f, 12, 9, .17, look='steel', inside=hand(4.5, 1, -.5), dents=[(.8, .45, .12, .7), (.55, .75, .1, .6)], curl=(.04, .05, 0, .08), rough=.06, snip=.015, corner=7, name='side')
    for u0, u1 in ((.09, .36), (.40, .67)):
        q = [(web.at(u, 0), big.at(u, 1)) for u in np.linspace(u0, u1, 12)]
        bead([(x[0] + y[0]) / 2 + unit(x[1] + y[1]) * .03 for x, y in q], A([unit(x[1] + y[1]) for x, y in q]), w=.24, h=.13, step=.36)
    for u, v, k in ((.05, .5, 'hex'), (.95, .5, 'rivet'), (.24, .88, 'rivet'), (.44, .94, 'rivet'), (.58, .94, 'rivet'), (.70, .93, 'rivet')):
        q, n = web.at(u, v)
        {'hex': hexbolt, 'rivet': rivet, 'slot': slotted}[k](q, n)

    # A strap holds them, round the hand and through the web of the thumb, as tight as it goes
    plates = BVHTree.FromPolygons(np.concatenate([big.part.V, web.part.V]).tolist(), np.concatenate([big.part.F, web.part.F + len(big.part.V)]).tolist())

    def under(c, d):
        r = 1.
        for _ in range(60):
            r -= np.clip(float(FIELD((c + d * r)[None])[0]) - .12, -.5, .5) * .8
        hit = plates.ray_cast((c + d * 9).tolist(), (-d).tolist(), 9.)[0]
        return r if hit is None else max(r, np.linalg.norm(A(hit) - c) + .21)
    c = hand(6.5, .9, -.1)
    d = A([H[:, 2] * math.cos(a * D) + H[:, 1] * math.sin(a * D) for a in np.linspace(20, 205, 26)])
    s = np.linspace(-.56, .56, 7)
    high = A([[under(c + hx * x, e) for x in s] for e in d])
    lie = (high @ s) / (s @ s)  # It lies aslant where the metal does
    lie = np.convolve(np.pad(lie, 2, 'edge'), np.ones(5) / 5, 'valid')
    low = (high - lie[:, None] * s).max(1)
    r = low.copy()
    for _ in range(200):
        P = d * r[:, None]
        r[1:-1] = np.maximum(low[1:-1], ((P[:-2] + P[2:]) / 2 * d[1:-1]).sum(1))
    strap = Plate(ribbon(c + d * r[:, None], unit(hx + d * lie[:, None]), 1.1), 2, 20, .16, look='cuff', group='leather', rim='leather', corner=30, rough=.03, snip=.02, inside=c, name='strap')
    q, n = strap.at(.5, .42)
    buckle(q, unit(strap.at(.5, .46)[0] - strap.at(.5, .38)[0]), n, 1.05)
    q, n = strap.at(.5, .05)
    rivet(q, n, .2)
    # A staple for the thin wires
    q, n = big.at(.60, .845)
    staple = Station(q, hx - hy * .35, n, A([[.19 - .127 * k, .075] for k in range(4)]))
    saddle(q, staple.along, n, .3, .30, foot=.24, thick=.07, high=.15, bolts=('slot', 'slot'))

    # -- The wrist: two lames over each other, then the glove's cuff, which is open along the arm
    f = onArm(-1.5, .6, -44, 112, .20)
    short = lambda u, v: f(1 - (1 - u) * (.45 + .55 * smooth(15, 75, -44 + 156 * v)), v)  # Not under the plate on the back, which comes towards it when the hand is bent up
    w1 = Plate(short, 4, 11, .15, look='rusty', inside=f.inside, rough=.05, name='wrist')
    f = onArm(-.1, 3.2, -42, 128, .46, flare=(0, .12))
    w2 = Plate(f, 4, 11, .16, look='steel', inside=f.inside, rough=.08, dents=[(.6, .4, .12, .8)], name='wrist')
    for w_, v in ((w1, .06), (w1, .94), (w2, .05), (w2, .95)):
        q, n = w_.at(.5, v)
        rivet(q, n)
    # The upper one cracked once, and was closed again
    q = [w2.at(u, .73 + .012 * math.sin(u * 11)) for u in np.linspace(.04, .78, 10)]
    bead([x[0] - x[1] * .02 for x in q], A([x[1] for x in q]), w=.22)
    f = onArm(2.6, 7.2, 138, 462, .22, flare=(0, .55), wave=.08)
    low = onArm(2.6, 7.2, 138, 462, .12, flare=(0, -.12))
    lie = lambda u, v: low(u, v) + (f(u, v) - low(u, v)) * smooth(.25, .5, v)[..., None]  # It stands off in front only. Underneath you would look into its dark inside
    Plate(lie, 6, 26, .26, look='cuff', group='leather', rim='leather', inside=f.inside, rough=.12, corner=12, curl=(0, .15, 0, .1), name='cuff')

    # -- The open arm: hoops and bars to hold everything
    for s, look, g in ((9.2, 'steel', 8), (16.2, 'rusty', -6), (23.4, 'steel', 4), (30.8, 'zinc', -3), (47.5, 'rusty', 6)):
        f = onArm(s, s + 1.0, 154 + g, 154 + g + 350, .42)
        Plate(f, 1, 18, .16, look=look, inside=f.inside, rough=.03, snip=.02, corner=12, name='hoop')
        q, n = armAt(s + .5, 149 + g, .5)
        hexbolt(q, n, .26)
    for a, s0, s1, look in ((100, 7.6, 32.8, 'steel'), (218, 8.4, 33.4, 'rusty'), (-36, 8.2, 25.6, 'zinc')):
        f = onArm(s0, s1, a - 6, a + 6, .62)
        P0, P1 = f(A([[0.]]), A([[.5]]))[0, 0], f(A([[1.]]), A([[.5]]))[0, 0]
        n = unit(armAt((s0 + s1) / 2, a, 0)[1])
        c = unit(np.cross(n, P1 - P0))
        b = Plate(lambda u, v: P0 + (P1 - P0) * u[..., None] + c * ((v - .5) * .95)[..., None] + n * (.0 + .5 * np.sin(u * math.pi) * 0)[..., None], 10, 1, .2, look=look, corner=20, rough=.03, inside=arm(16), name='bar')
        for s in (9.7, 16.7, 23.9, 31.3):
            u = (s - s0) / (s1 - s0)
            if u > 1:
                continue
            q, n1 = b.at(u, .5)
            hexbolt(q, n1, .25) if s != 16.7 else rivet(q, n1, .27)

    # Half a stovepipe over the underside, cut open where something got hot
    f = onArm(19.2, 30., 132, 208, .30)
    pipe = Plate(f, 8, 9, .15, look='rusty', inside=f.inside, rough=.10, corner=7, curl=(.05, .2, .1, .1), dents=[(.35, .5, .2, 1.1), (.75, .3, .12, .8)], name='pipe')
    for u, v, k in ((.07, .12, 'rivet'), (.07, .5, 'rivet'), (.07, .88, 'hex'), (.93, .12, 'hex'), (.93, .5, 'rivet'), (.93, .88, 'rivet')):
        q, n = pipe.at(u, v)
        hexbolt(q, n, .27) if k == 'hex' else rivet(q, n)
    f = onArm(23.2, 27.2, 136, 170, .52)
    patch = Plate(f, 4, 4, .13, look='paint', inside=f.inside, rough=.06, corner=5, curl=(.05, 0, .1, 0), name='patch')
    q = [patch.at(u, .985) for u in np.linspace(.08, .9, 9)]
    bead([x[0] - x[1] * .08 for x in q], A([x[1] for x in q]), w=.22)
    q = [patch.at(.985, v) for v in np.linspace(.1, .75, 7)]
    bead([x[0] - x[1] * .08 for x in q], A([x[1] for x in q]), w=.22)
    for v in (.15, .85):
        q, n = patch.at(.15, v)
        slotted(q, n, .24)

    # -- The elbow: three lames that slide under each other, on a pivot at each side
    for s0, s1, a0, a1, off, look, dents in ((ELBOW - 6.4, ELBOW - 1.2, 110, 328, .35, 'steel', [(.5, .2, .15, .9)]), (ELBOW + 1.2, ELBOW + 6., 114, 324, .35, 'rusty', [(.5, .3, .15, .9)]),
                                             (ELBOW - 2.8, ELBOW + 2.8, 106, 332, .62, 'paint', [(.4, .25, .2, 1.1), (.7, .5, .15, .8)])):
        f = onArm(s0, s1, a0, a1, off)
        e = Plate(f, 2, 7, .17, look=look, inside=f.inside, rough=.09, snip=.03, dents=dents, name='elbow')
        for v in (.03, .97):
            q, n = e.at(.5, v)
            hexbolt(q, n, .42) if look == 'paint' else rivet(q, n, .3)
    f = onArm(ELBOW + 7.2, ELBOW + 8.6, 66, 421, .32)
    Plate(f, 1, 17, .22, look='cuff', group='leather', rim='leather', inside=f.inside, rough=.05, corner=20, name='belt')

    # Cables may not go through any of this
    solids = [p for p in PARTS if p.name != 'glove' and p.G[0] in ('plate', 'edge', 'leather')]
    o = np.cumsum([0] + [len(p.V) for p in solids])
    Rope.solid = BVHTree.FromPolygons(np.concatenate([p.V for p in solids]).tolist(), np.concatenate([p.F + k for p, k in zip(solids, o)]).tolist())

    makeGlove()

    # -- A thin piston works the thumb
    a, n = w1.at(.35, .9)
    p, _, F = SEG['thumb'][1]
    n2 = unit(F[:, 2] * math.cos(66 * D) - F[:, 1] * math.sin(66 * D))  # The side of its joint that you see, a little underneath
    b = p + n2 * (GIRTH['thumb'][1] * S + 1.15)
    piston(a + n * 1.25, b, n + n2, r=.25, part=.52)
    lathe([(.3, -.2), (.3, 1.25), (0, 1.25)], 7, a, n, strip='dark', name='post')
    lathe([(.2, -.8), (.2, 0), (0, 0)], 6, b, n2, strip='dark', name='post')
    # and a spring pulls the first finger open again
    a, n = big.at(.93, .87)
    a = a + n * .62
    slotted(a, n, .2)
    lathe([(.13, -.72), (.13, .02), (0, .02)], 6, a, n, strip='steel', name='post')
    b, n2 = side('index', 0, 1, .86)
    d = unit(b - a)
    L = np.linalg.norm(b - a)
    helix((a + b) / 2, d, .17, .045, 10, L * .56, strip='steel', group='bolt', sides=3, per=6)
    for q, e in ((a, 1), (b, -1)):
        tube([q, q + d * e * L * .22], .045, 'steel', group='bolt', sides=4, name='hook')

    # -- The board, on the gusset, where you can watch it work
    q, n = web.at(.36, .56)
    bp, bx, by = board(q + n * .72, hx - hz * .39, n)
    bz = n

    # -- Solenoids on the fingers, pushing the next joint
    ends = {}
    for name, s, a in (('index', .50, 14), ('middle', .52, 24), ('ring', .5, 16), ('little', .5, 16)):
        p, q, F = SEG[name][0]
        f = onBone(name, 0, s, s + .01, a, a + .01, .27)
        c = f(A([[0.]]), A([[0.]]))[0, 0]
        n = unit(F[:, 2] * math.cos(a * D) + F[:, 1] * math.sin(a * D))
        r = .34 if name != 'little' else .28
        ends[name] = (*solenoid(c, F[:, 0], n, r=r, L=1.5 if name != 'little' else 1.1), (F[:, 1] * math.cos(a * D) - F[:, 2] * math.sin(a * D)) * r)

    # -- Thin wire from the board to every finger's muscle
    for k, (name, col) in enumerate((('index', 'ochre'), ('middle', 'red'), ('ring', 'blue'), ('little', 'grey'))):
        e, d, rim = ends[name]
        o = bp.at(.90 - .13 * k, .04)[0] + bz * .16
        path = Rope.run([o, staple.pin(k), e + rim + d * .06], [.10 + .03 * (3 - k), .03 + .02 * k], .07, ends=(-by, -d), step=.36, over=True, wobble=.1)
        tube(path, .062, col, sides=4, bendy=.05, name='wire')

    # -- The main bundle: along the arm, over the wrist, to the fingers and the board
    rad = [.27, .22, .22, .18, .18, .15, .15, .13]
    kind = ['black', 'grey', 'black', 'braid', 'red', 'ochre', 'black', 'blue']
    off = pack(rad, [(-.35, .3), (.15, .3), (.6, .3), (1., .2), (-.8, .2), (-.6, .7), (.4, .8), (-.1, .9)])
    held = [(47.2, 48), (30.4, 38), (23.0, 48), (15.9, 42), (8.9, 49)]
    stops = [(*armAt(ARMLEN - .3, 40, .3), 1)]
    for (s0, a0), (s1, a1) in zip([(ARMLEN - .3, 40)] + held, held):
        k = max(int((s0 - s1) / 2.4), 2)
        stops += [(*armAt(s0 + (s1 - s0) * x, a0 + (a1 - a0) * smooth(0, 1, x), .75 - .24 * math.sin(math.pi * x)), 0) for x in np.arange(1, k) / k] + [(*armAt(s1, a1, .75), 1)]
    q, n = armAt(7., 49, 0)  # Over the edge of the cuff
    stops.append((A(Rope.solid.ray_cast((q + n * 3).tolist(), (-n).tolist(), 3.)[0]) + n * .2, n, .6))
    q, n = w2.at(.45, .47)
    stops.append((q + n * .06, n, 1))
    st = [Station(q, -ARM[:, 0], n, off) for q, n, tight in stops if tight == 1]
    for x in st[1:]:
        x.clamp(rad, .75)
    goal = ['index', 'middle', 'ring', 'little']
    for i, (r, path) in enumerate(zip(rad, loom(stops, off))):
        Rope.laid.append((path, r))
        go = unit(path[-1] - path[-2])
        if i < 4:
            e, d, _ = ends[goal[i]]
            path = np.concatenate([path, Rope.run([path[-1], e], .05 + .05 * RNG.random(), r, ends=(go, -d), over=True, wobble=.1)[1:]])
        elif i < 6:
            e = bp.at(.02, .82 - .2 * (i - 4))[0] + bz * .2 - bx * .02
            path = np.concatenate([path, Rope.run([path[-1], e], .10, r, ends=(go, -bx), wobble=.1)[1:]])
        tube(path, r, kind[i], sides=7 if r > .2 else 6 if r > .16 else 5, bendy=.12, name='cable')

    # A second, heavier bundle comes down the arm, as far as a block of screws on one of the bars
    rad2 = [.3, .3, .24]
    off2 = pack(rad2, [(.3, .3), (0, .9), (-.3, .3)])
    way = [(ARMLEN - .3, 66, .2, 1), (55, 70, .2, 0), (48, 74, .5, 0), (46.8, 74, .5, 1), (42, 75, .3, 0), (37, 74, .3, 0), (33.6, 73, .3, 1), (31.3, 73, .5, 0), (27.6, 75, .3, 0), (23.9, 77, .5, 0), (19.6, 78, .2, 1)]
    stops = [(*armAt(*x[:3]), x[3]) for x in way]
    st2 = [Station(q, -ARM[:, 0], n, off2) for q, n, tight in stops if tight]
    for x in st2[1:]:
        x.clamp(rad2, .75)
    p, n = armAt(11.4, 91, .72)
    c = unit(np.cross(n, ARM[:, 0]))
    box(p, unit(-ARM[:, 0]), c, n, .62, 1.02, .62, 'board', 'dark', foot=.02)
    for i, (r, col, path) in enumerate(zip(rad2, ('red', 'black', 'ochre'), loom(stops, off2))):
        Rope.laid.append((path, r))
        e = p + c * (i - 1) * .64 + n * .3 - ARM[:, 0] * .56
        path = np.concatenate([path, Rope.run([path[-1], e], .04, r, ends=(unit(path[-1] - path[-2]), -ARM[:, 0]), wobble=.1)[1:]])
        tube(path, r, col, sides=7, bendy=.12, name='cable')
        slotted(p + c * (i - 1) * .64 + n * .62, n, .24, strip='zinc')
    # Three cells in a row, soldered to each other, and a valve that shouldn't be needed
    d = -ARM[:, 0]
    for k in range(3):
        p, n = armAt(26.4, 102 + k * 13., .78)
        lathe([(0, -2.2), (.64, -2.2), (.70, -2.1), (.70, 2.0), (.62, 2.1), (.26, 2.1), (.26, 2.32), (0, 2.32)], 9, p, d, group='board', strip=('black', 'ochre', 'black')[k], name='cell')
    f = lambda s: ribbon(A([armAt(s, a, .78)[0] + armAt(s, a, 0)[1] * (.86 if 96 < a < 134 else -.35) for a in (90, 94, 98, 106, 115, 124, 132, 136, 140)]), ARM[:, 0], .55)
    for s in (24.9, 27.7):
        Plate(f(s), 1, 14, .08, look='zinc', corner=20, rough=.01, snip=.02, inside=arm(s), name='band')
        q, n = armAt(s, 88, .5)
        slotted(q, n, .24)
    p, n = armAt(13.2, 18, .3)
    lathe([(.62, -.2), (.62, .35), (.52, .45), (0, .45)], 9, p, n, group='board', strip='dark', name='socket')
    lathe([(.40, .44), (.40, .62), (.24, .72), (.24, 1.9), (.10, 2.05), (0, 2.05)], 8, p, n, strip='zinc', name='plates')
    for k in range(3):
        a = k * 2.1
        t, b, _ = frame(n)
        o = p + (t * math.cos(a) + b * math.sin(a)) * .36
        tube([o + n * .4, o + n * 1.2, o + n * 2.0], .035, 'steel', group='bolt', sides=3, name='pin')
    helix(p + n * 1.3, n, .33, .045, 4, 1.0, strip='glow', group='glow', sides=3, per=7)
    # A big old capacitor, held by two bands
    p, n = armAt(18.4, 128, .95)
    d = -ARM[:, 0]
    lathe([(0, -2.4), (.80, -2.4), (.92, -2.3), (.92, 2.2), (.86, 2.3), (.86, 2.2), (0, 2.2)], 12, p, d, group='board', strip='blue', name='can')
    for s in (-1.5, 1.3):
        lathe([(.92, -.22), (.97, -.22), (.97, .22), (.92, .22)], 12, p + d * s, d, strip='zinc', name='band')
    for s in (-.35, .35):
        lathe([(.14, 2.2), (.14, 2.5), (0, 2.5)], 6, p + n * s, d, strip='brass', name='pole')

    # -- What hangs loose
    def loose(p0, d0, p1, d1, r, strip, n=8, long=1.3, wave=.25, seed=1, mark=True):
        P = hermite(p0, d0, p1, d1, 30, wave, seed)
        k = 9 + seed  # Mended once, with tape
        for q in (P[:k + 1], P[k + 4:]):
            tube(q, r, strip, sides=7, bendy=.06, name='loose cable')
        tube(P[k:k + 5], [r * 1.15, r * 1.24, r * 1.3, r * 1.24, r * 1.15], 'black' if strip != 'black' else 'grey', group='rubber', sides=7, bendy=.05, name='tape')
        d = unit(P[-1] - P[-2])
        splay(P[-1], d, r, n=n, long=long)
        if mark:
            spark(P[-1] + d * long * .8, d)
        Rope.laid.append((P, r))
    # Where they end, in real centimetres from the Frame's middle: free all around. On an upright phone the arm comes up out of the sand
    # and the flame stands right beside it. There the grey one ends short of the flame, and the red one and the coil's in the sand
    at = lambda x, y, z: A((x, y, z)) * S
    w = st[-1]
    loose(w.pin(7), w.along * -1 + w.n * 9, at(17., 5.9, 3.2), A((-8, -5, 2)), .15, 'blue', seed=2, wave=.35)
    loose(w.pin(6), w.along * -3 + w.n * 13, at(22.2, 2.6, 4.6), A((4, -4, 2)), .18, 'black', seed=3, n=9, long=1.5, wave=.2)
    p, n = armAt(13.6, 112, .62)
    p = lug(p, ARM[:, 0], n, .24)
    loose(p, ARM[:, 0] * 9 + n * 13, at(22.1, -8.35, 2.6), A((-9, 2, 1)), .24, 'red', seed=4, n=10, long=1.5, wave=.5)

    # -- The coil under the wrist. One of its leads came off
    p, n = armAt(2.4, 118, 1.62)
    d = unit(-ARM[:, 0] + n * .05)
    lathe([(0, -2.2), (.2, -2.2), (.2, 2.2), (0, 2.2)], 7, p, d, strip='dark', name='core')
    P = helix(p, d, .72, .125, 9, 3.0, sides=4)
    for s in (-1, 1):
        lathe([(0, 1.62), (.95, 1.62), (.95, 1.8), (0, 1.8)], 10, p, d * s, group='board', strip='dark', name='cheek')
        q = p + d * s * 1.95
        lathe([(.3, -.1), (.3, .16), (.16, .3), (0, .3)], 6, q, d * s, strip='zinc', name='nut')
    loose(p + d * 2.2, d * 6 + A((0, 0, 5)), at(22.3, -5.9, 4.6), A((-1, -8, 1)), .15, 'black', seed=5, n=7, long=1.2, wave=.3)
    p, n = armAt(9.7, 170, .62)
    p = lug(p, ARM[:, 0], n, .2)
    loose(p, ARM[:, 0] * 11 + A((0, 0, -9)), at(15.6, -4.4, 1.2), A((-6, 5, 3)), .2, 'grey', seed=6, n=9, wave=.5)

    # -- The hose, under the arm to the thumb's plate
    e, n = hoseEnd()
    p0, n0 = armAt(31.2, 140, .95)
    p1, n1 = armAt(16.4, 154, .95)
    p2, n2 = armAt(9.0, 150, 1.0)
    path = Rope.run([p0, p1, p2, e], [.05, .05, .10], .46, ends=(ARM[:, 0], -n), stiff=.55, step=.6, weight=.02)
    tube(path, .46, 'hose', group='rubber', sides=10, bendy=.07, name='hose')
    # It starts at a tap on the pipe's end
    d = -ARM[:, 0]
    lathe([(.52, -.5), (.52, .5), (.42, .6), (.42, 1.5), (0, 1.5)], 8, p0, d, strip='brass', name='tap')
    lathe([(.16, 0), (.16, 1.0), (.5, 1.0), (.5, 1.16), (0, 1.16)], 7, p0 + d * .95, n0, strip='brass', name='tap')
    lathe([(.4, -1.2), (.4, 0), (0, 0)], 7, p0 + d * .1, n0, strip='dark', name='foot')
    d = unit(path[-1] - path[-4])
    lathe([(.3, -.4), (.3, .5), (.44, .5), (.44, .8), (0, .8)], 6, path[-1], d, strip='brass', name='fitting')
    lathe([(.88, -.55), (.88, -.06), (.82, .02), (0, .02)], 16, e - n * .55, n, group='plate', strip='steel', name='flange')
    jubilee(path[-5], unit(path[-3] - path[-7]), .48, n)
    s = Station(p1 - n1 * .5, -ARM[:, 0], n1, A([[0, .46]])); s.clamp(.5, .8)
    s = Station(p2 - n2 * .5, -ARM[:, 0], n2, A([[0, .46]])); s.clamp(.5, .8)


def hoseEnd():
    """On the thumb's root, underneath and a little away from you"""
    p, q, F = SEG['thumb'][0]
    n = A((.10, -.92, -.34))
    n = unit(n - F[:, 0] * (n @ F[:, 0]))
    c = p + (q - p) * .30 + n * 6
    for _ in range(60):
        c = c - n * max(float(FIELD(c[None])[0]) - .05, 0) * .8
    return c + n * .5, unit(n - F[:, 0] * .8)


def jubilee(p, d, r, hint):
    """A worm-drive clip"""
    t, b, d = frame(d, hint)
    a = np.linspace(0, 2 * math.pi, 17)
    path = [p + (t * math.cos(x) + b * math.sin(x)) * (r + .05 + .05 * x / 6.3) for x in a]
    Plate(ribbon(path, d, .55), 1, 16, .07, look='zinc', corner=20, rough=0, snip=0, inside=p + (t * -r) * .0 + 0 * p, name='clip')
    q = p + t * (r + .2)
    box(q, b, d, t, .42, .24, .2, 'bolt', 'zinc', foot=.12)
    lathe([(.17, -.7), (.17, .5), (.24, .5), (.24, .78), (0, .78)], 6, q + t * .06, b, strip='steel', name='worm')



# ---- The texture: one square for everything. The upper part is unwrapped, the lower part has strips that run across it

STRIPS = {'black': 22, 'grey': 22, 'red': 22, 'ochre': 22, 'blue': 22, 'braid': 24, 'copper': 14, 'burnt': 14, 'winding': 18, 'hose': 30, 'weld': 26, 'steel': 18, 'zinc': 16, 'dark': 16, 'brass': 16, 'glow': 10}
SIZE = 1024


def bands():
    out, y = {}, 0
    for k, h in STRIPS.items():
        out[k] = ((y + 2) / SIZE, (y + h - 2) / SIZE)
        y += h
    return out, y / SIZE


BAND, BANDTOP = bands()


def joined():
    """All parts as arrays: places, normals, triangles, groups, corners' uv (in cm where unwrapped), and what each triangle belongs to"""
    o = np.cumsum([0] + [len(p.V) for p in PARTS])
    V = np.concatenate([p.V for p in PARTS])
    N = np.concatenate([p.N for p in PARTS])
    F = np.concatenate([p.F + k for p, k in zip(PARTS, o)])
    G = A([g for p in PARTS for g in p.G])
    I = np.concatenate([np.full(len(p.F), i) for i, p in enumerate(PARTS)])
    L = np.concatenate([p.local for p in PARTS])
    E = np.concatenate([p.edge for p in PARTS])
    return V, N, F, G, I, L, E


def unwrap(V, F, I, L):
    """Corner uvs. Strips are placed directly; the rest is packed above them"""
    uv = np.zeros((len(F), 3, 2))
    strip = A([p.strip is not None for p in PARTS])[I]
    for i, p in enumerate(PARTS):
        if p.strip:
            m = I == i
            a, b = BAND[p.strip]
            c = L[F[m]].copy()
            c[..., 1] = a + (b - a) * np.clip(c[..., 1], 0, 1)
            uv[m] = c
    ids = np.nonzero(~strip)[0]
    # The glove is cut by Blender, once for what shows and once for what doesn't
    for i, p in enumerate(PARTS):
        if p.strip:
            continue
        m = np.nonzero(I == i)[0]
        if p.name == 'glove':
            for hid in (False, True):
                k = m[p.hidden == hid]
                if len(k):
                    uv[k] = cut(V, F[k]) * (.45 if hid else 1.)
        else:
            x = V[F[m]][:, 0, 0].mean()
            k = getattr(p, 'shrink', 1.) * (1. if x < 40 else .75 if x < 54 else .4)
            if p.look == 'pcb':
                k *= 1.6
            uv[m] = L[F[m]] * k
        if p.name == 'glove':
            far = V[F[m]][:, :, 0].mean(1) > 52
            uv[m[far]] *= .5
    uv[ids] = pack2(V, F[ids], uv[ids])
    return uv


def islands(F, uv):
    """Which triangles hang together on the sheet"""
    key = np.concatenate([F.reshape(-1, 1), np.round(uv.reshape(-1, 2) * 200)], 1)
    _, c = np.unique(key, axis=0, return_inverse=True)
    c = c.reshape(-1, 3)
    root = np.arange(c.max() + 1)
    while True:
        low = root[c].min(1)
        new = root.copy()
        for k in range(3):
            np.minimum.at(new, c[:, k], low)
        new = new[new]
        if (new == root).all():
            return np.unique(root[c[:, 0]], return_inverse=True)[1]
        root = new


def pack2(V, F, uv, cells=512):
    """Puts the pieces next to each other by their true shapes, as large as they go, above the strips"""
    isl = islands(F, uv)
    out = uv.copy()
    pieces = []
    for i in range(isl.max() + 1):
        m = np.nonzero(isl == i)[0]
        q = uv[m].reshape(-1, 2)
        q = q - q.mean(0)
        best = min(np.linspace(0, math.pi / 2, 31)[:-1], key=lambda a: np.prod(np.ptp(q @ A([[math.cos(a), -math.sin(a)], [math.sin(a), math.cos(a)]]), axis=0)))
        q = q @ A([[math.cos(best), -math.sin(best)], [math.sin(best), math.cos(best)]])
        if np.ptp(q[:, 0]) < np.ptp(q[:, 1]):
            q = q @ A([[0, 1], [-1, 0]])
        pieces.append((m, (q - q.min(0)).reshape(-1, 3, 2)))
    pieces.sort(key=lambda p: -np.prod(np.ptp(p[1].reshape(-1, 2), axis=0)))
    top = int(math.ceil(BANDTOP * cells)) + 1
    high = cells - top
    total = sum(np.abs(area2(q)).sum() for _, q in pieces)

    def place(k):
        full = np.zeros((high, cells), np.float32)
        full[0] = 1
        where = []
        for m, q in pieces:
            done = None
            for flip in (False, True):
                t = (q @ A([[0, 1], [-1, 0]]) if flip else q) * k * cells
                t = t - t.reshape(-1, 2).min(0)
                w, h = np.ceil(t.reshape(-1, 2).max(0)).astype(int) + 2
                if w >= cells or h >= high:
                    continue
                mask = np.zeros((h, w), bool)
                for T in t + 1:
                    x0, y0 = np.floor(T.min(0)).astype(int)
                    x1, y1 = np.ceil(T.max(0)).astype(int)
                    x, y = np.meshgrid(np.arange(x0, x1 + 1), np.arange(y0, y1 + 1))
                    ok = np.ones(x.shape, bool)
                    c = T.mean(0)
                    for s in range(3):
                        a_, b_ = T[s], T[(s + 1) % 3]
                        e = A([b_[1] - a_[1], a_[0] - b_[0]])
                        e = e / max(np.linalg.norm(e), 1e-9)
                        if (c - a_) @ e < 0:
                            e = -e
                        ok &= (x + .5 - a_[0]) * e[0] + (y + .5 - a_[1]) * e[1] > -1.05
                    ok = ok[max(0, -y0):, max(0, -x0):]
                    y0, x0 = max(y0, 0), max(x0, 0)
                    ok = ok[:h - y0, :w - x0]
                    mask[y0:y0 + ok.shape[0], x0:x0 + ok.shape[1]] |= ok
                f = np.fft.irfft2(FULL[0] * np.conj(np.fft.rfft2(mask, SHAPE)), SHAPE)[:high - h + 1, :cells - w + 1] < .5
                if not f.any():
                    continue
                y = np.argmax(f.any(1))
                x = np.argmax(f[y])
                if done is None or y + h < done[0]:
                    done = (y + h, y, x, mask, t)
            if done is None:
                return None
            _, y, x, mask, t = done
            full[y:y + mask.shape[0], x:x + mask.shape[1]] += mask
            FULL[0] = np.fft.rfft2(full, SHAPE)
            where.append((m, (t + A([x + 1, y + 1 + top])) / cells))
        return where
    SHAPE = (high * 2, cells * 2)
    lo, hi = math.sqrt(.40 * (1 - BANDTOP) / total), math.sqrt(.92 * (1 - BANDTOP) / total)
    best = None
    for _ in range(6):
        k = (lo + hi) / 2 if best else lo
        FULL = [np.zeros((SHAPE[0], SHAPE[1] // 2 + 1), complex)]
        got = place(k)
        if got:
            best, lo = got, k
        else:
            hi = k
            if not best:
                lo *= .85
    for m, q in best:
        out[m] = q
    print('packed', len(pieces), 'pieces, used', round(sum(np.abs(area2(q)).sum() for _, q in best) / (1 - BANDTOP), 2))
    return out


def cut(V, F):
    used, G = np.unique(F, return_inverse=True)
    G = G.reshape(F.shape)
    me = bpy.data.meshes.new('cut')
    me.from_pydata(V[used].tolist(), [], G.tolist())
    me.uv_layers.new(name='uv')
    ob = bpy.data.objects.new('cut', me)
    bpy.context.scene.collection.objects.link(ob)
    bpy.context.view_layer.objects.active = ob
    ob.select_set(True)
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.smart_project(angle_limit=70 * D, island_margin=.001, area_weight=.6, scale_to_bounds=False, correct_aspect=True)
    bpy.ops.object.mode_set(mode='OBJECT')
    out = np.zeros(len(me.loops) * 2)
    me.uv_layers[0].data.foreach_get('uv', out)
    out = out.reshape(-1, 3, 2)
    bpy.data.objects.remove(ob)
    return out * math.sqrt(area3(V[F]).sum() / np.abs(area2(out)).sum())


area3 = lambda T: np.linalg.norm(np.cross(T[:, 1] - T[:, 0], T[:, 2] - T[:, 0]), axis=1) / 2
area2 = lambda T: ((T[:, 1, 0] - T[:, 0, 0]) * (T[:, 2, 1] - T[:, 0, 1]) - (T[:, 1, 1] - T[:, 0, 1]) * (T[:, 2, 0] - T[:, 0, 0])) / 2


def raster(uv, which, res):
    """For every texel: which triangle, and where in it"""
    tri = np.full((res, res), -1)
    W_ = np.zeros((res, res, 3), np.float32)
    P = uv * res - .5
    for t in which:
        a, b, c = P[t]
        x0, y0 = np.maximum(np.floor(P[t].min(0)).astype(int), 0)
        x1, y1 = np.minimum(np.ceil(P[t].max(0)).astype(int), res - 1)
        det = (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])
        if abs(det) < 1e-9 or x1 < x0 or y1 < y0:
            continue
        x, y = np.meshgrid(np.arange(x0, x1 + 1), np.arange(y0, y1 + 1))
        v = ((x - a[0]) * (c[1] - a[1]) - (y - a[1]) * (c[0] - a[0])) / det
        w = ((b[0] - a[0]) * (y - a[1]) - (b[1] - a[1]) * (x - a[0])) / det
        u = 1 - v - w
        e = -.02
        m = (u >= e) & (v >= e) & (w >= e)
        tri[y0:y1 + 1, x0:x1 + 1][m] = t
        W_[y0:y1 + 1, x0:x1 + 1][m] = np.stack([u, v, w], -1)[m]
    return tri, W_


def worley(P, seed=0):
    """Distance to the nearest of scattered points, and which one"""
    i = np.floor(P)
    best = np.full(P.shape[:-1], 9.)
    who = np.zeros(P.shape[:-1])
    for a in (-1, 0, 1):
        for b in (-1, 0, 1):
            for c in (-1, 0, 1):
                j = i + A((a, b, c))
                q = j + np.stack([hash3(j, seed + k) for k in (1, 2, 3)], -1)
                d = ((P - q) ** 2).sum(-1)
                n = d < best
                best[n] = d[n]
                who[n] = hash3(j[n], seed + 9)
    return np.sqrt(best), who


def mix(a, b, t):
    t = np.asarray(t)[..., None] if np.ndim(a) and np.shape(a)[-1:] == (3,) or np.ndim(b) and np.shape(b)[-1:] == (3,) else t
    return a + (np.asarray(b) - a) * t


def metal(P, N, e, ao, look, tone, L, weld, seed):
    """Colour, roughness, metalness and height (cm) of sheet metal"""
    n = len(P)
    cloud = fbm(P * .45 + tone[:, None] * 9, 3, 4)
    fine = fbm(P * 3.1, 5, 3)
    grit = noise(P * 14, 6)
    # Scratches: long noise, in a few directions
    s1 = noise(np.stack([L[:, 0] * .9 + L[:, 1] * .25, L[:, 1] * 26 - L[:, 0] * 7, tone * 50], 1), 8)
    s2 = noise(np.stack([L[:, 0] * 22 + L[:, 1] * 12, L[:, 1] * .8 - L[:, 0] * 1.4, tone * 70], 1), 9)
    s3 = noise(np.stack([L[:, 0] * 34 - L[:, 1] * 20, L[:, 1] * .6 + L[:, 0], tone * 90], 1), 10)
    scratch = smooth(.80, .93, s1) * smooth(.4, .6, cloud) + smooth(.82, .95, s2) * .8 + smooth(.86, .96, s3) * .7
    # Hammer: shallow bowls that meet in soft ridges
    d, who = worley(np.concatenate([L * 1.25, tone[:, None] * 30], 1) + (fine[:, None] - .5) * .25, 11)
    bowl = d * d
    d2, _ = worley(np.concatenate([L * 2.3, tone[:, None] * 40], 1), 12)
    h = bowl * .085 + d2 * d2 * .016 + (fine - .5) * .006 - scratch * .005 + (grit - .5) * .0025
    base = np.full((n, 3), .0) + A((.335, .33, .32))
    c = base * (.80 + .28 * cloud)[:, None] * (.96 + .06 * who)[:, None]
    rough = .38 + .12 * cloud + .14 * (fine - .5)
    met = np.ones(n)
    worn = smooth(.16, .01, e + (fine - .5) * .85)
    patch = fbm(P * 1.5 + tone[:, None] * 5, 21, 6)
    if look == 'blued':
        c = mix(A((.085, .095, .125)), A((.13, .115, .12)), smooth(.35, .7, cloud)) * (.8 + .4 * who)[:, None]
        c = mix(c, A((.36, .35, .34)), np.clip(worn + scratch * .7, 0, 1))
        rough = rough - .04
    elif look == 'zinc':
        d, who = worley(P * 4.5 + (fine[:, None] - .5) * .8, 31)
        c = mix(A((.30, .315, .325)), A((.36, .375, .38)), who) * (.8 + .3 * cloud)[:, None]
        h = h * .5
        rough = .40 + .07 * who
        white = smooth(.60, .72, patch) * .6
        c = mix(c, A((.55, .56, .54)), white)
        rough = rough + white * .3
        met = met - white * .6
    elif look == 'brassy':
        c = mix(A((.20, .155, .085)), A((.115, .085, .055)), smooth(.35, .65, cloud)) * (.8 + .4 * fine)[:, None]
        c = mix(c, A((.36, .29, .17)), np.clip(worn * .8 + scratch * .5, 0, 1))
        green = smooth(.62, .74, patch) * smooth(.95, .5, ao)
        c = mix(c, A((.12, .21, .17)), green * .7)
        met = met - green * .7
        rough = rough + .06
        h = h * .6
    elif look == 'paint':
        # Enamel from a box that had another life: chipped to the primer and through it
        t = patch + worn * .24 + smooth(.55, .1, e) * .06 + (fine - .5) * .34 + (grit - .5) * .08 + scratch * .22
        chip = smooth(.605, .625, t)
        deep = smooth(.645, .67, t)
        coat = mix(A((.105, .150, .140)), A((.150, .185, .165)), cloud) * (.86 + .2 * fine)[:, None]
        coat = mix(coat, A((.24, .25, .22)), smooth(.55, .8, cloud) * .35)
        steel = c * .7
        rust = mix(A((.060, .028, .017)), A((.165, .074, .036)), np.clip(fine * 1.5 - .25, 0, 1))
        c = mix(coat, A((.20, .115, .085)), chip)
        c = mix(c, mix(rust, steel, smooth(.4, .6, grit * .4 + worn * .5)), deep)
        rough = mix(.42 + .16 * cloud, .72 + 0 * cloud, chip)
        rough = mix(rough, .5 + 0 * cloud, deep * worn)
        met = deep * (.35 + .5 * worn)
        h = h * .8 - chip * .010 - deep * .008
    if look in ('steel', 'rusty'):
        c = mix(c, A((.62, .61, .59)), np.clip(worn * .75 + scratch * .45, 0, 1))
        rough = rough - worn * .12
        # Rust starts at the edges, in the pits and under the bolts
        t = patch + smooth(.8, .3, ao) * .10 + smooth(.5, .1, e) * .05
        lim = .625 if look == 'steel' else .52
        film = smooth(lim - .10, lim + .06, t + (fine - .5) * .30) * .45  # A brown breath of it, then the real thing
        rust = np.maximum(film, smooth(lim, lim + .12, t + (fine - .5) * .42 + (grit - .5) * .12)) * (1 - worn * .7)
        rc = mix(A((.065, .030, .018)), A((.175, .078, .036)), np.clip(fine * 1.5 - .25, 0, 1))
        rc = mix(rc, A((.055, .030, .024)), smooth(.5, .7, cloud) * smooth(.6, 1., rust))
        c = mix(c, rc, rust * .93)
        rough = mix(rough, .86 + 0 * rough, smooth(.2, 1., rust))
        met = 1 - smooth(.35, 1., rust) * .85
        h = h + rust * ((fine - .5) * .030 + (grit - .5) * .014)
    # Where it was welded: straw, purple, blue, and soot close to the bead
    if weld is not None:
        w = weld * 1.45 + (fine - .5) * .25
        on = met * smooth(1.7, .9, w)
        tint = np.stack([np.interp(w, [.2, .5, .75, 1.0, 1.35], [a, b, x, y, z]) for a, b, x, y, z in ((.09, .12, .16, .26, .32), (.09, .13, .11, .19, .31), (.10, .19, .13, .11, .29))], -1)
        c = mix(c, tint, on * .75)
        soot = smooth(.62, .28, w)
        c = mix(c, A((.035, .032, .03)), soot * .8)
        rough = mix(rough, .75 + 0 * rough, soot * .7)
    # Oil and hand dirt in every corner
    dirt = smooth(.85, .30, ao) * .75 + smooth(.50, .85, fbm(P * .8, 41, 4)) * .12
    dirt = np.clip(dirt * (1 - worn * .5), 0, .88)
    c = mix(c, A((.040, .033, .026)), dirt)
    rough = mix(rough, .62 + .2 * fine, dirt)
    met = met * (1 - dirt * .6)
    return c, rough, met, h


def leather(P, N, e, ao, look, L, near):
    cloud = fbm(P * .5, 51, 4)
    fine = fbm(P * 3.5, 53, 3)
    d, who = worley(P * 9.5 + (fine[:, None] - .5) * 1.2, 55)
    grain = d
    # Creases, more of them in the bends
    r1 = 1 - np.abs(fbm(P * A((1.6, 1.6, 1.6)), 57, 4) * 2 - 1)
    r2 = 1 - np.abs(fbm(P * 3.4 + 40, 58, 3) * 2 - 1)
    crease = np.maximum(smooth(.955, .998, r1), smooth(.95, 1., r2) * .55) * smooth(.35, .6, noise(P * .8, 59))
    c = mix(A((.080, .044, .026)), A((.125, .072, .042)), smooth(.25, .75, cloud)) * (.84 + .25 * who)[:, None]
    rough = .50 + .18 * cloud
    h = grain * .010 - crease * .035 + (cloud - .5) * .05 + (fine - .5) * .018
    if look == 'cuff':
        c = mix(A((.110, .066, .040)), A((.165, .102, .060)), smooth(.25, .75, cloud)) * (.84 + .25 * who)[:, None]
        rim = smooth(.30, .10, e)
        c = mix(c, A((.05, .028, .018)), rim * .6)
        stitch = smooth(.05, .02, np.abs(e - .34)) 
        on = smooth(.35, .5, np.abs(((L[:, 0] + L[:, 1]) / .30) % 1 - .5) * 2)
        c = mix(c, A((.34, .28, .19)), stitch * on)
        h = h + stitch * (on * .035 - .02)
    # The arm is wrapped in a strap of its own
    if look == 'glove':
        q = (P - W) @ ARM
        lap = (-q[:, 0] / 2.7 + np.arctan2(q[:, 1], q[:, 2]) / (2 * math.pi)) % 1.
        on = smooth(-5, -8, q[:, 0])
        wc = mix(A((.095, .070, .047)), A((.150, .112, .076)), cloud) * (.85 + .25 * who)[:, None]
        c = mix(c, wc, on)
        line = smooth(.90, .97, lap) + smooth(.05, .0, lap)
        c = mix(c, A((.028, .018, .012)), on * np.clip(line, 0, 1) * .9)
        h = h - on * np.clip(line, 0, 1) * .05
        # Seams with thread, along the sides of the fingers and round the thumb
        s, run = seams(P)
        ridge = np.exp(-(s / .085) ** 2)
        h = h + ridge * .045 - np.exp(-((s - .17) / .05) ** 2) * .03
        off = np.exp(-((s - .20) / .035) ** 2)
        thread = off * smooth(.3, .45, np.abs((run / .26) % 1 - .5) * 2)
        c = mix(c, A((.030, .018, .012)), np.exp(-((s - .10) / .05) ** 2) * .6)
        c = mix(c, A((.36, .29, .19)), thread * .9)
        h = h + thread * .03
    # Rubbed bright where it's proud, black with oil where the metal works on it
    rub = smooth(.45, .90, fbm(P * 1.3, 61, 4)) * smooth(.75, 1., ao)
    c = mix(c, A((.27, .175, .11)), rub * .42 * (1 - crease))
    scuff = smooth(.80, .92, noise(P * A((3, 19, 5)), 63)) * .5
    c = mix(c, A((.30, .21, .14)), scuff * smooth(.4, .7, cloud) * .6)
    c = mix(c, c * .62, crease)
    oil = np.clip(smooth(.9, .35, ao) * .8 + smooth(.55, .05, near) * .75 + smooth(.58, .80, fbm(P * .7, 65, 4)) * .35, 0, .92)
    c = mix(c, A((.018, .013, .010)), oil)
    rough = np.clip(rough - oil * .10 + rub * .06, .25, .95)
    return c, rough, np.zeros(len(P)), h


SEAMS = []


def seams(P):
    """Distance to the nearest seam and how far along it"""
    if not SEAMS:
        for k, s0 in (('index', 1), ('index', -1), ('middle', 1), ('middle', -1), ('ring', -1), ('ring', 1), ('little', -1), ('thumb', 1), ('thumb', -1)):
            pts = []
            for i, (p, q, F) in enumerate(SEG[k]):
                for t in np.linspace(0, .9 if i == 2 else 1, 5)[(1 if i else 0):]:
                    g = (GIRTH[k][i] * (1 - t) + GIRTH[k][i + 1] * t) * S
                    pts.append(p + (q - p) * t + F[:, 1] * s0 * g - F[:, 2] * g * .25)
            SEAMS.append(curve(A(pts), 5))
        # From the first finger's side down to the wrist, and round the ball of the thumb
        SEAMS.append(onto(curve(A([SEAMS[0][4], hand(7.4, 3.8, -.5), hand(6.3, 3.8, -.8), hand(4.4, 3.6, -.6), hand(2., 2.6, .3), hand(-.4, 2.2, .7)]), 8)))
        SEAMS.append(onto(curve(A([hand(6.2, 3.4, -1.6), hand(5., 4.6, -1.2), hand(3.6, 4.6, 0.), hand(2.2, 3.6, .6)]), 8)))
    best, run = np.full(len(P), 9.), np.zeros(len(P))
    for s in SEAMS:
        a, b = s[:-1], s[1:]
        at = np.concatenate([[0], np.cumsum(np.linalg.norm(b - a, axis=1))])
        box_ = ((P > s.min(0) - .5) & (P < s.max(0) + .5)).all(1)
        k = np.nonzero(box_)[0]
        for i in range(len(a)):
            d = b[i] - a[i]
            L = d @ d
            q = P[k] - a[i]
            t = np.clip(q @ d / max(L, 1e-9), 0, 1)
            r = np.linalg.norm(q - t[:, None] * d, axis=1)
            n = r < best[k]
            best[k[n]] = r[n]
            run[k[n]] = at[i] + t[n] * math.sqrt(L)
    return best, run


def onto(P):
    for _ in range(30):
        P = P - FIELD.slope(P) * FIELD(P)[:, None] * .8
    return P


def pcb(L, P):
    """The board: L runs over it in cm, from its middle"""
    n = len(L)
    x, y = L[:, 0] - L[:, 0].mean(), L[:, 1]
    fine = fbm(P * 4, 71, 3)
    c = np.tile(A((.018, .062, .042)), (n, 1)) * (.8 + .4 * fine)[:, None]
    h = np.zeros(n)
    met = np.zeros(n)
    # Tracks: lines that turn at 45 degrees, in lanes
    lane = .19
    t = np.zeros(n)
    for k, (dx, dy, sel) in enumerate((((1, 0, 81)), (0, 1, 82), (.7071, .7071, 83))):
        u, v = x * dx + y * dy, -x * dy + y * dx
        j = np.floor(v / lane)
        cell = np.floor(u / .85)
        on = hash3(np.stack([j, cell, j * 0 + k], 1), sel) > (.45, .62, .80)[k]
        t = np.maximum(t, smooth(.040, .028, np.abs((v / lane) % 1 - .5) * lane) * on)
    c = mix(c, A((.045, .125, .075)), t)
    h += t * .008
    gx, gy = (x / .38) % 1 - .5, (y / .38) % 1 - .5
    r = np.hypot(gx, gy) * .38
    pad = smooth(.085, .070, r) * (hash3(np.stack([np.floor(x / .38), np.floor(y / .38), x * 0], 1), 85) > .55)
    c = mix(c, A((.42, .41, .39)), pad)
    met = met + pad
    h += pad * .02
    burn = smooth(.9, .3, np.hypot(x + .9, y - .5) + (fine - .5) * .6)
    c = mix(c, A((.022, .014, .010)), burn * .85)
    return c, .42 + .2 * fine + burn * .2, met * (1 - burn), h


def strips(res):
    """The strips: colour, roughness, metal, height, rows from the bottom"""
    rows = int(round(BANDTOP * res))
    C, R, M, Hh = np.zeros((rows, res, 3)), np.full((rows, res), .5), np.zeros((rows, res)), np.zeros((rows, res))
    y0 = 0
    for k, px in STRIPS.items():
        hpx = px * res // SIZE
        x, v = np.meshgrid((np.arange(res) + .5) / res * 25, (np.arange(hpx) + .5) / hpx)
        v = np.clip((v - 2 / px) / (1 - 4 / px), 0, 1)
        # Round the texture and round the cable: noise on a torus of sorts
        a = x / 25 * 2 * math.pi
        ring = np.stack([np.cos(a) * 4, np.sin(a) * 4, np.cos(v * 2 * math.pi) * .16], -1)
        far = np.stack([np.cos(a) * 4, np.sin(a) * 4, np.sin(v * 2 * math.pi) * .16 + 7], -1)
        cloud, fine = (fbm(ring * 1.5, 91, 4) + fbm(far * 1.5, 92, 4)) / 2, (fbm(ring * 9, 93, 3) + fbm(far * 9, 94, 3)) / 2
        h = (fine - .5) * .01
        m = np.zeros_like(x)
        r = .42 + .3 * cloud
        flat = {'black': (.018, .018, .020), 'grey': (.105, .108, .110), 'red': (.092, .030, .021), 'ochre': (.150, .108, .046), 'blue': (.030, .050, .078)}
        if k in flat:
            c = A(flat[k]) * (.75 + .5 * cloud)[..., None]
            c = mix(c, A((.16, .145, .125)), smooth(.52, .75, cloud) * .35 + smooth(.62, .7, fine) * .25)
            c = mix(c, A((.012, .011, .010)), smooth(.48, .30, cloud) * .6)
            # Printed lettering nobody can read any more
            ink = (np.abs(v - .5) < .085) & (hash3(np.stack([np.floor(x / .055), np.floor(v * 24), x * 0], -1), 95) > .5) & (x % 12.5 < 1.7) & (fine > .42)
            c = mix(c, A((.22, .22, .21)), ink * .55)
        elif k == 'braid':
            u = x / .16
            w1_, w2_ = np.sin((u + v * 4) * math.pi), np.sin((u - v * 4) * math.pi)
            over = np.maximum(np.abs(w1_), np.abs(w2_))
            pick = np.floor(u + v * 4) % 4 == 0
            c = mix(A((.060, .052, .042)), A((.165, .145, .110)), over) * (.7 + .5 * cloud)[..., None]
            c = mix(c, A((.17, .060, .035)), pick * .7)
            h = over * .02
            r = r * 0 + .85
        elif k in ('copper', 'burnt'):
            c = mix(A((.42, .175, .085)), A((.56, .27, .15)), fine) if k == 'copper' else mix(A((.16, .062, .042)), A((.30, .13, .09)), fine)
            c = mix(c, A((.09, .045, .035)), smooth(.55, .75, cloud) * .7)
            m += 1.
            r = r * 0 + (.28 if k == 'copper' else .5) + .15 * cloud
        elif k == 'winding':
            u = np.abs((x / .098) % 1 - .5) * 2
            c = mix(A((.40, .165, .075)), A((.085, .032, .020)), smooth(.55, 1., u)) * (.7 + .6 * cloud)[..., None]
            m += .9
            r = r * 0 + .34
            h = np.sqrt(np.clip(1 - u * u, 0, 1)) * .04
        elif k == 'hose':
            c = A((.020, .020, .021)) * (.8 + .5 * cloud)[..., None]
            u = np.abs((x / .3125) % 1 - .5) * 2
            c = mix(c, A((.085, .080, .072)), smooth(.35, .0, u) * .5 + smooth(.55, .75, cloud) * .4)
            h = smooth(.75, .25, u) * .045
            r = r * 0 + .62 + .2 * fine
        elif k == 'weld':
            u = (x / .1953 + 1.1 * np.abs(v - .5) ** 1.6 * 2.2 + (cloud - .5) * .5) % 1
            c = mix(A((.13, .118, .108)), A((.27, .255, .24)), smooth(.1, .8, u)) * (.7 + .5 * fine)[..., None]
            c = mix(c, A((.17, .105, .07)), smooth(.5, .7, cloud) * .6)
            c = mix(c, A((.05, .045, .045)), smooth(.62, .98, np.abs(v - .5) * 2) * .8)
            m += .9
            r = r * 0 + .42 + .2 * cloud
            h = np.minimum(u * 1.0, (1 - u) * 5) * .05
        elif k in ('steel', 'zinc', 'dark', 'brass'):
            c = A({'steel': (.40, .395, .385), 'zinc': (.46, .455, .42), 'dark': (.060, .058, .058), 'brass': (.27, .20, .105)}[k]) * (.65 + .6 * cloud)[..., None]
            c = mix(c, A((.16, .072, .035)), smooth(.56, .72, cloud) * (.75 if k == 'steel' else .3))
            c = mix(c, A((.035, .03, .026)), smooth(.46, .30, cloud) * .6)
            m += .92
            m = m * (1 - smooth(.56, .72, cloud) * .5)
            r = r * 0 + .34 + .25 * cloud
        else:
            c = np.full((*x.shape, 3), 1.) * A((1., .62, .28))
        C[y0:y0 + hpx], R[y0:y0 + hpx], M[y0:y0 + hpx], Hh[y0:y0 + hpx] = c, r, m, h
        y0 += hpx
    # Along the strip 25 cm are the whole width; across, a strip stands for some millimetres
    gx = (np.roll(Hh, -1, 1) - np.roll(Hh, 1, 1)) / 2 * res / 25
    gy = np.gradient(Hh, axis=0) * res / 25 
    return C, R, M, unit(np.stack([-gx, -gy, np.ones_like(gx)], -1))


def twice(uv, ids, isl, res=1024):
    """Pieces may not lie on each other"""
    own = np.full((res, res), -1)
    bad = 0
    for i in range(isl.max() + 1):
        t, _ = raster(uv, ids[isl == i], res)
        m = t >= 0
        bad += (m & (own >= 0)).sum()
        own[m] = i
    print('overlaid texels', bad)


def paint(V, N, F, G, I, L, E, uv, AO, res):
    ids = np.nonzero(A([p.strip is None for p in PARTS])[I])[0]
    tri, bc = raster(uv, ids, res)
    on = tri >= 0
    t, b = tri[on], bc[on].astype(float)
    corner = lambda X: (X[F[t]] * b.reshape(len(t), 3, *([1] * (X.ndim - 1)))).sum(1)
    P, Nn, Lc, Ec = corner(V), unit(corner(N)), corner(L), corner(E)
    ys, xs = np.nonzero(on)
    twice(uv, ids, islands(F[ids], uv[ids]))
    k = AO.shape[0] / res
    ao = AO[np.minimum((ys * k).astype(int), AO.shape[0] - 1), np.minimum((xs * k).astype(int), AO.shape[1] - 1)]
    C, R, M, h = np.zeros((len(t), 3)), np.zeros(len(t)), np.zeros(len(t)), np.zeros(len(t))
    looks = A([p.look for p in PARTS])[I][t]
    tones = A([p.tone for p in PARTS])[I][t]
    welds = A(WELDS)
    near = np.full(len(t), 9.)
    for look in sorted(set(looks)):
        m = np.nonzero(looks == look)[0]
        if look == 'pcb':
            C[m], R[m], M[m], h[m] = pcb(Lc[m], P[m])
        elif look in ('glove', 'cuff'):
            if look == 'glove':
                near[m] = [x[3] if x[3] is not None else 9. for x in (Rope.solid.find_nearest(q, .8) for q in P[m].tolist())]
            C[m], R[m], M[m], h[m] = leather(P[m], Nn[m], Ec[m], ao[m], look, Lc[m], near[m])
        else:
            w = np.full(len(m), 9.)
            close = ((P[m] > welds.min(0) - 2) & (P[m] < welds.max(0) + 2)).all(1)
            q = P[m][close]
            w[close] = np.min([np.linalg.norm(q - x, axis=1) for x in welds[::2]], 0) if len(q) else 9.
            C[m], R[m], M[m], h[m] = metal(P[m], Nn[m], Ec[m], ao[m], look, tones[m], Lc[m], w, 0)
    tally(C, h, Lc, A([p.name == 'wrist' and p.look == 'steel' for p in PARTS])[I][t])
    # From heights to normals, only between texels of the same piece
    Himg = np.zeros((res, res)); Himg[on] = h
    piece = np.full((res, res), -1); piece[on] = I[t]
    scale = np.zeros((res, res))
    dens = np.sqrt(np.abs(area2(uv)) / np.maximum(area3(V[F]), 1e-9)) * res
    scale[on] = dens[t]
    def slope(ax):
        f, bk = np.roll(Himg, -1, ax) - Himg, Himg - np.roll(Himg, 1, ax)
        okf, okb = np.roll(piece, -1, ax) == piece, np.roll(piece, 1, ax) == piece
        w = okf.astype(float) + okb
        return np.where(w > 0, (f * okf + bk * okb) / np.maximum(w, 1), 0) * scale
    nx, ny = -slope(1), -slope(0)
    big_ = np.maximum(np.hypot(nx, ny) / .8, 1)
    Nimg = unit(np.stack([nx / big_, ny / big_, np.ones_like(nx)], -1))
    col, rough, met, aoi = np.zeros((res, res, 3)), np.full((res, res), .6), np.zeros((res, res)), np.ones((res, res))
    col[on], rough[on], met[on], aoi[on] = C, R, M, ao
    # Past the borders of the pieces
    full = on.copy()
    layers = [col, rough, met, aoi, Nimg]
    for _ in range(6 * res // SIZE):
        for ax, st in ((0, 1), (0, -1), (1, 1), (1, -1)):
            src = np.roll(full, st, ax)
            new = src & ~full
            for X in layers:
                X[new] = np.roll(X, st, ax)[new]
            full |= new
    col[~full] = (.08, .07, .06)
    sc, sr, sm, sn = strips(res)
    k = len(sc)
    col[:k], rough[:k], met[:k], aoi[:k], Nimg[:k] = sc, sr, sm, 1., sn
    return col, rough, met, aoi, Nimg


def tally(C, h, L, which):
    """Somebody counted the nights, with a scriber"""
    m = np.nonzero(which)[0]
    y, x = L[m, 0] - .55, L[m, 1]
    x = x - x.min() * .19 - x.max() * .81
    for i in range(9):
        k, j = divmod(i, 5)
        if j < 4:
            a, b = (.02 * (i % 3), k * 1.15 + j * .2), (.62 - .03 * (i % 2), k * 1.15 + j * .2 + .05)
        else:
            a, b = (.08, k * 1.15 - .1), (.5, k * 1.15 + .75)
        a, b = A(a), A(b)
        q = np.stack([x, y], 1) - a
        d = b - a
        t = np.clip(q @ d / (d @ d), 0, 1)
        r = np.linalg.norm(q - t[:, None] * d, axis=1)
        s = smooth(.055, .015, r)
        C[m] = mix(C[m], A((.60, .58, .55)), s * .9)
        h[m] -= s * .02


def rays(V, N, F, which, n=40, far=5.):
    """How much sky every point sees, for what has no place of its own on the texture"""
    tree = BVHTree.FromPolygons(V.tolist(), F.tolist())
    i = np.arange(n) + .5
    z = np.sqrt(1 - i / n)
    r = np.sqrt(1 - z * z)
    a = i * 2.39996
    d = np.stack([r * np.cos(a), r * np.sin(a), z], 1)
    out = np.ones(len(V))
    for v in which:
        t, b, m = frame(N[v])
        o = V[v] + m * .04
        s = 0
        for q in (d @ np.stack([t, b, m])).tolist():
            hit = tree.ray_cast(o.tolist(), q, far)[3]
            s += 1 if hit is None else (hit / far) ** 1.5 * .6
        out[v] = s / n
    return out


def srgb(c):
    c = np.clip(c, 0, 1)
    return np.where(c <= .0031308, c * 12.92, 1.055 * c ** (1 / 2.4) - .055)


def save(name, X, res):
    """Down to the size we ship, as an 8 bit png"""
    k = X.shape[0] // SIZE
    if k > 1:
        X = X.reshape(SIZE, k, SIZE, k, -1).mean((1, 3))
    im = bpy.data.images.new(name, SIZE, SIZE, alpha=False)
    im.colorspace_settings.name = 'Non-Color'
    im.pixels.foreach_set(np.concatenate([X, np.ones((SIZE, SIZE, 1))], -1).astype(np.float32).ravel())
    im.filepath_raw = os.path.join(TEX, name + '.png')
    im.file_format = 'PNG'
    im.save()


def bakeAO(V, N, F, uv, res=1024, samples=48):
    me = bpy.data.meshes.new('bake')
    me.from_pydata(V.tolist(), [], F.tolist())
    me.uv_layers.new(name='uv').data.foreach_set('uv', uv.reshape(-1, 2).ravel())
    me.polygons.foreach_set('use_smooth', [True] * len(F))
    me.normals_split_custom_set_from_vertices(N.tolist())
    ob = bpy.data.objects.new('bake', me)
    bpy.context.scene.collection.objects.link(ob)
    mat = bpy.data.materials.new('bake'); mat.use_nodes = True
    im = bpy.data.images.new('ao', res, res, float_buffer=True)
    im.colorspace_settings.name = 'Non-Color'
    node = mat.node_tree.nodes.new('ShaderNodeTexImage'); node.image = im
    mat.node_tree.nodes.active = node
    me.materials.append(mat)
    sc = bpy.context.scene
    sc.render.engine = 'CYCLES'; sc.cycles.device = 'CPU'; sc.cycles.samples = samples
    sc.world = sc.world or bpy.data.worlds.new('w')
    sc.world.light_settings.distance = 4.
    for o in list(bpy.context.selected_objects): o.select_set(False)
    ob.select_set(True); bpy.context.view_layer.objects.active = ob
    bpy.ops.object.bake(type='AO', margin=8, use_clear=True)
    out = np.zeros(res * res * 4, np.float32)
    im.pixels.foreach_get(out)
    bpy.data.objects.remove(ob)
    return out.reshape(res, res, 4)[..., 0].astype(float)


ROOT = os.path.dirname(os.path.dirname(HERE))
OBJ = os.path.join(ROOT, 'resources', 'objects', 'Site')
TEX = os.path.join(ROOT, 'resources', 'textures', 'Site')
ORDER = ['plate', 'edge', 'leather', 'cable', 'copper', 'rubber', 'board', 'glow', 'bolt']


def oneWay(V, N, F, uv):
    """Neighbours turn the same way, and every piece's outside is where most of its normals point"""
    _, at = np.unique(np.round(V, 3), axis=0, return_inverse=True)
    T = at.ravel()[F]
    edges = {}
    for f, t in enumerate(T.tolist()):
        for k in range(3):
            a, b = t[k], t[(k + 1) % 3]
            edges.setdefault((min(a, b), max(a, b)), []).append((f, a < b))
    near = [[] for _ in F]
    for e in edges.values():
        if len(e) == 2:
            (f, x), (g, y) = e
            near[f].append((g, x == y))
            near[g].append((f, x == y))
    C = V[F]
    n = np.cross(C[:, 1] - C[:, 0], C[:, 2] - C[:, 0])
    good = (n * N[F].sum(1)).sum(1)
    turn_ = np.full(len(F), -1)
    count = 0
    for s in range(len(F)):
        if turn_[s] >= 0:
            continue
        turn_[s] = 0
        todo, piece = [s], [s]
        while todo:
            f = todo.pop()
            for g, odd in near[f]:
                if turn_[g] < 0:
                    turn_[g] = turn_[f] ^ int(odd)
                    todo.append(g)
                    piece.append(g)
        piece = A(piece)
        if (good[piece] * (1 - 2 * turn_[piece])).sum() < 0:
            turn_[piece] ^= 1
        count += 1
    m = turn_ == 1
    F, uv = F.copy(), uv.copy()
    F[m], uv[m] = F[m][:, ::-1], uv[m][:, ::-1]
    print('turned', int(m.sum()), 'triangles in', count, 'pieces')
    return F, uv


def write(V, N, F, G, uv, shade):
    def rows(tag, X, d):
        text = [tag + ' ' + ' '.join(('%.*f' % (d, x)).rstrip('0').rstrip('.') if '.' in '%.*f' % (d, x) else '%.*f' % (d, x) for x in r) for r in X]
        return [t.replace('-0 ', '0 ') if t.endswith(' -0') or ' -0 ' in t else t for t in text]
    def once(X, d):
        q, i = np.unique(np.round(X, d), axis=0, return_inverse=True)
        return q, i.ravel()
    v, vi = once(V, 3)
    grey = np.bincount(vi, shade) / np.bincount(vi)
    v = np.concatenate([v, grey[:, None]], 1)
    # In tight corners a point's normal can face away from a triangle: there it leans back over it
    C = V[F]
    up = unit(np.cross(C[:, 1] - C[:, 0], C[:, 2] - C[:, 0]))[:, None]
    CN = N[F]
    lean = (CN * up).sum(2, keepdims=True)
    CN = np.where(lean < .15, unit(CN + up * (.2 - lean)), CN)
    n, ni = once(CN.reshape(-1, 3), 3)
    u, ui = once(uv.reshape(-1, 2), 5)
    ui = ui.reshape(-1, 3) + 1
    vi, ni = vi[F] + 1, ni.reshape(-1, 3) + 1
    v = np.concatenate([v[:, :3], np.round(np.repeat(v[:, 3:], 3, 1), 2)], 1)
    out = ['# The smith: assets/hands/smith.py made this. Centimetres, y up, z towards you, the middle of the Frame at the origin.',
           '# After x y z every point has its occlusion as a grey. Textures repeat sideways.']
    out += rows('v', v, 3) + rows('vt', u, 5) + rows('vn', n, 3)
    for g in ORDER:
        out += ['g ' + g, 'usemtl ' + g, 's 1']
        out += ['f ' + ' '.join('%d/%d/%d' % (vi[f, c], ui[f, c], ni[f, c]) for c in range(3)) for f in np.nonzero(G == g)[0]]
    os.makedirs(OBJ, exist_ok=True)
    open(os.path.join(OBJ, 'duneSmith.obj'), 'w').write('\n'.join(out) + '\n')
    pts = ['smith.spark%d ' % (i + 1) + ' '.join('%.2f' % x for x in (*(p / S), *d)) for i, (p, d) in enumerate(SPARKS)]
    open(os.path.join(OBJ, 'duneHands.smith.txt'), 'w').write('\n'.join(pts) + '\n')


def make(draft):
    os.makedirs(TEX, exist_ok=True)
    t = time.time()
    V, N, F, G, I, L, E = joined()
    uv = unwrap(V, F, I, L)
    print('uv', round(time.time() - t, 1))
    AO = bakeAO(V, N, F, uv, samples=24 if draft else 96)
    print('occlusion', round(time.time() - t, 1))
    strip = A([p.strip is not None for p in PARTS])[I]
    shade = rays(V, N, F, np.unique(F[strip]), n=16 if draft else 48)
    print('rays', round(time.time() - t, 1))
    res = SIZE if draft else SIZE * 2
    col, rough, met, ao, nn = paint(V, N, F, G, I, L, E, uv, AO, res)
    print('painted', round(time.time() - t, 1))
    save('duneSmith', srgb(col), res)
    save('duneSmithNormal', nn * .5 + .5, res)
    save('duneSmithSurface', np.stack([ao, rough, met], -1), res)
    F, uv = oneWay(V, N, F, uv)
    write(V / S, N, F, G, uv, shade)
    # Across the knuckles, first to little finger, in real centimetres
    ks = [SEG[k][0][0] for k in FINGERS]
    a = unit(ks[0] - ks[3])
    for what, test in (('leather', lambda p: p.name == 'glove'), ('metal', lambda p: p.name.startswith(('joint', 'plate', 'back')))):
        X = np.concatenate([p.V[(np.abs((p.V - ks[1]) @ H[:, 0]) < 2.2) & (np.abs((p.V - ks[1]) @ H[:, 2]) < 3)] for p in PARTS if test(p)])
        print('TRIANGLES knuckles,', what, round(float(np.ptp(X @ a) / S), 2))
    print('TRIANGLES', len(F), {g: int((G == g).sum()) for g in ORDER})
    print('texels a cm', round(float(np.median(np.sqrt(np.abs(area2(uv)) / np.maximum(area3(V[F]), 1e-9))[~strip])) * SIZE, 1), 'done', round(time.time() - t, 1))


for o in list(bpy.data.objects): bpy.data.objects.remove(o)
build()
yieldTo()
make('--draft' in sys.argv)
