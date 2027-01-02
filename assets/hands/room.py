# The two hands and the Frame, seen from where you stand in the Journey room of the picture, as flat layers that
# picture.frag engraves. Run with
#   blender -b -P assets/hands/room.py -- --out <folder> [--frame frame.obj] [--only-frame] [--draft]
# Out come two files that the picture loads once it is up:
#   roomHands.js   the hands, without the Frame
#   roomFrame.js   the part of the same layers around the Frame, with it. The Frame's model stays out of this repo: it is
#                  given with --frame, and without it a plain stand-in is used
# --only-frame leaves roomHands.js as it is, for another Frame between the same hands. Needs ffmpeg and cwebp.
# After another pose or another place in the room, follow.py brings the shader and the engine after them.
#
# The layers, all with y down:
#   lines  how covered a pixel is (alpha), and a drawing: lighter than the middle is a light line, darker a dark one
#   form   the normal's x and y, and how much of the flame gets there
#   depth  z in the room, coarse, then the same as a zigzag that says it 12 times as finely, and how bright the material is
#   kind   how much it shines, which way the lines go, and the colour of its light: 0 cold, 1 warm
import base64, json, math, os, resource, shutil, subprocess, sys, tempfile, time
import bpy
import numpy as np

sys.dont_write_bytecode = True
sys.path.append(os.path.dirname(os.path.abspath(__file__)))
import follow

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
ARGS = sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else []
DRAFT = '--draft' in ARGS


def option(name, otherwise=None):
    return os.path.expanduser(ARGS[ARGS.index(name) + 1]) if name in ARGS else otherwise


# ---- The room, with the numbers of picture.frag. Metres, y from the floor, z from the far wall

EYE = (0.0, 1.28, 5.0)
W, D = 3.60, 5.00
SCALE, PLACE = 0.093, (0.0, 1.03, 1.50)   # a centimetre of the models, and where the Frame's middle is. Also in picture.frag
# At this size you would stand 37 cm away from the Frame, and the arms would fill everything. So it is drawn as somebody sees
# it who stands further back, and gets less deep for that: this far away and this much higher, in centimetres
STAND, ABOVE, DEEP = 90.0, 2.0, 0.5
FLAME = (0.0, 0.33, 2.12)
LEFT, RIGHT = -1.08, 1.00                 # what the layers show, in units of the picture on the wall. How high they are is up to the hands
FAR, NEAR, FOLDS = 0.60, 3.00, 12         # depth is measured between these
UNIT = 640 if DRAFT else 1280             # pixels in a unit: a little less than a screen of 1440 x 900 has, twice

NAMES = ['acetate', 'lens', 'hinge', 'skin', 'nail', 'ring', 'stone', 'velvet', 'hem', 'cuff', 'plate', 'edge', 'leather', 'cable', 'copper', 'rubber', 'board', 'glow', 'bolt', 'pad', 'mark']
#          bright shine lines warm.  lines: 1 across an arm or a cable, so that they wind around it, 0 along it
LOOK = {
    'acetate': (0.05, 0.60, 0, 0.4), 'pad': (0.60, 0.50, 1, 0.2), 'mark': (0.95, 0.60, 0, 0.5), 'hinge': (0.80, 0.90, 0, 0.5), 'lens': (0, 0, 0, 0),
    'skin': (1.00, 0.10, 1, 0.8), 'nail': (1.25, 0.45, 0, 0.6), 'ring': (0.80, 0.95, 1, 0.35), 'stone': (1.25, 0.90, 0, 0.1),
    'velvet': (0.42, 0.00, 0, 0.35), 'hem': (0.36, 0.05, 0, 0.35), 'cuff': (0.62, 0.00, 1, 0.3),
    'plate': (0.66, 0.90, 0, 0.6), 'edge': (0.95, 0.90, 0, 0.7), 'leather': (0.50, 0.10, 0, 0.9), 'cable': (0.46, 0.35, 1, 0.5),
    'copper': (1.05, 0.90, 1, 1.0), 'rubber': (0.34, 0.25, 1, 0.4), 'board': (0.42, 0.45, 0, 0.3), 'glow': (1.3, 0, 0, 1.0), 'bolt': (0.95, 0.90, 0, 0.6)}


# The magus is a kind old man: his skin is full mid-tones. How much of its wrinkles the light sees, how dark their lines are,
# how much of its spots there is, and how dark it gets where little of the sky comes in
SOFT = {'wrinkles': 1.25, 'creases': 0.45, 'spots': 0.35, 'strokes': 0.92, 'hollows': 0.60}
ROUND = 0.42                              # how dark the far side of a finger gets
# Lines have no room on skin that turns far away from you. So it turns only this far (the cosine), and its depth falls no faster
TURN = 0.55
MAGUS = ('skin', 'nail', 'ring', 'stone', 'velvet', 'hem', 'cuff')
# The flame stands beside him and would leave the back of his hand in the dark. So he gets less of it, and a soft warm light
# from the front left: from where, how far it reaches around, how much of it, and how much of the flame is left
FRONT = (-0.50, 0.35, 0.79), 0.60, 0.15, 0.95


def say(*words):
    print('[room]', *words, flush=True)


# ---- The scene

def clear():
    for thing in list(bpy.data.objects):
        bpy.data.objects.remove(thing)


def materialName(name):
    word = name.split('.')[0].lower()
    if word in NAMES:
        return word
    if any(w in word for w in ('lens', 'glass', 'transparent', 'clear')):
        return 'lens'
    if any(w in word for w in ('hinge', 'metal', 'steel', 'screw', 'pin', 'brass', 'alumin')):
        return 'hinge'
    return 'acetate'


IMAGES = {}


def image(name):
    if name not in IMAGES:
        IMAGES[name] = bpy.data.images.load(os.path.join(ROOT, 'resources/textures/Site', name + '.png'))
        IMAGES[name].colorspace_settings.name = 'Non-Color'
    return IMAGES[name]


