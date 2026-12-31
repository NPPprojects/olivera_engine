"""Writes resources/objects/Gym/Gym.obj, the gym of the website's picture as real geometry:
    python3 assets/gym/make_gym.py
The picture's vanishing point is the origin: far wall at z = 0, viewer at z = 5, floor at y = -1.28.
Texture coordinates carry how light the material is, and what it is (see engraving.frag),
the second one upside down because Model flips it back."""
import math, os
from collections import OrderedDict
FLOOR, CEIL, RX, DEPTH = -1.28, 1.62, 2.0, 7.0
WALL, IRON, STEEL, KETTLE, WOOD = 0, 1, 2, 3, 4
v, n, t, f = OrderedDict(), OrderedDict(), OrderedDict(), []
def idx(d, k): return d.setdefault(tuple(round(c, 5) for c in k), len(d) + 1)

def tri(p, q, r, ns, mat, place):
    ps = [place(c, 1) for c in (p, q, r)]; ns = [place(c, 0) for c in ns]
    e1 = [b - a for a, b in zip(ps[0], ps[1])]; e2 = [b - a for a, b in zip(ps[0], ps[2])]
    c = [e1[1]*e2[2]-e1[2]*e2[1], e1[2]*e2[0]-e1[0]*e2[2], e1[0]*e2[1]-e1[1]*e2[0]]
    if sum(x*x for x in c) < 1e-16: return
    order = (0, 1, 2) if sum(x*(a+b+d) for x, a, b, d in zip(c, *ns)) > 0 else (0, 2, 1)   # outside is counter-clockwise
    f.append(tuple((idx(v, ps[i]), idx(t, (mat[0], 1 - mat[1])), idx(n, ns[i])) for i in order))
def quad(a, b, c, d, ns, mat, place): tri(a, b, c, (ns[0], ns[1], ns[2]), mat, place); tri(a, c, d, (ns[0], ns[2], ns[3]), mat, place)

def at(x, y, z, turn=0.0, s=1.0):
    c, k = math.cos(turn), math.sin(turn)
    return lambda p, w: (c*p[0]*(s if w else 1) + k*p[2]*(s if w else 1) + x*w, p[1]*(s if w else 1) + (y + FLOOR)*w, -k*p[0]*(s if w else 1) + c*p[2]*(s if w else 1) + z*w)

def box(cx, cy, cz, hx, hy, hz, mat, place):
    for ax in range(3):
        for sg in (-1, 1):
            h = (hx, hy, hz); nn = [0, 0, 0]; nn[ax] = sg; u, w = (ax+1) % 3, (ax+2) % 3
            pts = []
            for a, b in ((-1,-1),(1,-1),(1,1),(-1,1)):
                p = [cx, cy, cz]; p[ax] += sg*h[ax]; p[u] += a*h[u]; p[w] += b*h[w]; pts.append(tuple(p))
            quad(*pts, [tuple(nn)]*4, mat, place)

def lathe(profile, mat, place, cx=0, cy=0, cz=0, seg=56):
    """Spins (along x, radius) points around the x axis. Every step gets its own hard edge."""
    for (x0, r0), (x1, r1) in zip(profile, profile[1:]):
        dx, dr = x1-x0, r1-r0; l = math.hypot(dx, dr); nx, nr = -dr/l, dx/l
        for i in range(seg):
            a, b = 2*math.pi*i/seg, 2*math.pi*(i+1)/seg
            P = lambda x, r, g: (cx+x, cy+r*math.cos(g), cz+r*math.sin(g)); N = lambda g: (nx, nr*math.cos(g), nr*math.sin(g))
            quad(P(x0,r0,a), P(x0,r0,b), P(x1,r1,b), P(x1,r1,a), [N(a), N(b), N(b), N(a)], mat, place)
def rod(x0, x1, r, mat, place, cy=0, cz=0, seg=20): lathe([(x0,0),(x0,r),(x1,r),(x1,0)], mat, place, 0, cy, cz, seg)
def plate(x, r, h, mat, place, cy=0, cz=0):
    b = 0.008; i, o = r*0.42, r*0.80
    lathe([(-h,0),(-h,i),(-h+0.016,i+0.004),(-h+0.016,o),(-h,o+0.006),(-h,r-b),(-h+b,r),(h-b,r),(h,r-b),(h,o+0.006),(h-0.016,o),(h-0.016,i+0.004),(h,i),(h,0)], mat, place, x, cy, cz)

