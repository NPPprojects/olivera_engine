# Where the two hands are in the Journey room of the picture, for everything that has to know it without seeing them: the
# shadows they throw, the lightning at the smith's bare wires, the plain hands that are there until the drawn ones are
# loaded, and what a thrown ball bounces off. Their poses come from magus.py and smith.py, how thick everything is comes from
# their models, and room.py says where they are in the room. So after every change of a hand, once its model is made:
#   python3 assets/hands/follow.py            prints all the numbers, and says which ones aren't in the files yet
#   python3 assets/hands/follow.py --write    puts them there, and joins both hands' points in duneHands.txt, which the page reads
# After --write the engine has to be built, because that changes the shader and two C++ files: picture.frag, PictureRooms.cpp
# and PicturePainter.cpp. The numbers stand between two lines "follow.py: ..." and "follow.py: end". It needs numpy, and no Blender.
# room.py asks here for the magus's bones, to draw his creases.
#
# This repo is public and the real Frame isn't. So whatever is here about glasses has the sizes of the plain stand-in in
# DuneStandIn.cpp, never the real ones. Those only come from the page, with what room.py drew for it (see uLens in the shader).
import ast, importlib, math, os, re, sys
from types import SimpleNamespace
from unittest import mock
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, '..', '..'))
MODELS = os.path.join(ROOT, 'resources/objects/Site')
SHADER, ROOMS, PAINTER = 'resources/shaders/VertFragFiles/picture.frag', 'src/Site/PictureRooms.cpp', 'src/Site/PicturePainter.cpp'
FINGERS = ['thumb', 'index', 'middle', 'ring', 'little']
CLOTH = ('velvet', 'hem', 'cuff')
THUMB = 1.12                # how thick it is, where the other fingers have SIZE in magus.py
WALL = 2.0                  # the side walls of the room
PLAIN = 1.78                # how far from the far wall the plain hands and their Frame are
FRAME = (0.63, 0.26, 0.60)  # half the size of a box around that Frame
# The stand-in, from getDistance in DuneStandIn.cpp, in the models' centimetres from the Frame's middle: the middle of its right
# lens and half the size of that, how high the bridge is, how far out it goes, and where a temple hangs on with half its height there
LENS, LENS_SIZE, BRIDGE, WIDE, HINGE = (3.42, -0.12), (2.38, 2.06), 0.92, 7.1, (1.12, 0.56)
SLEEVE = 17                 # this far from the wrist, in the models' centimetres, the sleeves are out of the picture


def say(*words):
    print('[follow]', *words, flush=True)


def unit(v):
    return v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-9)


# ---- The stand-in

def temple(back):
    """The middle of its right temple, this far behind the front"""
    bow = max(back - 9.3, 0)
    return 6.88 - 0.035 * max(back - 2, 0) - 0.02 * bow ** 2, HINGE[0] - 0.105 * bow ** 2, -back


def standIn(room):
    """Where its parts would be in the room, in the place of the drawn Frame: the middle of a lens and half the size of that, the middle of
    the bridge, and two places on a temple, just behind the hinge and far back"""
    front = lambda x, y: room.toRoom((x, y, -0.22 - 0.011 * x * x))
    return front(*LENS), np.array(LENS_SIZE) * room.SCALE, front(0, BRIDGE), room.toRoom(temple(0.6)), room.toRoom(temple(10))


# ---- The poses

def load(name):
    """What a script knows, without what it does: only what it defines, and no hand gets made"""
    for needed in ('bpy', 'openvdb', 'mathutils', 'mathutils.kdtree', 'mathutils.bvhtree'):
        try:
            importlib.import_module(needed)
        except ImportError:
            sys.modules[needed] = mock.MagicMock()      # only making a hand needs them
    path = os.path.join(HERE, name + '.py')
    with open(path) as file:
        tree = ast.parse(file.read(), path)
    tree.body = [x for x in tree.body if isinstance(x, (ast.Import, ast.ImportFrom, ast.FunctionDef, ast.ClassDef, ast.Assign))]
    known = {'__file__': path, '__name__': name}
    exec(compile(tree, path, 'exec'), known)
    return known


class Pose:
    """In the models' centimetres: the wrist, which way the arm goes from there, and where every finger's bones start and end"""

    def __init__(self, wrist, arm, fingers):
        self.wrist, self.arm, self.fingers = np.array(wrist, float), unit(np.array(arm, float)), {k: np.array(v, float) for k, v in fingers.items()}


