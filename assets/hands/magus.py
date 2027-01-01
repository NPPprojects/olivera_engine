# The magus: the kind old hand that holds the Frame on the left of the Journey page.
#
#   blender -b -P assets/hands/magus.py                     the whole thing, a minute or two
#   blender -b -P assets/hands/magus.py -- --draft          a coarse one, to look at a pose
#   blender -b -P assets/hands/magus.py -- --fit frame.obj  where the fingertips have to be to rest on that Frame (see TOUCH)
#
# Out come resources/objects/Site/duneMagus.obj, duneHands.magus.txt next to it, and
# resources/textures/Site/duneMagus*.png. Nothing is loaded: every form is made here.
#
# How it works: a skeleton with real bone lengths is posed so that thumb and index meet at the hinge, and the other fingers
# follow them. Flesh is added up around it as a distance field, which gives one closed skin. Creases are pushed into a dense
# version of that skin, and baked into a normal map for the light one. The sleeve is a wide tube of cloth that falls over the
# forearm in Blender's simulation.
#
# What keeps it kind: full, soft fingers that stay together, bends shared over all joints, round tips, hardly a tendon or a vein.
# His age is only in the skin: ovals of creases over the joints, fine lines, a few spots.
#
# The hand is built in its own space, in life-size centimetres: x towards the fingertips, y towards the thumb,
# z out of the back of the hand, and the wrist at 0. toWorld brings it to the Frame. Hand, cloth and rings are put together
# 1.35 times as large, around a Frame that is as much larger too: the measures of the cloth are for that size. writeModel and
# the points bring all of it back to life size.

# The textures: Skin is for skin and nail, Cloth for velvet, hem and cuff. Ring and stone have none.
#   duneMagusSkin, duneMagusCloth              colour, as a screen shows it
#   duneMagusSkinNormal, duneMagusClothNormal  the normal in the model's own space, not in a tangent's: n = texel * 2 - 1,
#                                              x, y and z like the points. Where that is shorter than 0.5 (the velvet, the
#                                              lining, the cord) there is none, and the model's own normal is the right one
#   duneMagusSkinShade, duneMagusClothShade    red: how much light from around gets there. Green, only cloth: metal thread, 0.55 at most, as silk shines less than metal
#
# --draft is coarse. MAGUS_CLOTH=file keeps the fallen cloth for the next time.

import bpy
import numpy as np
import openvdb
from mathutils.kdtree import KDTree
import os
import sys
import time

arguments = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
isDraft = "--draft" in arguments

folder = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
objectFolder = os.path.join(folder, "resources", "objects", "Site")
textureFolder = os.path.join(folder, "resources", "textures", "Site")

SIDE = 1         # his right hand: he stands behind the Frame and holds it out to you
SCALE = 1.35    # the workshop's size, see above. What is written is life size, 1.0
VOXEL = 0.075 if isDraft else 0.036
started = time.time()


def say(*words):
    print("magus %6.1fs" % (time.time() - started), *words, flush=True)


def vec(*v):
    return np.array(v, dtype=np.float64)


def unit(v):
    v = np.asarray(v, dtype=np.float64)
    return v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-12)


def smooth(a, b, x):
    x = np.clip((x - a) / (b - a), 0.0, 1.0)
    return x * x * (3.0 - 2.0 * x)


# ---------------------------------------------------------------------------------------------- noise

generator = np.random.default_rng(1881)
lattice = generator.random((64, 64, 64)).astype(np.float32) * 2.0 - 1.0


def noise(p, frequency=1.0, offset=0.0):
    """Smooth value noise, -1 to 1, for points in rows"""
    q = np.asarray(p, dtype=np.float64) * frequency + offset
    i = np.floor(q).astype(np.int64)
    f = q - i
    f = f * f * f * (f * (f * 6 - 15) + 10)
    out = 0.0
    for dx in (0, 1):
        for dy in (0, 1):
            for dz in (0, 1):
                w = (f[:, 0] if dx else 1 - f[:, 0]) * (f[:, 1] if dy else 1 - f[:, 1]) * (f[:, 2] if dz else 1 - f[:, 2])
                out = out + w * lattice[(i[:, 0] + dx) & 63, (i[:, 1] + dy) & 63, (i[:, 2] + dz) & 63]
    return out


def fractal(p, frequency=1.0, octaves=4, offset=0.0):
    out, amount, total = 0.0, 1.0, 0.0
    for o in range(octaves):
        out = out + amount * noise(p, frequency * 2.03 ** o, offset + o * 17.31)
        total += amount
        amount *= 0.5
    return out / total


# ------------------------------------------------------------------------------------------- skeleton

class Bone:
    """From start along u for length. v goes to the thumb's side, w out of the back"""

    def __init__(self, start, u, w, length):
        self.start = np.asarray(start, dtype=np.float64)
        self.u = unit(u)
        self.w = unit(np.asarray(w) - np.dot(w, self.u) * self.u)
        self.v = np.cross(self.w, self.u)
        self.length = length

    def at(self, t, v=0.0, w=0.0):
        return self.start + self.u * self.length * t + self.v * v + self.w * w

    def local(self, p):
        d = p - self.start
        return d @ self.u, d @ self.v, d @ self.w


def bend(u, w, flex, side=0.0, roll=0.0):
    """Turn a frame towards the palm, sideways to the thumb, and around itself. In degrees"""
    v = np.cross(w, u)
    s = np.radians(side)
    u, v = np.cos(s) * u + np.sin(s) * v, np.cos(s) * v - np.sin(s) * u
    f = np.radians(flex)
    u, w = np.cos(f) * u - np.sin(f) * w, np.cos(f) * w + np.sin(f) * u
    r = np.radians(roll)
    w = np.cos(r) * w + np.sin(r) * v
    return u, w


FINGERS = ["index", "middle", "ring", "little"]

# Where the metacarpals start and end. The heads lie on an arc, both along the hand and across it
CMC = {"index": vec(2.7, 1.55, 0.30), "middle": vec(2.9, 0.38, 0.42), "ring": vec(2.75, -0.80, 0.32), "little": vec(2.45, -1.82, 0.05)}
MCP = {"index": vec(9.2, 2.62, 0.10), "middle": vec(9.45, 0.32, 0.30), "ring": vec(8.95, -1.86, 0.12), "little": vec(8.1, -3.78, -0.35)}

# Proximal, middle and end phalanx, the last one with the flesh in front of the bone. Long fingers, but not thin
LENGTHS = {"index": (4.6, 2.7, 2.05), "middle": (5.0, 3.05, 2.1), "ring": (4.7, 2.9, 2.05), "little": (3.8, 2.15, 1.85), "thumb": (4.7, 3.55, 2.65)}
SIZE = {"index": 1.14, "middle": 1.16, "ring": 1.10, "little": 0.99}

# Sideways angles at the middle and end joint: nearly straight
CROOK = {"index": (-1.0, -2.0), "middle": (0.5, -1.0), "ring": (1.0, 1.5), "little": (2.0, 3.0)}

# The pose: flex and side at the knuckle, flex at the middle and at the end joint. The index finds its own way to the hinge
# from here, and the others follow it: they lie beside each other and point the same way
START = {"index": [44, -2, 44, 16], "middle": [36, 0, 32, 13], "ring": [33, 3.5, 29, 12], "little": [31, 7, 27, 11]}


def makeFinger(name, pose):
    flex, side, second, third = pose
    direction = unit((MCP[name] - CMC[name]) * vec(1, 0.45, 0))
    u, w = bend(direction, vec(0, 0, 1), flex, side)
    bones = [Bone(MCP[name], u, w, LENGTHS[name][0])]
    u, w = bend(u, w, second, CROOK[name][0])
    bones.append(Bone(bones[0].at(1), u, w, LENGTHS[name][1]))
    u, w = bend(u, w, third, CROOK[name][1])
    bones.append(Bone(bones[1].at(1), u, w, LENGTHS[name][2]))
    return bones


def makeThumb(pose):
    out, down, roll, second, third = pose
    o, d = np.radians(out), np.radians(down)
    u = vec(np.cos(o) * np.cos(d), np.sin(o) * np.cos(d), -np.sin(d))
    w = vec(0, 0.8, 0.6)
    w = unit(w - np.dot(w, u) * u)
    u, w = bend(u, w, 0, 0, roll)
    base = vec(1.75, 2.05, -0.75)
    bones = [Bone(base, u, w, LENGTHS["thumb"][0])]
    u, w = bend(u, w, second, 0)
    bones.append(Bone(bones[0].at(1), u, w, LENGTHS["thumb"][1]))
    u, w = bend(u, w, third, 0)
    bones.append(Bone(bones[1].at(1), u, w, LENGTHS["thumb"][2]))
    return bones


def makeFrame(angles, position):
    """The hand's place in the world: columns are where its x, y and z point. SIDE 1 is a right hand, -1 a left one"""
    turn, lift, roll = np.radians(angles)
    f = vec(np.cos(lift) * np.cos(turn), np.sin(lift), -np.cos(lift) * np.sin(turn))
    side = unit(np.cross(f, vec(0, 1, 0)))
    up = np.cross(side, f)
    d = np.cos(roll) * up + np.sin(roll) * side
    return np.stack([f, np.cross(d, f) * SIDE, d], axis=1), np.asarray(position)


def toWorld(p, frame):
    return (np.asarray(p) * SCALE) @ frame[0].T + frame[1]


# Where the pads of thumb and index are, in the world and in life size, and which way they face: the thumb lies on top of
# the hinge, the index on the corner of the front below it. These were fitted to the real Frame, which isn't in this repo:
#   blender -b -P assets/hands/magus.py -- --fit frame.obj        prints what to write here
TOUCH = {
    "index": (vec(-6.783, 0.183, 0.124), vec(-0.5, 0.5, -0.7)),
    "thumb": (vec(-6.861, 1.711, -1.92), vec(0.3, -0.95, 0.1)),
}

# The spot on the end phalanx that touches: how far along it, and how far from the bone to the palm
SPOT = {"index": (0.62, 0.80), "thumb": (0.62, 0.95)}


# The hand's own turn, lift and roll in the world, and where its wrist is; then what the thumb would like
PLACE = [[-18, -8, 100], [-19, 2, -1]]
THUMB = [22, 42, 0, 10, 4]

# How far each may go from what it would like
LOOSE = [[10, 10, 10], [12, 12, 12], [7, 3, 6, 5], [12, 16, 14, 12, 10]]

# Where the forearm comes from: the left, a little below, and a little behind
ARM = vec(0.93, 0.25, 0.2)


def solvePose(target):
    guess = np.concatenate(PLACE + [START["index"], THUMB]).astype(float)
    loose = np.concatenate(LOOSE)

    def cost(x):
        frame = makeFrame(x[0:3], x[3:6])
        bones = {"index": makeFinger("index", x[6:10]), "thumb": makeThumb(x[10:15])}
        out = [(x - guess) / loose]
        for name in TOUCH:
            end = bones[name][2]
            out.append((toWorld(end.at(SPOT[name][0], 0, -SPOT[name][1]), frame) - target[name] * SCALE) * 25.0)
            out.append((frame[0] @ -end.w - unit(TOUCH[name][1])) * 0.5)
        # What the joints of a hand at rest do: nothing bends sharply, and nothing bends back
        over = [x[6] - 60, 5 - x[6], x[7] - 8, -x[7] - 8, x[8] - 55, 8 - x[8], x[9] - 30, 4 - x[9], x[13] - 40, -x[13] - 5, x[14] - 45, -x[14] - 8]
        out.append(np.maximum(np.array(over), 0) * 0.5)
        return np.concatenate(out)

    # Damped steps from a few starts, and the best of them. All the same every time
    pick = np.random.default_rng(3)
    found = []
    for start in range(3):
        x = guess + (pick.normal(size=len(guess)) * loose * 1.2 if start > 0 else 0)
        damp, c = 1.0, cost(x)
        for step in range(160):
            jacobian = np.stack([(cost(x + h) - c) / 0.01 for h in np.eye(len(x)) * 0.01], axis=1)
            square = jacobian.T @ jacobian
            y = x + np.linalg.solve(square + np.diag(np.diag(square)) * damp, -jacobian.T @ c)
            d = cost(y)
            if d @ d < c @ c:
                isDone = c @ c - d @ d < 1e-5 * (c @ c)
                x, c, damp = y, d, damp * 0.4
                if isDone:
                    break
            else:
                damp = min(damp * 4, 1e6)
        found.append((float(c @ c), x))
    found.sort(key=lambda one: one[0])
    say("pose", "starts end at", [round(one[0], 1) for one in found])
    x = found[0][1]
    for part, a, b in (("frame", 0, 6), ("index", 6, 10), ("thumb", 10, 15)):
        say("pose", part, np.round(x[a:b], 1).tolist(), "wanted", guess[a:b].tolist())
    say("misses by", np.round(cost(x)[[15, 16, 17, 21, 22, 23]] / 25, 2).tolist())
    return x


# ------------------------------------------------------------------------------------- distance field

