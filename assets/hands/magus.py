# The magus: the kind old hand that holds the Frame on the left of the Journey page. It's his left hand.
#
#   blender -b -P assets/hands/magus.py                     the whole thing, about five minutes
#   blender -b -P assets/hands/magus.py -- --draft          a coarse one, to look at a pose
#   blender -b -P assets/hands/magus.py -- --fit frame.obj  where the fingertips have to be to press on that Frame (see TOUCH)
#
# Out come resources/objects/Site/duneMagus.obj, duneHands.magus.txt next to it, and
# resources/textures/Site/duneMagus*.png. Nothing is loaded: every form is made here.
#
# How he holds it: as you hold your own glasses up to look through them. The index comes from above and the thumb lies underneath,
# both right at the hinge. The other fingers are raised and touch nothing, so nothing is in front of the Frame.
#
# How it works: a skeleton with real bone lengths is posed so that the pads of thumb and index are where they have to be.
# Flesh is added up around it as a distance field, which gives one closed skin. Creases are pushed into a dense version of
# that skin, and baked into a normal map for the light one. The sleeve is a wide bell of cloth, longer than the arm in it,
# that falls until it hangs in folds.
#
# What keeps it kind: full, soft fingers that stay together, each raised a little more than the one before and bent a little
# differently, round tips, hardly a tendon or a vein. His age is only in the skin: ovals of creases over the joints, fine lines, a few spots.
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
# --draft is coarse. MAGUS_CLOTH=file.npy keeps the fallen cloth for the next time.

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

SIDE = -1       # his left hand: he stands where you stand, and holds the Frame up as you would hold up your own glasses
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
# from here. The others have nothing to do: each is raised more than the one before, and no two are bent alike
START = {"index": [58, -2, 14, -10], "middle": [40, -3, 30, 12], "ring": [24, 2, 29, 12], "little": [9, 6.5, 25, 10]}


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


# Where the pads of thumb and index are, in the world and in life size, and which way they face: the index comes from above and
# presses on the top edge at the hinge, a little behind the front. The thumb lies under the hinge and presses up. Nothing is in
# front of the Frame. These were fitted to the real one, which isn't in this repo:
#   blender -b -P assets/hands/magus.py -- --fit frame.obj        prints what to write here
TOUCH = {
    "index": (vec(-6.56, 1.59, -1.66), vec(0.15, -0.97, 0.1)),
    "thumb": (vec(-6.92, 0.70, -1.50), vec(0.0, 0.97, -0.2)),
}

# The spot on the end phalanx that touches: how far along it, and how far from the bone to the palm
SPOT = {"index": (0.62, 0.80), "thumb": (0.64, 0.95)}


# The hand's own turn, lift and roll in the world, and where its wrist is; then what the thumb would like
PLACE = [[10, 28, 8], [-20, 0, -0.5]]
THUMB = [14, 40, 100, 4, -4]

# How far each may go from what it would like
LOOSE = [[10, 10, 10], [12, 12, 12], [7, 3, 6, 5], [12, 16, 14, 12, 10]]