def magus():
    """His pose, then his hand's own space (which way its x, y and z point, and where its wrist is), and his bones in that space:
    where each starts and ends, which way its back looks, and how thick the finger is"""
    script = load('magus')
    script['say'] = lambda *words: None
    hand, scale = script['Hand'](), script['SCALE']
    space = hand.frame[0], hand.frame[1] / scale
    bones = {name: (np.array([b.start for b in hand.bones[name]] + [hand.bones[name][-1].at(1)]), np.array([b.w for b in hand.bones[name]]), script['SIZE'].get(name, THUMB)) for name in FINGERS}
    return Pose(space[1], -hand.armWorld, {name: b[0] @ space[0].T + space[1] for name, b in bones.items()}), space, bones


def smith():
    script = load('smith')
    return Pose(script['W'] / script['S'], script['ARMDIR'], {name: np.array([s[0] for s in script['SEG'][name]] + [script['SEG'][name][-1][1]]) / script['S'] for name in FINGERS})


# ---- The models

class Model:
    def __init__(self, name):
        points, self.faces, now = [], {}, None
        with open(os.path.join(MODELS, name + '.obj')) as file:
            for line in file:
                if line.startswith('v '):
                    points.append([float(x) for x in line.split()[1:4]])
                elif line.startswith('usemtl'):
                    now = self.faces.setdefault(line.split()[1], [])
                elif line.startswith('f '):
                    now.append([int(x.split('/')[0]) - 1 for x in line.split()[1:4]])
        self.points, self.faces = np.array(points), {k: np.array(f) for k, f in self.faces.items() if f}

    def spread(self, groups, count):
        """Points evenly over the surface of these groups"""
        t = self.points[np.concatenate([self.faces[g] for g in groups if g in self.faces])]
        area = np.linalg.norm(np.cross(t[:, 1] - t[:, 0], t[:, 2] - t[:, 0]), axis=1)
        pick = np.random.default_rng(1)
        t = t[pick.choice(len(t), count, p=area / area.sum())]
        a, b = pick.random((2, count, 1))
        a, b = np.where(a + b > 1, 1 - a, a), np.where(a + b > 1, 1 - b, b)
        return t[:, 0] + (t[:, 1] - t[:, 0]) * a + (t[:, 2] - t[:, 0]) * b

    def pieces(self, group):
        """The points of every separate piece of a group"""
        root = {}

        def find(a):
            while root.setdefault(a, a) != a:
                root[a] = root[root[a]]
                a = root[a]
            return a
        for a, b, c in self.faces.get(group, np.zeros((0, 3), int)).tolist():
            root[find(a)] = find(b)
            root[find(b)] = find(c)
        out = {}
        for a in list(root):
            out.setdefault(find(a), []).append(a)
        return [self.points[p] for p in out.values()]


def marks(name):
    """The named points beside a model, a line for each: where, and which way. Its script writes them into a file of its own"""
    for file in ('duneHands.%s.txt' % name, 'duneHands.txt'):
        if os.path.exists(os.path.join(MODELS, file)):
            with open(os.path.join(MODELS, file)) as lines:
                return [line.strip() for line in lines if line.startswith(name + '.')]
    return []


def readMarks(name):
    return {line.split()[0]: np.array([float(x) for x in line.split()[1:]]) for line in marks(name)}


def away(p, a, b):
    """How far along from a to b, and how far from that line"""
    t = np.clip((p - a) @ (b - a) / ((b - a) @ (b - a)), 0, 1)
    return t, np.linalg.norm(p - a - t[:, None] * (b - a), axis=1)


# A hand's bones by number: three of every finger in the order of FINGERS, then these
PALM, ARM = (0, 15, 16, 17, 18), 19