def paint(material):
    """One output for each thing we want to know about a surface. show() picks one"""
    kind = materialName(material.name)
    material.use_nodes = True
    tree = material.node_tree
    tree.nodes.clear()
    new, link = tree.nodes.new, tree.links.new
    geometry = new('ShaderNodeNewGeometry')

    def texture(name):
        node = new('ShaderNodeTexImage')
        node.image = image(name)
        return node.outputs[0]

    def constant(*value):
        node = new('ShaderNodeCombineXYZ')
        for i, v in enumerate(value):
            node.inputs[i].default_value = v
        return node.outputs[0]

    out = {'place': geometry.outputs['Position'], 'normal': geometry.outputs['Normal'], 'detail': geometry.outputs['Normal'],
           'kind': constant(NAMES.index(kind) / 32, 1, 0), 'color': constant(.5, .5, .5), 'surface': constant(0, 0, 0)}
    if kind in ('skin', 'nail', 'velvet', 'hem', 'cuff'):
        part = 'Skin' if kind in ('skin', 'nail') else 'Cloth'
        turned = new('ShaderNodeVectorMath')
        turned.operation = 'MULTIPLY_ADD'
        link(texture('duneMagus%sNormal' % part), turned.inputs[0])
        turned.inputs[1].default_value, turned.inputs[2].default_value = (2, 2, 2), (-1, -1, -1)
        out['detail'] = turned.outputs[0]
        out['color'], out['surface'] = texture('duneMagus' + part), texture('duneMagus%sShade' % part)
    elif NAMES.index('plate') <= NAMES.index(kind) <= NAMES.index('bolt'):
        bump = new('ShaderNodeNormalMap')
        link(texture('duneSmithNormal'), bump.inputs['Color'])
        out['detail'] = bump.outputs[0]
        out['color'], out['surface'] = texture('duneSmith'), texture('duneSmithSurface')
    open_ = new('ShaderNodeAmbientOcclusion')
    open_.inputs['Distance'].default_value, open_.samples = 7 * SCALE, 8
    out['open'] = open_.outputs['Color']

    shine, end = new('ShaderNodeEmission'), new('ShaderNodeOutputMaterial')
    white = new('ShaderNodeBsdfDiffuse')
    white.inputs[0].default_value = (1, 1, 1, 1)
    end.name, shine.name, white.name = 'end', 'shine', 'white'
    for name, socket in out.items():
        stop = new('NodeReroute')
        stop.name = 'out ' + name
        link(socket, stop.inputs[0])


def show(what):
    for material in bpy.data.materials:
        tree = material.node_tree
        if not tree or 'end' not in tree.nodes:
            continue
        if what == 'light':
            tree.links.new(tree.nodes['white'].outputs[0], tree.nodes['end'].inputs[0])
        else:
            tree.links.new(tree.nodes['out ' + what].outputs[0], tree.nodes['shine'].inputs[0])
            tree.links.new(tree.nodes['shine'].outputs[0], tree.nodes['end'].inputs[0])


def bring(path):
    before = set(bpy.data.objects)
    bpy.ops.wm.obj_import(filepath=path, forward_axis='Y', up_axis='Z')
    made = [o for o in bpy.data.objects if o not in before and o.type == 'MESH']
    for thing in made:
        # These two axes leave the numbers as they are in the file
        thing.data.transform(thing.matrix_world)
        thing.matrix_world.identity()
    return made


def toRoom(p):
    """From centimetres of the models into the room, so that from your place it looks as it does from further back"""
    p = np.asarray(p, float)
    near = STAND / (STAND - p[..., 2])
    z = PLACE[2] + DEEP * SCALE * STAND * (near - 1)
    share = (EYE[2] - z) / (EYE[2] - PLACE[2])
    x = PLACE[0] + SCALE * p[..., 0] * near
    y = PLACE[1] + SCALE * (ABOVE + (p[..., 1] - ABOVE) * near)
    return np.stack([EYE[0] + (x - EYE[0]) * share, EYE[1] + (y - EYE[1]) * share, z], -1)


def fromRoom(p):
    share = (EYE[2] - p[..., 2]) / (EYE[2] - PLACE[2])
    near = 1 + (p[..., 2] - PLACE[2]) / (DEEP * SCALE * STAND)
    x = EYE[0] + (p[..., 0] - EYE[0]) / share - PLACE[0]
    y = EYE[1] + (p[..., 1] - EYE[1]) / share - PLACE[1]
    return np.stack([x / SCALE / near, ABOVE + (y / SCALE - ABOVE) / near, STAND - STAND / near], -1)


def trueNormal(place, normal):
    """What a normal in the room was on the model, before it got less deep"""
    p, step = fromRoom(place), 0.01
    out = []
    for axis in range(3):
        d = np.zeros(3)
        d[axis] = step
        out.append(((toRoom(p + d) - toRoom(p - d)) * normal).sum(-1).astype(np.float32))
    return unit(np.stack(out, -1))


def measure(corners):
    """Everything of the hands has to be on the layers, as far as the picture shows it"""
    global BOX, WIDTH, HEIGHT
    x, y = ((corners[:, k] - EYE[k]) / W * D / (EYE[2] - corners[:, 2]) for k in (0, 1))
    here = (x > LEFT) & (x < RIGHT)
    y, z = y[here], corners[here, 2]
    low, high = max(float(y.min()) - 0.01, -0.80), float(y.max()) + 0.01
    if z.min() < FAR or z.max() > NEAR:
        say('SOME OF IT IS TOO CLOSE OR TOO FAR for the depth, which goes from %.2f to %.2f: %.2f to %.2f' % (FAR, NEAR, z.min(), z.max()))
    WIDTH, HEIGHT = int(round((RIGHT - LEFT) * UNIT / 32)) * 32, math.ceil((high - low) * UNIT / 32) * 32
    BOX = LEFT, high - HEIGHT / UNIT, LEFT + WIDTH / UNIT, high
    say('the layers are %d x %d and reach from %.3f to %.3f' % (WIDTH, HEIGHT, BOX[1], BOX[3]))


def points(thing):
    data = np.empty(len(thing.data.vertices) * 3, np.float32)
    thing.data.vertices.foreach_get('co', data)
    return data.reshape(-1, 3)


def move(thing, data):
    thing.data.vertices.foreach_set('co', np.asarray(data, np.float32).ravel())
    thing.data.update()


def samples(things, count, seed):
    """Points spread evenly over the surface, without the lenses"""
    corners = []
    for thing in things:
        thing.data.calc_loop_triangles()
        at = points(thing)
        for t in thing.data.loop_triangles:
            slot = thing.data.materials[t.material_index] if thing.data.materials else None
            if not slot or materialName(slot.name) != 'lens':
                corners.append(at[list(t.vertices)])
    corners = np.array(corners)
    area = np.linalg.norm(np.cross(corners[:, 1] - corners[:, 0], corners[:, 2] - corners[:, 0]), axis=1)
    random = np.random.default_rng(seed)
    chosen = corners[random.choice(len(corners), count, p=area / area.sum())]
    a, b = random.random((2, count))
    a, b = np.where(a + b > 1, 1 - a, a)[:, None], np.where(a + b > 1, 1 - b, b)[:, None]
    return chosen[:, 0] + (chosen[:, 1] - chosen[:, 0]) * a + (chosen[:, 2] - chosen[:, 0]) * b