class Field:
    def __init__(self, low, high, voxel):
        self.low, self.voxel = np.asarray(low, dtype=np.float64), voxel
        self.size = np.ceil((np.asarray(high) - self.low) / voxel).astype(int)
        self.d = np.full(self.size, 2.0, dtype=np.float32)

    def box(self, points, margin):
        points = np.atleast_2d(points)
        a = np.clip(np.floor((points.min(0) - margin - self.low) / self.voxel).astype(int), 0, self.size)
        b = np.clip(np.ceil((points.max(0) + margin - self.low) / self.voxel).astype(int) + 1, 0, self.size)
        cut = tuple(slice(i, j) for i, j in zip(a, b))
        axes = [(np.arange(i, j) * self.voxel + l).astype(np.float32) for i, j, l in zip(a, b, self.low)]
        return cut, axes

    def join(self, cut, d, k):
        old = self.d[cut]
        h = np.maximum(k - np.abs(old - d), 0.0) / k
        self.d[cut] = np.minimum(old, d) - h * h * h * k / 6.0

    def carve(self, cut, d, k):
        old = self.d[cut]
        h = np.maximum(k - np.abs(old + d), 0.0) / k
        self.d[cut] = np.maximum(old, -d) + h * h * h * k / 6.0

    def aside(self):
        """An empty field of the same place, to build something that must not melt into its neighbours"""
        other = Field.__new__(Field)
        other.low, other.voxel, other.size = self.low, self.voxel, self.size
        other.d = np.full(self.size, 2.0, dtype=np.float32)
        return other

    def sample(self, p):
        q = np.clip((np.asarray(p) - self.low) / self.voxel, 0, self.size - 1.001)
        i = q.astype(int)
        f = q - i
        out = 0.0
        for dx in (0, 1):
            for dy in (0, 1):
                for dz in (0, 1):
                    w = (f[:, 0] if dx else 1 - f[:, 0]) * (f[:, 1] if dy else 1 - f[:, 1]) * (f[:, 2] if dz else 1 - f[:, 2])
                    out = out + w * self.d[i[:, 0] + dx, i[:, 1] + dy, i[:, 2] + dz]
        return out

    def local(self, axes, origin, u, v, w):
        x, y, z = axes[0][:, None, None], axes[1][None, :, None], axes[2][None, None, :]
        o = [float(np.dot(origin, a)) for a in (u, v, w)]
        return [np.float32(a[0]) * x + np.float32(a[1]) * y + np.float32(a[2]) * z - np.float32(c) for a, c in zip((u, v, w), o)]

    def tube(self, bone, stations, k, caps=(0.5, 0.5), isCarving=False, square=0.0):
        """Flesh along a bone. A station is (t, half width, height to the back, depth to the palm)"""
        s = np.array(stations, dtype=np.float32)
        most = s[:, 1:].max()
        ends = np.stack([bone.at(s[0, 0]), bone.at(s[-1, 0])])
        cut, axes = self.box(ends, most + k + 0.25)
        u, v, w = self.local(axes, bone.start, bone.u, bone.v, bone.w)
        first, last = s[0, 0] * bone.length, s[-1, 0] * bone.length
        inside = np.clip(u, first, last)
        fine = np.linspace(first, last, 96)
        # Monotone in between, so that nothing overshoots
        curve = [np.interp(inside, fine, hermite(s[:, 0] * bone.length, s[:, i], fine)).astype(np.float32) for i in (1, 2, 3)]
        a = curve[0]
        b = np.where(w > 0, curve[1], curve[2])
        over = u - inside
        c = np.where(over > 0, np.float32(caps[1]), np.float32(caps[0]))
        self.add(cut, (over, v, w), (c, a, b), k, isCarving, square)

    def add(self, cut, p, r, k, isCarving=False, square=0.0):
        q = [np.abs(x / y) for x, y in zip(p, r)]
        if square > 0:
            n = 2.0 + square
            f = (q[0] ** n + q[1] ** n + q[2] ** n) ** (1.0 / n)
            g = [np.maximum(x, 1e-6) ** (n - 1) / y for x, y in zip(q, r)]
            g = np.sqrt(g[0] ** 2 + g[1] ** 2 + g[2] ** 2) / np.maximum(f, 1e-4) ** (n - 1)
            d = (f - 1.0) / np.maximum(g, 1e-4)
        else:
            f = np.sqrt(q[0] ** 2 + q[1] ** 2 + q[2] ** 2)
            g = np.sqrt((q[0] / r[0]) ** 2 + (q[1] / r[1]) ** 2 + (q[2] / r[2]) ** 2)
            d = f * (f - 1.0) / np.maximum(g, 1e-4)
        d = np.where(f < 0.2, -0.8 * np.minimum(r[1], r[2]), d).astype(np.float32)
        (self.carve if isCarving else self.join)(cut, d, k)

    def ball(self, center, axes3, radii, k, isCarving=False, square=0.0):
        """An ellipsoid. axes3 are its three directions"""
        radii = np.broadcast_to(np.asarray(radii, dtype=np.float32), 3)
        cut, axes = self.box(center, radii.max() + k + 0.25)
        self.add(cut, self.local(axes, center, *axes3), tuple(radii), k, isCarving, square)

    def rope(self, points, radii, k, isCarving=False):
        """A round line through points, one distance for all of it"""
        points = np.asarray(points, dtype=np.float64)
        radii = np.broadcast_to(np.asarray(radii, dtype=np.float64), len(points))
        cut, axes = self.box(points, radii.max() + k + 0.2)
        x, y, z = axes[0][:, None, None], axes[1][None, :, None], axes[2][None, None, :]
        best = None
        for a, b, ra, rb in zip(points[:-1], points[1:], radii[:-1], radii[1:]):
            ab = (b - a).astype(np.float32)
            a = a.astype(np.float32)
            t = np.clip(((x - a[0]) * ab[0] + (y - a[1]) * ab[1] + (z - a[2]) * ab[2]) / max(float(ab @ ab), 1e-9), 0, 1)
            d = np.sqrt((x - a[0] - t * ab[0]) ** 2 + (y - a[1] - t * ab[1]) ** 2 + (z - a[2] - t * ab[2]) ** 2) - np.float32(ra) - t * np.float32(rb - ra)
            best = d if best is None else np.minimum(best, d)
        (self.carve if isCarving else self.join)(cut, best.astype(np.float32), k)

    def mesh(self, level=0.0):
        grid = openvdb.FloatGrid(2.0)
        grid.copyFromArray(self.d)
        grid.gridClass = openvdb.GridClass.LEVEL_SET
        points, quads = grid.convertToQuads(isovalue=level)
        return points.astype(np.float64) * self.voxel + self.low, quads


def hermite(x, y, at):
    x, y = np.asarray(x, dtype=np.float64), np.asarray(y, dtype=np.float64)
    if len(x) == 2:
        return np.interp(at, x, y)
    slope = np.diff(y) / np.diff(x)
    m = np.concatenate([[slope[0]], np.where(slope[:-1] * slope[1:] > 0, 2 * slope[:-1] * slope[1:] / np.where(slope[:-1] + slope[1:] == 0, 1, slope[:-1] + slope[1:]), 0), [slope[-1]]])
    i = np.clip(np.searchsorted(x, at) - 1, 0, len(x) - 2)
    h = x[i + 1] - x[i]
    t = (at - x[i]) / h
    return (1 + 2 * t) * (1 - t) ** 2 * y[i] + t * (1 - t) ** 2 * h * m[i] + t * t * (3 - 2 * t) * y[i + 1] + t * t * (t - 1) * h * m[i + 1]


def curveThrough(points, count):
    """Catmull-Rom, evenly in its parameter"""
    p = np.asarray(points, dtype=np.float64)
    p = np.concatenate([[2 * p[0] - p[1]], p, [2 * p[-1] - p[-2]]])
    s = np.linspace(0, len(p) - 3 - 1e-6, count)
    i = s.astype(int)
    t = (s - i)[:, None]
    a, b, c, d = p[i], p[i + 1], p[i + 2], p[i + 3]
    return 0.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t ** 2 + (3 * b - a - 3 * c + d) * t ** 3)


# --------------------------------------------------------------------------------------------- the flesh

class Hand:
    def __init__(self, target=None):
        x = solvePose(target or {name: TOUCH[name][0] for name in TOUCH})
        self.frame = makeFrame(x[0:3], x[3:6])
        self.pose = {"index": x[6:10], **{name: np.array(START[name], float) for name in FINGERS[1:]}}
        self.bones = {name: makeFinger(name, self.pose[name]) for name in FINGERS}
        self.bones["thumb"] = makeThumb(x[10:15])
        self.meta = {name: Bone(CMC[name], MCP[name] - CMC[name], vec(0, 0, 1), np.linalg.norm(MCP[name] - CMC[name])) for name in FINGERS}

        # The forearm, in the hand's space. In the world it comes from the left and a little down
        arm = unit(ARM)
        arm = arm @ self.frame[0]
        self.arm = Bone(-arm * 9.0, arm, vec(0, 0, 1), 9.0)
        self.armWorld = unit(self.frame[0] @ self.arm.u)

    def build(self, voxel):
        points = [toWorld(vec(0, 0, 0), self.frame) * 0]
        for bones in self.bones.values():
            for b in bones:
                points += [b.start, b.at(1)]
        points = np.array(points[1:] + [self.arm.at(0.78), vec(0, 3, 2), vec(0, -4, -3)])
        self.field = f = Field(points.min(0) - 1.9, points.max(0) + 1.9, voxel)
        say("field", f.size.tolist())
        self.buildPalm(f)
        for name in FINGERS:
            self.buildFinger(f, name)
        self.buildWebs(f)
        self.buildThumb(f)
        self.buildBack(f)
        self.buildNails(f)
        say("flesh")

    def buildPalm(self, f):
        axes = (vec(1, 0, 0), vec(0, 1, 0), vec(0, 0, 1))

        # Wrist and forearm: wide and flat, with the two bones at its sides
        f.tube(self.arm, [(0.0, 3.1, 2.3, 2.4), (0.45, 2.85, 2.0, 2.15), (0.8, 2.62, 1.7, 1.85), (1.0, 2.6, 1.55, 1.75)], 0.6, (0.6, 1.6), square=0.5)
        f.ball(vec(1.5, -0.05, -0.1), axes, (2.6, 2.45, 1.5), 1.6)

        # The palm's body, and over it one broad cushion that rounds the back
        widths = {"index": (1.0, 1.08), "middle": (1.0, 1.05), "ring": (0.98, 1.0), "little": (0.95, 0.98)}
        for name in FINGERS:
            a, b = widths[name]
            f.tube(self.meta[name], [(-0.1, a, 0.95, 1.40), (0.35, a, 0.86, 1.4), (0.75, b, 0.80, 1.4), (1.0, b, 0.78, 1.3)], 0.8, (0.8, 0.6))
        f.ball(vec(5.7, -0.35, 0.10), axes, (4.9, 3.9, 1.36), 1.2)
        f.ball(vec(5.4, -2.0, -0.35), axes, (3.6, 2.0, 1.15), 1.0)
        f.ball(vec(6.0, -0.4, -0.75), axes, (3.6, 3.1, 1.0), 0.9)
        f.ball(vec(8.5, 1.2, -1.0), axes, (1.3, 1.8, 0.9), 0.8)
        f.ball(vec(8.0, -1.8, -1.1), axes, (1.3, 2.0, 0.85), 0.8)
        # Hypothenar
        turn = unit(vec(1, -0.26, 0))
        f.ball(vec(4.4, -2.45, -0.95), (turn, vec(-turn[1], turn[0], 0), vec(0, 0, 1)), (3.6, 1.45, 1.5), 1.0)
        f.ball(vec(1.5, -1.75, -1.25), axes, (0.9, 0.75, 0.75), 0.7)

        # The knuckles: low, round hills
        for name in FINGERS:
            s = SIZE[name]
            flex = np.clip(self.pose[name][0] / 45.0, 0, 1)
            f.ball(MCP[name] + vec(-0.05, 0, 0.06 + 0.08 * flex), axes, (1.25 * s, 0.92 * s, 0.78 * s), 0.9)

        # The two ends of the forearm's bones
        f.ball(self.arm.at(0.93) + vec(0, -1.85, 0.85), axes, (1.1, 0.72, 0.62), 0.8)
        f.ball(self.arm.at(0.97) + vec(0, 1.95, 0.0), axes, (1.5, 0.62, 0.85), 1.0)
        f.ball(vec(1.1, 2.0, -0.2), axes, (2.2, 0.9, 1.0), 1.0)

    def buildFinger(self, whole, name):
        s = SIZE[name]
        first, second, third = self.bones[name]
        f = whole.aside()

        def at(*stations):
            return [(t, a * s, b * s, c * s) for t, a, b, c in stations]

        f.tube(first, at((0.0, 0.98, 0.80, 1.05), (0.25, 0.99, 0.81, 1.10), (0.55, 0.95, 0.79, 1.02), (0.8, 0.90, 0.755, 0.88), (1.0, 0.84, 0.68, 0.74)), 0.34, (0.6 * s, 0.7 * s))
        f.tube(second, at((0.0, 0.84, 0.68, 0.74), (0.3, 0.89, 0.725, 0.94), (0.6, 0.865, 0.69, 0.90), (0.85, 0.82, 0.64, 0.77), (1.0, 0.76, 0.58, 0.68)), 0.45, (0.7 * s, 0.6 * s))
        # The end is a soft bulb, as wide as it is long before the round tip
        f.tube(third, at((0.0, 0.76, 0.58, 0.68), (0.3, 0.80, 0.57, 0.82), (0.55, 0.77, 0.52, 0.84), (0.70, 0.71, 0.46, 0.75)), 0.45, (0.8 * s, 0.30 * third.length))

        # The middle joint is a little wider and flatter, no more
        for side in (-1, 1):
            f.ball(first.at(0.98, side * 0.40 * s, 0.10 * s), (unit(first.u + second.u), first.v, unit(first.w + second.w)), (0.80 * s, 0.50 * s, 0.56 * s), 0.55)
        f.ball(first.at(1.0, 0, 0.08 * s), (unit(first.u + second.u), first.v, unit(first.w + second.w)), (1.0 * s, 0.66 * s, 0.63 * s), 0.55)

        # It grows out of the hand softly, and further out it only touches its neighbour
        cut, axes = whole.box([first.start, first.at(1), second.at(1), third.at(1)], 1.8)
        along = whole.local(axes, first.start, first.u, first.v, first.w)[0] / first.length
        melt = 0.75 + (0.05 - 0.75) * smooth(0.05, 0.42, along)
        whole.join(cut, f.d[cut], melt.astype(np.float32))

    def buildWebs(self, f):
        for a, b in zip(FINGERS[:-1], FINGERS[1:]):
            one, two = self.bones[a][0], self.bones[b][0]
            for t in np.linspace(-0.05, 0.24, 5):
                p, q = one.at(t, -0.35 * SIZE[a], -0.12), two.at(t * one.length / two.length, 0.35 * SIZE[b], -0.12)
                gap = np.linalg.norm(p - q)
                back = unit(-(one.u + two.u)) * gap * gap * 0.09 * (0.4 + t * 2)
                mid = (p + q) / 2 + back
                f.rope(curveThrough([p, mid, q], 7), [0.55, 0.48, 0.43, 0.40, 0.43, 0.48, 0.55], 0.6)

    def buildThumb(self, f):
        meta, first, last = self.bones["thumb"]
        f.tube(meta, [(-0.05, 1.10, 0.92, 1.15), (0.35, 1.05, 0.88, 1.25), (0.75, 1.07, 0.87, 1.15), (1.0, 1.0, 0.80, 0.98)], 0.6, (0.7, 0.6))
        f.tube(first, [(0.0, 0.99, 0.79, 0.96), (0.35, 1.02, 0.80, 1.05), (0.65, 0.99, 0.75, 0.96), (1.0, 0.94, 0.68, 0.80)], 0.45, (0.6, 0.55))
        f.tube(last, [(0.0, 0.93, 0.67, 0.80), (0.28, 0.99, 0.64, 0.96), (0.55, 0.96, 0.56, 0.98), (0.72, 0.87, 0.49, 0.85)], 0.28, (0.6, 0.27 * last.length))
        f.ball(meta.at(0.98, 0, 0.20), (meta.u, meta.v, meta.w), (1.2, 0.85, 0.72), 0.7)
        f.ball(first.at(0.98, 0, 0.12), (first.u, first.v, first.w), (1.0, 0.86, 0.66), 0.55)
        f.ball(meta.at(0.02, 0.05, 0.25), (meta.u, meta.v, meta.w), (0.9, 0.8, 0.62), 0.8)

        # Thenar: the short muscles of the thumb, a drop from the wrist to its first joint
        palm = unit(vec(0.55, 0.05, -1.0))
        middle = meta.at(0.45) + palm * 0.75 + vec(0.2, -0.75, 0)
        w = unit(-palm - np.dot(-palm, meta.u) * meta.u)
        f.ball(middle, (meta.u, np.cross(w, meta.u), w), (2.8, 1.55, 1.40), 0.9)

        # The first dorsal interosseous, and the fold of skin that spans from the thumb to the index
        hand = self.meta["index"]
        for t, r in ((0.35, 0.75), (0.55, 0.72), (0.72, 0.62), (0.86, 0.50), (0.98, 0.40)):
            p, q = meta.at(t, -0.3, -0.3), hand.at(0.3 + t * 0.52, 0.25, -0.55)
            mid = (p + q) / 2 - unit(meta.u + hand.u) * np.linalg.norm(p - q) * 0.16
            f.rope(curveThrough([p, mid, q], 7), r, 0.6)
        p = (meta.at(0.42) + hand.at(0.45)) / 2
        f.ball(p + vec(0, 0, 0.1), (unit(meta.u + hand.u), vec(0, 1, 0), vec(0, 0, 1)), (2.0, 0.9, 0.62), 0.8)

    def top(self, x, y):
        """The height of the back of the hand"""
        f = self.field
        i = np.clip(((np.asarray(x) - f.low[0]) / f.voxel).astype(int), 0, f.size[0] - 1)
        j = np.clip(((np.asarray(y) - f.low[1]) / f.voxel).astype(int), 0, f.size[1] - 1)
        out = []
        for a, b in zip(i, j):
            column = np.nonzero(f.d[a, b, :] < 0)[0]
            out.append(column[-1] * f.voxel + f.low[2] if len(column) else 0.0)
        out = np.array(out)
        return np.convolve(np.pad(out, 2, mode="edge"), np.ones(5) / 5, "valid")

    def buildBack(self, f):
        # The extensor tendons fan out from the middle of the wrist to the knuckles
        self.tendons = []
        for name, start in (("index", 0.75), ("middle", 0.35), ("ring", -0.1), ("little", -0.6)):
            head = MCP[name]
            line = curveThrough([(1.3, start * 0.8), (3.2, start + (head[1] - start) * 0.2), (6.2, start + (head[1] - start) * 0.62), (head[0] - 0.1, head[1])], 26)
            height = self.top(line[:, 0], line[:, 1])
            t = np.linspace(0, 1, 26)
            out = -0.13 + {"index": 0.10, "middle": 0.135, "ring": 0.13, "little": 0.10}[name] * smooth(0.45, 0.85, t)
            r = 0.30 - 0.05 * t
            points = np.stack([line[:, 0], line[:, 1], height + out - r], 1)
            f.rope(points, r, 0.5)
            self.tendons.append(points)

        # Veins: they come down between the knuckles, join in an arch, and run to the wrist on both sides
        lines = [
            ([(8.0, 1.25), (7.2, 1.5), (6.3, 1.2), (5.2, 1.65), (4.0, 1.95), (2.9, 1.8), (1.6, 2.2)], 0.15, 0.19),
            ([(7.7, -0.75), (6.9, -1.1), (6.1, -0.8), (5.2, -1.2), (4.2, -1.25), (3.3, -1.7), (2.2, -1.5)], 0.15, 0.18),
        ]
        self.veins = []
        for points, a, b in lines:
            line = curveThrough(points, 34)
            t = np.linspace(0, 1, 34)
            wiggle = np.stack([noise(np.stack([t * 6, t * 0 + a * 90 + points[0][0], t * 0 + s], 1)) for s in (0.3, 9.7)], 1)
            line = line + wiggle * 0.10 * np.sin(t * np.pi)[:, None]
            r = np.interp(t, [0, 0.1, 1], [a * 0.5, a, b])
            height = self.top(line[:, 0], line[:, 1])
            # It rides over what it crosses, it doesn't climb it
            for i in range(6):
                height[1:-1] = (height[:-2] + height[2:] + 2 * height[1:-1]) / 4
            points3 = np.stack([line[:, 0], line[:, 1], height - r * 1.28], 1)
            f.rope(points3, r, 0.5)
            self.veins.append(points3)

    def nailPlace(self, name):
        """Middle of the nail's root, its size, and how far it is from the bone's axis"""
        bone = self.bones[name][2]
        s = 1.24 if name == "thumb" else SIZE[name]
        return bone, dict(root=0.42 * bone.length, tip=bone.length * (0.905 if name == "thumb" else 0.895), half=0.53 * s if name != "thumb" else 0.66, height=0.525 * s if name != "thumb" else 0.565)

    def nailPoint(self, name, along, across, lift=0.0):
        """The nail's surface. along 0 at the root to 1 at the free edge, across -1 to 1"""
        bone, n = self.nailPlace(name)
        along, across = np.asarray(along, dtype=np.float64), np.asarray(across, dtype=np.float64)
        round_ = np.clip(1 - 0.10 * (1 - smooth(0, 0.3, along)) , 0, 1)
        half = n["half"] * round_ * (1 - 0.10 * smooth(0.55, 1.0, along))
        angle = across * 1.02
        radius = half / np.sin(1.02)
        v = np.sin(angle) * radius
        w = n["height"] + (np.cos(angle) - 1) * radius * 0.86 + 0.05 * np.sin(np.clip(along, 0, 1) * np.pi) - 0.17 * along ** 2 - 0.05 * (1 - along) ** 2
        # Its root goes under the skin, and so do its sides
        w = w - 0.11 * smooth(0.20, 0.0, along) - 0.05 * smooth(0.80, 1.0, np.abs(across)) * smooth(0.95, 0.7, along)
        # A moon at the root, and a free edge that is round
        u = n["root"] + (n["tip"] - n["root"]) * along + np.where(along > 0.5, (along - 0.5) * 2, 0) * -0.52 * across ** 2 * n["half"] + (1 - along) ** 3 * 0.34 * np.abs(across) ** 3 * n["half"] / 0.52
        p = bone.start + u[..., None] * bone.u + v[..., None] * bone.v + (w + lift)[..., None] * bone.w
        return p

    def buildNails(self, f):
        for name in self.bones:
            bone, n = self.nailPlace(name)
            s = n["half"] / 0.52
            # A bed for the nail, then the fold of skin that holds it at the root and the sides
            for along in np.linspace(0.13, 1.04, 14):
                across = np.linspace(-0.86, 0.86, 9) * (1 - 0.22 * smooth(0.35, 0.10, along))
                f.rope(self.nailPoint(name, np.full(9, along), across, 0.075 * s), 0.085 * s, 0.03, True)
            root = np.linspace(-1.04, 1.04, 13)
            f.rope(self.nailPoint(name, np.full(13, 0.03), root * 0.9, 0.085), 0.085 * s, 0.10)
            for side in (-1, 1):
                t = np.linspace(0.03, 0.80, 9)
                f.rope(self.nailPoint(name, t, np.full(9, side * 1.10), 0.055), np.linspace(0.12, 0.07, 9) * s, 0.10)