class Hand:
    """A pose and its model, in the models' centimetres: points on it, and which bone each belongs to"""

    def __init__(self, name, pose):
        self.name, self.pose, self.model = name, pose, Model('dune' + name.capitalize())
        cloth = [g for g in self.model.faces if g in CLOTH]
        self.skin = self.model.spread([g for g in self.model.faces if g not in CLOTH], 60000)
        self.bones = [(pose.fingers[f][i], pose.fingers[f][i + 1]) for f in FINGERS for i in range(3)] + [(pose.wrist, pose.fingers[f][0]) for f in FINGERS[1:]] + [(pose.wrist, pose.wrist + pose.arm * 60)]
        measured = [away(self.skin, a, b) for a, b in self.bones]
        self.nearest = np.argmin([m[1] for m in measured], 0)
        self.t, self.far = (np.choose(self.nearest, [m[k] for m in measured]) for k in (0, 1))
        # A sleeve, or what the smith has instead of one, and how far from the wrist it starts
        self.bare = self.arm = self.on(ARM)
        self.start = 5
        self.sleeve = self.arm[(self.arm - pose.wrist) @ pose.arm > self.start]
        if cloth:
            self.sleeve = self.model.spread(cloth, 30000)
            self.arm, self.start = np.concatenate([self.arm, self.sleeve]), np.percentile((self.sleeve - pose.wrist) @ pose.arm, 1)
        # A joint that is far from any skin belongs to another pose
        lost = [f for f in FINGERS for p in pose.fingers[f][:3] if np.linalg.norm(self.skin - p, axis=1).min() > 2.2]
        if lost:
            sys.exit("[follow] The model of the %s isn't in the pose of his script (%s). Make it first." % (name, ', '.join(sorted(set(lost)))))

    def on(self, *bones):
        """Points on these bones, without what hangs around them"""
        chosen = np.isin(self.nearest, bones)
        return self.skin[chosen & (self.far < 1.6 * np.median(self.far[chosen]))]

    def thick(self, bone):
        """How thick it is where it starts, and where it ends"""
        chosen = self.nearest == bone
        return [np.median(self.far[chosen & side]) for side in (self.t < 0.35, self.t > 0.65)]


# ---- Cones of about their shape

class Cone:
    """Both ends and how thick it is there, in the room's metres, like sdCone in picture.frag: round beyond its ends"""

    def __init__(self, a, b, ra, rb):
        self.a, self.b, self.ra, self.rb = np.array(a, float), np.array(b, float), float(ra), float(rb)

    def spread(self):
        """Points on it, as far as the wall"""
        t, turn = (x.ravel() for x in np.meshgrid(np.linspace(0, 1, 60), np.linspace(0, 2 * math.pi, 16)))
        side = unit(np.cross(self.b - self.a, (0.1, 0.2, 1.0)))
        up = unit(np.cross(side, self.b - self.a))
        r = (self.ra + (self.rb - self.ra) * t)[:, None]
        p = self.a + (self.b - self.a) * t[:, None] + (side * np.cos(turn)[:, None] + up * np.sin(turn)[:, None]) * r
        p = np.concatenate([p] + [e + s * k for e, k in ((self.a, self.ra), (self.b, self.rb)) for s in (np.eye(3), -np.eye(3))])
        return p[abs(p[:, 0]) < WALL + 0.02]


def fit(points, a, b, eye, isOpen=(False, False)):
    """The cone from a to b whose outline, seen from your place, is the one of these points. At an open end it just stops there, at a
    round one it reaches as far as they do"""
    u = unit(b - a)
    side = unit(np.cross(u, (a + b) / 2 - eye))
    deep = np.cross(side, u)
    s, x, z = (points - a) @ u, (points - a) @ side, (points - a) @ deep
    low, high = 0 if isOpen[0] else np.percentile(s, 0.5), np.linalg.norm(b - a) if isOpen[1] else np.percentile(s, 99.5)
    edges, rows = np.linspace(low, high, 9), []
    for start, end in zip(edges, edges[1:]):
        here = (s >= start) & (s < end)
        if here.sum() > 12:
            left, right = np.percentile(x[here], (1.5, 98.5))
            rows.append(((start + end) / 2, (left + right) / 2, (right - left) / 2, (z[here].min() + z[here].max()) / 2))
    # A round end says nothing about how thick it is
    rows = np.array(rows)[0 if isOpen[0] else 1:None if isOpen[1] else -1]
    centre, half, depth = (np.poly1d(np.polyfit(rows[:, 0], rows[:, k], 1)) for k in (1, 2, 3))
    thick = lambda s: max(half(s), 0.35 * rows[:, 2].mean())
    start, end = low if isOpen[0] else low + thick(low), high if isOpen[1] else high - thick(high)
    start, end = (start, end) if end > start + 0.01 else ((start + end) / 2 - 0.005, (start + end) / 2 + 0.005)
    at = lambda s: a + u * s + side * centre(s) + deep * depth(s)
    return Cone(at(start), at(end), thick(start), thick(end))