def fitFrame(things, path):
    """Finds out which way it looks and how big it is, in the way DuneGeometry::fitFrame does"""
    everything = np.concatenate([points(t) for t in things])
    low, high = everything.min(0), everything.max(0)
    size, middle = high - low, (low + high) / 2
    grains = samples(things, 40000, 99)

    def symmetry(axis):
        cell = np.clip((grains - low) / np.maximum(size, 1e-6) * 24, 0, 23).astype(int)
        filled = np.zeros((24, 24, 24), bool)
        filled[tuple(cell.T)] = True
        return (filled & np.flip(filled, axis)).sum() / filled.sum() + 0.25 * size[axis] / size.max()

    across = max(range(3), key=symmetry)
    up, deep = (across + 1) % 3, (across + 2) % 3
    if size[up] > size[deep]:
        up, deep = deep, up
    front, upwards = np.zeros(3), np.zeros(3)
    bridge = grains[abs(grains[:, across] - middle[across]) < size[across] * 0.08]
    front[deep] = -1 if len(bridge) and bridge[:, deep].mean() < middle[deep] else 1
    behind = 0.5 - (grains[:, deep] - middle[deep]) / size[deep] * front[deep]
    temples, rims = grains[(behind > 0.25) & (behind < 0.55)], grains[behind < 0.12]
    upwards[up] = -1 if len(temples) and len(rims) and temples[:, up].mean() < rims[:, up].mean() else 1
    scale = 14.2 / size[across]
    # Somebody who knows better writes it into the file:  # journey: up y front -z scale 0.1
    with open(path) as file:
        for line in [l for _, l in zip(range(60), file)]:
            if line.startswith('# journey:'):
                words = line[10:].split()
                for word, value in zip(words[::2], words[1::2]):
                    if word == 'scale':
                        scale = float(value)
                        continue
                    axis = [i for i in range(3) if 'xyz'[i] in value.lower()]
                    if axis:
                        direction = np.zeros(3)
                        direction[axis[0]] = -1 if '-' in value else 1
                        if word == 'up':
                            upwards = direction
                        if word == 'front':
                            front = direction
    # A file made to these sizes stays exactly where it is, because the fingers were fitted to it
    if across == 0 and upwards[1] > 0.5 and front[2] > 0.5 and abs(scale - 1) < 0.08 and abs(middle[0]) < 0.3 and abs(high[2]) < 1:
        say('the frame is %.1f x %.1f x %.1f cm, and stays where it is' % tuple(size))
        return
    turn = np.stack([np.cross(upwards, front), upwards, front])
    turned = everything @ turn.T * scale
    rim = turned[turned[:, 2] > turned[:, 2].max() - 1.6]
    origin = np.array([(turned[:, 0].min() + turned[:, 0].max()) / 2, (rim[:, 1].min() + rim[:, 1].max()) / 2, turned[:, 2].max()])
    for thing in things:
        move(thing, points(thing) @ turn.T * scale - origin)
    say('the frame is %.1f x %.1f x %.1f cm, its front was %s and its top %s' % (*np.ptp(turned, 0), front, upwards))


def standIn():
    """Plain glasses, about like the stand-in in DuneStandIn.cpp, until there is a model"""
    corners, faces = [], []

    def tube(path, wide, high, closed):
        path = np.array(path, float)
        first, n = len(corners), len(path)
        along = np.roll(path, -1, 0) - np.roll(path, 1, 0) if closed else np.gradient(path, axis=0)
        along /= np.linalg.norm(along, axis=1)[:, None]
        for i in range(n):
            a = np.array((0, 0, 1.0) if abs(along[i][2]) < 0.7 else (1.0, 0, 0))
            a -= along[i] * a.dot(along[i])
            a /= np.linalg.norm(a)
            b = np.cross(along[i], a)
            w, h = (v[i] if np.ndim(v) else v for v in (wide, high))
            for k in range(12):
                c, s = math.cos(k * math.pi / 6), math.sin(k * math.pi / 6)
                r = (abs(c) ** 5 + abs(s) ** 5) ** -0.2
                corners.append(path[i] + a * c * r * w / 2 + b * s * r * h / 2)
        for i in range(n if closed else n - 1):
            for k in range(12):
                faces.append([first + i * 12 + k, first + i * 12 + (k + 1) % 12, first + (i + 1) % n * 12 + (k + 1) % 12, first + (i + 1) % n * 12 + k])
        if not closed:
            faces.extend([[first + k for k in range(12)][::-1], [first + (n - 1) * 12 + k for k in range(12)]])

    bend = lambda x: -0.011 * x * x - 0.22
    for side in (1, -1):
        angle = np.linspace(0, 2 * math.pi, 97)[:-1]
        c, s = np.cos(angle), np.sin(angle)
        r = (abs(c) ** 2.4 + abs(s) ** 2.4) ** (-1 / 2.4)
        y = s * r * 2.24 - 0.12
        x = 3.42 + c * r * 2.58 * (1 + 0.05 * y)
        tube(np.stack([side * x, y, bend(x)], 1), 0.44, 0.44 + 0.10 * np.clip(y, -1, 1.5), True)
        tube([(side * 5.6, 1.12, bend(5.6)), (side * 6.3, 1.12, bend(6.3)), (side * 6.78, 1.12, bend(6.6) - .1)], 0.44, [0.9, 1.1, 1.1], False)
        z = np.linspace(-0.45, -14, 30)
        low = np.maximum(-z - 9.3, 0)
        tube(np.stack([side * (6.88 - 0.035 * np.maximum(-z - 2, 0)), 1.12 - 0.105 * low ** 2, z], 1), 0.40, np.linspace(1.08, 0.8, 30), False)
    x = np.linspace(-1.35, 1.35, 15)
    tube(np.stack([x, 0.92 - 0.16 * x * x, bend(x)], 1), 0.42, 0.60, False)
    mesh = bpy.data.meshes.new('frame')
    mesh.from_pydata([tuple(c) for c in corners], [], faces)
    thing = bpy.data.objects.new('frame', mesh)
    bpy.context.scene.collection.objects.link(thing)
    mesh.materials.append(bpy.data.materials.new('acetate'))
    mesh.shade_smooth()
    # One piece, with soft joints
    for kind, settings in (('REMESH', dict(mode='VOXEL', voxel_size=0.05, use_smooth_shade=True)), ('SMOOTH', dict(factor=0.5, iterations=6))):
        modifier = thing.modifiers.new(kind, kind)
        for key, value in settings.items():
            setattr(modifier, key, value)
    return [thing]


# ---- Pictures out of Blender, as arrays with y down

def look(box):
    """What the next pictures show, in pixels of the layers: from the left, from the top, to the right, to the bottom"""
    global BOX, WIDTH, HEIGHT
    BOX, WIDTH, HEIGHT = (BOX[0] + box[0] / UNIT, BOX[3] - box[3] / UNIT, BOX[0] + box[2] / UNIT, BOX[3] - box[1] / UNIT), box[2] - box[0], box[3] - box[1]
    scene, camera = bpy.context.scene, bpy.data.cameras['eye']
    wide = (BOX[2] - BOX[0]) * W / D
    camera.sensor_fit, camera.sensor_width, camera.lens = 'HORIZONTAL', 36, 36 / wide
    camera.shift_x, camera.shift_y = (BOX[0] + BOX[2]) / 2 * W / D / wide, (BOX[1] + BOX[3]) / 2 * W / D / wide
    scene.render.resolution_x, scene.render.resolution_y = WIDTH, HEIGHT