# Which way the forearm points. It comes from the left, a little from below, and a little from your side
ARM = vec(0.95, 0.22, -0.28)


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
            out.append((frame[0] @ -end.w - unit(TOUCH[name][1])) * 3.0)
        # What joints do without effort. The end of a finger that presses may bend back a little
        over = [x[6] - 68, 5 - x[6], x[7] - 8, -x[7] - 8, x[8] - 55, 4 - x[8], x[9] - 30, -16 - x[9], x[13] - 40, -x[13] - 5, x[14] - 45, -x[14] - 8]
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

        # The forearm, in the hand's space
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
        f.tube(first, [(0.0, 1.02, 0.84, 1.06), (0.32, 0.98, 0.76, 1.06), (0.66, 0.92, 0.66, 0.88), (1.0, 0.94, 0.69, 0.76)], 0.45, (0.6, 0.55))
        f.tube(last, [(0.0, 0.93, 0.69, 0.76), (0.26, 0.98, 0.62, 0.91), (0.52, 0.96, 0.54, 0.99), (0.72, 0.86, 0.46, 0.84)], 0.28, (0.6, 0.27 * last.length))
        f.ball(meta.at(0.98, 0, 0.20), (meta.u, meta.v, meta.w), (1.2, 0.85, 0.72), 0.7)
        f.ball(first.at(1.0, 0, 0.14), (first.u, first.v, first.w), (0.85, 0.92, 0.70), 0.5)
        f.ball(meta.at(0.02, 0.05, 0.25), (meta.u, meta.v, meta.w), (0.9, 0.8, 0.62), 0.8)

        # Thenar: the short muscles of the thumb, a drop from the wrist to its first joint
        palm = unit(vec(0.55, 0.05, -1.0))
        middle = meta.at(0.45) + palm * 0.75 + vec(0.2, -0.75, 0)
        w = unit(-palm - np.dot(-palm, meta.u) * meta.u)
        f.ball(middle, (meta.u, np.cross(w, meta.u), w), (2.8, 1.55, 1.40), 0.9)

        # Where those muscles begin, at the heel of the hand. Without them there's a step between wrist and thumb
        ahead = unit(vec(0.82, 0.26, -0.52))
        side = unit(np.cross(palm, ahead))
        f.ball(vec(0.9, 1.35, -1.25), (ahead, side, np.cross(ahead, side)), (2.3, 1.1, 1.05), 1.2)

        # The fold of skin that spans from the thumb to the index, and under it the first dorsal interosseous. This is the side of
        # the hand you see, and where nothing fills it there's a deep furrow beside the index's bone
        hand = self.meta["index"]
        for t, r in ((0.30, 0.95), (0.50, 0.92), (0.68, 0.80), (0.84, 0.62), (0.98, 0.45), (1.08, 0.36)):
            p, q = meta.at(t, -0.3, -0.3), hand.at(0.3 + t * 0.56, 0.35, -0.40)
            mid = (p + q) / 2 - unit(meta.u + hand.u) * np.linalg.norm(p - q) * 0.16
            f.rope(curveThrough([p, mid, q], 7), r, 0.6)
        p = (meta.at(0.42) + hand.at(0.45)) / 2
        f.ball(p + vec(0, 0, 0.1), (unit(meta.u + hand.u), vec(0, 1, 0), vec(0, 0, 1)), (2.3, 1.1, 0.80), 0.9)
        f.ball(hand.at(0.60, 0.80, -0.25), (hand.u, hand.v, hand.w), (2.8, 0.95, 0.90), 1.0)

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
    """Targets for which the fingertips press on that Frame: a coarse hand is tried, and they move until each skin gives way by a good millimetre"""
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
        if all(-0.155 < gap[name] < -0.085 for name in TOUCH):
            break
        for name in TOUCH:
            target[name] = target[name] - unit(TOUCH[name][1]) * np.clip(-0.12 - gap[name], -0.45, 0.45)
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


# How much there is of what age does to skin, 1 is a lot
AGE = {"fingers": 0.6, "net": 0.45, "folds": 0.35, "grain": 0.6, "wrist": 0.5, "knuckles": 0.55, "thumb": 0.9}