def surface(fn, nu, nv, mat, place):
    e = 1e-3
    def N(u, w):
        a, b, c, d = fn(u+e,w), fn(u-e,w), fn(u,w+e), fn(u,w-e); p = [i-j for i,j in zip(a,b)]; q = [i-j for i,j in zip(c,d)]
        k = [p[1]*q[2]-p[2]*q[1], p[2]*q[0]-p[0]*q[2], p[0]*q[1]-p[1]*q[0]]; l = math.sqrt(sum(x*x for x in k)) or 1; return tuple(-x/l for x in k)
    for i in range(nu):
        for j in range(nv):
            c = [(i/nu,j/nv),((i+1)/nu,j/nv),((i+1)/nu,(j+1)/nv),(i/nu,(j+1)/nv)]
            quad(*[fn(*x) for x in c], [N(*x) for x in c], mat, place)
def torus(R, r, squash, mat, place, cy=0, nu=56, nv=18):
    def fn(u, w):
        a, b = 2*math.pi*u, 2*math.pi*w; k = R + r*math.cos(b); return (k*math.cos(a), cy + k*math.sin(a)*squash, -r*math.sin(b))
    surface(fn, nu, nv, mat, place)
def ball(r, cy, mat, place, nu=48, nv=28):
    def fn(u, w):
        a, b = 2*math.pi*u, math.pi*(0.0005 + 0.90*w); return (r*math.sin(b)*math.sin(a), cy + r*math.cos(b), r*math.sin(b)*math.cos(a))
    surface(fn, nu, nv, mat, place)

# the room: big quads facing inwards
room = lambda p, w: tuple(p); m = (0.9, WALL); H = (FLOOR, CEIL)
def wall(a, b, c, d, nn): quad(a, b, c, d, [nn]*4, m, room)
wall((-RX,H[0],0),(RX,H[0],0),(RX,H[0],DEPTH),(-RX,H[0],DEPTH),(0,1,0)); wall((-RX,H[1],0),(RX,H[1],0),(RX,H[1],DEPTH),(-RX,H[1],DEPTH),(0,-1,0))
wall((-RX,H[0],0),(-RX,H[1],0),(-RX,H[1],DEPTH),(-RX,H[0],DEPTH),(1,0,0)); wall((RX,H[0],0),(RX,H[1],0),(RX,H[1],DEPTH),(RX,H[0],DEPTH),(-1,0,0))
wall((-RX,H[0],0),(RX,H[0],0),(RX,H[1],0),(-RX,H[1],0),(0,0,1))

def cushion(cx, cy, cz, hx, hy, hz, r, mat, place, seg=6):
    """A box whose edges are all round, for what is upholstered."""
    corner = ((1, 1, 0), (-1, 1, 1), (-1, -1, 2), (1, -1, 3))
    ring = [(sx*(hx-r), sz*(hz-r), math.pi/2*(k + i/seg)) for sx, sz, k in corner for i in range(seg+1)]
    side = [(-1, math.pi/2*(i/seg - 1)) for i in range(seg+1)] + [(1, math.pi/2*i/seg) for i in range(seg+1)]
    P = lambda o, h: (cx + o[0] + r*math.cos(h[1])*math.cos(o[2]), cy + h[0]*(hy-r) + r*math.sin(h[1]), cz + o[1] + r*math.cos(h[1])*math.sin(o[2]))
    N = lambda o, h: (math.cos(h[1])*math.cos(o[2]), math.sin(h[1]), math.cos(h[1])*math.sin(o[2]))
    for o, q in zip(ring, ring[1:] + ring[:1]):
        for h, k in zip(side, side[1:]): quad(P(o,h), P(q,h), P(q,k), P(o,k), [N(o,h), N(q,h), N(q,k), N(o,k)], mat, place)
        for sg in (-1, 1): tri((cx, cy+sg*hy, cz), (cx+o[0], cy+sg*hy, cz+o[1]), (cx+q[0], cy+sg*hy, cz+q[1]), [(0, sg, 0)]*3, mat, place)

# Everything stands where it does in the picture's gym: mapGym in picture.frag, and docs/GYM.md of the website.
# What a visitor can walk into is also in src/Gym/GymScene.cpp.
st, iron, pale = (0.62, STEEL), (0.36, IRON), (0.68, IRON)