def prepare():
    scene = bpy.context.scene
    camera = bpy.data.cameras.new('eye')
    camera.clip_start, camera.clip_end = 0.05, 50
    thing = bpy.data.objects.new('eye', camera)
    thing.location = EYE
    scene.collection.objects.link(thing)
    scene.camera = thing
    lamp = bpy.data.lights.new('flame', 'POINT')
    lamp.shadow_soft_size, lamp.energy = 0.07, 100
    thing = bpy.data.objects.new('flame', lamp)
    thing.location = FLAME
    scene.collection.objects.link(thing)
    scene.world = bpy.data.worlds.new('night')
    scene.world.use_nodes = True
    scene.world.node_tree.nodes['Background'].inputs[1].default_value = 0
    scene.render.engine = 'CYCLES'
    scene.cycles.device = 'CPU'
    scene.cycles.max_bounces = 0
    scene.cycles.use_adaptive_sampling = False
    scene.render.film_transparent = True
    scene.view_settings.view_transform = 'Raw'
    scene.render.image_settings.file_format = 'OPEN_EXR'
    scene.render.image_settings.color_mode = 'RGBA'
    scene.render.image_settings.color_depth = '32'
    scene.cycles.pixel_filter_type = 'BOX'
    look((0, 0, WIDTH, HEIGHT))