def ageSkin(hand, p, n):
    """How deep every point of the dense skin lies under or over the smooth one, and its colour"""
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
            bent = np.clip(np.degrees(np.arccos(np.clip(a.u @ b.u, -1, 1))) / 70.0, 0, 1)

            # Over the joint the skin lies in folds: ovals around its middle, one in the other, like the rings of water.
            # Nothing tells an old and friendly hand sooner. Further out on the finger they're only a few lines across
            long_, deep, gap = {0: (0.74, 0.088, 0.150), 1: (0.40, 0.050, 0.115), 2: (0.70, 0.026, 0.19), 3: (0.60, 0.060, 0.155)}[kind]
            deep *= {2: AGE["knuckles"], 3: AGE["thumb"]}.get(kind, 1.0)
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

            # The creases a finger closes along. They run out softly on its side, which is what you see of it
            inside = smooth(0.0, 0.9, -z / np.maximum(r, 0.05)) * alone
            for at, much in {0: ((-0.09, 1.0), (0.11, 0.5)), 1: ((0.0, 0.8),), 2: (), 3: ((-0.08, 0.5), (0.13, 0.3))}[kind]:
                c = (x - at + 0.05 * warp[near] - 0.10 * (y / 0.8) ** 2 * np.sign(at + 0.01)) / 0.05
                down[near] -= 0.052 * much * np.exp(-c * c) * inside
                down[near] += 0.020 * much * np.exp(-((np.abs(c) - 2.8) / 1.7) ** 2) * inside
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
            down -= AGE["fingers"] * 0.013 * line ** 7 * alone * (1 if i < 2 else 0.4)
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
    down -= AGE["net"] * (0.014 * a ** 8 + 0.009 * b ** 7) * (0.2 + 0.8 * back) * smooth(-2.5, 1.5, p[:, 0])

    # And where the thumb pulls at it, long soft folds from the root of the thumb over the back
    long_ = np.stack([p[:, 0] * 0.55 + p[:, 1] * 0.30, p[:, 1] * 1.5 - p[:, 0] * 0.35, p[:, 2] * 0.5], 1)
    down -= AGE["folds"] * 0.018 * (1 - np.abs(noise(long_ + warp[:, None] * 0.15, 1.5, 15.0))) ** 4 * back * smooth(8.6, 6.5, p[:, 0])

    # Everywhere, the grain
    down += AGE["grain"] * (0.0035 * noise(p, 16.0) + 0.0025 * noise(p, 27.0, 4.0))

    # The wrist: three lines on the inside, and a few loose folds on the outside
    x, y, z = hand.arm.local(p)
    x = x - hand.arm.length
    inside = smooth(-0.1, 0.5, -z / 1.8)
    for at in (0.15, 0.6, -0.5):
        c = (x - at + 0.12 * warp + 0.04 * y) / 0.06
        down -= 0.06 * np.exp(-c * c) * inside
    window = np.exp(-((x - 0.7) / 0.9) ** 4) * smooth(0.0, 0.7, z)
    down -= AGE["wrist"] * 0.014 * groove(x / 0.42 + 0.8 * warp + 0.10 * y * y * 0.4, 3.0) * window

    # Flesh between the knuckles, and a little off their tops: a soft row, no bones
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
    tint((0.740, 0.415, 0.335), 0.40 * smooth(-0.1, 0.65, -blotch + 0.25 * warp))
    tint((0.740, 0.430, 0.350), smooth(0.0, 0.8, -n[:, 2]) * 0.55)
    tint((0.735, 0.325, 0.265), red * 0.36)
    tint((0.590, 0.440, 0.430), np.exp(-(nearLine(p, hand.veins, 0.5) / 0.20) ** 2) * 0.40)
    # The sun's spots: a few, soft, none of them round, most of them small. Only where the sun gets: on the back of the hand
    # and of the thumb, never on the palm, a pad or a fingertip. The page's light is warm and takes half of their colour away
    pick = np.random.default_rng(5)
    isSunny = (n[:, 2] > 0.35) & (p[:, 0] > -1.0) & (p[:, 0] < 11.0)
    for i, bone in enumerate(hand.bones["thumb"]):
        x, y, z = bone.local(p)
        isThumb = (np.hypot(y, z) < 1.5) & (x > (0.25 if i == 0 else 0.0) * bone.length)
        isSunny = np.where(isThumb, (n @ bone.w > 0.25) & (i < 2), isSunny)
    ragged = fractal(p, 5.0, 3, 21.0)
    for i in pick.choice(np.nonzero(isSunny)[0], 42, replace=False):
        size = 0.09 + 0.24 * pick.random() ** 2.0
        d = np.linalg.norm(p - p[i], axis=1)
        tint((0.490, 0.275, 0.175), smooth(size * 1.7, size * 0.2, d * (1 + 0.45 * ragged)) * pick.uniform(0.40, 0.80))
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

    light = toObject("light", points + normals * (down * 0.8)[:, None], quads)
    lighten(light, count)
    unwrapSkin(hand, light)
    return dense, light


def unwrapSkin(hand, light):
    """Every finger is cut into the half you see and the half you don't, and so is the hand. Then no cut runs through the picture"""
    mesh = light.data
    centers = np.array([p.center[:] for p in mesh.polygons])
    turned = np.array([p.normal[:] for p in mesh.polygons])
    # The page looks along the world's z. In the hand's space that is the thumb's side and a little of the back
    seen = hand.frame[0].T @ vec(0, 0, 1)
    out = unit(vec(0, 0, 1) - seen[2] * seen)
    ahead = np.cross(seen, out)
    # The hand has more sides than a finger: the one you see, the one behind it, the back, the palm, and the webs that face forward
    sides = np.stack([turned @ seen * 2.4, turned @ -seen * 1.5, turned @ out, turned @ -out, turned @ ahead], 1)
    label = np.array([0, 1, 12, 13, 14])[sides.argmax(1)]
    best = np.full(len(centers), 1.35)
    # Where a finger is cut off the hand: under a ring, behind its neighbour, or along the thumb's crease
    roots = {"index": RINGS["stone"][1], "middle": 0.15, "ring": RINGS["band"][1], "little": 0.4, "thumb": 0.05}
    for i, (name, bones) in enumerate(hand.bones.items()):
        for j, bone in enumerate(bones):
            if name == "thumb" and j == 0:
                continue
            x, y, z = bone.local(centers)
            isFirst = j == (1 if name == "thumb" else 0)
            t = np.clip(x / bone.length, roots[name] if isFirst else -0.1, 1.2)
            d = np.sqrt((x - t * bone.length) ** 2 + y * y + z * z)
            mine = (d < best) & (x / bone.length > (roots[name] if isFirst else -0.2))
            best = np.where(mine, d, best)
            label = np.where(mine, 2 + i * 2 + ((centers - bone.start) @ (seen - seen @ bone.u * bone.u) < 0.0), label)

    # The cut end of the arm is never seen
    isEnd = (np.minimum(centers - hand.field.low, hand.field.low + hand.field.size * hand.field.voxel - centers) < hand.field.voxel * 2.5).any(1)
    label[isEnd] = 15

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
    # What you see gets most of the texture, what you hardly see less, and the end of the arm next to nothing. Each piece shrinks as a whole
    uv = np.empty(len(mesh.loops) * 2, dtype=np.float32)
    mesh.uv_layers[0].data.foreach_get("uv", uv)
    size = np.where(label == 15, 0.1, np.where((label == 0) | (label == 12) | ((label % 2 == 0) & (label < 12)), 1.0, 0.72))
    uv = uv.reshape(-1, 3, 2) * size[:, None, None]
    mesh.uv_layers[0].data.foreach_set("uv", uv.astype(np.float32).ravel())
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.select_all(action="SELECT")
    bpy.ops.uv.pack_islands(margin=0.010, rotate=True)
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