NAIL_ROWS = 104      # of the skin's texture, from the top: thumb, index, middle, ring, little side by side
NAILS = ["thumb", "index", "middle", "ring", "little"]


def nailPlaceInTexture(name, uv):
    """uv across and along the nail, 0 to 1"""
    x = NAILS.index(name) * 200 + 6 + uv[:, 0] * 188
    y = 5 + (1 - uv[:, 1]) * 92
    return np.stack([x / 1024, 1 - y / 1024], 1)


def paintNail(hand, name):
    """Its colour, normals and shadows, 200 wide"""
    x, y = np.meshgrid((np.arange(200) + 0.5 - 6) / 188, 1 - (np.arange(NAIL_ROWS) + 0.5 - 5) / 92)
    across, along = np.clip(x * 2 - 1, -1.02, 1.02), np.clip(y, -0.02, 1.0)
    grain = noise(np.stack([across.ravel() * 9, along.ravel() * 0.5, along.ravel() * 0 + NAILS.index(name) * 7], 1), 1.0).reshape(x.shape)
    fine = noise(np.stack([across.ravel() * 24, along.ravel() * 0.8, along.ravel() * 0 + NAILS.index(name) * 5], 1), 1.0).reshape(x.shape)
    cloud = fractal(np.stack([across.ravel() * 2, along.ravel() * 3, along.ravel() * 0 + NAILS.index(name) * 3], 1), 1.0, 3).reshape(x.shape)
    colour = np.ones(x.shape + (3,)) * vec(0.760, 0.520, 0.440)

    def tint(to, amount):
        nonlocal colour
        colour = colour + (vec(*to) - colour) * np.clip(amount, 0, 1)[..., None]

    tint((0.800, 0.585, 0.500), 0.5 + cloud)
    tint((0.850, 0.710, 0.630), smooth(0.30, 0.22, along + 0.22 * across ** 2) * 0.75)
    edge = along + 0.10 * across ** 2
    tint((0.70, 0.45, 0.38), np.exp(-((edge - 0.875) / 0.03) ** 2) * 0.5)
    tint((0.850, 0.760, 0.650), smooth(0.895, 0.92, edge + 0.006 * grain) * 0.8)
    tint((0.60, 0.40, 0.33), smooth(0.80, 1.0, np.abs(across)) * 0.55 + smooth(0.07, 0.0, along) * 0.6)
    colour *= (1 + 0.05 * grain + 0.03 * fine)[..., None]
    h = 0.01
    a = hand.nailPoint(name, along, across + h) - hand.nailPoint(name, along, across - h)
    b = hand.nailPoint(name, along + h, across) - hand.nailPoint(name, along - h, across)
    a, b = unit(a), unit(b)
    normal = np.cross(b, a)
    normal = normal * np.sign(normal @ hand.bones[name][2].w)[..., None]
    normal = unit(normal + a * (0.06 * grain + 0.05 * fine)[..., None] + b * (0.05 * cloud)[..., None])
    shade = 1 - 0.45 * smooth(0.82, 1.0, np.abs(across)) * smooth(0.9, 0.7, along) - 0.4 * smooth(0.08, 0.0, along)
    return colour, normal @ hand.frame[0].T * 0.5 + 0.5, np.repeat(shade[..., None], 3, 2)


FIT = 0.07      # how fine the coarse hand is


def framePoints(path):
    """Points all over the left half of a Frame, in its own centimetres: about one on every half millimetre"""
    places, faces = [], []
    for line in open(path):
        words = line.split()
        if words and words[0] == "v":
            places.append([float(x) for x in words[1:4]])
        elif words and words[0] == "f":
            corner = [int(x.split("/")[0]) - 1 for x in words[1:]]
            faces += [(corner[0], corner[i], corner[i + 1]) for i in range(1, len(corner) - 1)]
    places = np.array(places)
    t = places[np.array(faces)]
    t = t[t[:, :, 0].min(1) < -2.5]
    area = np.linalg.norm(np.cross(t[:, 1] - t[:, 0], t[:, 2] - t[:, 0]), axis=1) / 2
    pick = np.random.default_rng(8)
    which = pick.choice(len(t), 60000, p=area / area.sum())
    a, b = pick.random((2, 60000, 1))
    a, b = np.where(a + b > 1, 1 - a, a), np.where(a + b > 1, 1 - b, b)
    return t[which, 0] + (t[which, 1] - t[which, 0]) * a + (t[which, 2] - t[which, 0]) * b


def fitTouch(path):
    """Targets for which the fingertips rest on that Frame: a coarse hand is tried, and they move until it neither sinks in nor floats"""
    points = framePoints(path)
    target = {name: TOUCH[name][0].copy() for name in TOUCH}
    for step in range(12):
        hand = Hand(target)
        hand.build(FIT)
        p = fromWorld(points * SCALE, hand.frame)
        d = hand.field.sample(p)
        # Whose skin is it? The one whose bones are nearest
        far = []
        whose = list(TOUCH) + [name for name in hand.bones if name not in TOUCH]
        for name in whose:
            near = np.full(len(p), 1e9)
            for bone in hand.bones[name][1:]:
                t = np.clip((p - bone.start) @ bone.u / bone.length, 0, 1)
                near = np.minimum(near, np.linalg.norm(p - bone.start - (t * bone.length)[:, None] * bone.u, axis=1))
            far.append(near)
        owner = np.argmin(far, axis=0)
        gap = {name: float(d[owner == i].min()) if (owner == i).any() else 1.0 for i, name in enumerate(whose)}
        say("gaps", {name: round(g, 3) for name, g in gap.items()})
        if all(-0.035 < gap[name] < 0.012 for name in TOUCH):
            break
        for name in TOUCH:
            target[name] = target[name] - unit(TOUCH[name][1]) * np.clip(-0.012 - gap[name], -0.45, 0.45)
    return target


def makeNail(hand, name):
    """A plate with thickness, sunk into its bed"""
    rows, columns = 10, 10
    along, across = np.meshgrid(np.linspace(-0.02, 1.0, rows), np.linspace(-1.02, 1.02, columns), indexing="ij")
    ridge = 0.004 * np.sin(across * 23.0) * np.sin(across * 9.0 + 1)
    top = hand.nailPoint(name, along, across, 0.028 + ridge - 0.02 * np.abs(across) ** 6)
    bottom = hand.nailPoint(name, along, across, -0.035)
    points = np.concatenate([top.reshape(-1, 3), bottom.reshape(-1, 3)])
    faces = []
    n = rows * columns
    for i in range(rows - 1):
        for j in range(columns - 1):
            a, b, c, d = i * columns + j, i * columns + j + 1, (i + 1) * columns + j + 1, (i + 1) * columns + j
            faces += [(a, b, c, d), (n + d, n + c, n + b, n + a)]
    border = [(0, j) for j in range(columns - 1)] + [(i, columns - 1) for i in range(rows - 1)] + [(rows - 1, j) for j in range(columns - 1, 0, -1)] + [(i, 0) for i in range(rows - 1, 0, -1)]
    border = [i * columns + j for i, j in border]
    for a, b in zip(border, border[1:] + border[:1]):
        faces.append((b, a, n + a, n + b))
    uv = np.clip(np.stack([across * 0.5 + 0.5, along], -1).reshape(-1, 2), 0, 1)
    return points, faces, np.concatenate([uv, uv])


# ----------------------------------------------------------------------------------------- what age has done

def groove(phase, sharp=3.0):
    """Lines where the phase is a whole number: 1 in the crease, 0 between"""
    return (1.0 - np.abs(np.sin(np.pi * phase))) ** sharp


def nearLine(p, lines, reach):
    """How far points are from a set of polylines"""
    best = np.full(len(p), reach * 4.0)
    for line in lines:
        near = np.nonzero(((p > line.min(0) - reach) & (p < line.max(0) + reach)).all(1))[0]
        q = p[near]
        d = np.full(len(near), reach * 4.0)
        for a, b in zip(line[:-1], line[1:]):
            ab = b - a
            t = np.clip((q - a) @ ab / (ab @ ab), 0, 1)
            d = np.minimum(d, np.linalg.norm(q - a - t[:, None] * ab, axis=1))
        best[near] = np.minimum(best[near], d)
    return best