def take(what, count=1, soft=False, denoise=False, less=1):
    """count 1 without soft looks through the middle of every pixel. less is 2 for what goes into the files at half the size"""
    scene = bpy.context.scene
    scene.render.resolution_percentage = 100 // less
    show(what)
    scene.cycles.samples = count
    scene.cycles.use_denoising = denoise
    scene.cycles.filter_width = 1.0 if soft else 0.01
    scene.render.filepath = os.path.join(FOLDER, 'pass.exr')
    bpy.ops.render.render(write_still=True)
    picture = bpy.data.images.load(scene.render.filepath, check_existing=False)
    picture.colorspace_settings.name = 'Non-Color'
    data = np.empty(WIDTH * HEIGHT * 4 // less ** 2, np.float32)
    picture.pixels.foreach_get(data)
    bpy.data.images.remove(picture)
    data = data.reshape(HEIGHT // less, WIDTH // less, 4)[::-1].repeat(less, 0).repeat(less, 1)
    say('rendered', what)
    return data[..., :3], np.clip(data[..., 3], 0, 1)


# ---- Drawing

def smooth(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def blur(a, radius):
    if radius <= 0:
        return a
    n = int(math.ceil(radius * 2.5))
    k = np.exp(-0.5 * (np.arange(-n, n + 1) / radius) ** 2)
    k /= k.sum()
    for axis in (0, 1):
        out = np.zeros_like(a)
        padded = np.pad(a, [(n, n) if i == axis else (0, 0) for i in range(a.ndim)], mode='edge')
        for i, w in enumerate(k.tolist()):
            out += w * padded[(slice(None),) * axis + (slice(i, i + a.shape[axis]),)]
        a = out
    return a


def halve(a, weight):
    """Half the size, and only what is covered counts"""
    a = a if a.ndim == 3 else a[..., None]
    w = weight[..., None] + 1e-6
    total = sum((a * w)[i::2, j::2] for i in (0, 1) for j in (0, 1))
    return (total / sum(w[i::2, j::2] for i in (0, 1) for j in (0, 1))).squeeze(), sum(weight[i::2, j::2] for i in (0, 1) for j in (0, 1)) / 4


def fill(a, weight):
    """Goes on smoothly where there is nothing, so that the edges of the hands have no fringe"""
    flat = a.ndim == 2
    a = a[..., None] if flat else a
    levels = [(a * weight[..., None], weight)]
    while min(levels[-1][1].shape) > 2:
        v, w = levels[-1]
        v, w = (np.pad(x, [(0, x.shape[0] % 2), (0, x.shape[1] % 2)] + [(0, 0)] * (x.ndim - 2), mode='edge') for x in (v, w))
        levels.append((sum(v[i::2, j::2] for i in (0, 1) for j in (0, 1)) / 4, sum(w[i::2, j::2] for i in (0, 1) for j in (0, 1)) / 4))
    v, w = levels[-1]
    result = v / np.maximum(w, 1e-6)[..., None]
    for v, w in levels[-2::-1]:
        bigger = np.repeat(np.repeat(result, 2, 0), 2, 1)[:w.shape[0], :w.shape[1]]
        bigger = blur(bigger, 1.0) if max(w.shape) < 900 else bigger
        share = np.clip(w, 0, 1)[..., None]
        result = v / np.maximum(w, 1e-6)[..., None] * share + bigger * (1 - share)
    return result[..., 0] if flat else result


def unit(v):
    return v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-6)


def kindly(room, normal, shade):
    """The normal and the shadow with which handsAt() in picture.frag, that only knows the flame, lights him like that"""
    way, around, front, flame = FRONT
    to = np.array(FLAME) - room
    far = 1 + 0.62 * (to ** 2).sum(-1)
    to = unit(to)
    wrap = lambda n: np.clip(((n * to).sum(-1) + 0.18) / 1.18, 0, 1)
    wanted = flame * wrap(normal) * (0.10 + 0.90 * shade) / far
    wanted = wanted + front * np.clip((normal @ unit(np.array(way)) + around) / (1 + around), 0, 1)
    # Turned towards the flame or away from it until it gets as much, but never away from you
    toward = np.clip(wanted * far * 1.18 - 0.18, -0.18, 0.95)[..., None]
    beside = unit(normal - (normal * to).sum(-1, keepdims=True) * to)
    turned = toward * to + np.sqrt(1 - toward ** 2) * beside
    turned[..., 2] = np.maximum(turned[..., 2], 0.25)
    turned = unit(turned)
    # Seen from its side, skin keeps its own normal: the shader needs it there to know how close the lines get
    own = smooth(0.60, 0.34, normal[..., 2])[..., None]
    turned = unit(turned * (1 - own) + normal * own)
    return turned, np.clip((wanted * far / np.maximum(wrap(turned), 1e-3) - 0.10) / 0.90, 0, 1)


# What an engraver knows about his hand, and the soft skin of the model only hints at. In the hand's own centimetres, as in
# magus.py: x towards the fingertips, y towards the thumb, z out of its back. HAND is where that is on the model, and BONES has for
# every finger where its three bones start, where it ends, which way the back of each bone faces, and how thick it is
HAND, BONES = follow.magus()[1:]
VEINS = [[(8.1, 1.35), (7.2, 1.55), (6.3, 1.25), (5.2, 1.65), (4.0, 1.95), (2.9, 1.80)], [(7.8, -0.75), (6.9, -1.10), (6.1, -0.85), (5.2, -1.20), (4.2, -1.30)]]
SPOTS = [(5.9, 0.30, 0.17), (5.45, 0.02, 0.09), (4.3, 0.75, 0.13), (6.6, -2.10, 0.12), (3.5, -0.35, 0.10), (7.5, 2.35, 0.10)]


def anatomy(place, seen):
    """For every pixel of his skin: which finger it is on (0 is the back, -1 nothing), how much lighter or darker, and how
    strong a stroke is there"""
    which, tone, stroke = np.full(seen.shape, -1), np.ones(seen.shape), np.zeros(seen.shape)
    p = (fromRoom(place[seen]) - HAND[1]) @ HAND[0]
    best, finger, how = np.full(len(p), 1e9), np.zeros(len(p), int), np.zeros(len(p))
    light, lines = np.ones(len(p)), np.zeros(len(p))
    bell = lambda d, size: np.exp(-(d / size) ** 2)
    # Which way it is from the fire to him
    shady = unit(toRoom(HAND[1]) - FLAME) @ HAND[0]
    for number, (ends, backs, thick) in enumerate(BONES.values(), 1):
        ends, backs = np.array(ends), np.array(backs)
        for i in range(3):
            d = ends[i + 1] - ends[i]
            t = np.clip((p - ends[i]) @ d / (d @ d), 0, 1)
            away = np.linalg.norm(p - ends[i] - t[:, None] * d, axis=1)
            closer = away < best
            best = np.where(closer, away, best)
            finger = np.where(closer, number if i else np.where(t > (0.50 if number == 1 else 0.36), number, 0), finger)
            # Round: the side away from the light is a soft half-tone, and it starts softly in the palm
            across = (p - ends[i] - t[:, None] * d) @ unit(shady - d * (shady @ d) / (d @ d)) / thick
            how = np.where(closer, smooth(0.10, 1.0, across) * (1 if i else smooth(0, 0.8, t)), how)
    for number, (ends, backs, thick) in enumerate(BONES.values(), 1):
        ends, backs = np.array(ends), np.array(backs)
        on = finger == number
        for i in (1, 2):
            u, w = unit(unit(ends[i] - ends[i - 1]) + unit(ends[i + 1] - ends[i])), unit(backs[i - 1] + backs[i])
            q = (p - ends[i]) / thick
            x, y, z = q @ u, q @ np.cross(w, u), q @ w
            wide, inner = np.arctan2(y, z), np.arctan2(y, -z)
            # Ovals, one in the other, each drawn as two bows that get thin towards their ends. At the last joint only bows
            main = i == 1 and number > 1
            rows = ((0.19, 0.62, 1.0), (0.45, 1.00, 1.0), (0.74, 0.95, 0.65)) if main else ((0.15, 0.75, 0.9),) if number > 1 else ((0.17, 0.70, 1.0), (0.45, 0.85, 0.75))
            for k, (far, reach, strong) in enumerate(rows):
                for side in (-1, 1):
                    lean = 0.10 * math.sin(7.1 * number + 3.7 * k + side)
                    a = (wide - lean) / reach
                    bow = side * far * np.sqrt(np.clip(1 - 0.72 * a * a, 0.05, 1)) + 0.018 * np.sin(wide * 5 + 2.0 * k + number)
                    thin = np.clip(1 - a * a, 0, 1) ** 0.7
                    mark = bell(x - bow, 0.022 + 0.030 * thin) * np.where(np.abs(a) < 1, thin, 0) * strong * (1.0 if i == 1 else 0.7)
                    lines = np.maximum(lines, np.where(on & (z > 0), mark, 0))
            # From the other side, where it bends, a crease or two come around it
            for far, strong in ((-0.11, 1.0), (0.10, 0.8)) if main else ((0.02, 0.9),):
                thin = np.clip(1 - (inner / 1.5) ** 2, 0, 1) ** 0.7
                mark = bell(x - far - 0.05 * (inner / 1.5) ** 2 - 0.018 * np.sin(inner * 4 + number), 0.020 + 0.030 * thin) * thin * strong
                lines = np.maximum(lines, np.where(on & (z < 0), mark, 0))
            if main:
                light += np.where(on, 0.12 * bell(np.hypot(x, wide * 0.8), 0.5) - 0.16 * bell(np.abs(x) - 1.05, 0.32), 0)
    light *= 1 - ROUND * how
    # The back: lightest at the knuckles of index and middle, and a soft half-tone towards the little finger's side and the wrist
    back = 1 - smooth(8.5, 11.0, p[:, 0])
    edge = smooth(0.8, -4.6, p[:, 1] + 0.12 * (p[:, 0] - 6))
    wrist = smooth(6.5, 0.5, p[:, 0])
    light *= 1 + back * (0.16 - 0.50 * edge - 0.42 * wrist * (1 - 0.5 * edge))
    # Soft knuckles: a little light on each, a little shade between them and behind them
    heads = [np.array(BONES[name][0][0]) for name in ('index', 'middle', 'ring', 'little')]
    top = smooth(-0.3, 0.3, p[:, 2] + 0.9)
    for head in heads:
        d = p - head
        light += top * 0.26 * bell(np.hypot(d[:, 0] - 0.1, d[:, 1]), 0.62)
        light -= top * 0.17 * bell(d[:, 0] + 1.15 + 0.35 * d[:, 1] ** 2, 0.50) * bell(d[:, 1], 0.95)
    for one, two in zip(heads[:-1], heads[1:]):
        d = p - (one + two) / 2
        light -= top * 0.30 * bell(d[:, 0] - 0.25, 1.0) * bell(d[:, 1], 0.30)
    # Two veins, as a hint: a light side and a shady one
    for line in VEINS:
        line = np.array(line)
        t = np.linspace(line[0, 0], line[-1, 0], 60)
        y = blur(np.interp(-t, -line[:, 0], line[:, 1])[:, None], 3)[:, 0]
        off = p[:, 1] - np.interp(-p[:, 0], -t, y)
        fade = smooth(line[-1, 0], line[-1, 0] + 1, p[:, 0]) * smooth(line[0, 0], line[0, 0] - 0.8, p[:, 0]) * (finger == 0)
        light += fade * (0.09 * bell(off - 0.12, 0.14) - 0.20 * bell(off + 0.15, 0.14))
    for x, y, size in SPOTS:
        d = np.hypot(p[:, 0] - x, (p[:, 1] - y) * 1.25) * (1 + 0.15 * np.sin(3 * np.arctan2(p[:, 1] - y, p[:, 0] - x) + x))
        light -= 0.24 * smooth(size * 1.35, size * 0.6, d) * (finger == 0)
    which[seen], tone[seen], stroke[seen] = finger, np.clip(light, 0.42, 1.40), lines
    return which, tone, stroke


def turnLess(place, normal, z, skin):
    """Skin turns away from you only as far as TURN: its normal, and with it its depth"""
    if not skin.any():
        return normal, z
    view = unit(np.array(EYE, np.float32) - place[skin])
    so = (normal[skin] * view).sum(-1, keepdims=True)
    less = np.clip(TURN + 0.06 * np.logaddexp(0, (so - TURN) / 0.06), 0, 1)
    normal = normal.copy()
    normal[skin] = unit(normal[skin] - so * view) * np.sqrt(1 - less ** 2) + less * view
    # From wherever it faces you more, the depth goes on so steeply at most. But not from one finger to another behind it
    rows, columns = np.nonzero(skin)
    part = slice(max(rows.min() - 1, 0), rows.max() + 2), slice(max(columns.min() - 1, 0), columns.max() + 2)
    here, on, from_ = z[part].astype(np.float32), skin[part], (place[part] - np.array(EYE, np.float32))
    flat = np.hypot(from_[..., 0], from_[..., 1])
    cos = 1 / np.sqrt(1 + (flat / from_[..., 2]) ** 2)
    step = W / UNIT * -from_[..., 2] / D
    ways = []
    for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1), (1, 1), (-1, -1), (1, -1), (-1, 1)):
        joined = on & np.roll(on, (dy, dx), (0, 1)) & (np.abs(np.roll(here, (dy, dx), (0, 1)) - here) < 0.05)
        outwards = (dx * from_[..., 0] - dy * from_[..., 1]) / np.maximum(flat, 1e-6)
        fall = step * cos * (cos * math.hypot(dx, dy) * math.sqrt(1 - TURN ** 2) / TURN - np.sqrt(1 - cos ** 2) * outwards)
        ways.append((dx, dy, np.where(joined, fall, 1e6).astype(np.float32)))
    for _ in range(200):
        before = here.copy()
        for dx, dy, fall in ways:
            np.maximum(here, np.roll(here, (dy, dx), (0, 1)) - fall, out=here)
        if np.abs(here - before)[on].max() < 1e-4:
            break
    z = z.copy()
    z[part] = np.where(on, here, z[part])
    return normal, z