# Which finger each ring is on, how far along its first bone, and how far it has turned to the thumb's side, in degrees
RINGS = {"stone": ("index", 0.46, 34), "band": ("ring", 0.52, 0)}


def makeRings(hand):
    parts = []

    def add(material, thing):
        parts.append(Part(material, toWorld(thing[0], hand.frame), thing[1]))

    # On the index, where you see it: an old silver band that grows into two crescent moons. They hold a pale, round-backed stone
    # between their horns, and nothing else does: no claws. It's heavy, so it has slipped a little to the side
    name, t, turned = RINGS["stone"]
    fit = fitRing(hand, name, t)
    bone, around, a, b, middle = fit
    turned = np.radians(turned)

    def spot(angle, lift=0.0, along=0.0):
        """A place on the band, and which way is out there"""
        high = unit(bone.v * np.sin(angle) / a + bone.w * np.cos(angle) / b)
        return bone.at(t, np.sin(angle) * a, middle + np.cos(angle) * b) + high * lift + bone.u * along, high

    top = lambda s: np.maximum(np.cos(s - turned), 0) ** 3
    add("ring", makeBand(fit, t, [(-0.17, -0.03), (-0.20, 0.045), (-0.15, 0.085), (-0.08, 0.070), (0, 0.095), (0.08, 0.070), (0.15, 0.085), (0.20, 0.045), (0.17, -0.03)],
                         width=lambda s: 1 + 0.75 * top(s), height=lambda s: 1 + 0.3 * top(s)))
    center, high = spot(turned)
    aside = np.cross(high, bone.u)
    add("ring", makeDome(center, bone.u, aside, high, ellipse(0.50, 0.44, 28), [(0.80, -0.12), (0.98, 0.04), (1.05, 0.10), (1.03, 0.17), (0.97, 0.205), (0.90, 0.19), (0.86, 0.12)]))
    add("stone", makeDome(center, bone.u, aside, high, ellipse(0.445, 0.385, 24), [(0.96, 0.06), (1.0, 0.165), (0.95, 0.24), (0.82, 0.315), (0.60, 0.375), (0.32, 0.41)]))
    for way in (-1, 1):
        # A moon is a bent wire, thick in the middle, that lies against the setting and sinks with the band
        bow = np.linspace(-1.25, 1.25, 15)
        far = np.cos(bow) * 0.545
        line = center + (np.sin(bow) * 0.60)[:, None] * bone.u + (way * far)[:, None] * aside + (0.075 - 0.30 * far ** 2)[:, None] * high
        add("ring", makeRope(line, 0.018 + 0.088 * np.cos(bow / 1.25 * np.pi / 2) ** 1.3, 8))
        for along in (-0.23, 0.0, 0.23):
            # Three grains of silver beyond it
            place, out = spot(turned + way * 1.02, 0.095, along * 0.55)
            add("ring", makeDome(place, bone.u, np.cross(out, bone.u), out, ellipse(0.062, 0.062, 8), [(1.0, -0.03), (0.92, 0.03), (0.55, 0.06)]))

    # On the ring finger, as a wedding ring: three wires plaited into a band
    name, t, turned = RINGS["band"]
    fit = fitRing(hand, name, t, 72)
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
LONG = 82       # and along it, from the opening to the elbow
OPENING = -0.6  # where the opening is on the forearm, seen from the wrist
SLEEVE = 52.0
HEM = 5.2       # the broad border
BELL = (6.1, 3.4)       # how wide the sleeve is cut at the hem, and at the elbow. Wider, and it lies on the sand
CUT = 5.2       # how far its opening is cut back on the side you see, and longer on the other. So you look into it
RISE = 0.0024   # the forearm rises a little inside the sleeve, or the cloth at the elbow would lie on the sand too
GATHERS = (1.7, 5.5)    # how deep the velvet is gathered on the arm, and how far apart. They turn into its folds
WAVES = (1.1, 0.7, 9.0)     # the folds the hem stands in: how deep, how far its edge goes with them, and how far up they reach