def ageSkin(hand, p, n, isCut=False):
    """How deep every point of the dense skin lies under or over the smooth one, and its colour. isCut gives the rougher skin
    that the light model's triangles were laid out for: they and their places in the texture stay as they are"""
    # How much there is of each: folds along the fingers, the net on the back, folds from the thumb, grain, wrist, knuckles, thumb
    along_, net_, pull_, grain_, wrist_, row_, thumb_ = (1.0,) * 7 if isCut else (0.45, 0.16, 0.08, 0.5, 0.4, 0.30, 0.7)
    down = np.zeros(len(p))
    red = np.zeros(len(p))
    calm = np.zeros(len(p))
    warp = fractal(p, 1.9, 2)
    fine = fractal(p, 6.0, 2, 5.0)

    for name, bones in hand.bones.items():
        s = 1.12 if name == "thumb" else SIZE[name]
        joints = [(bones[0], bones[1], 0), (bones[1], bones[2], 1)]
        if name != "thumb":
            joints = [(hand.meta[name], bones[0], 2)] + joints
        for a, b, kind in joints:
            if name == "thumb":
                kind = 1 if kind == 1 else 3
            u, w = unit(a.u + b.u), unit(a.w + b.w)
            v = np.cross(w, u)
            near = np.nonzero(np.linalg.norm(p - b.start, axis=1) < 1.7 * s)[0]
            q = (p[near] - b.start) / s
            x, y, z = q @ u, q @ v, q @ w
            r = np.sqrt(y * y + z * z)
            alone = 1 - smooth(1.0, 1.3, r)
            back = smooth(-0.15, 0.45, z / np.maximum(r, 0.05)) * alone
            front = smooth(-0.05, 0.5, -z / np.maximum(r, 0.05)) * alone
            bent = np.clip(np.degrees(np.arccos(np.clip(a.u @ b.u, -1, 1))) / 70.0, 0, 1)

            # Over the joint the skin lies in folds: ovals around its middle, one in the other, like the rings of water.
            # Nothing tells an old and friendly hand sooner. Further out on the finger they're only a few lines across
            long_, deep, gap = {0: (0.74, 0.088, 0.150), 1: (0.40, 0.050, 0.115), 2: (0.70, 0.026, 0.19), 3: (0.60, 0.060, 0.155)}[kind]
            deep *= {2: row_, 3: thumb_}.get(kind, 1.0)
            wide = np.arcsin(np.clip(y / np.maximum(r, 0.05), -1, 1)) * 0.80
            oval = np.sqrt((x / 0.86) ** 2 + ((wide + 0.10 * warp[near]) / 2.05) ** 2)
            bow = x / np.maximum(1 - 0.42 * np.clip(y / 0.95, -1, 1) ** 2, 0.4)
            far = bow if kind in (1, 2) else oval
            phase = far / gap + 0.85 * warp[near] + 0.22 * fine[near] + 0.5 * noise(q + s * 5, 1.5) + (0.5 if kind in (0, 3) else 0.0)
            window = np.exp(-(far / long_) ** 4)
            # A line across the very middle too, and where a ring is seen from its end it fades
            strength = np.clip(0.62 + 0.75 * noise(np.stack([np.round(phase) * 1.7, y * 2.3, np.sign(x) * 3.0 + s * 7], 1), 1.3), 0, 1.1)
            strength = strength * (0.10 + 0.90 * smooth(0.15, 0.60, np.abs(x) / np.maximum(oval, 0.05))) if kind in (0, 3) else strength
            down[near] -= deep * groove(phase, 2.2) * window * back * strength
            if kind in (0, 3):
                down[near] -= deep * 0.8 * np.exp(-((x + 0.03 * warp[near]) / 0.035) ** 2) * smooth(0.42, 0.25, np.abs(wide)) * back
            # What isn't in a crease swells a little
            down[near] += deep * 0.30 * window * back

            # The creases a finger closes along
            if kind != 2:
                lines = [0.0] if kind == 1 else [-0.09, 0.10]
                for at in lines:
                    c = (x - at + 0.05 * warp[near] - 0.10 * (y / 0.8) ** 2 * np.sign(at + 0.01)) / 0.045
                    down[near] -= 0.055 * np.exp(-c * c) * front
                    down[near] += 0.018 * np.exp(-((np.abs(c) - 2.6) / 1.5) ** 2) * front
            away = np.linalg.norm(q, axis=1)
            red[near] = np.maximum(red[near], np.exp(-(x / 0.95) ** 2) * smooth(-0.5, 0.8, z / np.maximum(r, 0.05)) * alone * (1 - smooth(0.7, 1.65, away)) * (1.0 if kind != 1 else 0.6))

        for i, bone in enumerate(bones):
            x, y, z = bone.local(p)
            r = np.sqrt(y * y + z * z) / s
            t = x / bone.length
            alone = (1 - smooth(1.0, 1.25, r)) * smooth(0.0, 0.2, t) * (1 - smooth(0.85, 1.05 if i < 2 else 1.6, t))
            around = np.arctan2(y, z)
            # Thin skin wrinkles along the bone where nothing fills it any more
            stretched = np.stack([x * 0.9, around * 3.4 + 7 * i, np.full(len(p), s * 11.0)], 1)
            line = 1 - np.abs(noise(stretched, 1.6))
            down -= along_ * 0.013 * line ** 7 * alone * (1 if i < 2 else 0.4)
            if i == 2:
                # The pad of the fingertip has shrunk, and carries its ridges
                pad = smooth(0.1, 0.6, -z / np.maximum(r * s, 0.05)) * alone
                down += 0.003 * np.sin(np.sqrt((x - 0.55 * bone.length) ** 2 + y ** 2 * 1.4) * 62 + warp * 5) * pad
                red = np.maximum(red, 0.95 * smooth(0.25, 0.95, t) * (1 - smooth(1.0, 1.25, r)))
            calm = np.maximum(calm, alone)

    # The back of the hand: a net of tiny furrows, drawn out across the tendons
    back = smooth(0.1, 0.6, n[:, 2]) * (1 - calm)
    net = np.stack([p[:, 0] * 1.35, p[:, 1] * 2.3, p[:, 2]], 1)
    a = 1 - np.abs(noise(net + warp[:, None] * 0.25, 2.3, 3.0))
    b = 1 - np.abs(noise(net @ np.array([[0.7, 0.7, 0], [-0.7, 0.7, 0], [0, 0, 1]]) + warp[:, None] * 0.2, 4.1, 9.0))
    down -= net_ * (0.014 * a ** 8 + 0.009 * b ** 7) * (0.2 + 0.8 * back) * smooth(-2.5, 1.5, p[:, 0])

    # And where the thumb pulls at it, long soft folds from the root of the thumb over the back
    long_ = np.stack([p[:, 0] * 0.55 + p[:, 1] * 0.30, p[:, 1] * 1.5 - p[:, 0] * 0.35, p[:, 2] * 0.5], 1)
    down -= pull_ * 0.018 * (1 - np.abs(noise(long_ + warp[:, None] * 0.15, 1.5, 15.0))) ** (9 if isCut else 4) * back * smooth(8.6, 6.5, p[:, 0])

    # Everywhere, the grain
    down += grain_ * (0.0035 * noise(p, 16.0) + 0.0025 * noise(p, 27.0, 4.0))

    # The wrist: three lines on the inside, and a few loose folds on the outside
    x, y, z = hand.arm.local(p)
    x = x - hand.arm.length
    inside = smooth(-0.1, 0.5, -z / 1.8)
    for at in (0.15, 0.6, -0.5):
        c = (x - at + 0.12 * warp + 0.04 * y) / 0.06
        down -= 0.06 * np.exp(-c * c) * inside
    window = np.exp(-((x - 0.7) / 0.9) ** 4) * smooth(0.0, 0.7, z)
    down -= wrist_ * 0.014 * groove(x / 0.42 + 0.8 * warp + 0.10 * y * y * 0.4, 3.0) * window

    # Flesh between the knuckles, and a little off their tops: a soft row, no bones
    if not isCut:
        heads = [MCP[name] for name in FINGERS]
        for one, two in zip(heads[:-1], heads[1:]):
            d = (p - (one + two) / 2 - vec(-0.25, 0, 0)) * vec(0.62, 1.0, 0.0)
            down += 0.100 * np.exp(-(d ** 2).sum(1) / 0.62 ** 2) * smooth(0.1, 0.6, n[:, 2])
        for head in heads:
            d = (p - head) * vec(0.9, 1.0, 0.0)
            down -= 0.045 * np.exp(-(d ** 2).sum(1) / 0.55 ** 2) * smooth(0.1, 0.6, n[:, 2])
        # And a vein is guessed more than seen
        down -= 0.032 * np.exp(-(nearLine(p, hand.veins, 0.5) / 0.22) ** 2)

    # The lines of the palm
    palm = smooth(0.1, 0.6, -n[:, 2])
    flat = p * vec(1, 1, 0)
    lines = [[(8.1, -4.0), (7.9, -2.4), (8.1, -0.8), (9.0, 1.0)], [(7.9, 2.3), (7.3, 1.2), (6.4, -0.8), (5.5, -3.2)], [(7.9, 2.3), (6.4, 1.4), (4.6, 0.1), (2.4, -0.3)], [(3.0, -0.6), (5.5, -0.7), (7.7, -0.6)]]
    for line, deep in zip(lines, (0.07, 0.07, 0.09, 0.04)):
        d = nearLine(flat, [np.pad(curveThrough(line, 20), ((0, 0), (0, 1)))], 0.4)
        down -= deep * np.exp(-(d / 0.055) ** 2) * palm

    # Colour. The scene takes it as it is, as light. Fair and rosy: blood shows at the joints, the tips and the edge of the
    # hand, in soft blotches with paler ones between them. Nothing is grey or blue, a vein is only a little cooler
    colour = np.tile(vec(0.730, 0.505, 0.405), (len(p), 1))

    def tint(to, amount):
        nonlocal colour
        colour = colour + (vec(*to) - colour) * np.clip(amount, 0, 1)[:, None]

    blotch = fractal(p, 0.75, 3, 31.0)
    tint((0.790, 0.600, 0.490), 0.7 * smooth(-0.1, 0.65, blotch + 0.25 * warp))
    tint((0.740, 0.415, 0.335), 0.50 * smooth(-0.1, 0.65, -blotch + 0.25 * warp))
    tint((0.740, 0.430, 0.350), smooth(0.0, 0.8, -n[:, 2]) * 0.55)
    tint((0.735, 0.325, 0.265), red * 0.42)
    tint((0.590, 0.440, 0.430), np.exp(-(nearLine(p, hand.veins, 0.5) / 0.20) ** 2) * 0.40)
    # The sun's spots: a few dozen, soft, none of them round, most of them small
    pick = np.random.default_rng(5)
    top = np.nonzero((n[:, 2] > 0.35) & (p[:, 0] > -1.0) & (p[:, 0] < 11.0))[0]
    ragged = fractal(p, 5.0, 3, 21.0)
    for i in pick.choice(top, 74, replace=False):
        size = 0.05 + 0.24 * pick.random() ** 2.2
        d = np.linalg.norm(p - p[i], axis=1)
        tint((0.520, 0.285, 0.170), smooth(size * 1.4, size * 0.5, d * (1 + 0.55 * ragged)) * pick.uniform(0.40, 0.80))
    # A crease is warm inside, not dark
    tint((0.560, 0.245, 0.185), smooth(0.006, 0.055, -down) * 0.36)
    colour = colour * (1 + 0.03 * fractal(p, 8.0, 2, 2.0))[:, None]
    return down, np.clip(colour, 0, 1)


# ------------------------------------------------------------------------------------------------- meshes

class Part:
    """Triangles or quads of one material, in the world, with a place in a texture"""

    def __init__(self, material, points, faces, uv=None, normals=None):
        self.material = material
        self.points = np.asarray(points, dtype=np.float64)
        self.faces = [tuple(int(i) for i in f) for f in faces]
        self.uv = uv            # one for every corner, or None
        self.normals = normals  # one for every point, or None
        if self.volume() < 0:
            self.faces = [f[::-1] for f in self.faces]
            if uv is not None:
                self.uv = np.concatenate([u[::-1] for u in np.split(np.asarray(uv), np.cumsum([len(f) for f in self.faces])[:-1])])

    def triangles(self):
        return np.array([(f[0], f[i], f[i + 1]) for f in self.faces for i in range(1, len(f) - 1)])

    def volume(self):
        t = self.points[self.triangles()]
        return np.einsum("ij,ij->i", t[:, 0], np.cross(t[:, 1], t[:, 2])).sum() / 6

    def getNormals(self):
        if self.normals is not None:
            return self.normals
        t = self.triangles()
        c = self.points[t]
        n = np.cross(c[:, 1] - c[:, 0], c[:, 2] - c[:, 0])
        out = np.zeros_like(self.points)
        for i in range(3):
            np.add.at(out, t[:, i], n)
        return unit(out)


def toObject(name, points, faces):
    mesh = bpy.data.meshes.new(name)
    faces = np.asarray(faces)
    mesh.vertices.add(len(points))
    mesh.vertices.foreach_set("co", np.asarray(points, dtype=np.float32).ravel())
    mesh.loops.add(faces.size)
    mesh.loops.foreach_set("vertex_index", faces.astype(np.int32).ravel())
    mesh.polygons.add(len(faces))
    mesh.polygons.foreach_set("loop_start", np.arange(len(faces), dtype=np.int32) * faces.shape[1])
    mesh.update(calc_edges=True)
    mesh.polygons.foreach_set("use_smooth", np.ones(len(faces), dtype=bool))
    thing = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(thing)
    return thing


def getPoints(mesh, normals=False):
    out = np.empty(len(mesh.vertices) * 3, dtype=np.float32)
    if normals:
        mesh.vertex_normals.foreach_get("vector", out)
    else:
        mesh.vertices.foreach_get("co", out)
    return out.reshape(-1, 3).astype(np.float64)


def activate(thing):
    bpy.ops.object.select_all(action="DESELECT")
    thing.select_set(True)
    bpy.context.view_layer.objects.active = thing


def lighten(thing, count):
    """Fewer triangles, most of them left where the form turns"""
    modifier = thing.modifiers.new("fewer", "DECIMATE")
    now = sum(len(p.vertices) - 2 for p in thing.data.polygons)
    modifier.ratio = min(1.0, count / now)
    modifier.use_collapse_triangulate = True
    activate(thing)
    bpy.ops.object.modifier_apply(modifier=modifier.name)


def makeSkin(hand, count):
    points, quads = hand.field.mesh()
    quads = quads.astype(np.int64)

    # Only the hand itself: anything that floats would be a mistake
    parent = np.arange(len(points))
    while True:
        low = parent[quads].min(1)
        new = parent.copy()
        for i in range(4):
            np.minimum.at(new, quads[:, i], low)
        new = new[new]
        if (new == parent).all():
            break
        parent = new
    keep = parent == np.bincount(parent).argmax()
    if not keep.all():
        say("dropped", int((~keep).sum()), "loose points")
        index = np.cumsum(keep) - 1
        points, quads = points[keep], index[quads[keep[quads].all(1)]]

    h = 0.03
    normals = unit(np.stack([hand.field.sample(points + e) - hand.field.sample(points - e) for e in np.eye(3) * h], 1))
    # Onto the surface itself, so that the steps of the grid don't show
    points = points - normals * hand.field.sample(points)[:, None] * 0.7
    a, b, c, d = [points[quads[:, i]] for i in range(4)]
    if np.einsum("ij,ij->", a + b + c + d, np.cross(c - a, d - b)) < 0:
        quads = quads[:, ::-1]
    down, colour = ageSkin(hand, points, normals)
    aged = points + normals * down[:, None]
    say("skin", len(points), "points, creases to %.3f" % down.min())

    dense = toObject("dense", aged, quads)
    layer = dense.data.color_attributes.new("tone", "FLOAT_COLOR", "POINT")
    layer.data.foreach_set("color", np.concatenate([colour, np.ones((len(colour), 1))], 1).astype(np.float32).ravel())

    cut, _ = ageSkin(hand, points, normals, True)
    light = toObject("light", points + normals * (cut * 0.8)[:, None], quads)
    lighten(light, count)
    unwrapSkin(hand, light)
    # Cut and laid out, it moves to the skin as it is
    tree = KDTree(len(points))
    for i, p in enumerate(points + normals * (cut * 0.8)[:, None]):
        tree.insert(p, i)
    tree.balance()
    at = getPoints(light.data)
    near = np.array([tree.find(p)[1] for p in at])
    light.data.vertices.foreach_set("co", (at + normals[near] * ((down - cut)[near] * 0.8)[:, None]).astype(np.float32).ravel())
    light.data.update()
    return dense, light