def layers():
    """Everything the shader needs, at full size for the drawing and half for the rest"""
    few, many = (4, 16) if DRAFT else (12, 48)
    place, _ = take('place')
    normal, seen = take('normal')
    kind, _ = take('kind')
    detail, cover = take('detail', few, True)
    color, _ = take('color', few, True)
    surface, _ = take('surface', few, True)
    open_, around = take('open', few, True, True, 2)
    lamp = bpy.data.objects['flame'].data
    lit, _ = take('light', many, True, True, 2)
    lamp.use_shadow = False
    bare, _ = take('light', few, True, True, 2)
    lamp.use_shadow = True

    say('drawing')
    some = seen > 0.5
    seen = some.astype(np.float32)
    number = np.round(kind[..., 0] * 32).astype(np.int8) * some
    is_ = lambda *names: np.isin(number, [NAMES.index(n) for n in names]) & (seen > 0)
    edge = np.maximum(cover, 1e-3)[..., None]
    detail, color, surface, open_ = detail / edge, color / edge, surface / edge, open_[..., 0] / np.maximum(around, 1e-3)

    def onModel(v):
        """Only where there is something, which needs much less memory"""
        out = np.zeros_like(v)
        out[some] = trueNormal(place[some], v[some])
        return out
    normal = onModel(unit(normal))
    # What was painted on the back of a cloth has its own side, and where nothing was painted there is no direction
    bad = np.linalg.norm(detail, axis=-1) < 0.45
    # The magus's are painted in the model's own directions, the others lie on what is drawn
    detail = np.where(is_('skin', 'nail', 'velvet', 'hem', 'cuff')[..., None], detail, onModel(detail))
    detail = np.where(bad[..., None], normal, unit(detail))
    against = (detail * normal).sum(-1, keepdims=True)
    detail = np.where(against < 0, detail - 2 * against * normal, detail)
    # A little more of the wrinkles than there is: lines have to show them
    strong = np.where(is_('skin'), SOFT['wrinkles'], 1.35)[..., None]
    detail = unit(normal + (detail - normal) * strong)

    shade = np.clip(lit[..., 0] / np.maximum(bare[..., 0], 1e-4), 0, 1)
    shade = np.where(bare[..., 0] < 2e-3, 0.5, shade)
    light = color @ np.array([0.299, 0.587, 0.114], np.float32)
    # Silk thread is written as 0.55 metal
    thread = np.where(is_('hem', 'velvet'), np.clip(surface[..., 1] / 0.55, 0, 1), 0)

    bright, shine, across, warm = (np.zeros_like(seen) for _ in range(4))
    for name, look in LOOK.items():
        here = number == NAMES.index(name)
        for target, value in zip((bright, shine, across, warm), look):
            target[here] = value
    bright *= seen
    # The painting on the metal, the leather and the skin, only as lighter and darker
    even = blur(np.where(seen > 0, light, 0), 24) / np.maximum(blur(seen, 24), 1e-3)
    relief = np.clip(light / np.maximum(even, 0.02), 0.45, 1.7)
    bright *= np.where(is_('plate', 'edge', 'leather', 'board'), relief ** 0.8, np.where(is_('skin', 'nail'), relief ** SOFT['spots'], np.where(is_('cuff'), relief ** 1.3, 1)))
    bright = np.where(is_('cable', 'rubber'), bright * np.clip(0.75 + 1.6 * light, 0.7, 1.7), bright)
    bright += thread * 0.62
    shine += thread * 0.75
    warm = np.maximum(warm, thread * np.clip(1.1 - 2.2 * (color[..., 2] / np.maximum(color[..., 0], 0.05) - 0.4), 0.15, 1))
    open_ = np.clip(open_ * 1.12, 0, 1)
    finger, tone, stroke = anatomy(place, is_('skin'))
    bright *= tone
    # Where little of the sky gets in it is darker, but on his skin never dark
    bright = bright * np.where(is_('skin', 'nail'), 1 - SOFT['hollows'] * (1 - open_), 0.22 + 0.78 * open_ ** 1.2)

    # The drawing. Dark: behind an edge, in folds and between parts. Light: thread, stitches, wire, and worn corners
    z = np.where(seen > 0, place[..., 2], np.nan)
    size = UNIT / 1424
    dark, clear_ = np.zeros_like(seen), np.zeros_like(seen)
    for step, weight in ((1, 1.0), (2, 1.0), (3, 0.55)):
        step = max(int(round(step * size)), 1)
        for dx, dy in ((step, 0), (-step, 0), (0, step), (0, -step), (step, step), (-step, -step), (step, -step), (-step, step)):
            other = np.roll(z, (dy, dx), (0, 1))
            before = np.nan_to_num(other - z, nan=0.0)
            # A finger that turns away from you is steep, which is no edge: there it goes on as steeply on the other side
            slope = np.nan_to_num(z - np.roll(z, (-dy, -dx), (0, 1)), nan=0.0)
            before = np.where(is_('skin', 'nail'), before - 1.5 * np.clip(slope, 0, 0.03), before)
            dark = np.maximum(dark, weight * smooth(0.004, 0.012, before))
            # Where one finger lies before another there is a clear edge, however close they are
            next_ = np.roll(finger, (dy, dx), (0, 1))
            dark = np.maximum(dark, 0.80 * weight * ((finger > 0) & (next_ > 0) & (finger != next_) & (other > z)))
            if step == 1:
                changed = (np.roll(number, (dy, dx), (0, 1)) != number) & (seen > 0) & ~np.isnan(other)
                dark = np.maximum(dark, 0.5 * changed * ~is_('copper'))
                dark = np.maximum(dark, 0.8 * changed * is_('nail'))
    # Where the surface turns quickly, and to which side
    tilt = blur(detail * seen[..., None], 1.1 * size) / np.maximum(blur(seen, 1.1 * size), 1e-3)[..., None]
    turn = (np.roll(tilt[..., 0], -1, 1) - np.roll(tilt[..., 0], 1, 1)) - (np.roll(tilt[..., 1], -1, 0) - np.roll(tilt[..., 1], 1, 0))
    turn /= 2 * size
    inside = np.minimum(seen, smooth(0.6, 1.0, blur(seen, 1.5 * size)))
    turn *= inside * (1 - smooth(0.2, 0.6, dark))
    dark = np.maximum(dark, 0.85 * smooth(0.055, 0.20, -turn) * np.where(is_('skin', 'nail'), SOFT['creases'], np.where(is_('velvet'), 1.0, 0.9)))
    # Skin that is seen from its side gets a contour: lines can't keep their distance there
    side = blur(np.where(is_('skin'), normal[..., 2], 1), 1.0 * size)
    dark = np.maximum.reduce([dark, SOFT['strokes'] * stroke, np.where(is_('skin'), 0.75 * smooth(0.34, 0.12, side), 0)])
    worn = smooth(0.08, 0.26, turn) * np.where(is_('plate', 'edge', 'bolt', 'ring', 'hinge', 'board'), 0.75, np.where(is_('leather', 'cable', 'rubber', 'hem', 'velvet', 'acetate'), 0.35, 0.0))
    stitch = np.where(is_('leather'), smooth(0.10, 0.24, light - blur(light, 5 * size)), 0)
    clear_ = np.maximum.reduce([worn, 0.95 * smooth(0.25, 0.75, thread), stitch, 0.9 * is_('glow'), 0.55 * is_('copper')])
    # The Frame is black, so it gets a light line along its edges, or it would be lost on what is dark behind it
    black = (is_('acetate') | is_('mark')).astype(np.float32)
    rim = black * (1 - smooth(0.72, 0.90, blur(black, 2.2 * size)))
    dark = np.where(black > 0, dark * 0.3, dark)
    clear_ = np.maximum(clear_ * np.where(black > 0, 0.6, 1), 0.95 * rim)
    clear_ *= 1 - 0.8 * dark
    lines = np.clip(0.5 + 0.5 * blur(clear_, 0.5 * size) - 0.5 * blur(dark, 0.5 * size), 0, 1)

    his = is_(*MAGUS)
    # How far apart the lines are goes by the normal too, and every little wrinkle would put a nick in them
    calm = lambda a, radius: blur(np.where(his[..., None], a, 0), radius * size) / np.maximum(blur(his.astype(np.float32), radius * size), 1e-3)[..., None]
    z = np.nan_to_num(z)
    less, z = turnLess(place, unit(calm(detail, 3.0)), z, is_('skin'))
    detail[his], shade[his] = kindly(place[his], less[his], calm(shade[..., None], 3.0)[his][:, 0])

    # The zigzag of the depth never quite gets to its ends once it is packed, and there every line would have a nick
    folds = np.where(his, 1, 0)
    # And from one finger to the next it jumps faster than half the size can say. The lines run more calmly if it doesn't
    z = np.where(his, calm(z[..., None], 4.5)[..., 0], z)

    big = {'lines': lines, 'cover': cover}
    half = {}
    for name, data in dict(normal=detail[..., :2], shade=shade, z=np.nan_to_num(z), folds=folds, bright=np.clip(bright / 1.5, 0, 1), shine=np.clip(shine, 0, 1), across=across, warm=np.clip(warm, 0, 1)).items():
        half[name], weight = halve(data, seen)
        half[name] = fill(half[name], (weight > 0).astype(np.float32))
    big['lines'] = fill(lines, (cover > 0.02).astype(np.float32))
    return big, half