def armFrame(hand):
    """Around the forearm in the world: along it to the elbow, up, and to the side"""
    back = -hand.armWorld
    up = unit(vec(0, 1, 0) - back[1] * back)
    return hand.frame[1], back, up, np.cross(back, up)


def letFall(hand):
    """The sleeve: a bell of heavy cloth, longer than the arm in it, that falls until it hangs. What is too long turns into folds.
    It is a net of points with threads between them. In many short steps the points fall, and every thread pulls its two ends back"""
    saved = os.environ.get("MAGUS_CLOTH")
    if saved and os.path.exists(saved):
        return np.load(saved)
    wrist, back, up, side = armFrame(hand)
    a, t = np.meshgrid(np.linspace(0, 2 * np.pi, ROUND, endpoint=False), np.linspace(0, SLEEVE, LONG), indexing="ij")
    # Widest at the hem and narrower towards the elbow, so that its lower line is level although the arm goes down
    radius = BELL[1] + (BELL[0] - BELL[1]) * (1 - smooth(0.0, 17.0, t))
    under = 0.5 - 0.5 * np.cos(a)
    # The hem stands in a few soft waves. There are none where it lies on the arm, and none right below it: there it hangs round
    swing, lean, reach = WAVES
    uneven = noise(np.stack([np.cos(a) * 1.1, np.sin(a) * 1.1, a * 0 + 14.0], 2).reshape(-1, 3), 1.0, 51.0).reshape(a.shape)
    phase = 6.0 * np.minimum(a, 2 * np.pi - a) + 1.6 * np.pi * uneven + np.where(np.sin(a) > 0, 2.0, 0.0) * under
    fade = np.exp(-(t / reach) ** 2) * smooth(0.06, 0.45, under) * (1 - smooth(0.75, 1.0, under))
    wave = swing * fade * np.cos(phase)
    # The opening is cut at a slant. On top it begins behind the wrist, where the hand doesn't bend up yet
    start = OPENING - CUT * np.sin(a) + 0.3 * np.cos(a) + 0.8 * np.cos(a) ** 2
    s = start + t * (1 - start / SLEEVE) + lean * fade * np.sin(phase)
    # The gathers run down like the folds of a curtain. No two are alike. There are hardly any on top of the arm and in the hem,
    # and the velvet next to it few: what is too long there hangs down as a bag
    place = np.stack([np.cos(a) * 1.3, np.sin(a) * 1.3, s * 0.16], 2).reshape(-1, 3)
    deep = GATHERS[0] * (1 + 0.8 * noise(place, 1.1, 31.0).reshape(a.shape)) * (1 - 0.85 * (1 - under) ** 2)
    deep = deep * (0.1 + 0.9 * smooth(HEM * 0.5, 24.0, t)) * smooth(0, 3.0, SLEEVE - t)
    deep = deep * (1 - 0.75 * smooth(0.5, 1.0, under) * (1 - smooth(12.0, 26.0, t)))
    gathered = radius + deep * np.sin(2 * np.pi * (s / GATHERS[1] + 0.9 * np.cos(a) + 0.9 * noise(place, 1.0, 9.0).reshape(a.shape))) + wave
    top = 3.75 + 0.4 * smooth(0.0, 32.0, t) + RISE * np.maximum(s, 0) ** 2
    x = wrist + s[..., None] * back + (top - radius + np.cos(a) * gathered)[..., None] * up + (np.sin(a) * gathered)[..., None] * side
    x = x.reshape(-1, 3)
    sewn = x.copy()

    # Threads around it, along it and across, and weak ones past the next point, which make it stiff. In each set no two share a point
    at = np.arange(ROUND * LONG).reshape(ROUND, LONG)
    ring = np.hypot(2 * np.pi / ROUND * radius, (np.roll(wave, -1, 0) - np.roll(wave, 1, 0)) / 2)
    row = (SLEEVE - start) / (LONG - 1) * (1 + (np.pi * deep / GATHERS[1]) ** 2)
    gives = np.where(t < HEM * 1.1, 20.0, 25.0)
    threads = []

    def weave(i, j, di, dj, length, give):
        i, j = [k.ravel() for k in np.meshgrid(i, j, indexing="ij")]
        one, two = at[i, j], at[(i + di) % ROUND, j + dj]
        length = np.linalg.norm(sewn[one] - sewn[two], axis=1) if length is None else length[i, j]
        threads.append((one, two, length, np.broadcast_to(give, a.shape)[i, j]))

    i, j = np.arange(ROUND), np.arange(LONG)
    for odd in (0, 1):
        weave(i[odd::2], j, 1, 0, ring, 0.0)
        weave(i, j[odd:-1:2], 0, 1, row, 0.0)
        for way in (1, -1):
            weave(i, j[odd:-1:2], way, 1, np.hypot(ring, row), 1.5)
        weave(i[i // 2 % 2 == odd], j, 2, 0, ring * 2, gives * 1.5)
        weave(i, j[:-2][j[:-2] // 2 % 2 == odd], 0, 2, row * 2, gives)
    # The border is wool on wool, felted and stiff: it keeps the shape it was sewn in. From there to the velvet it gets softer bit by
    # bit, over 12 cm. If it did so at once, the velvet would crumple there
    along = t[0]
    softer = 12 * np.clip((t - reach) / 12, 0, 1)
    for step in range(3):
        weave(i[i // 4 % 3 == step], j[along < reach * 1.3 + 12], 4, 0, None, 0.1 + 12 * np.clip((t - reach * 1.3) / 12, 0, 1))
    for step in (0, 1):
        weave(i[i // 8 % 2 == step], j[along < reach + 12], 8, 0, None, 0.3 + softer)
        weave(i[i // 16 % 2 == step], j[along < reach], 16, 0, None, 0.3)
        weave(i, j[:-4][(j[:-4] // 4 % 2 == step) & (along[:-4] < reach + 12)], 0, 4, None, 0.5 + softer)

    # The last rows are held, and the top of the opening is caught on the cuff with a tailor's stitch
    free = np.ones(len(x))
    free[at[:, -2:]] = 0
    free[at[np.arange(-4, 5), 1]] = 0

    wide = hand.frame[0] @ hand.arm.v
    wide = unit(wide - wide @ back * back)
    high = np.cross(back, wide)

    def layOnArm(x, before):
        """Nothing goes into the forearm, the shirt's cuff or the root of the hand, and what lies on them hardly slides"""
        d = x - wrist
        s = d @ back
        d = d - (RISE * np.maximum(s, 0) ** 2)[:, None] * up
        y, z = d @ wide, d @ high
        w = np.interp(s, [-7.5, -3, 0, 4, 12], [2.8, 4.1, 4.35, 4.5, 4.0])
        h = np.interp(s, [-7.5, -3, 0, 4, 12], [1.8, 2.7, 3.15, 3.4, 3.1])
        deep = np.hypot(y / w, z / h)
        hit = np.nonzero((deep < 1) & (s > -7.5) & (free > 0))[0]
        out = (1 / np.maximum(deep[hit], 0.05) - 1)[:, None]
        x[hit] += y[hit, None] * out * wide + z[hit, None] * out * high
        x[hit] += (before[hit] - x[hit]) * 0.97

    def keepApart(x, thick=0.55):
        """Where the cloth meets itself it doesn't go through. Points are sorted into boxes, and looked for in those next to them"""
        box = np.floor((x - x.min(0)) / thick).astype(np.int64) + 1
        size = box.max(0) + 2
        key = (box[:, 0] * size[1] + box[:, 1]) * size[2] + box[:, 2]
        order = np.argsort(key, kind="stable")
        for shift in range(14):
            dx, dy, dz = (shift + 13) // 9 - 1, (shift + 13) // 3 % 3 - 1, (shift + 13) % 3 - 1
            wanted = key + (dx * size[1] + dy) * size[2] + dz
            first, last = [np.searchsorted(key[order], wanted, end) for end in ("left", "right")]
            count = last - first
            one = np.repeat(np.arange(len(x)), count)
            two = order[np.repeat(first - np.cumsum(count) + count, count) + np.arange(len(one))]
            i, j = np.abs(one // LONG - two // LONG), np.abs(one % LONG - two % LONG)
            isNew = ((np.minimum(i, ROUND - i) > 2) | (j > 2)) & ((shift > 0) | (one < two))
            one, two = one[isNew], two[isNew]
            d = x[two] - x[one]
            far = np.maximum(np.linalg.norm(d, axis=1), 1e-3)
            d *= (np.maximum(thick - far, 0) / far * 0.5)[:, None]
            np.add.at(x, one, -d * free[one, None])
            np.add.at(x, two, d * free[two, None])

    beat, steps = 1 / 480, 900
    speed = np.zeros_like(x)
    for step in range(steps):
        before = x.copy()
        # A fifth less than a stone falls: the air carries a little of it
        speed[:, 1] -= 784 * beat
        x += speed * beat * free[:, None]
        for one, two, length, give in threads:
            d = x[two] - x[one]
            far = np.sqrt((d * d).sum(1))
            d *= ((far - length) / (np.maximum(far, 1e-6) * (free[one] + free[two] + give + 1e-9)))[:, None]
            x[one] += d * free[one, None]
            x[two] -= d * free[two, None]
        layOnArm(x, before)
        if step % 3 == 0:
            keepApart(x)
        speed = (x - before) / beat * np.exp(-3 * beat * (1 + 6 * step / steps))
        fast = np.linalg.norm(speed, axis=1)
        speed *= np.minimum(1, 120 / np.maximum(fast, 1e-6))[:, None]
        if step % 300 == 299:
            say("falling", step + 1, "fastest %.0f, lowest %.1f" % (fast.max(), x[:, 1].min()))
    grid = x.reshape(ROUND, LONG, 3)
    for i in range(4):
        grid[:, 1:-1] = grid[:, 1:-1] * 0.5 + (np.roll(grid, 1, 0) + np.roll(grid, -1, 0))[:, 1:-1] * 0.125 + (grid[:, 2:] + grid[:, :-2]) * 0.125
        grid[:, 0] = grid[:, 0] * 0.6 + 0.2 * (np.roll(grid, 1, 0) + np.roll(grid, -1, 0))[:, 0]
    low = grid.reshape(-1, 3) / SCALE
    say("cloth has fallen", np.round(low.min(0), 1).tolist(), np.round(low.max(0), 1).tolist(), "lowest to the hem's end %.2f, to x -40 %.2f. The sand is at -10" % (low[low[:, 0] > -26, 1].min(), low[low[:, 0] > -40, 1].min()))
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


STRIP = 1008    # the hem lies in the texture as three strips, each so many texels long, and goes on for 8 more at both ends. The page mixes those in

# Old thread: gold that has gone dull, silver that has gone warm
GOLD = (0.690, 0.520, 0.270)
OLDGOLD = (0.540, 0.395, 0.205)
SILVER = (0.640, 0.640, 0.640)
MIDNIGHT = (0.082, 0.086, 0.185)


def drawHem(length, columns=3 * STRIP, rows=256):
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
            y += pick.uniform(0.66, 0.92) * (HEM - 3.0) / 3.4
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
PLAIN_ROW = 1002            # three plain patches: linen, lining, gold thread. From row to row the lining gets darker, as it does from the opening inwards
PLAIN = {"linen": 170, "lining": 510, "gold": 850}
FRILL = 5.4
DARK = 6.5      # how far in the sleeve is dark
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
                # In front of the opening there is no cloth to stay under
                if tree.find(p[i])[1] % len(heights) == 0:
                    continue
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
    rows = np.linspace(0, HEM, 10)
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
        return np.stack([((c[:, 0] * 3 - piece) * STRIP + 8) / 1024, 1 - row / 1024], 1)

    border = wall.points[-1], wall.normals[-1], u
    parts.append(wall.part("hem", onHem))

    # Velvet up to the elbow, with a lid nobody sees. It starts with the hem's own last points
    wall = Wall()
    u = np.arange(AROUND) / AROUND
    rings = [wall.ring(border[0], border[1], border[2], HEM)]
    # Its folds run around the arm. So there are few points around it and many rows, most of them where you look
    few = np.arange(AROUND // 2) / (AROUND // 2)
    rows = HEM + (end - HEM) * np.linspace(0, 1, 58) ** 1.25
    for v in rows[1:]:
        w = u if v == rows[1] else few
        rings.append(wall.ring(outside.at(w, np.full(len(w), v)), outside.normal(w, np.full(len(w), v)), w, v))
    for a, b in zip(rings[:-1], rings[1:]):
        wall.join(a, b)
    center = outside.at(few, np.full(len(few), end)).mean(0)
    lid = wall.ring(center[None], unit(center - outside.at(few, np.full(len(few), end - 2)).mean(0))[None], np.array([0.5]), end)
    for i in range(len(few)):
        wall.face((rings[-1][0], i, len(few)), (rings[-1][0], i + 1, len(few)), (lid[0], 0, 1))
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
    lid = wall.ring(last.mean(0)[None], unit(outside.at(u, np.full(AROUND, 5.0)).mean(0) - last.mean(0))[None], np.array([0.5]), depth[-1])
    for i in range(AROUND):
        wall.face((rings[-1][0], i, AROUND), (rings[-1][0], i + 1, AROUND), (lid[0], 0, 1))
    lining = wall.part("velvet", lambda c: np.stack([np.full(len(c), PLAIN["lining"] / 1024), 1 - (PLAIN_ROW + 2 + 18 * np.clip(c[:, 1] / DARK, 0, 1)) / 1024], 1))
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
    # Under the velvet the wool is pressed in. It begins softly, or you'd see a dent next to the hem
    keepInside = makeKeeper(outside)
    pressed = np.zeros((n, len(along)))
    for j, t in enumerate(along):
        if t > 0.9:
            pressed[:, j] = np.linalg.norm(grid[:, j] - keepInside(grid[:, j].copy(), 0.30), axis=1)
    for i in range(8):
        wide = np.pad(pressed, ((1, 1), (0, 0)), mode="wrap")
        if i < 3:
            pressed = np.maximum(pressed, np.maximum(wide[:-2], wide[2:]) * 0.9)
        else:
            pressed = (wide[:-2] + wide[2:] + 2 * pressed) / 4
            pressed[:, 1:-1] = pressed[:, 1:-1] / 2 + (pressed[:, 2:] + pressed[:, :-2]) / 4
    grid -= pressed[..., None] * ways[:, None]
    for i in range(3):
        # But never into the skin
        high = hand.field.sample(fromWorld(grid.reshape(-1, 3), hand.frame)).reshape(pressed.shape) * SCALE
        grid += (np.maximum(0.07 - high, 0) * (along < FRILL + 1))[..., None] * ways[:, None]
    sheet = Sheet(grid)
    girth = np.interp(FRILL / 2, sheet.reach, sheet.girth)
    drawing = drawCuff(girth, FRILL, rows=FRILL_ROWS)

    wall = Wall()
    u = np.arange(n) / n
    rings = []
    for v in FRILL * np.linspace(0, 1, 10) ** 1.2:
        rings.append(wall.ring(sheet.at(u, np.full(n, v)), sheet.normal(u, np.full(n, v)), u, v))
    for a, b in zip(rings[:-1], rings[1:]):
        wall.join(a, b)
    frill = wall.part("cuff", lambda c: np.stack([np.clip(c[:, 0], 0.0006, 0.9994), 1 - (FRILL_ROW + np.clip(c[:, 1] / FRILL, 0.005, 0.995) * FRILL_ROWS) / 1024], 1))

    wall = Wall()
    rings = []
    end = sheet.reach[-1] - 0.3
    for v in np.linspace(FRILL, end, 5):
        rings.append(wall.ring(sheet.at(u, np.full(n, v)), sheet.normal(u, np.full(n, v)), u, v))
    for a, b in zip(rings[:-1], rings[1:]):
        wall.join(a, b)
    # It has an inner side too, as far as you can look under its edge
    thin = 0.13
    rings = []
    for v in (1.3, 0.8, 0.4, 0.0):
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


def fillGaps(image, isPiece):
    """Between the pieces of skin lies nothing. From far away the page draws smaller copies of a texture, and they would mix
    that into the seams as fine dark lines. So it gets the colours from around it, the wider the gap the softer"""
    if isPiece.all():
        return image
    weight = isPiece[..., None].astype(np.float64)
    four = lambda a: a[::2, ::2] + a[1::2, ::2] + a[::2, 1::2] + a[1::2, 1::2]
    count = four(weight)
    small = fillGaps(four(image * weight) / np.maximum(count, 1), count[..., 0] > 0)
    wide = np.pad(small.repeat(2, 0).repeat(2, 1), ((1, 1), (1, 1), (0, 0)), mode="edge")
    soft = (4 * wide[1:-1, 1:-1] + wide[:-2, 1:-1] + wide[2:, 1:-1] + wide[1:-1, :-2] + wide[1:-1, 2:]) / 8
    return np.where(isPiece[..., None], image, soft)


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
    isPiece = colour.max(2) > 0.02
    colour, shadow = fillGaps(colour, isPiece), fillGaps(shadow, isPiece)
    normal = unit(fillGaps(normal * 2 - 1, isPiece)) * 0.5 + 0.5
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
        rows, columns = slice(i * 256, i * 256 + 256), np.arange(i * STRIP - 8, i * STRIP + 1016) % (3 * STRIP)
        colour[rows], normal[rows], metal[rows] = hem.colour[:, columns], turned[:, columns], hem.thread[:, columns] * 0.55
    rows = slice(FRILL_ROW, FRILL_ROW + FRILL_ROWS)
    colour[rows], normal[rows] = frill.colour, turnThread(sheet, frill, 0.0, FRILL) * 0.5 + 0.5
    colour[FRILL_ROW + FRILL_ROWS:VELVET_ROW] = (0.250, 0.218, 0.340)
    normal[FRILL_ROW + FRILL_ROWS:VELVET_ROW] = normal[FRILL_ROW + FRILL_ROWS - 1]
    x, y = np.meshgrid(np.arange(1024) / 1024 * 2 * np.pi, np.arange(VELVET_ROWS + 2) / 3.2)
    crushed = fractal(np.stack([np.cos(x) * 7, np.sin(x) * 7, y], 2).reshape(-1, 3), 0.32, 3).reshape(x.shape)
    colour[VELVET_ROW:VELVET_ROW + VELVET_ROWS + 2] = vec(0.172, 0.100, 0.185) * (1 + 0.24 * crushed)[..., None]
    colour[PLAIN_ROW:, :340] = (0.175, 0.152, 0.245)
    deep = np.clip((np.arange(size - PLAIN_ROW) - 1.5) / 18, 0, 1)[:, None, None]
    colour[PLAIN_ROW:, 340:680] = vec(0.250, 0.120, 0.160) * (1 - deep) ** 1.5 + vec(0.030, 0.014, 0.024)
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