def unwrapSkin(hand, light):
    """Every finger is cut along its sides, so each has a back and a front, and so has the hand"""
    mesh = light.data
    centers = np.array([p.center[:] for p in mesh.polygons])
    turned = np.array([p.normal[:] for p in mesh.polygons])
    # The hand has more sides than a finger: back, palm, both edges, and the webs that face forward
    sides = np.stack([turned[:, 2] * 1.5, -turned[:, 2] * 1.4, turned[:, 1], -turned[:, 1], turned[:, 0], -turned[:, 0]], 1)
    label = np.array([0, 1, 12, 13, 14, 15])[sides.argmax(1)]
    best = np.full(len(centers), 1.35)
    for i, (name, bones) in enumerate(hand.bones.items()):
        for j, bone in enumerate(bones):
            if name == "thumb" and j == 0:
                continue
            x, y, z = bone.local(centers)
            t = np.clip(x / bone.length, 0.4 if j == (1 if name == "thumb" else 0) else -0.1, 1.2)
            d = np.sqrt((x - t * bone.length) ** 2 + y * y + z * z)
            mine = (d < best) & (x / bone.length > (0.4 if j == (1 if name == "thumb" else 0) else -0.2))
            best = np.where(mine, d, best)
            label = np.where(mine, 2 + i * 2 + (z < 0.0), label)

    # Straighten the borders
    edges = {}
    for p in mesh.polygons:
        for key in p.edge_keys:
            edges.setdefault(key, []).append(p.index)
    pairs = np.array([e for e in edges.values() if len(e) == 2])
    for step in range(12):
        votes = np.zeros((len(label), label.max() + 1))
        votes[np.arange(len(label)), label] += 1.2
        np.add.at(votes, (pairs[:, 0], label[pairs[:, 1]]), 1)
        np.add.at(votes, (pairs[:, 1], label[pairs[:, 0]]), 1)
        label = votes.argmax(1)

    # A scrap of a few triangles joins what's next to it
    for step in range(6):
        parent = np.arange(len(label))
        same = pairs[label[pairs[:, 0]] == label[pairs[:, 1]]]
        while True:
            low = np.minimum(parent[same[:, 0]], parent[same[:, 1]])
            new = parent.copy()
            np.minimum.at(new, same[:, 0], low)
            np.minimum.at(new, same[:, 1], low)
            new = new[new]
            if (new == parent).all():
                break
            parent = new
        few = np.bincount(parent, minlength=len(label))[parent] < 60
        if not few.any():
            break
        for a, b in ((0, 1), (1, 0)):
            hit = few[pairs[:, a]] & ~few[pairs[:, b]]
            label[pairs[hit, a]] = label[pairs[hit, b]]
    for edge in mesh.edges:
        two = edges[tuple(sorted(edge.vertices[:]))]
        edge.use_seam = bool(len(two) == 2 and label[two[0]] != label[two[1]])

    mesh.uv_layers.new(name="place")
    activate(light)
    area = np.array([p.area for p in mesh.polygons])
    for method in ("MINIMUM_STRETCH", "ANGLE_BASED", "CONFORMAL"):
        bpy.ops.object.mode_set(mode="EDIT")
        bpy.ops.mesh.select_all(action="SELECT")
        bpy.ops.uv.select_all(action="SELECT")
        if method == "MINIMUM_STRETCH":
            bpy.ops.uv.unwrap(method=method, no_flip=True, iterations=60, margin=0.004)
        else:
            bpy.ops.uv.unwrap(method=method, margin=0.004)
        bpy.ops.uv.average_islands_scale()
        bpy.ops.object.mode_set(mode="OBJECT")
        # Now and then a whole finger shrinks to a dot, and would have no skin to show
        uv = np.empty(len(mesh.loops) * 2, dtype=np.float32)
        mesh.uv_layers[0].data.foreach_get("uv", uv)
        uv = uv.reshape(-1, 3, 2).astype(np.float64)
        a, b = uv[:, 1] - uv[:, 0], uv[:, 2] - uv[:, 0]
        dense = np.sqrt(np.abs(a[:, 0] * b[:, 1] - a[:, 1] * b[:, 0]) / 2 / np.maximum(area, 1e-9))
        lost = area[~(dense > np.median(dense) / 4)].sum() / area.sum()
        say("laid out by", method.lower(), "%.2f%% of the skin lost" % (lost * 100))
        if lost < 0.005:
            break
    else:
        raise RuntimeError("No way of laying out the skin keeps all of it")
    # The cut end of the arm is never seen
    hidden = [k for p in mesh.polygons if label[p.index] == 15 and p.center.x < centers[:, 0].min() + 1.2 for k in p.loop_indices]
    if hidden:
        middle = np.mean([mesh.uv_layers[0].data[k].uv[:] for k in hidden], axis=0)
        for k in hidden:
            mesh.uv_layers[0].data[k].uv = middle + (np.array(mesh.uv_layers[0].data[k].uv[:]) - middle) * 0.12
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.select_all(action="SELECT")
    bpy.ops.uv.pack_islands(margin=0.006, rotate=True)
    bpy.ops.object.mode_set(mode="OBJECT")

    # No place may be used twice
    uv = np.empty(len(mesh.loops) * 2, dtype=np.float32)
    mesh.uv_layers[0].data.foreach_get("uv", uv)
    uv = uv.reshape(-1, 3, 2) * 1024
    used = np.zeros((1024, 1024), dtype=int)
    for t in uv:
        a, b = np.floor(t.min(0)).astype(int), np.ceil(t.max(0)).astype(int)
        x, y = np.meshgrid(np.arange(a[0], b[0]) + 0.5, np.arange(a[1], b[1]) + 0.5)
        turn = lambda p, q: (q[0] - p[0]) * (y - p[1]) - (q[1] - p[1]) * (x - p[0])
        e = np.stack([turn(t[0], t[1]), turn(t[1], t[2]), turn(t[2], t[0])])
        inside = (e > 0.01).all(0) | (e < -0.01).all(0)
        used[np.clip(a[1], 0, 1023):b[1], np.clip(a[0], 0, 1023):b[0]] += inside[:1024, :1024]
    say("places", len(set(parent.tolist())), "pieces, %.0f%% of the texture used, %d texels twice" % ((used > 0).mean() * 100, (used > 1).sum()))
    # The strip along the top is for the nails
    uv = uv.reshape(-1, 2) / 1024
    uv[:, 1] *= 1 - NAIL_ROWS / 1024
    mesh.uv_layers[0].data.foreach_set("uv", uv.astype(np.float32).ravel())


# -------------------------------------------------------------------------------------------------- rings

def sweep(rows, isClosedAlong=True, isClosedAcross=True):
    """Faces between rows of points: rows x columns"""
    n, m = rows
    faces = []
    for i in range(n if isClosedAlong else n - 1):
        for j in range(m if isClosedAcross else m - 1):
            a, b = i, (i + 1) % n
            c, d = j, (j + 1) % m
            faces.append((a * m + c, a * m + d, b * m + d, b * m + c))
    return faces


def fitRing(hand, name, t, steps=40):
    """The outline of the finger there, as an ellipse a ring could have"""
    bone = hand.bones[name][0]
    around = np.linspace(0, 2 * np.pi, steps, endpoint=False)
    r = np.full(steps, 0.2)
    for i in range(60):
        p = bone.at(t) + (np.sin(around) * r)[:, None] * bone.v + (np.cos(around) * r)[:, None] * bone.w
        r += np.maximum(-hand.field.sample(p), 0.0) * 0.7
    # A neighbour that touches isn't a part of this finger
    r = np.minimum(r, SIZE[name] * (0.98 + 0.10 * (np.cos(around) < 0)))
    a = np.abs(np.sin(around) * r).max()
    up, low = (np.cos(around) * r).max(), (np.cos(around) * r).min()
    return bone, around, a + 0.012, (up - low) / 2 + 0.012, (up + low) / 2


def ringPoints(bone, t, around, a, b, middle, along, lift):
    """A point around the ring, along the finger, and lifted from it. All the same shape"""
    around, along, lift = np.broadcast_arrays(around, along, lift)
    y, z = np.sin(around) * (a + lift), np.cos(around) * (b + lift) + middle
    return bone.at(t) + along[..., None] * bone.u + y[..., None] * bone.v + z[..., None] * bone.w


def makeBand(fit, t, profile, width=None, height=None):
    """profile: (along, lift) around the section of the band"""
    bone, around, a, b, middle = fit
    profile = np.asarray(profile, dtype=np.float64)
    w = np.ones(len(around)) if width is None else width(around)
    h = np.ones(len(around)) if height is None else height(around)
    p = ringPoints(bone, t, around[:, None], a, b, middle, profile[None, :, 0] * w[:, None], profile[None, :, 1] * h[:, None])
    return p.reshape(-1, 3), sweep(p.shape[:2])


def makeDome(center, x, y, z, outline, heights):
    """Rings of an outline, from the outside in, closed below"""
    outline = np.asarray(outline)
    points, faces = [], []
    m = len(outline)
    for size, high in heights:
        points.append(center + outline[:, :1] * size * x + outline[:, 1:] * size * y + high * z)
    faces = sweep((len(heights), m), False)
    points = np.concatenate(points + [[center + heights[-1][1] * z], [center + heights[0][1] * z]])
    last = (len(heights) - 1) * m
    for j in range(m):
        faces.append((last + j, last + (j + 1) % m, len(points) - 2))
        faces.append(((j + 1) % m, j, len(points) - 1))
    return points, faces


def ellipse(a, b, count):
    s = np.linspace(0, 2 * np.pi, count, endpoint=False)
    return np.stack([np.cos(s) * a, np.sin(s) * b], 1)


def star(count, outside, inside):
    s = np.arange(count * 2) * np.pi / count
    r = np.where(np.arange(count * 2) % 2 == 0, outside, inside)
    return np.stack([np.cos(s) * r, np.sin(s) * r], 1)


def crescent(size, count=10):
    a = np.linspace(-2.2, 2.2, count)
    outer = np.stack([np.cos(a), np.sin(a)], 1)
    b = np.linspace(2.2, -2.2, count)[1:-1]
    r = np.hypot(np.cos(2.2) - 0.42, np.sin(2.2))
    c = np.arctan2(np.sin(2.2), np.cos(2.2) - 0.42)
    b = np.linspace(c, -c, count)[1:-1]
    inner = np.stack([0.42 + r * np.cos(b) * 0.86, r * np.sin(b)], 1)
    return np.concatenate([outer, inner]) * size


def makeRings(hand):
    parts = []

    def add(material, thing):
        parts.append(Part(material, toWorld(thing[0], hand.frame), thing[1]))

    # The ring finger's: an old silver band that grows into two crescent moons. They hold a pale, round-backed stone between
    # their horns, and nothing else does: no claws
    t = 0.45
    fit = fitRing(hand, "ring", t)
    bone, around, a, b, middle = fit
    top = lambda s: np.maximum(np.cos(s), 0) ** 3
    add("ring", makeBand(fit, t, [(-0.17, -0.03), (-0.20, 0.045), (-0.15, 0.085), (-0.08, 0.070), (0, 0.095), (0.08, 0.070), (0.15, 0.085), (0.20, 0.045), (0.17, -0.03)],
                         width=lambda s: 1 + 0.75 * top(s), height=lambda s: 1 + 0.3 * top(s)))
    center = bone.at(t, 0, middle + b)
    add("ring", makeDome(center, bone.u, bone.v, bone.w, ellipse(0.50, 0.44, 28), [(0.80, -0.12), (0.98, 0.04), (1.05, 0.10), (1.03, 0.17), (0.97, 0.205), (0.90, 0.19), (0.86, 0.12)]))
    add("stone", makeDome(center, bone.u, bone.v, bone.w, ellipse(0.445, 0.385, 24), [(0.96, 0.06), (1.0, 0.165), (0.95, 0.24), (0.82, 0.315), (0.60, 0.375), (0.32, 0.41)]))
    for way in (-1, 1):
        # A moon is a bent wire, thick in the middle, that lies against the setting and sinks with the band
        bow = np.linspace(-1.25, 1.25, 15)
        aside = np.cos(bow) * 0.545
        line = center + (np.sin(bow) * 0.60)[:, None] * bone.u + (way * aside)[:, None] * bone.v + (0.075 - 0.30 * aside ** 2)[:, None] * bone.w
        add("ring", makeRope(line, 0.018 + 0.088 * np.cos(bow / 1.25 * np.pi / 2) ** 1.3, 8))
        for along in (-0.23, 0.0, 0.23):
            # Three grains of silver beyond it
            place = bone.start + bone.u * (bone.length * t + along * 0.55) + bone.w * (middle + np.cos(1.02) * (b + 0.10)) + bone.v * way * np.sin(1.02) * (a + 0.10)
            high = unit(bone.w * np.cos(1.02) + bone.v * way * np.sin(1.02))
            add("ring", makeDome(place, bone.u, np.cross(high, bone.u), high, ellipse(0.062, 0.062, 8), [(1.0, -0.03), (0.92, 0.03), (0.55, 0.06)]))

    # The little finger's: three wires plaited into a band
    t = 0.44
    fit = fitRing(hand, "little", t, 72)
    bone, around, a, b, middle = fit
    for turn in (0, 2 * np.pi / 3, 4 * np.pi / 3):
        s = np.linspace(0, 2 * np.pi, 4, endpoint=False)
        phase = around * 6 + turn
        along = np.sin(phase)[:, None] * 0.105 + np.sin(s)[None, :] * 0.056
        lift = 0.066 + np.sin(2 * phase)[:, None] * 0.050 + np.cos(s)[None, :] * 0.052
        p = ringPoints(bone, t, around[:, None], a, b, middle, along, lift)
        add("ring", (p.reshape(-1, 3), sweep(p.shape[:2])))
    return parts


def makeRope(line, radii, sides, isClosed=False):
    line = np.asarray(line, dtype=np.float64)
    n = len(line)
    radii = np.broadcast_to(np.asarray(radii, dtype=np.float64), n)
    ahead = unit(np.roll(line, -1, 0) - np.roll(line, 1, 0)) if isClosed else unit(np.gradient(line, axis=0))
    side = unit(np.cross(ahead[0], vec(0.31, 0.87, 0.38)))
    s = np.linspace(0, 2 * np.pi, sides, endpoint=False)
    rows = []
    for i in range(n):
        side = unit(side - side @ ahead[i] * ahead[i])
        other = np.cross(ahead[i], side)
        rows.append(line[i] + radii[i] * (np.cos(s)[:, None] * side + np.sin(s)[:, None] * other))
    points = np.concatenate(rows)
    faces = sweep((n, sides), isClosed)
    if not isClosed:
        points = np.concatenate([points, line[:1], line[-1:]])
        for j in range(sides):
            faces.append(((j + 1) % sides, j, n * sides))
            faces.append(((n - 1) * sides + j, (n - 1) * sides + (j + 1) % sides, n * sides + 1))
    return points, faces


# ------------------------------------------------------------------------------------------------- cloth

ROUND = 96      # threads of cloth around the sleeve
LONG = 98       # and along it, from the opening to the elbow
OPENING = 0.3   # where the opening is on the forearm, behind the wrist
SLEEVE = 62.0
HEM = 6.4       # the broad border


def armFrame(hand):
    """Around the forearm in the world: along it to the elbow, up, and to the side"""
    back = -hand.armWorld
    up = unit(vec(0, 1, 0) - back[1] * back)
    return hand.frame[1], back, up, np.cross(back, up)