def cones(hand, room):
    """Seven: the arm, the palm, two for the index, and one each for the thumb, the middle finger, and the last two together"""
    place, eye = room.toRoom, np.array(room.EYE)
    ends = {name: place(p) for name, p in hand.pose.fingers.items()}
    ends['last'] = (ends['ring'] + ends['little']) / 2
    wrist, far = place(hand.pose.wrist), place(hand.pose.wrist + hand.pose.arm * 60)
    on = lambda *bones: place(hand.on(*bones))
    # The arm only as far as the wall
    return [fit(place(hand.arm), wrist, wrist + (far - wrist) * (WALL + 0.1 - abs(wrist[0])) / (abs(far[0]) - abs(wrist[0])), eye, (True, True)),
            fit(on(*PALM), wrist, np.mean([ends[f][0] for f in FINGERS[1:]], 0), eye),
            fit(on(3), ends['index'][0], ends['index'][1], eye, (True, True)),
            fit(on(4, 5), ends['index'][1], ends['index'][3], eye, (True, False)),
            fit(on(1, 2), ends['thumb'][1], ends['thumb'][3], eye, (True, False)),
            fit(on(6, 7, 8), ends['middle'][0], ends['middle'][3], eye, (True, False)),
            fit(on(*range(9, 15)), ends['last'][0], ends['last'][3], eye, (True, False))]


def boxes(cone):
    """The same as boxes, which is all that the engine bounces things off: one for every piece that is about as long as thick"""
    a, d = cone.a, cone.b - cone.a
    share = min((WALL + 0.02 - abs(a[0])) / max(abs(cone.b[0]) - abs(a[0]), 1e-6), 1) if abs(cone.b[0]) > WALL else 1
    # Boxes don't turn, so what lies askew needs more of them
    thick = cone.ra + (cone.rb - cone.ra) * share / 2
    count = max(round(np.linalg.norm(d * share) / thick / (1.5 if abs(unit(d)).max() > 0.9 else 0.9)), 1)
    out = []
    for i in range(count):
        t = (i + 0.5) / count * share
        out.append((a + d * t, abs(d) * share / count / 2 + 0.71 * (cone.ra + (cone.rb - cone.ra) * t) * np.sqrt(1 - unit(d) ** 2)))
    return out


def around(parts):
    """The middle and half the size of a box around them"""
    low, high = np.min([p.min(0) for p in parts], 0), np.max([p.max(0) for p in parts], 0)
    return (low + high) / 2, (high - low) / 2


# ---- The lightning

def onPlane(p, z, room):
    """Where you see it on a plane that is this far from the far wall"""
    eye = np.array(room.EYE)
    return eye[:2] + (p[..., :2] - eye[:2]) * ((eye[2] - z) / (eye[2] - p[..., 2]))[..., None]


class Seen:
    """How close to you the nearest surface is, in every direction"""
    CELL = 0.016                # on the far wall, in metres

    def __init__(self, points, room):
        self.room, flat = room, onPlane(points, 0, room)
        self.low = flat.min(0) - self.CELL
        cell = ((flat - self.low) / self.CELL).astype(int)
        self.near = np.full(cell.max(0) + 2, -9.0)
        np.maximum.at(self.near, tuple(cell.T), points[:, 2])

    def free(self, p):
        """Is there nothing in front of it?"""
        cell = ((onPlane(p, 0, self.room) - self.low) / self.CELL).astype(int)
        cell = np.clip(cell, 0, np.array(self.near.shape) - 1)
        return p[:, 2] > self.near[tuple(cell.T)] - 0.03


def four(root, tips):
    """Four of them, as far apart as they are"""
    turn = np.angle((tips - root) @ (1, 1j) / ((tips.mean(0) - root) @ (1, 1j)))
    return tips[np.argsort(turn)[np.round(np.linspace(0, len(tips) - 1, 4)).astype(int)]]


def goals(root, tips, places):
    """Two places to jump to: not far from the tips, further out than they are, and not both the same way"""
    far, way, out = np.linalg.norm(places[:, None] - tips, axis=2).min(1), unit(places - root), unit(tips.mean(0) - root)
    score = abs(far - 0.10) + 0.05 * (1 - way @ out) + 9 * (np.linalg.norm(places - root, axis=1) < 0.07)
    one = score.argmin()
    return places[[one, (score + 0.12 * np.clip(way @ way[one], 0, 1) ** 2).argmin()]]