def pictures(big, half):
    """As they go into the files, 0 to 255"""
    deep = np.clip((half['z'] - FAR) / (NEAR - FAR), 0, 1)
    fold = deep * FOLDS
    zigzag = 1 - np.abs(2 * (fold - np.floor(fold)) - 1)
    zigzag = np.where(half['folds'] > 0.5, np.clip((zigzag - ENDS) / (1 - 2 * ENDS), 0, 1), zigzag)
    rgb = lambda *c: np.clip(np.stack(c, 2) * 255 + 0.5, 0, 255).astype(np.uint8)
    n = half['normal'] * 0.5 + 0.5
    return {'lines': np.clip(np.dstack([big['lines']] * 3 + [big['cover']]) * 255 + 0.5, 0, 255).astype(np.uint8),
            'form': rgb(n[..., 0], n[..., 1], half['shade']), 'depth': rgb(deep, zigzag, half['bright']), 'kind': rgb(half['shine'], half['across'], half['warm'])[::2, ::2]}


QUALITY = {'form': 5, 'depth': 5, 'kind': 8, 'lines': 60}
ENDS = 0.12                               # how much of each end the zigzag of his depth leaves out


def pack(name, data, finer=0):
    height, width = data.shape[:2]
    if name == 'lines':
        source, out = os.path.join(FOLDER, 'l.pam'), os.path.join(FOLDER, 'l.webp')
        with open(source, 'wb') as file:
            file.write(b'P7\nWIDTH %d\nHEIGHT %d\nDEPTH 4\nMAXVAL 255\nTUPLTYPE RGB_ALPHA\nENDHDR\n' % (width, height) + data.tobytes())
        subprocess.run(['cwebp', '-quiet', '-q', str(QUALITY[name] + finer * 5), '-alpha_q', '70', '-m', '6', '-exact', source, '-o', out], check=True)
        kind = 'webp'
    else:
        source, out = os.path.join(FOLDER, 'c.ppm'), os.path.join(FOLDER, 'c.jpg')
        with open(source, 'wb') as file:
            file.write(b'P6 %d %d 255\n' % (width, height) + data.tobytes())
        subprocess.run(['ffmpeg', '-y', '-loglevel', 'error', '-i', source, '-pix_fmt', 'yuvj444p', '-q:v', str(max(QUALITY[name] - finer, 2)), out], check=True)
        kind = 'jpeg'
    with open(out, 'rb') as file:
        packed = file.read()
    say('%7.1f kB  %s, %d x %d' % (len(packed) / 1024, name, width, height))
    return 'data:image/%s;base64,%s' % (kind, base64.b64encode(packed).decode())