def letFall(hand):
    """The sleeve: a tube wider than any arm, longer than the way it has to go, that falls until it hangs"""
    saved = os.environ.get("MAGUS_CLOTH")
    if saved and os.path.exists(saved):
        return np.load(saved)
    wrist, back, up, side = armFrame(hand)
    M = 0.02
    scene = bpy.context.scene
    around = np.linspace(0, 2 * np.pi, ROUND, endpoint=False)
    along = np.linspace(0, 1, LONG)
    a, t = np.meshgrid(around, along, indexing="ij")
    radius = 7.6 - 0.9 * smooth(0.0, 34.0, t * SLEEVE)
    # Longer below than above, as such sleeves are cut
    start = OPENING - 2.2 * (0.5 - 0.5 * np.cos(a)) * np.clip(1 - t * SLEEVE / 40, 0, 1) ** 2
    s = start + (SLEEVE - start) * t
    center = wrist + s[..., None] * back - ((radius - 4.2 - 2.0 * smooth(0.0, 32.0, t * SLEEVE))[..., None] * up)
    points = center + (np.cos(a) * radius)[..., None] * up + (np.sin(a) * radius)[..., None] * side
    flat = points.reshape(-1, 3)
    flat = flat + 0.35 * np.stack([noise(flat, 0.23, k) for k in (1.0, 20.0, 40.0)], 1) * smooth(0, 0.1, 1 - t).reshape(-1, 1)
    faces = [(i * LONG + j, i * LONG + j + 1, (i + 1) % ROUND * LONG + j + 1, (i + 1) % ROUND * LONG + j) for i in range(ROUND) for j in range(LONG - 1)]
    cloth = toObject("sleeve", flat * M, faces)

    group = cloth.vertex_groups.new(name="held")
    for j, weight in ((LONG - 1, 1.0), (LONG - 2, 1.0), (LONG - 3, 0.6)):
        group.add([i * LONG + j for i in range(ROUND)], weight, "REPLACE")
    # A tailor's stitch: the top of the opening is caught on the cuff
    group.add([i % ROUND * LONG + 1 for i in range(-4, 5)], 1.0, "REPLACE")

    # What it falls on: the forearm, the wrist with the shirt's cuff on it, and the root of the hand
    n = 20
    body = []
    for s in np.linspace(-7.5, SLEEVE + 3, 33):
        w = np.interp(s, [-7.5, -3, 0, 4, 12, 62], [2.6, 3.9, 4.15, 4.35, 4.8, 5.6])
        h = np.interp(s, [-7.5, -3, 0, 4, 12, 62], [1.6, 2.5, 2.95, 3.25, 3.8, 5.0])
        wide = hand.frame[0] @ hand.arm.v
        turn = np.arctan2(wide @ up, wide @ side)
        c, d = np.cos(np.linspace(0, 2 * np.pi, n, endpoint=False)) * w, np.sin(np.linspace(0, 2 * np.pi, n, endpoint=False)) * h
        y, z = c * np.cos(turn) - d * np.sin(turn), c * np.sin(turn) + d * np.cos(turn)
        body.append(wrist + s * back + z[:, None] * up + y[:, None] * side)
    # Outside must be outside, or the cloth is pulled in. Part sees to that
    solid = Part("skin", np.concatenate(body) * M, sweep((33, n), False))
    limb = toObject("limb", solid.points, solid.faces)
    limb.modifiers.new("hit", "COLLISION")
    limb.collision.thickness_outer = 0.004
    limb.collision.cloth_friction = 30

    scene.gravity = (0, -9.81, 0)
    modifier = cloth.modifiers.new("fall", "CLOTH")
    q = modifier.settings
    q.quality = 6
    q.mass = 0.7
    q.air_damping = 1.5
    q.tension_stiffness = q.compression_stiffness = 25
    q.shear_stiffness = 8
    q.bending_stiffness = 14
    q.tension_damping = q.compression_damping = 12
    q.bending_damping = 2.0
    q.vertex_group_mass = "held"
    q.shrink_min = -0.09
    hits = modifier.collision_settings
    hits.distance_min = 0.006
    hits.collision_quality = 2
    hits.use_self_collision = True
    hits.self_distance_min = 0.007
    last = 60 if isDraft else 120
    scene.frame_start, scene.frame_end = 1, last
    modifier.point_cache.frame_end = last
    for frame in range(1, last + 1):
        scene.frame_set(frame)
        if frame % 25 == 0:
            say("falling", frame)
    fallen = cloth.evaluated_get(bpy.context.evaluated_depsgraph_get()).to_mesh()
    grid = getPoints(fallen).reshape(ROUND, LONG, 3) / M
    bpy.data.objects.remove(cloth)
    bpy.data.objects.remove(limb)
    for i in range(6):
        grid[:, 1:-1] = grid[:, 1:-1] * 0.5 + (np.roll(grid, 1, 0) + np.roll(grid, -1, 0))[:, 1:-1] * 0.125 + (grid[:, 2:] + grid[:, :-2]) * 0.125
        grid[:, 0] = grid[:, 0] * 0.6 + 0.2 * (np.roll(grid, 1, 0) + np.roll(grid, -1, 0))[:, 0]
    say("cloth has fallen", np.round(grid.min((0, 1)), 1).tolist(), np.round(grid.max((0, 1)), 1).tolist())
    if saved:
        np.save(saved, grid)
    return grid


class Sheet:
    """A smooth surface through a grid of points that closes around. u goes around in 0 to 1, v along in the grid's own length"""

    def __init__(self, grid):
        self.grid = grid
        step = np.linalg.norm(np.diff(grid, axis=1), axis=2).mean(0)
        self.reach = np.concatenate([[0], np.cumsum(step)])
        self.girth = np.linalg.norm(grid - np.roll(grid, 1, 0), axis=2).sum(0)
        self.sign = 1.0
        u = np.linspace(0, 1, 60, endpoint=False)
        v = np.full(60, self.reach[-1] * 0.8)
        p = self.at(u, v)
        if ((p - p.mean(0)) * self.normal(u, v)).sum() < 0:
            self.sign = -1.0

    def at(self, u, v):
        g = self.grid
        n, m = g.shape[:2]
        x = np.mod(np.asarray(u, dtype=np.float64), 1.0) * n
        y = np.interp(v, self.reach, np.arange(m))
        i, j = np.floor(x).astype(int), np.minimum(np.floor(y).astype(int), m - 2)
        fx, fy = (x - i)[..., None], (y - j)[..., None]

        def weights(t):
            return (-t ** 3 + 2 * t ** 2 - t) / 2, (3 * t ** 3 - 5 * t ** 2 + 2) / 2, (-3 * t ** 3 + 4 * t ** 2 + t) / 2, (t ** 3 - t ** 2) / 2

        out = 0.0
        for a, wa in enumerate(weights(fx)):
            for b, wb in enumerate(weights(fy)):
                k = j + b - 1
                row = g[(i + a - 1) % n, np.clip(k, 0, m - 1)]
                # Past the edge it goes straight on
                row = np.where((k < 0)[..., None], 2 * g[(i + a - 1) % n, 0] - g[(i + a - 1) % n, 1], row)
                out = out + wa * wb * row
        return out

    def normal(self, u, v, h=0.12):
        du = h / self.girth.mean()
        a = self.at(np.asarray(u) + du, v) - self.at(np.asarray(u) - du, v)
        b = self.at(u, np.minimum(np.asarray(v) + h, self.reach[-1])) - self.at(u, np.maximum(np.asarray(v) - h, 0))
        return unit(np.cross(a, b)) * self.sign


# --------------------------------------------------------------------------------------------- embroidery

class Stitching:
    """A strip of cloth in centimetres, with thread on it: how high, which colour, and where it's metal"""

    def __init__(self, width, height, columns, rows, ground):
        self.width, self.height = width, height
        self.x, self.y = np.meshgrid((np.arange(columns) + 0.5) / columns * width, (np.arange(rows) + 0.5) / rows * height)
        self.high = np.zeros_like(self.x)
        self.thread = np.zeros_like(self.x)
        self.colour = np.ones(self.x.shape + (3,)) * vec(*ground)
        self.soft = width / columns
        # No hand draws a straight line: everything that's stitched is a little off. The same again after once around
        a = self.x / width * 2 * np.pi
        place = np.stack([np.cos(a) * width / 6.28, np.sin(a) * width / 6.28, self.y], 2).reshape(-1, 3)
        self.even = self.x, self.y
        self.x = self.x + 0.045 * fractal(place, 1.1, 2, 3.0).reshape(a.shape)
        self.y = self.y + 0.045 * fractal(place, 1.1, 2, 23.0).reshape(a.shape)
        self.tremble = noise(place, 6.0, 11.0).reshape(a.shape)

    def lay(self, distance, high, colour, angle=0.0, pitch=0.088, full=0.10):
        """Fill where the distance is negative with satin stitch that runs at an angle"""
        inside = smooth(self.soft * 0.8, -self.soft * 0.8, distance)
        dome = np.sqrt(np.clip(-distance / full, 0, 1))
        across = -np.sin(angle) * self.x + np.cos(angle) * self.y
        # Wool and silk, thread by thread, not every one pulled as tight as the next
        phase = across / pitch + 0.16 * self.tremble
        loose = np.random.default_rng(4).random(4096)[np.floor(phase + 0.5).astype(int) % 4096]
        wire = (0.5 + 0.5 * np.cos(2 * np.pi * phase)) * (0.72 + 0.28 * loose)
        value = high * (0.35 + 0.65 * dome) * (0.66 + 0.34 * wire)
        self.high = np.where(inside * value > self.high, self.high + (value - self.high) * inside, self.high)
        shade = (0.50 + 0.50 * wire) * (0.80 + 0.20 * dome)
        self.colour = self.colour + (vec(*colour) * shade[..., None] - self.colour) * inside[..., None]
        self.thread = np.maximum(self.thread, inside)

    def row(self, y, pitch, long_, half, turn, colour, high=0.05, jitter=0.16):
        """A row of single stitches, each of them set by hand. long_ may be two lengths that take turns"""
        count = round(self.width / pitch)
        pitch = self.width / count
        i = np.floor(self.x / pitch).astype(int) % count
        pick = np.random.default_rng(int(y * 1000) + count)
        off, lean, size = (pick.normal(size=count) * jitter * k for k in (pitch * 0.6, 0.5, 0.7))
        x = self.x / pitch
        x = (x - np.floor(x) - 0.5) * pitch - off[i]
        v = self.y - y
        a = turn + lean[i]
        reach = np.array(np.broadcast_to(long_, 2))[i % 2] * (1 + size[i])
        along, across = x * np.cos(a) + v * np.sin(a), -x * np.sin(a) + v * np.cos(a)
        d = np.hypot(np.maximum(np.abs(along) - reach / 2, 0), across) - half
        self.lay(np.where(np.abs(v) < max(np.max(long_), pitch) * 1.2, d, 1.0), high, colour, turn, 9.0, half)

    def polar(self, x, y):
        dx, dy = self.x - x, self.y - y
        return dx, dy, np.hypot(dx, dy), np.arctan2(dy, dx)

    def starAt(self, x, y, points, size, inner, colour, high=0.10, turn=np.pi / 2):
        """Every ray has two halves, stitched towards each other"""
        dx, dy, r, a = self.polar(x, y)
        wedge = 2 * np.pi / points
        b = np.mod(a - turn + wedge / 2, wedge) - wedge / 2
        px, py = r * np.cos(b), np.abs(r * np.sin(b))
        ex, ey = inner * np.cos(wedge / 2), inner * np.sin(wedge / 2)
        way = np.hypot(ex - size, ey)
        d = (py * (size - ex) - (size - px) * ey) / way
        near = r < size * 1.2
        d = np.where(near, d, 1.0)
        self.lay(d, high, colour, turn + np.pi / 4 * (1 if points == 4 else 0.7), full=0.14)
        # The ridge along each ray
        self.high = np.where((d < 0) & near, self.high - 0.15 * np.clip(py / 0.10, 0, 1) * high, self.high)

    def moonAt(self, x, y, size, turn, colour, bite=0.55, high=0.11):
        dx, dy, r, a = self.polar(x, y)
        cx, cy = x + np.cos(turn) * size * bite, y + np.sin(turn) * size * bite
        d = np.maximum(r - size, size * 0.86 - np.hypot(self.x - cx, self.y - cy))
        self.lay(d, high, colour, turn + np.pi / 2 + 0.3, full=0.2)

    def discAt(self, x, y, size, colour, high=0.09, angle=0.0):
        self.lay(self.polar(x, y)[2] - size, high, colour, angle)

    def line(self, x0, y0, x1, y1, half, colour, high=0.05, dash=0.0):
        ax, ay = x1 - x0, y1 - y0
        length = np.hypot(ax, ay)
        t = np.clip(((self.x - x0) * ax + (self.y - y0) * ay) / length ** 2, 0, 1)
        d = np.hypot(self.x - x0 - t * ax, self.y - y0 - t * ay) - half
        if dash > 0:
            d = np.maximum(d, 0.045 - np.abs(np.mod(t * length, dash) - dash / 2))
        self.lay(d, high, colour, np.arctan2(ay, ax) + 0.7, 0.09, half)


# Old thread: gold that has gone dull, silver that has gone warm
GOLD = (0.690, 0.520, 0.270)
OLDGOLD = (0.540, 0.395, 0.205)
SILVER = (0.640, 0.640, 0.640)
MIDNIGHT = (0.082, 0.086, 0.185)


def drawHem(length, columns=3072, rows=256):
    """The whole border in one, y 0 at the opening. It closes around"""
    h = Stitching(length, HEM, columns, rows, MIDNIGHT)
    pick = np.random.default_rng(77)
    # The ground is felted wool: no weave, only soft clouds and short hairs
    a = h.even[0] / length * 2 * np.pi
    place = np.stack([np.cos(a) * length / 6.28, np.sin(a) * length / 6.28, h.even[1]], 2).reshape(-1, 3)
    felt, hairs = fractal(place, 1.6, 3, 7.0).reshape(a.shape), fractal(place * vec(1, 1, 0.6), 9.0, 2, 41.0).reshape(a.shape)
    h.colour *= (1 + 0.28 * felt + 0.26 * hairs)[..., None]
    h.high += 0.010 * hairs

    # Borders: blanket stitch over the edge, a thin line of silver, a row of running stitch and one of seeds. Above it's the same,
    # and the last row of all joins the velvet to the wool
    h.row(0.34, 0.36, (0.62, 0.40), 0.035, np.pi / 2, GOLD, 0.06)
    h.lay(np.abs(h.y - 0.84) - 0.042, 0.06, SILVER, 0.6, 0.13, 0.05)
    h.row(1.12, 0.33, 0.20, 0.034, 0.0, OLDGOLD, 0.05)
    h.row(HEM - 1.06, 0.33, 0.20, 0.034, 0.0, OLDGOLD, 0.05)
    h.lay(np.abs(h.y - HEM + 0.80) - 0.042, 0.06, SILVER, 0.6, 0.13, 0.05)
    h.row(HEM - 0.30, 0.34, 0.42, 0.036, 1.05, GOLD, 0.06)
    h.row(HEM - 0.30, 0.34, 0.42, 0.036, -1.05, GOLD, 0.065)

    # The sky between them: the moon goes through her month, and constellations hang between
    middle = HEM / 2 + 0.03
    fields = 10
    step = length / fields
    for i in range(fields):
        x = (i + 0.5) * step + pick.uniform(-0.12, 0.12)
        y = middle + pick.uniform(-0.12, 0.12)
        phase = i % 5
        lean = pick.uniform(-0.14, 0.14)
        if phase == 0:
            # Full: stitched round and round from the middle, with a ring of single stitches for her light
            dx, dy, r_, a_ = h.polar(x, y)
            h.discAt(x, y, 0.80, GOLD, 0.10, 0.5 + lean)
            ring = np.cos(2 * np.pi * (r_ / 0.17 + a_ / (2 * np.pi)))
            h.high = np.where(r_ < 0.74, h.high + 0.016 * ring, h.high)
            h.colour = np.where((r_ < 0.74)[..., None], h.colour * (0.90 + 0.12 * ring)[..., None], h.colour)
            for k in range(14):
                b = k / 14 * 2 * np.pi + pick.normal() * 0.05
                one, two = 0.98, 1.24 + 0.13 * (k % 2) + pick.normal() * 0.03
                h.line(x + np.cos(b) * one, y + np.sin(b) * one, x + np.cos(b) * two, y + np.sin(b) * two, 0.036, GOLD if k % 2 else SILVER, 0.05)
        elif phase == 3:
            h.starAt(x, y, 8, 1.22, 0.42, SILVER, 0.10, np.pi / 2 + lean)
            h.starAt(x, y, 4, 0.72, 0.24, GOLD, 0.13, np.pi / 4 + lean)
        else:
            waxing = phase in (1, 2)
            thin = phase in (1, 4)
            h.moonAt(x, y, 1.02, (0.30 if waxing else np.pi - 0.30) + lean, GOLD if thin else SILVER, 0.55 if thin else 0.40)
            h.starAt(x + (0.40 if waxing else -0.40), y + 0.10, 5, 0.34, 0.15, SILVER if thin else GOLD, 0.08, np.pi / 2 + lean * 2)

    for i in range(fields):
        # Between two of them a constellation nobody has named: stars on a line of running stitch
        x = (i + 1.0) * step
        way = []
        y = pick.uniform(1.65, 1.95)
        for k in range(4):
            way.append((x + (k - 1.5) * 0.30 + pick.uniform(-0.24, 0.24), y))
            y += pick.uniform(0.66, 0.92)
        for shift in (-length, 0, length):
            for (x0, y0), (x1, y1) in zip(way[:-1], way[1:]):
                h.line(x0 + shift, y0, x1 + shift, y1, 0.030, SILVER, 0.04, 0.21)
            for k, (x0, y0) in enumerate(way):
                if y0 < HEM - 1.45:
                    h.starAt(x0 + shift, y0, 4 if k % 2 else 5, 0.29 if k in (1, 2) else 0.22, 0.08, SILVER if k % 2 else GOLD, 0.07, np.pi / 2 + pick.uniform(-0.3, 0.3))
    # Knots where there's room
    for i in range(110):
        x, y = pick.uniform(0, length), pick.uniform(1.5, HEM - 1.5)
        column, row = int(x / length * columns) % columns, int(y / HEM * rows)
        if h.thread[max(row - 9, 0):row + 9, max(column - 9, 0):column + 9].max() < 0.05:
            h.discAt(x, y, pick.uniform(0.045, 0.07), SILVER if i % 3 else GOLD, 0.06)
    # The thread has dulled in some places, and the wool is rubbed paler along the edge
    worn = fractal(place, 0.8, 3, 5.0).reshape(a.shape)
    h.colour *= (0.94 + 0.34 * worn)[..., None]
    rubbed = smooth(0.55, 0.0, h.even[1] + 0.35 * worn) * (1 - h.thread) * 0.35
    h.colour += (vec(0.25, 0.235, 0.31) - h.colour) * rubbed[..., None]
    return h