def lightning(hand, room):
    """Every place where it crackles: how far that is from the wall, and there where the strands leave the cable, the tips of four of
    them, and two places an arc can jump to: metal, or another strand. From that strand itself it goes into the air, see lightning() in
    the shader. The last one is no wire, there it arcs over the circuits, where most of them is seen"""
    model, out = hand.model, []
    seen = Seen(room.toRoom(model.spread(model.faces, 900000)), room)

    def visible(groups):
        p = room.toRoom(model.spread(groups, 60000))
        return p[seen.free(p) & (onPlane(p, 0, room)[:, 0] < 0.86 * room.W)]
    strands, ends = [p for p in model.pieces('copper') if len(p) < 40], []
    for name, mark in hand.marks.items():
        if '.spark' in name:
            mine = [s for s in strands if np.linalg.norm(s - mark[:3], axis=1).min() < 1.2]
            root = np.mean([s[((s - mark[:3]) @ mark[3:]).argmin()] for s in mine], 0)
            ends.append(room.toRoom(np.array([root] + [s[np.linalg.norm(s - root, axis=1).argmax()] for s in mine])))
            hidden = (~seen.free(ends[-1])).sum()
            if hidden:
                say('%s: something is in front of %d of its %d strands' % (name, hidden, len(mine)))
    places = np.concatenate([visible(('plate', 'edge', 'bolt'))] + [e[1:] for e in ends])
    for end in ends:
        flat, z = onPlane(end, end[0, 2], room), end[0, 2]
        tips = four(flat[0], flat[1:])
        out.append((z, [flat[0], *tips, *goals(flat[0], tips, onPlane(places, z, room))]))

    circuits = visible(('board',))
    wall = onPlane(circuits, 0, room)
    filled = [len(np.unique((wall[np.linalg.norm(wall - p, axis=1) < 0.22] / 0.02).astype(int), axis=0)) for p in wall[::80]]
    here = np.linalg.norm(wall - wall[::80][int(np.argmax(filled))], axis=1) < 0.22
    z = np.median(circuits[here, 2])
    flat = onPlane(circuits[here], z, room)
    # From their upper end on the Frame's side
    root = flat[(flat @ (-0.7, 1.0)).argmax()]
    far = np.linalg.norm(flat - root, axis=1)
    tips = four(root, flat[np.argsort(abs(far - 0.07))[:max(len(flat) // 12, 4)]])
    out.append((z, [root, *tips, *goals(root, tips, flat)]))
    return out


# ---- The plain hand, seen twice in a mirror

def plainHand(hands, room):
    """The lines for mapJourney: one hand of about the shape of both, where you see them but closer to you. And a box around it"""
    eye = np.array(room.EYE)
    share = (eye[2] - PLAIN) / (eye[2] - room.PLACE[2])
    size = room.SCALE * share
    # Everything is measured from the middle between its lenses
    middle = eye + (np.array(room.PLACE) - eye) * share + (0, LENS[1] * size, 0)
    both = lambda what: np.mean([what(h) for h in hands], 0)
    mirror = lambda hand: np.array((-1 if hand.name == 'magus' else 1, 1, 1))

    def closer(p):
        """How much closer a place in the room comes. What would be behind a side wall comes in front of it, and you still see it there"""
        return np.minimum(share, (WALL - 0.08) / np.maximum(abs(p[..., :1]), 1e-6))
    to = lambda p, hand: (eye + (room.toRoom(p) - eye) * closer(room.toRoom(p)) - middle) * mirror(hand)

    fingers = {f: both(lambda h: to(h.pose.fingers[f], h)) for f in FINGERS}
    thick = {f: [both(lambda h: np.array(h.thick(k * 3 + i))) * size for i in range(3)] for k, f in enumerate(FINGERS)}
    wrist, arm = both(lambda h: to(h.pose.wrist, h)), both(lambda h: to(h.pose.wrist + h.pose.arm * 6, h))
    thickWrist = both(lambda h: np.median([d for d, out in zip(away(h.bare, h.pose.wrist, h.pose.wrist + h.pose.arm * 2.5)[1], (h.bare - h.pose.wrist) @ h.pose.arm) if out < 2.5])) * size
    knuckles = np.array([fingers[f][0] for f in FINGERS[1:]])
    parts = [[], []]                                    # the arm with the palm, and the fingers

    def cone(part, a, b, ra, rb):
        parts[part].append(Cone(a, b, ra, rb).spread())
        return 'sdCone(q, %s, %s, %.3f, %.3f)' % (vec(a), vec(b), ra, rb)

    # The palm: from the wrist to the knuckles, from the index to the little finger, and as thick as they are
    u = unit(knuckles.mean(0) - wrist)
    v = unit((knuckles[0] - knuckles[3]) - u * ((knuckles[0] - knuckles[3]) @ u))
    turn, r, long = np.array([u, v, np.cross(u, v)]), np.mean([thick[f][0][0] for f in FINGERS[1:]]), (knuckles.mean(0) - wrist) @ u
    palm, half = wrist + u * long * 0.56, np.array((long * 0.46, (knuckles[0] - knuckles[3]) @ v / 2 + r * 0.9, r * 1.2))
    parts[0].append(palm + np.array([(a, b, c) for a in (-1, 1) for b in (-1, 1) for c in (-1, 1)]) * half @ turn)
    first = ['vec3 pq = (q - %s)*mat3(%s);' % (vec(palm), ', '.join('%.3f' % (x + 0.0) for x in turn.ravel())),
             'b = sdRBox(pq, %s, %.3f);' % (vec(half), 0.8 * half.min()),
             'b = smin(b, %s, 0.08);' % cone(0, wrist + u * long * 0.35, wrist, r * 1.5, thickWrist),
             'b = smin(b, %s, 0.04);' % cone(0, wrist, arm, thickWrist, thickWrist * 1.1)]

    # Their sleeves don't start in the same place, and aren't equally wide. There isn't much more to see of them. Each is cut off at its hem
    # by a plane through your eye, so that you see only its edge, and the arm ends there too
    def hem(h):
        """That plane: which way it looks, and how far it is from the middle"""
        flat = onPlane(room.toRoom(h.sleeve[(h.sleeve - h.pose.wrist) @ h.pose.arm < h.start + 4]), 0, room) * mirror(h)[:2]
        edges, rows = np.linspace(*np.percentile(flat[:, 1], (12, 88)), 9), []
        for low, high in zip(edges, edges[1:]):
            here = flat[(flat[:, 1] >= low) & (flat[:, 1] < high), 0]
            rows += [((low + high) / 2, np.percentile(here, 1))] if len(here) > 50 else []
        line = np.poly1d(np.polyfit(*np.transpose(rows), 1))
        normal = unit(np.cross(*[np.array((line(y), y, 0)) - eye for y in (edges[0], edges[-1])]))
        normal *= np.sign(normal[0])
        return normal, (eye - middle) @ normal
    sleeves = []
    for h in hands:
        ends = room.toRoom(h.pose.wrist + h.pose.arm * np.array([[h.start], [SLEEVE]]))
        c = fit(room.toRoom(h.sleeve), *ends, eye, (True, True))
        near = [float(closer(e)[0]) for e in (c.a, c.b)]
        sleeves.append([(eye + (e - eye) * n - middle) * mirror(h) for e, n in zip((c.a, c.b), near)] + [c.ra * near[0], c.rb * near[1], *hem(h)])
        parts[0].append(Cone(*sleeves[-1][:4]).spread())
    a, b, ra, rb, way, far = ('his ? %s : %s' % tuple(('%.3f' % s[k] if np.ndim(s[k]) == 0 else vec(s[k])) for s in sleeves) for k in range(6))
    first += ['bool his = p.x < 0.0; float inside = dot(q, %s) - (%s), sl = max(sdCone(q, %s, %s, %s, %s), -inside); b = max(b, inside - 0.02);' % (way, far, a, b, ra, rb),
              'sl += 0.006*sin(q.z*18.0 + q.y*13.0)*smoothstep(0.02, 0.25, inside); add(r, sl*0.8, side + 2.0);']

    last = []
    for f in FINGERS:
        p, t = fingers[f], thick[f]
        tip = t[2][1] * 0.85
        end = p[3] - unit(p[3] - p[2]) * tip
        if f == 'thumb':
            last.append('g = smin(%s, %s, 0.020); b = smin(b, g, 0.040);' % (cone(1, p[0], p[1], t[0][0] * 0.8, t[1][0]), cone(1, p[1], end, t[1][0], tip)))
        else:
            last.append('g = smin(smin(%s, %s, 0.012), %s, 0.010); b = smin(b, g, 0.014);' % (cone(1, p[0], p[1], *t[0]), cone(1, p[1], p[2], *t[1]), cone(1, p[2], end, t[2][0], tip)))

    # From further away a ball around each half is enough
    lines = ['float b = 1e3, g, m;']
    for part, inside in zip(parts, (first, last)):
        centre = around(part)[0]
        reach = max(np.linalg.norm(p - centre, axis=1).max() for p in part)
        lines += ['m = length(q - %s) - %.2f; if (m > 0.12) b = min(b, m); else {' % (vec(centre), reach)] + ['  ' + x for x in inside] + ['}']
    centre, half = around(parts[0] + parts[1])
    return middle, size, lines + ['add(r, b*0.93, side); return r;'], (centre + middle, half + 0.02)


# ---- Into the files

def vec(v, kind='vec'):
    return '%s%d(%s)' % (kind, len(v), ', '.join('%.3f' % (round(float(x), 3) + 0.0) for x in v))


def row(things, each=7):
    """Rows of an array"""
    things = [vec(t).replace(' ', '') for t in things]
    return ['  ' + ', '.join(things[i:i + each]) + (',' if i + each < len(things) else ');') for i in range(0, len(things), each)]


def numbers(room):
    """What has to stand where: a file, the name of a place in it, and the lines"""
    his, its = Hand('magus', magus()[0]), Hand('smith', smith())
    hands = his, its
    for hand in hands:
        hand.marks, hand.cones = readMarks(hand.name), cones(hand, room)
    middle, size, plain, (at, half) = plainHand(hands, room)
    ends = lightning(its, room)

    # Boxes around the plain Frame, the plain hands, the sticks, and around each of the others with its half of the Frame
    frame = np.array([(x, room.PLACE[1] + y, z) for x in (0, WIDE * room.SCALE) for y in (-0.26, 0.26) for z in (1.04, room.PLACE[2] + 0.03)])
    mirror = np.array((-1, 1, 1))
    rest = [around([c.spread() for c in h.cones] + [frame * (mirror if h is his else 1)]) for h in hands]
    where = [np.array((0, middle[1], PLAIN - 0.38)), at * mirror, at, np.array((0, 0.06, 2.12)), *[b[0] for b in rest]]
    halves = [np.array(FRAME), half, half, np.array((0.20, 0.07, 0.14)), *[b[1] for b in rest]]

    # Which way both arms and their fingers go, more or less
    to = lambda a, b, h: unit(room.toRoom(b) - room.toRoom(a)) * (1 if h is his else -1, 1, -1)
    ways = np.array([to(h.pose.wrist, h.pose.wrist - h.pose.arm, h) * 1.5 for h in hands] + [to(*h.pose.fingers[f][i:i + 2], h) for h in hands for f in FINGERS for i in range(3)])
    along = np.linalg.eigh(ways.T @ ways)[1][:, -1]
    along *= np.sign(along[0])
    over = unit(np.array((0, 1.0, 0.38)) - along * (along @ (0, 1.0, 0.38)))

    wide = [onPlane(np.array([(*(e[0] + d), z) for d in ((-0.5, -0.75), (0.5, 0.42))]), 0, room) for z, e in ends]
    sparks = np.array([np.min([w[0] for w in wide], 0) - 0.02, np.max([w[1] for w in wide], 0) + 0.02]) - np.array(room.EYE)[:2]
    shadows = ['d = min(d, sdCone(p, %s, %s, %.3f, %.3f));' % (vec(c.a), vec(c.b), c.ra, c.rb) for c in his.cones + its.cones]
    metres = lambda v: vec(v, 'glm::vec').replace(',', 'f,').replace(')', 'f)')
    bounce = lambda hand: ['addBox(_room, %s, %s);' % tuple(metres(v) for v in box) for c in hand.cones for box in boxes(c)]

    # The stand-in: the plain Frame in the shader, the shadow of a temple, and what a ball bounces off. A lens is two boxes, one over the other
    lens, big, bridge, hinge, end = standIn(room)
    pair = lambda place, size: 'addPair(_room, %s, %.3ff, %s);' % (metres((0, *place[1:])), place[0], metres(size))
    glasses = ['//The Frame, as big as the stand-in. Its lenses are glass, so nothing flies through them',
               *[pair(lens, (big[0] * x, big[1] * y, 0.02)) for x, y in ((0.98, 0.62), (0.62, 0.98))],
               'addBox(_room, %s, %s);' % (metres(bridge), metres((0.10, 0.03, 0.02))),
               pair((hinge + end) / 2, (0.022, 0.045, (hinge - end)[2] / 2)), '']
    return [(SHADER, 'the plain Frame', ['const vec3 LENS  = %s, HINGE = %s;' % (vec((LENS[0] * size, middle[1], PLAIN)), vec((WIDE * size - 0.048, (HINGE[0] - LENS[1]) * size, HINGE[1] * size))),
                                         'const vec2 ROUND = %s;' % vec((LENS_SIZE[0] * size, LENS_SIZE[0] / LENS_SIZE[1]))]),
            (SHADER, 'shadows of the hands', ['d = min(d, sdCaps(q, %s, %s, 0.030));' % (vec(hinge), vec(end)), 'if (p.x < 0.0){'] + ['  ' + s for s in shadows[:7]] + ['} else {'] + ['  ' + s for s in shadows[7:]] + ['}']),
            (SHADER, 'the plain hand', plain),
            (SHADER, 'where the boxes are', [x.strip() for x in row(where)]),
            (SHADER, 'half of their sizes', [x.strip() for x in row(halves)]),
            (SHADER, 'which way the arms go', ['vec3 along = vec3(%.3f*side, %.3f, %.3f), over = vec3(%.3f*side, %.3f, %.3f);' % (*along, *over)]),
            (SHADER, 'bare ends', ['const vec2 WIRES[ENDS*7] = vec2[ENDS*7]('] + row([p for z, e in ends for p in e])
             + ['const float FROM_WALL[ENDS] = float[ENDS](%s);' % ', '.join('%.2f' % z for z, e in ends),
                'const vec4 SPARKS = %s;' % vec(np.concatenate(sparks) / room.W)]),
            (ROOMS, 'the Frame and the hands', glasses + ['//The magus: his arm, the palm, the fingers'] + bounce(his) + ['//The smith, in the same order'] + bounce(its)),
            (PAINTER, 'bare ends', ['const glm::dvec3 PLACES[WIRES] = { %s };' % ', '.join('glm::dvec3(%.3f, %.3f, %.2f)' % (*e[0], z) for z, e in ends)])]


def put(path, old, new):
    """Writes it if that is asked for. True if it's in the file now"""
    if new == old:
        return True
    if '--write' not in sys.argv:
        say("THIS ISN'T IN THE FILE YET")
        return False
    with open(path, 'w') as target:
        target.write(new)
    say('written')
    return True


def main():
    room, missing = SimpleNamespace(**load('room')), []
    for file, name, lines in numbers(room):
        path = os.path.join(ROOT, file)
        with open(path) as source:
            text = source.read()
        print('\n==== %s, %s' % (file, name))
        print('\n'.join(lines))
        place = re.search(r'^([ \t]*)// ?follow\.py: %s[^\n]*\n(.*?)^[ \t]*// ?follow\.py: end' % re.escape(name), text, re.M | re.S)
        if not place:
            say('THERE IS NO PLACE FOR THIS IN THE FILE')
        elif put(path, text, text[:place.start(2)] + ''.join((place.group(1) + line).rstrip() + '\n' for line in lines) + text[place.end(2):]):
            continue
        missing.append('%s in %s' % (name, os.path.basename(file)))

    # Each hand's script only writes its own points, and the page reads all of them in one file
    path, text, points = os.path.join(MODELS, 'duneHands.txt'), '', ''.join(line + '\n' for name in ('magus', 'smith') for line in marks(name))
    if os.path.exists(path):
        with open(path) as source:
            text = source.read()
    print('\n==== duneHands.txt, the points of both hands')
    print(points, end='')
    if not put(path, text, points):
        missing.append('duneHands.txt')
    print()
    if missing:
        sys.exit('[follow] NOT IN THE FILES: %s%s' % ('; '.join(missing), '' if '--write' in sys.argv else '. --write puts them there, and then the engine has to be built'))
    say('everything is in the files')


if __name__ == '__main__':
    main()