def barbell(y, z, place):
    """Along x, with two plates on both ends."""
    rod(-0.600, 0.600, 0.017, st, place, y, z)
    for s in (-1, 1):
        plate(s*0.468, 0.230, 0.025, pale, place, y, z); plate(s*0.524, 0.200, 0.025, pale, place, y, z)
        rod(s*0.565-0.016, s*0.565+0.016, 0.040, st, place, y, z)

# the bench press, x along the bar and z from the head to the feet
b = at(-0.78, 0, 1.50, math.atan2(0.714, 0.700)); barbell(0.90, 0, b)
cushion(0, 0.435, 0.40, 0.150, 0.042, 0.56, 0.030, (0.92, STEEL), b)
for x in (-0.335, 0.335):
    box(x, 0.460, -0.045, 0.028, 0.460, 0.028, st, b)                                                      # upright
    box(x, 0.870, 0.010, 0.024, 0.012, 0.050, st, b); box(x, 0.895, 0.050, 0.024, 0.032, 0.010, st, b)     # hook
box(0, 0.030, -0.045, 0.335, 0.028, 0.030, st, b); box(0, 0.365, 0.38, 0.028, 0.028, 0.46, st, b)
for z in (-0.045, 0.80): box(0, 0.200, z, 0.028, 0.190, 0.028, st, b)
box(0, 0.028, 0.80, 0.220, 0.026, 0.030, st, b)

# the squat rack, x along the bar and z towards the one who squats
r = at(1.35, 0, 1.70, math.atan2(0.247, 0.969)); barbell(1.42, 0.085, r)
for x in (-0.350, 0.350):
    box(x, 1.080, 0, 0.036, 1.080, 0.036, st, r); box(x, 0.034, 0.02, 0.034, 0.032, 0.36, st, r)
    box(x, 1.387, 0.080, 0.024, 0.014, 0.060, st, r); box(x, 1.415, 0.130, 0.024, 0.036, 0.010, st, r)     # hook
    box(x, 0.800, 0.210, 0.024, 0.030, 0.190, st, r)                                                       # safety arm
box(0, 2.115, 0, 0.350, 0.036, 0.030, st, r); box(0, 0.034, -0.31, 0.350, 0.030, 0.034, st, r)

# dumbbells
d = at(-1.78, 0, 1.26)
for y in (0.28, 0.70, 1.12): box(0, y, 0, 0.20, 0.018, 0.56, st, d)
for z in (-0.54, 0.54):
    for x in (-0.175, 0.175): box(x, 0.64, z, 0.022, 0.64, 0.022, st, d)
    box(0, 1.26, z, 0.19, 0.020, 0.020, st, d)
for i in range(3):
    for j in range(-2, 2):
        k = 0.066 + 0.008*(2-i) + 0.004*j; y, z = 0.298 + 0.42*i + k, 0.262*j + 0.131
        rod(-0.12, 0.12, 0.018, st, d, y, z, 14)
        for x in (-0.115, 0.115): lathe([(-0.058,0),(-0.058,k-0.010),(-0.048,k),(0.048,k),(0.058,k-0.010),(0.058,0)], iron, d, x, y, z, 28)

# kettlebells
for x, z, s, turn in ((0.88, 0.30, 1.25, 0.0), (0.50, 0.34, 0.95, 0.0)):
    k = at(x, 0, z, turn, s); ball(0.140, 0.135, (0.30, KETTLE), k); torus(0.094, 0.0215, 1.08, (0.30, KETTLE), k, 0.285)

# rings, on straps that go up to the ceiling
for x, turn in ((-0.41, 0.30), (0.17, -0.30)):
    g = at(x, 1.98, 1.90, turn); torus(0.150, 0.021, 1.0, (0.80, WOOD), g)
    box(0, 0.532, 0, 0.020, 0.382, 0.006, st, g); box(0, 0.33, 0.012, 0.030, 0.024, 0.014, iron, g)

out = os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../resources/objects/Gym/Gym.obj')
with open(out, 'w') as o:
    o.write('# Made by assets/gym/make_gym.py\no Gym\n')
    for k, d in (('v', v), ('vt', t), ('vn', n)): o.writelines(f'{k} ' + ' '.join(f'{c:g}' for c in x) + '\n' for x in d)
    o.write('s 1\n'); o.writelines('f ' + ' '.join('/'.join(map(str, c)) for c in x) + '\n' for x in f)
print(len(f), 'triangles,', os.path.getsize(out)//1024, 'kB')