def drawCuff(length, tall, columns=1024, rows=120):
    """Knitted and felted wool, soft as an old pullover: two rows of stitches along the edge, and small stars between them"""
    h = Stitching(length, tall, columns, rows, (0.270, 0.235, 0.365))
    a = h.even[0] / length * 2 * np.pi
    place = np.stack([np.cos(a) * length / 6.28, np.sin(a) * length / 6.28, h.even[1]], 2).reshape(-1, 3)
    felt, hairs = fractal(place, 1.9, 3, 7.0).reshape(a.shape), fractal(place, 8.0, 2, 41.0).reshape(a.shape)
    h.colour *= (1 + 0.22 * felt + 0.22 * hairs)[..., None]
    h.high += 0.012 * hairs
    pale, dull = (0.760, 0.700, 0.640), (0.600, 0.455, 0.290)
    h.row(0.20, 0.30, (0.36, 0.24), 0.035, np.pi / 2, pale, 0.05)
    h.row(0.56, 0.30, 0.18, 0.034, 0.0, dull, 0.045)
    h.row(1.52, 0.30, 0.18, 0.034, 0.0, dull, 0.045)
    count = round(length / 1.45)
    pick = np.random.default_rng(12)
    for i in range(count):
        x = (i + 0.5) * length / count
        for shift in (-length, 0, length):
            if i % 3 == 1:
                h.moonAt(x + shift, 1.04, 0.27, 0.4, dull, 0.55, 0.05)
            else:
                h.starAt(x + shift, 1.04 + pick.uniform(-0.05, 0.05), 5, 0.27, 0.11, pale if i % 3 else dull, 0.05, np.pi / 2 + pick.uniform(-0.3, 0.3))
    return h


# ------------------------------------------------------------------------------------------- the garment

# Where things lie in the cloth's texture, in rows of 1024: the hem in three pieces, the frill, the velvet
FRILL_ROW, FRILL_ROWS = 768, 120
VELVET_ROW, VELVET_ROWS = 896, 104
PLAIN_ROW = 1002            # three plain patches: linen, lining, gold thread
PLAIN = {"linen": 170, "lining": 510, "gold": 850}
FRILL = 3.6
AROUND = 132    # points around the light sleeve. The hem has twice as many


def plainAt(name, count):
    return np.tile(vec(PLAIN[name] / 1024, 1 - (PLAIN_ROW + 11) / 1024), (count, 1))