def write(path, name, what, numbers, images):
    with open(path, 'w') as file:
        file.write("// %s, for the Journey room of the picture. Written by assets/hands/room.py in the engine's repo.\n" % what)
        file.write('window.%s = %s;\n' % (name, json.dumps({**numbers, **images}, separators=(',', ':'))))
    say('%7.1f kB  %s' % (os.path.getsize(path) / 1024, path))


def main():
    global FOLDER
    start, out = time.time(), option('--out')
    if not out:
        sys.exit('Say where to with --out')
    FOLDER = tempfile.mkdtemp(prefix='room-hands-')
    os.makedirs(out, exist_ok=True)
    clear()
    hands = [t for name in ('duneMagus', 'duneSmith') for t in bring(os.path.join(ROOT, 'resources/objects/Site', name + '.obj'))]
    path = option('--frame')
    frame = bring(path) if path else standIn()
    if path:
        fitFrame(frame, path)
    glass = []
    for thing in hands + frame:
        if thing.modifiers:
            bpy.context.view_layer.objects.active = thing
            for modifier in list(thing.modifiers):
                bpy.ops.object.modifier_apply(modifier=modifier.name)
        corners = points(thing)
        if thing in frame:
            for i, material in enumerate(thing.data.materials):
                if material and materialName(material.name) == 'lens':
                    mine = [v for f in thing.data.polygons if f.material_index == i for v in f.vertices]
                    glass.append(corners[sorted(set(mine))])
        move(thing, toRoom(corners))
    measure(np.concatenate([points(thing) for thing in hands]))
    for material in bpy.data.materials:
        paint(material)
    for thing in frame:
        # Glass is the shader's own
        for i, material in enumerate(thing.data.materials):
            if material and materialName(material.name) == 'lens':
                mesh = thing.data
                import bmesh
                form = bmesh.new()
                form.from_mesh(mesh)
                bmesh.ops.delete(form, geom=[f for f in form.faces if f.material_index == i], context='FACES')
                form.to_mesh(mesh)
                form.free()
    prepare()
    numbers = {'box': [round(v, 6) for v in BOX], 'size': [WIDTH, HEIGHT], 'depth': [FAR, NEAR, FOLDS]}

    # The holes in the frame: whatever the outside can't get to
    for thing in hands:
        thing.hide_render = True
    place, _ = take('place')
    _, alone = take('normal')
    # Only the front, or the temples would cut the hole in two
    solid = (alone > 0.5) & (place[..., 2] > toRoom((0, 0, -1.8))[2])
    outside = np.zeros_like(solid)
    outside[0], outside[-1], outside[:, 0], outside[:, -1] = True, True, True, True
    while True:
        grown = outside.copy()
        for axis in (0, 1):
            for way in (1, -1):
                # as far as it goes in this direction, before turning
                front = grown if way > 0 else np.flip(grown, axis)
                wall = solid if way > 0 else np.flip(solid, axis)
                front, wall = (np.moveaxis(x, axis, 0).copy() for x in (front, wall))
                for i in range(1, len(front)):
                    front[i] |= front[i - 1] & ~wall[i]
                front = np.moveaxis(front, 0, axis)
                grown |= front if way > 0 else np.flip(front, axis)
        if (grown == outside).all():
            break
        outside = grown
    hole = ~outside & ~solid
    ys, xs = np.nonzero(hole & (np.arange(WIDTH) > (0 - BOX[0]) * UNIT))
    if glass:
        # The model has some, so take that. In metres on the plane of the front, as the shader measures it
        p = toRoom(np.concatenate(glass))
        p = np.array(EYE)[:2] + (p[:, :2] - np.array(EYE)[:2]) * ((EYE[2] - PLACE[2]) / (EYE[2] - p[:, 2]))[:, None]
        p = p[p[:, 0] > 0]
        low, high = p.min(0), p.max(0)
        numbers['lens'] = [round(float(v), 4) for v in (*((low + high) / 2), *((high - low) / 2))]
        say('lens, from the model', numbers['lens'])
    elif len(xs) < 50:
        say('no lenses found, is the rim closed?')
        numbers['lens'] = [0, 0, 0, 0]
    else:
        # In metres on the plane of the front, as the shader measures it
        far = (EYE[2] - PLACE[2]) / D * W
        x = lambda p: (BOX[0] + p / UNIT) * far
        y = lambda p: EYE[1] + (BOX[3] - p / UNIT) * far
        numbers['lens'] = [round(float(v), 4) for v in ((x(xs.min()) + x(xs.max() + 1)) / 2, (y(ys.min()) + y(ys.max() + 1)) / 2, (x(xs.max() + 1) - x(xs.min())) / 2, (y(ys.min()) - y(ys.max() + 1)) / 2)]
        say('lens', numbers['lens'])
    ys, xs = np.nonzero((alone > 0.02) | hole)
    margin = 40 * UNIT // 1424
    cut = [max(xs.min() - margin, 0) // 32 * 32, max(ys.min() - margin, 0) // 32 * 32, min(-(-(xs.max() + margin) // 32) * 32, WIDTH), min(-(-(ys.max() + margin) // 32) * 32, HEIGHT)]
    for thing in hands:
        thing.hide_render = False

    keep = option('--keep')
    if '--only-frame' not in ARGS:
        for thing in frame:
            thing.hide_render = True
        bare = pictures(*layers())
        if keep:
            np.savez(os.path.join(keep, 'hands.npz'), **bare)
        write(os.path.join(out, 'roomHands.js'), 'ROOM_HANDS', 'The two hands', {k: v for k, v in numbers.items() if k != 'lens'}, {name: pack(name, data) for name, data in bare.items()})
        for thing in frame:
            thing.hide_render = False
    # With the Frame only the part around it counts, and a margin for what looks around itself
    wider = [int(v) for v in (max(cut[0] - 96, 0), max(cut[1] - 96, 0), min(cut[2] + 96, WIDTH), min(cut[3] + 96, HEIGHT))]
    look(wider)
    part = {}
    for name, data in pictures(*layers()).items():
        less = WIDTH // data.shape[1]
        part[name] = pack(name, np.ascontiguousarray(data[(cut[1] - wider[1]) // less:(cut[3] - wider[1]) // less, (cut[0] - wider[0]) // less:(cut[2] - wider[0]) // less]), 2)
    write(os.path.join(out, 'roomFrame.js'), 'ROOM_FRAME', 'The Frame between the two hands', {'cut': [int(v) for v in cut], 'lens': numbers['lens']}, part)
    shutil.rmtree(FOLDER)
    say('ready after %d s, with %.1f GB of memory at most' % (time.time() - start, resource.getrusage(resource.RUSAGE_SELF).ru_maxrss / 1e6))


if __name__ == '__main__':
    main()
