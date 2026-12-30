"""Writes resources/objects/Gym/Gym.obj, the gym from the website mockup as real geometry.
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

# the bar on the floor, loaded with the last merged deadlift: 210 kg = 20 + 2 * (25 + 25 + 25 + 20)
b = at(-0.16, 0.323, 1.42, -0.50); rod(-1.14, 1.14, 0.016, (0.62, STEEL), b)
for s in (-1, 1):
    rod(min(s*0.70, s*1.15), max(s*0.70, s*1.15), 0.027, (0.62, STEEL), b)
    for i in range(4): plate(s*(0.735 + i*0.078), 0.315 if i < 3 else 0.300, 0.034 if i < 3 else 0.028, (0.36, IRON), b)
    rod(s*1.035-0.020, s*1.035+0.020, 0.060, (0.62, STEEL), b)

# rack
r, st = at(1.40, 0, 0.62), (0.62, STEEL)
for x in (-0.36, 0.36):
    for z in (-0.36, 0.36): box(x, 1.16, z, 0.036, 1.16, 0.036, st, r)
    for y in (0.04, 2.30): box(x, y, 0, 0.034, 0.034, 0.33, st, r)
for z in (-0.36, 0.36): box(0, 2.30, z, 0.33, 0.030, 0.030, st, r)
rod(-0.66, 0.66, 0.017, st, r, 1.10, 0.43)
for x in (-0.50, 0.50): plate(x, 0.215, 0.050, (0.36, IRON), r, 1.10, 0.43)

# dumbbells
d = at(-1.78, 0, 0.98)
for y in (0.28, 0.70, 1.12): box(0, y, 0, 0.20, 0.018, 0.82, st, d)
for x in (-0.175, 0.175):
    for z in (-0.80, 0.80): box(x, 0.64, z, 0.022, 0.64, 0.022, st, d)
for i in range(3):
    for j in range(-3, 3):
        k = 0.062 + 0.008*(2-i) + 0.004*j; y, z = 0.302 + 0.42*i + k, 0.262*j + 0.13
        rod(-0.12, 0.12, 0.018, st, d, y, z, 14)
        for x in (-0.115, 0.115): lathe([(-0.055,0),(-0.055,k-0.010),(-0.045,k),(0.045,k),(0.055,k-0.010),(0.055,0)], (0.36, IRON), d, x, y, z, 28)

# kettlebells
for x, z, s, turn in ((1.10, 1.78, 1.25, 0.25), (0.74, 1.98, 0.95, -0.35)):
    k = at(x, 0, z, turn, s); ball(0.140, 0.135, (0.30, KETTLE), k); torus(0.094, 0.0215, 1.08, (0.30, KETTLE), k, 0.285)

# rings
for x in (-0.92, -0.32):
    g = at(x, 2.02, 0.95, 0.49); torus(0.150, 0.024, 1.0, (0.80, WOOD), g); box(0, 0.62, 0, 0.020, 0.45, 0.004, st, g)

out = os.path.join(os.path.dirname(os.path.abspath(__file__)), '../resources/objects/Gym/Gym.obj')
with open(out, 'w') as o:
    o.write('# Made by tools/make_gym.py\no Gym\n')
    for k, d in (('v', v), ('vt', t), ('vn', n)): o.writelines(f'{k} ' + ' '.join(f'{c:g}' for c in x) + '\n' for x in d)
    o.write('s 1\n'); o.writelines('f ' + ' '.join('/'.join(map(str, c)) for c in x) + '\n' for x in f)
print(len(f), 'triangles,', os.path.getsize(out)//1024, 'kB')