class Wall:
    """Collects the faces between rings of points, with u and v at every corner"""

    def __init__(self):
        self.points, self.normals, self.places, self.faces, self.corners = [], [], [], [], []
        self.count = 0

    def ring(self, points, normals, u, v):
        start = self.count
        self.points.append(points)
        self.normals.append(normals)
        self.places.append(np.stack([u, np.broadcast_to(v, u.shape)], 1))
        self.count += len(points)
        return start, len(points)

    def face(self, *corner):
        """Corners are (start, index, ring size). An index past the end is the start again, once around"""
        self.faces.append([a + i % n for a, i, n in corner])
        self.corners.append([(a + i % n, i // n) for a, i, n in corner])

    def join(self, one, two):
        (a, n), (b, m) = one, two
        if n == m:
            for i in range(n):
                self.face((a, i, n), (a, i + 1, n), (b, i + 1, m), (b, i, m))
        elif n == 2 * m:
            for i in range(m):
                self.face((a, 2 * i, n), (a, 2 * i + 1, n), (b, i, m))
                self.face((a, 2 * i + 1, n), (b, i + 1, m), (b, i, m))
                self.face((a, 2 * i + 1, n), (a, 2 * i + 2, n), (b, i + 1, m))
        else:
            self.join(two, one)
            for i in range(-3 * n, 0):
                self.faces[i] = self.faces[i][::-1]
                self.corners[i] = self.corners[i][::-1]

    def part(self, material, place):
        """place turns the u and v of one face's corners into the texture's"""
        points, normals, places = np.concatenate(self.points), np.concatenate(self.normals), np.concatenate(self.places)
        uv = []
        for corners in self.corners:
            uv.append(place(np.array([[places[i, 0] + turns, places[i, 1]] for i, turns in corners])))
        a, b, c = [points[i] for i in self.faces[len(self.faces) // 2][:3]]
        if np.cross(b - a, c - a) @ normals[self.faces[len(self.faces) // 2][0]] < 0:
            self.faces = [f[::-1] for f in self.faces]
            uv = [x[::-1] for x in uv]
        part = Part.__new__(Part)
        part.material, part.points, part.faces, part.uv, part.normals = material, points, self.faces, np.concatenate(uv), normals
        return part


def look(image, x, y):
    """A value between the texels. x closes around"""
    rows, columns = image.shape
    x, y = x * columns - 0.5, np.clip(y * rows - 0.5, 0, rows - 1.001)
    i, j = np.floor(x).astype(int), np.floor(y).astype(int)
    fx, fy = x - i, y - j
    at = lambda a, b: image[np.minimum(b, rows - 1), a % columns]
    return (at(i, j) * (1 - fx) + at(i + 1, j) * fx) * (1 - fy) + (at(i, j + 1) * (1 - fx) + at(i + 1, j + 1) * fx) * fy


def blur(image, times):
    for i in range(times):
        image = (np.roll(image, 1, 1) + np.roll(image, -1, 1) + 2 * image) / 4
        up, low = np.concatenate([image[:1], image[:-1]]), np.concatenate([image[1:], image[-1:]])
        image = (up + low + 2 * image) / 4
    return image


def turnThread(sheet, stitching, first, reach):
    """The normal of every texel of a strip: the cloth's own, tilted by the thread on it"""
    rows, columns = stitching.high.shape
    out = np.zeros((rows, columns, 3))
    high = blur(stitching.high, 1)
    along = (np.concatenate([high[1:], high[-1:]]) - np.concatenate([high[:1], high[:-1]])) / (2 * reach / rows)
    around = (np.roll(high, -1, 1) - np.roll(high, 1, 1)) / (2 * stitching.width / columns)
    u = (np.arange(columns) + 0.5) / columns
    for j in range(rows):
        v = np.full(columns, first + (j + 0.5) / rows * reach)
        n = sheet.normal(u, v)
        a = unit(sheet.at(u + 0.001, v) - sheet.at(u - 0.001, v))
        b = np.cross(n, a)
        b *= np.sign(((sheet.at(u, v + 0.05) - sheet.at(u, v)) * b).sum(1))[:, None]
        out[j] = unit(n - around[j][:, None] * a - along[j][:, None] * b)
    return out


def makeKeeper(outside):
    """What is under the outer cloth has to stay there: a function that pushes points in, room deep"""
    m, heights = AROUND * 2, np.linspace(0, 14, 40)
    wide = np.arange(m) / m
    shell = np.stack([outside.at(wide, np.full(m, v)) for v in heights], 1).reshape(-1, 3)
    out = np.stack([outside.normal(wide, np.full(m, v)) for v in heights], 1).reshape(-1, 3)
    tree = KDTree(len(shell))
    for i, p in enumerate(shell):
        tree.insert(p, i)
    tree.balance()

    def keepInside(p, room):
        for step in range(3):
            for i in range(len(p)):
                # Everything near counts, the other side of a fold too
                for q, k, far in tree.find_range(p[i], room * 1.6):
                    high = (p[i] - shell[k]) @ out[k]
                    if high > -room:
                        p[i] = p[i] - out[k] * (high + room) * 0.6
                q, k, far = tree.find(p[i])
                high = (p[i] - shell[k]) @ out[k]
                if high > -room:
                    p[i] = p[i] - out[k] * (high + room)
        return p

    return keepInside


def makeSleeve(grid):
    outside = Sheet(grid)
    end = outside.reach[-1]
    parts = []
    middle = np.interp(HEM / 2, outside.reach, outside.girth)
    hem = drawHem(middle)
    relief = blur(hem.high, 5)
    thick = 0.17

    # The hem: raised thread on a cloth of its own
    wall = Wall()
    n = AROUND * 2
    u = np.arange(n) / n
    rings = []
    rows = np.linspace(0, HEM, 12)
    for v in rows:
        p = outside.at(u, np.full(n, v))
        if v == HEM:
            p[1::2] = (p[0::2] + np.roll(p[0::2], -1, 0)) / 2
        normal = outside.normal(u, np.full(n, v))
        lift = look(relief, u, np.full(n, v / HEM)) + 0.05 * smooth(0, 0.6, HEM - v)
        rings.append(wall.ring(p + normal * (lift * (0 < v < HEM))[:, None], normal, u, v))
    for a, b in zip(rings[:-1], rings[1:]):
        wall.join(a, b)

    def onHem(c):
        piece = np.floor(c[:, 0].min() * 3 + 1e-6)
        row = piece * 256 + np.clip(c[:, 1] / HEM, 0.003, 0.997) * 256
        return np.stack([np.clip(c[:, 0] * 3 - piece, 0.0006, 0.9994), 1 - row / 1024], 1)

    border = wall.points[-1], wall.normals[-1], u
    parts.append(wall.part("hem", onHem))

    # Velvet up to the elbow, with a lid nobody sees. It starts with the hem's own last points
    wall = Wall()
    u = np.arange(AROUND) / AROUND
    rings = [wall.ring(border[0], border[1], border[2], HEM)]
    rows = HEM + (end - HEM) * np.linspace(0, 1, 29) ** 1.7
    for v in rows[1:]:
        rings.append(wall.ring(outside.at(u, np.full(AROUND, v)), outside.normal(u, np.full(AROUND, v)), u, v))
    for a, b in zip(rings[:-1], rings[1:]):
        wall.join(a, b)
    center = outside.at(u, np.full(AROUND, end)).mean(0)
    lid = wall.ring(center[None], unit(center - outside.at(u, np.full(AROUND, end - 2)).mean(0))[None], np.array([0.5]), end)
    for i in range(AROUND):
        wall.face((rings[-1][0], i, AROUND), (rings[-1][0], i + 1, AROUND), (lid[0], 0, 1))
    parts.append(wall.part("velvet", lambda c: np.stack([np.clip(c[:, 0], 0.001, 0.999), 1 - (VELVET_ROW + 2 + np.clip((c[:, 1] - HEM) / (end - HEM), 0, 1) ** 0.6 * (VELVET_ROWS - 4)) / 1024], 1)))

    # The lining, as far in as light gets, and a lid there
    wall = Wall()
    n = AROUND * 2
    fine = np.arange(n) / n
    rings = [wall.ring(outside.at(fine, np.zeros(n)), unit(outside.at(fine, np.zeros(n)) - outside.at(fine, np.full(n, 0.5))), fine, 0)]
    depth = [0.0, 0.5, 1.7, 3.6, 5.9, 8.4]
    keepInside = makeKeeper(outside)
    for v in depth:
        q = np.full(AROUND, v)
        normal = outside.normal(u, q)
        # Deeper in it follows the folds less and less, or it would go through itself
        loose, count = outside.at(u, q) - normal * thick * 2, int(np.interp(v, [0.5, 6.0], [0, 24]))
        for i in range(count):
            loose = (np.roll(loose, 1, 0) + np.roll(loose, -1, 0) + 2 * loose) / 4
        if v > 0:
            loose = keepInside(loose, np.interp(v, [0.5, 3.0], [thick * 2, 0.6]))
            for i in range(3):
                loose = keepInside((np.roll(loose, 1, 0) + np.roll(loose, -1, 0) + 2 * loose) / 4, np.interp(v, [0.5, 3.0], [thick * 2, 0.6]))
        rings.append(wall.ring(loose, -normal, u, v))
    for a, b in zip(rings[:-1], rings[1:]):
        wall.join(a, b)
    last = outside.at(u, np.full(AROUND, depth[-1]))
    lid = wall.ring(last.mean(0)[None], unit(outside.at(u, np.full(AROUND, 5.0)).mean(0) - last.mean(0))[None], np.array([0.5]), 0)
    for i in range(AROUND):
        wall.face((rings[-1][0], i, AROUND), (rings[-1][0], i + 1, AROUND), (lid[0], 0, 1))
    lining = wall.part("velvet", lambda c: plainAt("lining", len(c)))
    lining.normals = None
    parts.append(lining)

    # A cord of two strands along the edge
    steps = 176
    fine = np.arange(steps) / steps
    edge = outside.at(fine, np.zeros(steps))
    normal = outside.normal(fine, np.zeros(steps))
    out = unit(edge - outside.at(fine, np.full(steps, 0.4)))
    edge = edge - normal * thick + out * 0.05
    for turn in (0, np.pi):
        a = fine * 2 * np.pi * 44 + turn
        line = edge + (np.cos(a) * normal.T + np.sin(a) * out.T).T * 0.062
        points, faces = makeRope(line, 0.082, 4, True)
        cord = Part("hem", points, faces)
        cord.uv = plainAt("gold", sum(len(f) for f in cord.faces))
        parts.append(cord)
    return outside, hem, parts


def fromWorld(p, frame):
    return ((np.asarray(p) - frame[1]) @ frame[0]) / SCALE


def makeCuff(hand, outside):
    """A sleeve of soft wool under the velvet, close around the wrist. Over the back of the hand it's longer, and ends in a round tongue"""
    wrist, back, up, side = armFrame(hand)
    n = 132
    around = np.arange(n) / n * 2 * np.pi
    along = np.concatenate([np.linspace(0.0, 2.85, 13), [3.1, 3.4, 3.8, 4.6, 5.8, 7.4]])
    grid = np.zeros((n, len(along), 3))
    ways = np.cos(around)[:, None] * up + np.sin(around)[:, None] * side
    over = hand.frame[0][:, 2]
    over = unit(over - over @ back * back)
    tongue = np.clip(ways @ over, 0, 1) ** 2.2
    edge = -0.55 - 2.0 * tongue
    wobble = noise(np.stack([np.cos(around) * 2.0, np.sin(around) * 2.0, around * 0 + 3], 1), 1.0)
    for j, t in enumerate(along):
        # Every thread around starts somewhere else, and further up all of them run level
        s = edge * (1 - smooth(0.0, 4.2, t)) + t - 0.55 * smooth(0.0, 4.2, t)
        level = np.minimum(s, 1.8)
        r = np.full(n, 1.0)
        for i in range(70):
            d = hand.field.sample(fromWorld(wrist + level[:, None] * back + ways * r[:, None], hand.frame)) * SCALE
            r += np.where(d < 0, np.maximum(-d, 0.012) * 0.7, 0)
        # Cloth bridges the hollows
        for i in range(30):
            r = np.maximum(r, (np.roll(r, 2) + np.roll(r, -2)) / 2)
        for i in range(3):
            r = (np.roll(r, 1) + np.roll(r, -1) + 2 * r) / 4
        # The edge is turned in and a little thick, and behind it the wool lies in a few low folds
        soft = smooth(0.4, 1.9, t)
        fold = 0.10 * np.sin(t * 3.3 + 2.2 * wobble + 1.5 * np.cos(around - 0.7)) * soft
        lift = 0.17 + 0.07 * np.exp(-((t - 0.16) / 0.16) ** 2) + 0.05 * wobble + fold + 0.10 * soft
        grid[:, j] = wrist + s[:, None] * back + ways * (r + lift)[:, None]
    # Everything a little smoother than measured
    for i in range(4):
        grid = (np.roll(grid, 1, 0) + np.roll(grid, -1, 0) + 2 * grid) / 4
    keepInside = makeKeeper(outside)
    for j, t in enumerate(along):
        if t > 2.2:
            grid[:, j] = keepInside(grid[:, j], 0.30)
    sheet = Sheet(grid)
    girth = np.interp(FRILL / 2, sheet.reach, sheet.girth)
    drawing = drawCuff(girth, FRILL, rows=FRILL_ROWS)

    wall = Wall()
    u = np.arange(n) / n
    rings = []
    for v in list(np.linspace(0, FRILL, 9)):
        rings.append(wall.ring(sheet.at(u, np.full(n, v)), sheet.normal(u, np.full(n, v)), u, v))
    for a, b in zip(rings[:-1], rings[1:]):
        wall.join(a, b)
    frill = wall.part("cuff", lambda c: np.stack([np.clip(c[:, 0], 0.0006, 0.9994), 1 - (FRILL_ROW + np.clip(c[:, 1] / FRILL, 0.005, 0.995) * FRILL_ROWS) / 1024], 1))

    wall = Wall()
    rings = []
    end = sheet.reach[-1] - 0.3
    for v in np.linspace(FRILL, end, 5):
        rings.append(wall.ring(sheet.at(u, np.full(n, v)), sheet.normal(u, np.full(n, v)), u, v))
    thin = 0.13
    for v in [end, FRILL + 0.8, FRILL - 0.3, FRILL * 0.55, FRILL * 0.25, 0.0]:
        q = np.full(n, v)
        rings.append(wall.ring(sheet.at(u, q) - sheet.normal(u, q) * thin, -sheet.normal(u, q), u, v))
    rings.append(wall.ring(sheet.at(u, np.zeros(n)), unit(sheet.at(u, np.zeros(n)) - sheet.at(u, np.full(n, 0.3))), u, 0))
    for a, b in zip(rings[:-1], rings[1:]):
        wall.join(a, b)
    rest = wall.part("cuff", lambda c: plainAt("linen", len(c)))
    return sheet, drawing, [frill, rest]


# --------------------------------------------------------------------------------------- textures and files

def readImage(image):
    out = np.empty(image.size[0] * image.size[1] * 4, dtype=np.float32)
    image.pixels.foreach_get(out)
    return out.reshape(image.size[1], image.size[0], 4)[::-1, :, :3].astype(np.float64)


def writeImage(name, pixels):
    """8 bits, exactly these values. The first row is the top"""
    rows, columns = pixels.shape[:2]
    noiseless = np.clip(pixels, 0, 1)
    image = bpy.data.images.new(name, columns, rows, alpha=False, is_data=True)
    full = np.ones((rows, columns, 4), dtype=np.float32)
    full[..., :3] = noiseless[::-1]
    image.pixels.foreach_set(full.ravel())
    image.filepath_raw = os.path.join(textureFolder, name + ".png")
    image.file_format = "PNG"
    image.save()
    say("wrote", name + ".png", os.path.getsize(image.filepath_raw) // 1024, "KB")


def bakeInto(thing, size, kind, samples=1, dense=None):
    """What thing's texture would show: its shadows, or what lies on the dense one in front of it"""
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = samples
    image = bpy.data.images.new("bake", size, size, float_buffer=True, is_data=True)
    material = bpy.data.materials.new("bake")
    material.use_nodes = True
    node = material.node_tree.nodes.new("ShaderNodeTexImage")
    node.image = image
    material.node_tree.nodes.active = node
    thing.data.materials.clear()
    thing.data.materials.append(material)
    activate(thing)
    options = {}
    if dense is not None:
        dense.select_set(True)
        bpy.context.view_layer.objects.active = thing
        options = dict(use_selected_to_active=True, cage_extrusion=0.12, max_ray_distance=0.4)
    if kind == "NORMAL":
        options["normal_space"] = "OBJECT"
    bpy.ops.object.bake(type=kind, margin=6, use_clear=True, **options)
    out = readImage(image)
    bpy.data.images.remove(image)
    return out


def withoutFlecks(shadow, reach=9):
    """Lighter first and then darker again by as much: what is dark and small is gone, what is large stays"""
    def spread(image, best):
        for step in range(reach):
            wide = np.pad(image, 1, mode="edge")
            image = best.reduce([wide[1:-1, 1:-1], wide[:-2, 1:-1], wide[2:, 1:-1], wide[1:-1, :-2], wide[1:-1, 2:]])
        return image

    shadow = spread(spread(shadow, np.maximum), np.minimum)
    for step in range(10):
        wide = np.pad(shadow, 1, mode="edge")
        shadow = (4 * wide[1:-1, 1:-1] + wide[:-2, 1:-1] + wide[2:, 1:-1] + wide[1:-1, :-2] + wide[1:-1, 2:]) / 8
    return 0.22 + 0.78 * np.clip(shadow, 0, 1)


def partObject(name, parts):
    """Parts as one Blender mesh with their places, to bake on"""
    points, faces, uv, start = [], [], [], 0
    for part in parts:
        points.append(part.points)
        if part.uv is not None:
            at = 0
            for f in part.faces:
                for i in range(1, len(f) - 1):
                    uv += [part.uv[at], part.uv[at + i], part.uv[at + i + 1]]
                at += len(f)
        else:
            uv += [vec(0, 0)] * (3 * len(part.triangles()))
        faces.append(part.triangles() + start)
        start += len(part.points)
    thing = toObject(name, np.concatenate(points), np.concatenate(faces))
    layer = thing.data.uv_layers.new(name="place")
    layer.data.foreach_set("uv", np.asarray(uv, dtype=np.float32).ravel())
    return thing


def writeModel(parts, path):
    lines = ["# The magus's hand, made by assets/hands/magus.py. Centimetres, y-up", "o duneMagus"]
    order = ["skin", "nail", "ring", "stone", "velvet", "hem", "cuff"]
    v, vt, vn = {}, {}, {}
    faces = []
    counts = {}

    def index(table, prefix, value, digits):
        key = " ".join(("%.*f" % (digits, x + 0.0)) for x in value)
        if key not in table:
            table[key] = len(table) + 1
        return table[key]

    for material in order:
        faces.append("g " + material)
        faces.append("usemtl " + material)
        for part in parts:
            if part.material != material:
                continue
            normals = part.getNormals()
            at = 0
            c = part.points
            for f in part.faces:
                uv = part.uv[at:at + len(f)] if part.uv is not None else np.zeros((len(f), 2))
                at += len(f)
                corner = [(index(v, "v", part.points[i] / SCALE, 4), index(vt, "vt", uv[k], 5), index(vn, "vn", normals[i], 3)) for k, i in enumerate(f)]
                for i in range(1, len(f) - 1):
                    three = (corner[0], corner[i], corner[i + 1])
                    if len({t[0] for t in three}) < 3:
                        continue
                    # Where cloth turns sharply its smooth normal can look away from a face. That would be a dark spot
                    k = (f[0], f[i], f[i + 1])
                    flat = unit(np.cross(c[k[1]] - c[k[0]], c[k[2]] - c[k[0]]))
                    three = tuple(t if normals[j] @ flat > 0.05 else (t[0], t[1], index(vn, "vn", unit(normals[j] + flat * (0.2 - normals[j] @ flat)), 3)) for t, j in zip(three, k))
                    faces.append("f " + " ".join("%d/%d/%d" % t for t in three))
                    counts[material] = counts.get(material, 0) + 1
    with open(path, "w") as file:
        file.write("\n".join(lines + ["v " + k for k in v] + ["vt " + k for k in vt] + ["vn " + k for k in vn] + faces) + "\n")
    say("wrote", os.path.basename(path), os.path.getsize(path) // 1024, "KB", counts, "together", sum(counts.values()))


def main():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    os.makedirs(objectFolder, exist_ok=True)
    os.makedirs(textureFolder, exist_ok=True)
    if "--fit" in arguments:
        target = fitTouch(arguments[arguments.index("--fit") + 1])
        say("fitted", {name: np.round(target[name], 3).tolist() for name in target})
        return
    hand = Hand()
    hand.build(VOXEL)
    x = np.linspace(7.4, 9.0, 9)
    y = np.linspace(-6, 5, 1101)
    across = [y[hand.field.sample(np.stack([y * 0 + i, y, y * 0 - 0.35], 1)) < 0] for i in x]
    say("back of the hand", round(max(a[-1] - a[0] for a in across), 2), "cm wide, the Frame 14.2")
    grid = letFall(hand)
    outside, hem, sleeve = makeSleeve(grid)
    sheet, frill, cuff = makeCuff(hand, outside)
    rings = makeRings(hand)
    nails = []
    for name in hand.bones:
        points, faces, uv = makeNail(hand, name)
        corners = nailPlaceInTexture(name, uv)[np.array([i for f in faces for i in f])]
        nails.append(Part("nail", toWorld(points, hand.frame), faces, corners))

    dense, light = makeSkin(hand, 15500)
    for thing in (dense, light):
        thing.data.vertices.foreach_set("co", toWorld(getPoints(thing.data), hand.frame).astype(np.float32).ravel())
        if SIDE < 0:
            thing.data.flip_normals()
        thing.data.update()
    uv = np.empty(len(light.data.loops) * 2, dtype=np.float32)
    light.data.uv_layers[0].data.foreach_get("uv", uv)
    skin = Part("skin", getPoints(light.data), [p.vertices[:] for p in light.data.polygons], uv.reshape(-1, 2).astype(np.float64), getPoints(light.data, True))
    parts = [skin] + nails + rings + sleeve + cuff
    writeModel(parts, os.path.join(objectFolder, "duneMagus.obj"))

    with open(os.path.join(objectFolder, "duneHands.magus.txt"), "w") as file:
        for name in ["thumb"] + FINGERS:
            bone = hand.bones[name][2]
            p, d = toWorld(bone.at(1.0, 0, -0.05), hand.frame), hand.frame[0] @ bone.u
            file.write("magus.%s %.3f %.3f %.3f %.3f %.3f %.3f\n" % ((name,) + tuple(p / SCALE) + tuple(d)))

    # The skin's textures: everything the dense one has and the light one doesn't
    size = 1024
    tone = bpy.data.materials.new("tone")
    tone.use_nodes = True
    tree = tone.node_tree
    tree.nodes.clear()
    source = tree.nodes.new("ShaderNodeAttribute")
    source.attribute_name = "tone"
    shine = tree.nodes.new("ShaderNodeEmission")
    end = tree.nodes.new("ShaderNodeOutputMaterial")
    tree.links.new(source.outputs["Color"], shine.inputs["Color"])
    tree.links.new(shine.outputs[0], end.inputs[0])
    dense.data.materials.append(tone)
    others = partObject("others", nails + rings + cuff + sleeve)
    others.hide_render = True
    normal = bakeInto(light, size, "NORMAL", 1, dense)
    colour = bakeInto(light, size, "EMIT", 1, dense)
    dense.hide_render = True
    others.hide_render = False
    if bpy.context.scene.world is None:
        bpy.context.scene.world = bpy.data.worlds.new("world")
    bpy.context.scene.world.light_settings.distance = 9.0
    shadow = bakeInto(light, size, "AO", 24 if isDraft else 256)[..., 0]
    shadow = np.repeat(shadow[..., None], 3, 2)
    for i, name in enumerate(NAILS):
        cut = slice(0, NAIL_ROWS), slice(i * 200, i * 200 + 200)
        colour[cut], normal[cut], shadow[cut] = paintNail(hand, name)
    writeImage("duneMagusSkin", colour)
    writeImage("duneMagusSkinNormal", normal)
    # Shadows are soft: half the size is enough
    writeImage("duneMagusSkinShade", (shadow[::2, ::2] + shadow[1::2, ::2] + shadow[::2, 1::2] + shadow[1::2, 1::2]) / 4)

    # The cloth's: drawn, not baked, but for the shadows
    bpy.data.objects.remove(others)
    others = partObject("others", nails + rings)
    cloth = partObject("cloth", [p for p in sleeve + cuff])
    shadow = bakeInto(cloth, size, "AO", 24 if isDraft else 256)[..., 0]
    # Where the cloth touches itself single texels go black: they get what's around them, and all of it is soft
    for top, low in ((0, 256), (256, 512), (512, 768), (FRILL_ROW, FRILL_ROW + FRILL_ROWS), (VELVET_ROW, VELVET_ROW + VELVET_ROWS)):
        shadow[top:low] = withoutFlecks(shadow[top:low])
    shadow[FRILL_ROW + FRILL_ROWS:VELVET_ROW] = shadow[FRILL_ROW + FRILL_ROWS - 1]
    shadow[VELVET_ROW + VELVET_ROWS:PLAIN_ROW] = shadow[VELVET_ROW + VELVET_ROWS - 1]
    colour = np.zeros((size, size, 3))
    normal = np.full((size, size, 3), 0.5)
    metal = np.zeros((size, size))
    turned = turnThread(outside, hem, 0.0, HEM) * 0.5 + 0.5
    for i in range(3):
        rows, columns = slice(i * 256, i * 256 + 256), slice(i * 1024, i * 1024 + 1024)
        colour[rows], normal[rows], metal[rows] = hem.colour[:, columns], turned[:, columns], hem.thread[:, columns] * 0.55
    rows = slice(FRILL_ROW, FRILL_ROW + FRILL_ROWS)
    colour[rows], normal[rows] = frill.colour, turnThread(sheet, frill, 0.0, FRILL) * 0.5 + 0.5
    colour[FRILL_ROW + FRILL_ROWS:VELVET_ROW] = (0.250, 0.218, 0.340)
    normal[FRILL_ROW + FRILL_ROWS:VELVET_ROW] = normal[FRILL_ROW + FRILL_ROWS - 1]
    x, y = np.meshgrid(np.arange(1024) / 1024 * 2 * np.pi, np.arange(VELVET_ROWS + 2) / 3.2)
    crushed = fractal(np.stack([np.cos(x) * 7, np.sin(x) * 7, y], 2).reshape(-1, 3), 0.32, 3).reshape(x.shape)
    colour[VELVET_ROW:VELVET_ROW + VELVET_ROWS + 2] = vec(0.172, 0.100, 0.185) * (1 + 0.24 * crushed)[..., None]
    colour[PLAIN_ROW:, :340] = (0.175, 0.152, 0.245)
    colour[PLAIN_ROW:, 340:680] = (0.150, 0.075, 0.110)
    colour[PLAIN_ROW:, 680:] = (0.600, 0.450, 0.235)
    metal[PLAIN_ROW:, 680:] = 0.55
    shadow[PLAIN_ROW:] = 0.85
    shadow[PLAIN_ROW:, 340:680] = 0.45
    writeImage("duneMagusCloth", colour)
    writeImage("duneMagusClothNormal", normal)
    writeImage("duneMagusClothShade", np.stack([shadow, metal, shadow * 0], 2))
    say("done")


if __name__ == "__main__" and not os.environ.get("MAGUS_PARTS"):
    main()
