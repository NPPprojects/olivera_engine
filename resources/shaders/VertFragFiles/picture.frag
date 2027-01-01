#version 330 core
precision highp float;
precision highp int;

// One picture, six rooms. Every room has the next room hanging on its far wall,
// and the last has the first. Each pixel works out which room it is in, then
// looks into that room with a ray and draws what it finds as engraved lines.
// Two things have colours of their own: the big monitors in the control room, which
// shows a real desktop, and the Journey room, a night drawn in pale lines on dark.

uniform vec2  uRes;    // canvas size in device pixels
uniform vec4  uPlate;  // the picture on the sheet: centre x, y and half width, half height, in device pixels
uniform vec2  uJit;    // sub-pixel offset, for smoothing a still picture
uniform float uPxr;    // device pixels per CSS pixel
uniform vec2  uWa;     // anchor point, in the coordinates of room uBase
uniform vec2  uPa;     // where the anchor sits on screen (screen half-height = 1)
uniform vec2  uDc;     // room units per screen unit at the anchor (complex)
uniform vec2  uAl;     // twist: (1, 0) is straight, (1, -BETA) is Print Gallery
uniform float uBase;   // room of the anchor
uniform vec2  uCam;    // viewer's head movement, in metres
uniform float uT;      // seconds, for the few things that move
uniform vec3  uHole;   // hole in the paper: x, y, radius (screen units)
uniform vec3  uThing, uThingHalf; // the thing in the gym under the pointer, its box in the room
uniform float uThingOn;  // how strongly everything else steps back
uniform vec2  uHover;  // room under the pointer (-1 for none), strength
uniform vec2  uPass;   // how solid the things in front of the picture are: room behind you, this room
uniform float uTone;   // 1 = plain tones for the ASCII copy, 0 = engraved
uniform float uLine;   // line spacing in CSS pixels
uniform float uBake;   // 1 while drawing the shadow sheet
uniform sampler2D uShade; // shadows on walls, floor and ceiling: a row for every room, 5 surfaces across
uniform sampler2D uDesk;  // the desktop on the big monitor, 1280 x 800 with mipmaps, uploaded without a flip: its first row is the top, at v = 0
uniform float uDeskOn;    // 1 when there is a desktop, 0 shows a drawing of one
uniform sampler2D uEngine; // the same for the monitor on the right, which shows the engine at work
uniform float uEngineOn;

// The two hands of the Journey room and what they hold, drawn by assets/hands/room.py. See handsAt()
uniform sampler2D uLines, uForm, uDepth, uKind;
uniform float uHands;     // 0 until they are there, then up to 1. Until then plainer ones out of map() hold the glasses
uniform vec4  uHandsBox;  // left, bottom, width and height of what they show, in units of the picture on the wall
uniform vec4  uLens;      // the right lens: its middle and half its size, in metres

// What moves while the rest of the picture stands still would leave ghosts in a picture that is an average of many. So a
// program of its own, with LIVE defined, draws the flame and the lightning over the finished picture, every frame
uniform float uFlame;     // 1 if this program draws the flame
uniform vec3  uBolts[12]; // what the smith's six bare wires do, two each: which shapes, seconds since it began (below 0 for nothing), how long it lasts

// The ball of fire. z is measured from the far wall and y from the floor
uniform float uBallRoom;  // the room it's in, -1 for none
uniform vec3  uBall;      // where, in metres
uniform vec3  uBallMove;  // metres per second
uniform float uBallSize;  // radius in metres, 0 once it has burst
uniform float uBallLight; // how strong its light is
uniform float uBurst;     // seconds since it burst, -1 before that
// Even with no ball about, all this costs a tenth more time. A program with NO_BALL defined leaves it out and draws the same.
#ifdef NO_BALL
#define BALL false
#else
#define BALL (uBallRoom > -0.5 && uBallLight > 0.0)
#endif

out vec4 outColor;

const float PI   = 3.14159265359;
const float LS   = 1.10903548890;   // each room is this much deeper in, as a logarithm
const float S    = 0.32987700;      // e^-LS: each room is about a third of the last

// The rooms, in the order in which they hang inside each other: also in PictureOrder.h, and in the website's src/rooms.js
const int   LIBRARY = 0, GYM = 1, WORKSHOP = 2, WORK = 3, CONTROL = 4, JOURNEY = 5, ROOMS = 6;
const float NR   = float(ROOMS);
bool isRoom(float room, int name){ return int(room + 0.5) == name; }

// the picture's edges, measured from the point everything shrinks towards
const vec2  VMIN = vec2(-1.04, -0.70);
const vec2  VMAX = vec2( 0.96,  0.62);

const float W    = 3.60;            // metres of far wall per picture unit
const float D    = 5.00;            // metres from the viewer to the far wall
const float RX   = 2.00;            // half the room's width
const float Y0   = -1.28;           // floor
const float Y1   = 1.62;            // ceiling
const float ZM   = 3.00;            // how far from the far wall the shadow sheet reaches
const float TILE = 448.0;           // size of one surface on the shadow sheet

const vec3 PAPER = vec3(0.905, 0.900, 0.872), INK = vec3(0.075, 0.070, 0.062);
const vec3 NIGHT = vec3(0.031, 0.039, 0.063), EARTH = vec3(0.114, 0.110, 0.106);        // the Journey room
const vec3 PALE  = vec3(0.957, 0.925, 0.871), EMBER = vec3(0.878, 0.569, 0.184);
const vec3 ICE   = vec3(0.690, 0.882, 1.000);
const vec3 FIRE  = vec3(0.0, 0.27, 2.12);                                               // where its flame burns
const vec3 LENS  = vec3(0.325, 0.77, 1.78);                                             // the middle of a lens, until uLens knows better

int   gRoom;
float gPx;                          // room units per device pixel
vec3  gGround, gLine;               // what the last look() drew on, and with
float gT;                           // how far away it was
float gThing = 0.0;                 // 1 on the thing under the pointer

vec2 cmul(vec2 a, vec2 b){ return vec2(a.x*b.x - a.y*b.y, a.x*b.y + a.y*b.x); }
vec2 cdiv(vec2 a, vec2 b){ return vec2(dot(a,b), a.y*b.x - a.x*b.y) / dot(b,b); }
mat2 rot(float a){ float c = cos(a), s = sin(a); return mat2(c, s, -s, c); }

float hash1(float n){ return fract(sin(n*127.1)*43758.5453); }
float hash2(vec2 p){ p = fract(p*vec2(123.34, 456.21)); p += dot(p, p + 45.32); return fract(p.x*p.y); }
float noise(vec2 p){
  vec2 i = floor(p), f = fract(p); f = f*f*(3.0 - 2.0*f);
  return mix(mix(hash2(i), hash2(i + vec2(1,0)), f.x),
             mix(hash2(i + vec2(0,1)), hash2(i + vec2(1,1)), f.x), f.y);
}

// 1 on the edge of the picture, smaller inside, larger outside
float rectNorm(vec2 w){
  return max(max(w.x/VMAX.x, w.x/VMIN.x), max(w.y/VMAX.y, w.y/VMIN.y));
}

// ---------------------------------------------------------------- shapes

float sdBox(vec3 p, vec3 b){ vec3 q = abs(p) - b; return length(max(q, 0.0)) + min(max(q.x, max(q.y, q.z)), 0.0); }
float sdRBox(vec3 p, vec3 b, float r){ return sdBox(p, b - r) - r; }
float sdCyl(vec2 q, float ax, float r, float h){ vec2 d = vec2(length(q) - r, abs(ax) - h); return min(max(d.x, d.y), 0.0) + length(max(d, 0.0)); }
float sdCaps(vec3 p, vec3 a, vec3 b, float r){ vec3 pa = p - a, ba = b - a; float h = clamp(dot(pa, ba)/dot(ba, ba), 0.0, 1.0); return length(pa - ba*h) - r; }
float sdCone(vec3 p, vec3 a, vec3 b, float r1, float r2){ vec3 pa = p - a, ba = b - a; float h = clamp(dot(pa, ba)/dot(ba, ba), 0.0, 1.0); return (length(pa - ba*h) - mix(r1, r2, h))*0.92; }
float sdTorus(vec2 q, float ax, float R, float r){ return length(vec2(length(q) - R, ax)) - r; }
float sdEll(vec3 p, vec3 r){ float k0 = length(p/r), k1 = length(p/(r*r)); return k0*(k0 - 1.0)/max(k1, 1e-4); }
float smin(float a, float b, float k){ float h = max(k - abs(a - b), 0.0)/k; return min(a, b) - h*h*k*0.25; }

void add(inout vec2 r, float d, float id){ if (d < r.x) r = vec2(d, id); }

// Heights are measured from the floor, z from the far wall towards the viewer.

// The library: stairs, books and readers, but not everybody agrees on which way is down. Everything in it is in a group of its
// own with its own gravity, and only one group at a time is worked out, turned the right way up. So they can all share one
// flight of stairs and one wooden figure. First the flights, then plain boxes, which are landings and bookcases, then the
// figures, the ladder, the lectern, the books on the floor, and the desk
const float RUN = 0.135, RISE = 0.120;
const int FLIGHTS = 4, BOXES = 10, READERS = 13, GROUPS = 17;
const vec3 GC[GROUPS - FLIGHTS] = vec3[GROUPS - FLIGHTS](
  vec3(-1.57,0.45,0.79), vec3(1.72,1.53,0.295), vec3(-1.55,2.60,0.32), vec3(1.70,2.45,0.70), vec3(0.25,2.58,0.14), vec3(1.72,1.34,1.98),
  vec3(-1.43,0.99,1.30), vec3(-1.01,2.50,0.32), vec3(1.19,2.03,0.70), vec3(-1.81,1.12,2.06), vec3(0.72,0.36,1.98), vec3(1.08,0.112,1.98), vec3(1.645,2.08,1.55));
const vec3 GH[GROUPS - FLIGHTS] = vec3[GROUPS - FLIGHTS](
  vec3(0.43,0.03,0.79), vec3(0.28,0.03,0.30), vec3(0.03,0.31,0.25), vec3(0.31,0.03,0.25), vec3(0.50,0.32,0.12), vec3(0.28,0.33,0.12),
  vec3(0.27,0.53,0.27), vec3(0.53,0.32,0.20), vec3(0.32,0.53,0.20), vec3(0.19,1.13,0.19), vec3(0.24,0.37,0.21), vec3(0.15,0.12,0.16), vec3(0.37,0.31,0.21));
int gGroup = 0;                       // the group map() looked at last
int gOnly = -1;                       // a ray goes through one group after the other, and then only that one counts
bool gRails = false;                  // the balustrades are in map() for the shadow sheet only, see rails()

bool gFront = false;                  // only what can stand in front of the picture: the first flight

// The figure on a landing throws its shadow on it. -1 for none, the other things only have shadows on the walls
int over(int k){ return k == 4 ? 10 : (k == 6 ? 11 : (k == 7 ? 12 : -1)); }
vec3 upOf(int k){ return k == 2 || k == 6 || k == 11 ? vec3(1,0,0) : (k == 3 || k == 7 || k == 8 || k == 12 ? vec3(0,-1,0) : (k == 9 || k == 16 ? vec3(-1,0,0) : vec3(0,1,0))); }

// A place on a flight: along it, up, and across it. n: how many steps, and wide: half its width
vec3 onFlight(vec3 p, int k, out float n, out float wide){
  n = 4.0; wide = 0.25;
  if (k == 0){ wide = 0.28; return vec3(-0.60 - p.x, p.y, p.z - 1.28); }
  if (k == 1){ n = 13.0; return vec3(2.35 - p.z, p.y, p.x - 1.72); }
  if (k == 2) return vec3(p.y - 1.75, p.x + 2.0, p.z - 0.32);
  return vec3(p.x - 0.85, 2.90 - p.y, p.z - 0.70);
}

// As thick everywhere, so there are steps on its underside too
vec2 flight(vec3 q, float n, float wide, bool open){
  float i = clamp(floor((q.x*RUN + q.y*RISE)/(RUN*RUN + RISE*RISE)), 0.0, n - 1.0), d = 1e3;
  float more = q.x*RUN + q.y*RISE - (i + 0.5)*(RUN*RUN + RISE*RISE) > 0.0 ? 1.0 : -1.0;              // the nearest step, and the one next to it
  for (int k = 0; k < 2; k++){
    float j = clamp(i + float(k)*more, 0.0, n - 1.0);
    d = min(d, sdBox(q - vec3((j + 0.5)*RUN, (j + 1.0)*RISE - 0.085, 0.0), vec3(0.5*RUN + 0.004, 0.085, wide)));
  }
  vec2 r = vec2(d, 70.0); if (!gRails) return r;
  float z = (open ? -q.z : abs(q.z)) - wide + 0.022; i = clamp(floor(q.x/RUN), 0.0, n - 1.0);
  add(r, max(length(vec2(q.x - (i + 0.5)*RUN, z)) - 0.0085, abs(q.y - (i + 1.0)*RISE - 0.15) - 0.16), 71.0);
  float l = length(vec2(RUN, RISE)); vec2 way = vec2(RUN, RISE)/l, o = q.xy - vec2(0.5*RUN, RISE + 0.315);
  add(r, length(vec3(o - way*clamp(dot(o, way), 0.0, (n - 1.0)*l), z)) - 0.019, 71.0);
  return r;
}

// A wooden lay figure that reads. Its feet are at 0, it looks along z, and with a stride it walks
vec2 figure(vec3 q, float stride){
  float way = sdCaps(q, vec3(0.0,0.35,0.08), vec3(0.0,1.35,0.08), 0.46); if (way > 0.20 && !gRails) return vec2(way, 1.0);
  float side = q.x < 0.0 ? -1.0 : 1.0; vec3 a = vec3(abs(q.x), q.yz), l = a;
  l.z -= side*stride*max(0.88 - q.y, 0.0); l.y -= stride*0.30*max(-side, 0.0)*step(q.y, 0.7)*max(0.6 - q.y, 0.0);
  float b = 0.775 - q.y, g = q.y - 0.93;                          // at least as far away as what isn't worked out
  if (q.y > 0.68){
    b = sdEll(q - vec3(0.0, 1.560, 0.035), vec3(0.092, 0.125, 0.105));
    b = min(b, sdCaps(q, vec3(0,1.36,0), vec3(0,1.45,0.01), 0.042));
    float t = sdEll(q - vec3(0.0, 1.20, 0.0), vec3(0.185, 0.195, 0.115));
    b = min(b, smin(t, sdEll(q - vec3(0.0, 0.915, 0.0), vec3(0.150, 0.125, 0.115)), 0.05));
    b = min(b, length(a - vec3(0.215, 1.315, 0.0)) - 0.062);
    b = min(b, sdCone(a, vec3(0.225,1.30,0.0), vec3(0.270,1.055,0.08), 0.052, 0.038));
    b = min(b, length(a - vec3(0.270, 1.05, 0.08)) - 0.046);
    b = min(b, sdCone(a, vec3(0.270,1.05,0.08), vec3(0.120,1.08,0.300), 0.040, 0.030));
  }
  if (q.y < 1.05){
    g = sdCone(l, vec3(0.085,0.84,0.0), vec3(0.092,0.47,-0.01), 0.078, 0.052);
    g = min(g, length(l - vec3(0.092, 0.465, -0.01)) - 0.056);
    g = min(g, sdCone(l, vec3(0.092,0.46,-0.01), vec3(0.096,0.08,-0.01), 0.053, 0.034));
    g = min(g, sdEll(l - vec3(0.100, 0.035, 0.045), vec3(0.048, 0.036, 0.115)));
  }
  vec2 r = vec2(min(b, g*(1.0 - 0.35*stride)), 1.0);
  if (q.y < 0.68) return r;
  // an open book in its hands
  vec3 k = vec3(a.x, a.y - 1.115, a.z - 0.330); k.yz = rot(0.75)*k.yz; k.xy = rot(-0.22)*k.xy;
  add(r, sdBox(k - vec3(0.105, 0.0, 0.0), vec3(0.105, 0.012, 0.135)), 74.0);
  return r;
}

float openBook(vec3 q, float s){ q.x = abs(q.x); q.xy = rot(-0.16)*q.xy; return sdBox(q - vec3(0.5*s, 0.012, 0.0), vec3(0.5*s, 0.014, 0.66*s)); }

// The box around a group. A flight is a slanted slab in its own box
float groupAway(vec3 p, int i){
  if (i >= FLIGHTS) return sdBox(p - GC[i - FLIGHTS], GH[i - FLIGHTS]);
  float n, wide, more = gRails ? 0.35 : 0.0; vec3 q = onFlight(p, i, n, wide);
  vec3 lo = vec3(-0.005, RISE - 0.175, -wide), hi = vec3(n*RUN + 0.005, n*RISE + 0.005 + more, wide);
  return max(sdBox(q - 0.5*(lo + hi), 0.5*(hi - lo)), abs((q.y*RUN - q.x*RISE)/0.18062 + 0.0185 - 0.5*more) - 0.112 - 0.5*more);
}

vec2 mapGallery(vec3 p){
  int k = gOnly; vec2 r = vec2(1e3, 70.0);
  if (k < 0){
    float best = 1e3, rest = 1e3; k = 0;
    for (int i = 0; i < GROUPS; i++){ float d = groupAway(p, i); if (d < best){ rest = best; best = d; k = i; } else rest = min(rest, d); }
    gGroup = k; if (best > 0.25) return vec2(best, 70.0);
    r.x = max(rest, 0.0) + 0.02;                                             // nothing comes closer to the side of its box than that
  }
  gGroup = k;
  if (k < FLIGHTS){ float n, wide; vec3 q = onFlight(p, k, n, wide); add(r, flight(q, n, wide, k == 2).x, 70.0); }
  else if (k < BOXES) add(r, sdBox(p - GC[k - FLIGHTS], GH[k - FLIGHTS]), k < 8 ? 70.0 : 72.0);
  else if (k < READERS){
    vec3 q; if (k == 10){ q = p - vec3(-1.47, 0.48, 1.26); q.xz = rot(0.75)*q.xz; }
    else q = k == 11 ? vec3(p.z - 0.32, p.x + 1.52, p.y - 2.50) : vec3(p.z - 0.70, 2.54 - p.y, p.x - 1.19);
    vec2 f = figure(q/0.60, k == 10 ? 0.0 : 0.32); add(r, f.x*0.60, f.y);
  } else if (k == 13){
    vec3 q = p - vec3(-1.66, 0.0, 2.06); q.xy = rot(-0.125)*q.xy; q.z = abs(q.z);           // a ladder
    float y = q.y - 0.18*clamp(floor(q.y/0.18 + 0.5), 1.0, 12.0);
    add(r, min(sdBox(vec3(q.x, q.y - 1.12, q.z - 0.165), vec3(0.022, 1.12, 0.014)), max(length(vec2(q.x, y)) - 0.012, q.z - 0.165)), 73.0);
  } else if (k == 14){
    vec3 q = p - vec3(0.72, 0.0, 1.98); q.xz = rot(-0.30)*q.xz;                // a lectern
    float s = min(sdCyl(q.xz, q.y - 0.26, 0.022, 0.26), sdCyl(q.xz, q.y - 0.020, 0.115, 0.020));
    s = min(s, length(q - vec3(0.0, 0.30, 0.0)) - 0.042);
    vec3 b = q - vec3(0.0, 0.56, 0.0); b.yz = rot(-0.55)*b.yz;
    add(r, min(s, sdBox(b, vec3(0.20, 0.012, 0.145))), 73.0); add(r, openBook(b - vec3(0.0, 0.012, 0.0), 0.165), 74.0);
  } else if (k == 15){
    vec3 h = p - vec3(1.08, 0.0, 1.98); float y = clamp(floor(h.y/0.045), 0.0, 4.0); h.xz = rot(0.9*sin(y*2.3))*h.xz; h.x -= 0.012*sin(y*5.0);
    add(r, sdBox(vec3(h.x, h.y - (y + 0.5)*0.045, h.z), vec3(0.085, 0.0205, 0.115))*0.9, 72.5);
  } else {
    vec3 q = p - vec3(1.56, 2.08, 1.55);                                       // a desk and a lamp
    add(r, min(sdBox(q, vec3(0.016, 0.30, 0.20)), sdBox(vec3(q.x - 0.22, abs(q.y) - 0.265, q.z), vec3(0.22, 0.014, 0.17))), 73.0);
    add(r, openBook(vec3(q.y + 0.08, -q.x - 0.012, q.z), 0.10), 74.0);
    vec2 s = vec2(length(q.yz - vec2(0.19, -0.06)), -q.x);
    add(r, min(max(s.x - 0.010, abs(s.y - 0.13) - 0.13), max(s.x - 0.055, abs(s.y - 0.02) - 0.012)), 71.0);
    add(r, max(abs(s.x - 0.105 + (s.y - 0.20)*0.55)*0.87 - 0.006, abs(s.y - 0.245) - 0.055), 75.0);
    add(r, length(s - vec2(0.0, 0.245)) - 0.030, 26.0);
  }
  return r;
}

float barbell(vec3 q){                // along x, with two plates on both ends
  float ax = abs(q.x), d = sdCyl(q.yz, q.x, 0.017, 0.60);
  for (int i = 0; i < 2; i++){
    float x = 0.468 + float(i)*0.056, pl = sdCyl(q.yz, ax - x, 0.225 - 0.030*float(i), 0.020) - 0.005;
    d = min(d, max(pl, -sdCyl(q.yz, ax - (x + 0.026), 0.165 - 0.030*float(i), 0.012)));
  }
  return min(d, sdCyl(q.yz, ax - 0.560, 0.040, 0.014));
}

float kettle(vec3 q, float s){
  q /= s;
  float d = length(q - vec3(0.0, 0.135, 0.0)) - 0.140;
  d = max(d, -(q.y - 0.004));
  vec3 h = q - vec3(0.0, 0.285, 0.0);
  float t = length(vec2(length(vec2(h.x, h.y*0.92)) - 0.094, h.z)) - 0.0215;
  d = smin(d, t, 0.035);
  return d*s*0.95;
}

vec2 mapGym(vec3 p){
  vec2 r = vec2(1e3, 0.0);
  // Where the bench press, the squat rack and the rings are is also in docs/GYM.md of the website.
  // Far away from one of them, the distance to a box around it will do.
  float away = sdBox(p - vec3(-0.70, 0.57, 1.62), vec3(0.72, 0.60, 0.72));
  if (away > 0.30) add(r, away, 12.0);
  else {
  // the bench press: x along the bar, z from the head to the feet
  vec3 q = p - vec3(-0.78, 0.0, 1.50); q.xz = vec2(dot(q.xz, vec2(0.700, -0.714)), dot(q.xz, vec2(0.714, 0.700)));
  float ax = abs(q.x);
  add(r, barbell(q - vec3(0.0, 0.90, 0.0)), 15.0);
  add(r, sdRBox(q - vec3(0.0, 0.435, 0.40), vec3(0.150, 0.042, 0.56), 0.030), 2.0);
  float bn = sdBox(vec3(ax - 0.335, q.y - 0.46, q.z + 0.045), vec3(0.028, 0.46, 0.028));
  bn = min(bn, sdBox(vec3(ax - 0.335, q.y - 0.870, q.z - 0.010), vec3(0.024, 0.012, 0.050)));
  bn = min(bn, sdBox(vec3(ax - 0.335, q.y - 0.895, q.z - 0.050), vec3(0.024, 0.032, 0.010)));
  bn = min(bn, sdBox(vec3(q.x, q.y - 0.030, q.z + 0.045), vec3(0.335, 0.028, 0.030)));
  bn = min(bn, sdBox(q - vec3(0.0, 0.365, 0.38), vec3(0.028, 0.028, 0.46)));
  bn = min(bn, sdBox(q - vec3(0.0, 0.200, 0.80), vec3(0.028, 0.190, 0.028)));
  bn = min(bn, sdBox(q - vec3(0.0, 0.200, -0.045), vec3(0.028, 0.190, 0.028)));
  bn = min(bn, sdBox(q - vec3(0.0, 0.028, 0.80), vec3(0.220, 0.026, 0.030)));
  add(r, bn, 12.0);
  }
  away = sdBox(p - vec3(1.35, 1.08, 1.72), vec3(0.65, 1.09, 0.46));
  if (away > 0.30) add(r, away, 12.0);
  else {
  // the squat rack: x along the bar, z towards the one who squats
  vec3 k = p - vec3(1.35, 0.0, 1.70); k.xz = vec2(dot(k.xz, vec2(0.969, -0.247)), dot(k.xz, vec2(0.247, 0.969)));
  float ax = abs(k.x);
  add(r, barbell(k - vec3(0.0, 1.42, 0.085)), 15.0);
  float rk = sdBox(vec3(ax - 0.350, k.y - 1.08, k.z), vec3(0.036, 1.08, 0.036));
  rk = min(rk, sdBox(vec3(k.x, k.y - 2.115, k.z), vec3(0.350, 0.036, 0.030)));
  rk = min(rk, sdBox(vec3(ax - 0.350, k.y - 0.034, k.z - 0.02), vec3(0.036, 0.032, 0.36)));
  rk = min(rk, sdBox(vec3(k.x, k.y - 0.034, k.z + 0.31), vec3(0.350, 0.032, 0.034)));
  rk = min(rk, sdBox(vec3(ax - 0.350, k.y - 1.387, k.z - 0.080), vec3(0.024, 0.014, 0.060)));
  rk = min(rk, sdBox(vec3(ax - 0.350, k.y - 1.415, k.z - 0.130), vec3(0.024, 0.036, 0.010)));
  rk = min(rk, sdBox(vec3(ax - 0.350, k.y - 0.800, k.z - 0.210), vec3(0.024, 0.030, 0.190)));
  add(r, rk, 12.0);
  }
  // dumbbells on the left wall
  away = sdBox(p - vec3(-1.78, 0.65, 1.26), vec3(0.26, 0.69, 0.62));
  if (away > 0.30) add(r, away, 12.0);
  else {
  vec3 s = p - vec3(-1.78, 0.0, 1.26);
  float sy = clamp(floor((s.y - 0.30)/0.42 + 0.5), 0.0, 2.0);
  vec3 sh = vec3(s.x, s.y - 0.30 - 0.42*sy, s.z);
  float rackd = sdBox(sh + vec3(0,0.02,0), vec3(0.20, 0.018, 0.56));
  rackd = min(rackd, sdBox(vec3(abs(s.x) - 0.175, s.y - 0.64, abs(s.z) - 0.54), vec3(0.022, 0.64, 0.022)));
  rackd = min(rackd, sdBox(vec3(s.x, s.y - 1.26, abs(s.z) - 0.54), vec3(0.19, 0.020, 0.020)));
  add(r, rackd, 12.0);
  float dz = clamp(floor((sh.z - 0.131)/0.262 + 0.5), -2.0, 1.0);
  float rad = 0.062 + 0.008*(2.0 - sy) + 0.004*dz;
  vec3 db = vec3(sh.x, sh.y - rad, sh.z - 0.262*dz - 0.131);
  float dd = sdCyl(db.yz, abs(db.x) - 0.115, rad, 0.052) - 0.006;
  dd = min(dd, sdCyl(db.yz, db.x, 0.018, 0.12));
  add(r, dd, 11.0);
  }
  // kettlebells
  add(r, kettle(p - vec3(0.88, 0.0, 0.30), 1.25), 13.0);
  add(r, kettle(p - vec3(0.50, 0.0, 0.34), 0.95), 13.0);
  // rings on straps
  vec3 g = p - vec3(-0.12, 1.98, 1.90); g.x = abs(g.x) - 0.29;
  vec3 h = vec3(g.x*0.955 + g.z*0.296, g.y, g.z*0.955 - g.x*0.296);
  add(r, sdTorus(h.xy, h.z, 0.150, 0.021), 14.0);
  add(r, sdBox(h - vec3(0.0, 0.62, 0.0), vec3(0.020, 0.45, 0.006)), 12.0);
  add(r, sdBox(h - vec3(0.0, 0.33, 0.012), vec3(0.030, 0.024, 0.014)), 11.0);     // the buckle
  return r;
}

float helm(vec3 q){
  float d = sdEll(q - vec3(0,0.03,0), vec3(0.150, 0.195, 0.180));
  d = max(d, -(q.y + 0.13));
  d = smin(d, sdCyl(q.xz*vec2(1.0,0.86), q.y + 0.10, 0.138, 0.055), 0.03);
  // brow, eye slit and breaths
  d = max(d, -sdBox(q - vec3(0.0, 0.020, 0.19), vec3(0.112, 0.0190, 0.10)));
  vec3 b = q - vec3(0.0, -0.085, 0.19); b.x = abs(b.x) - 0.045; b.x -= 0.024*clamp(floor(b.x/0.024 + 0.5), -1.0, 1.0);
  d = max(d, -sdBox(b, vec3(0.0062, 0.036, 0.10)));
  d = min(d, sdBox(q - vec3(0.0, -0.045, 0.172), vec3(0.008, 0.085, 0.014)));
  // crest
  float cr = max(abs(q.x) - 0.011, abs(length(q.yz - vec2(0.03, -0.01)) - 0.235) - 0.050);
  cr = max(cr, -(q.y - 0.06));
  d = min(d, cr*0.8);
  return d;
}

float armour(vec3 q){
  float d = sdEll(q - vec3(0.0, 1.27, 0.0), vec3(0.205, 0.235, 0.150));
  d = smin(d, sdEll(q - vec3(0.0, 1.05, 0.0), vec3(0.155, 0.130, 0.120)), 0.05);
  d = min(d, sdCyl(q.xz*vec2(0.92,1.05), q.y - 1.445, 0.085, 0.035));
  // skirt plates
  float sk = q.y - 0.86;
  float ly = clamp(floor(sk/0.075 + 0.5), -1.0, 1.0);
  float lr = 0.190 - 0.020*ly;
  d = min(d, (length(vec2(length(q.xz*vec2(0.92,1.12)) - lr, (sk - 0.075*ly)*0.72)) - 0.036)*0.8);
  // shoulders: three overlapping plates each
  vec3 a = vec3(abs(q.x), q.yz);
  for (int i = 0; i < 3; i++){
    float f = float(i);
    vec3 c = a - vec3(0.262 + 0.036*f, 1.395 - 0.068*f, 0.0);
    float e = max(sdEll(c, vec3(0.128 - 0.012*f, 0.115, 0.138 - 0.010*f)), -(c.y + 0.020));
    d = min(d, e);
  }
  // stand
  d = min(d, sdCyl(q.xz, q.y - 0.42, 0.024, 0.42));
  d = min(d, sdCyl(q.xz, q.y - 0.02, 0.215, 0.018) - 0.006);
  d = min(d, helm(q - vec3(0.0, 1.655, 0.0)));
  return d;
}

vec2 mapWorkshop(vec3 p){
  vec2 r = vec2(1e3, 0.0);
  vec3 q = p - vec3(-1.20, 0.0, 1.22); q.xz = rot(-0.34)*q.xz;
  float bs = length(q - vec3(0,0.95,0)) - 1.02;
  if (bs < 0.12) add(r, armour(q)*0.9, 21.0); else add(r, bs, 21.0);
  // bench
  vec3 b = p - vec3(1.38, 0.0, 1.02);
  float t = sdBox(b - vec3(0,0.80,0), vec3(0.42, 0.040, 0.90));
  t = min(t, sdBox(vec3(abs(b.x) - 0.36, b.y - 0.38, abs(b.z) - 0.82), vec3(0.042, 0.38, 0.042)));
  t = min(t, sdBox(b - vec3(0,0.20,0), vec3(0.36, 0.020, 0.82)));
  add(r, t, 22.0);
  // on the bench: a second helmet, unfinished, and pots
  vec3 m = b - vec3(-0.06, 1.045, 0.42); m.xz = rot(-0.75)*m.xz;
  add(r, helm(m*0.95)/0.95*0.9, 21.0);
  add(r, sdCyl(b.xz - vec2(0.16, -0.10), b.y - 0.92, 0.070, 0.080), 23.0);
  add(r, sdCyl(b.xz - vec2(-0.04, -0.26), b.y - 0.89, 0.052, 0.050), 23.0);
  vec3 br = b - vec3(0.16, 1.02, -0.10);
  add(r, sdCaps(br, vec3(0.0), vec3(0.05,0.20,0.03), 0.010), 22.0);
  add(r, sdCaps(br, vec3(0.01,0,0), vec3(-0.06,0.17,-0.02), 0.009), 22.0);
  // shield and sword on the right wall
  vec3 h = vec3(RX - p.x, p.y - 1.95, p.z - 0.98);
  float sd = max(length(h - vec3(-0.52,0,0)) - 0.66, length(h.yz) - 0.365);
  sd = max(sd, -(h.x - 0.0));
  float rim = sdTorus(h.yz, h.x - 0.05, 0.355, 0.026);
  add(r, sd, 24.0); add(r, rim, 21.0);
  add(r, length(h - vec3(0.12,0,0)) - 0.080, 21.0);
  vec3 w = p - vec3(1.735, 1.72, 0.060);
  float tp = 0.046*clamp((w.y + 0.58)/0.20, 0.0, 1.0);
  float bl = max(sdBox(w, vec3(0.050, 0.58, 0.022)), (abs(w.x) + abs(w.z)*2.2 - tp)/2.42);
  bl = min(bl, sdBox(w - vec3(0,0.60,0), vec3(0.150, 0.024, 0.026)));
  bl = min(bl, sdCaps(w, vec3(0,0.62,0), vec3(0,0.80,0), 0.021));
  bl = min(bl, length(w - vec3(0,0.845,0)) - 0.042);
  add(r, bl, 21.0);
  // lamp
  vec3 l = p - vec3(0.10, 2.46, 1.05);
  float cone = max(abs(length(l.xz) - (0.255 - 0.75*(l.y + 0.02))) - 0.010, abs(l.y - 0.10) - 0.135);
  add(r, cone*0.72, 25.0);
  add(r, sdCyl(l.xz, l.y - 0.34, 0.034, 0.110), 21.0);
  add(r, sdCyl(l.xz, l.y - 0.50, 0.007, 0.32), 21.0);
  add(r, length(l - vec3(0,-0.005,0)) - 0.062, 26.0);
  return r;
}

float phone(vec3 q, vec2 b){ return sdRBox(q, vec3(b, 0.034), 0.030); }
vec3 toPhone(vec3 p, out vec2 b){ b = vec2(0.215,0.445); vec3 q = p - vec3(-0.66,2.30,1.05); q.xy = rot(1.17 + 0.05*sin(uT*0.5))*q.xy; q.xz = rot(-0.30)*q.xz; return q; }

const float PILE[7] = float[7](11.0, 7.0, 14.0, 5.0, 9.0, 3.0, 6.0);

vec2 mapWork(vec3 p){                 // a hen, a table of poker chips, and a phone held up to the stars
  vec2 r = vec2(1e3, 0.0);
  vec3 c = p - vec3(-1.30, 0.0, 1.28); c.xz = rot(-0.35)*c.xz;
  float cr = sdBox(c - vec3(0.0, 0.235, 0.0), vec3(0.31, 0.235, 0.27));
  cr = max(cr, -sdBox(vec3(abs(c.x) - 0.0, abs(c.y - 0.235) - 0.075, c.z - 0.27), vec3(0.262, 0.045, 0.022)));
  add(r, cr, 22.0);
  vec3 h = (c - vec3(0.0, 0.47, 0.0))/1.30;
  if (length(h - vec3(0.02, 0.30, 0.0)) < 0.55){
    float b = sdEll(h - vec3(-0.02, 0.235, 0.0), vec3(0.205, 0.145, 0.140));
    b = smin(b, sdCone(h, vec3(0.10, 0.27, 0.0), vec3(0.185, 0.455, 0.0), 0.098, 0.052), 0.07);
    b = smin(b, length(h - vec3(0.195, 0.478, 0.0)) - 0.062, 0.03);
    b = smin(b, sdCone(h, vec3(-0.15, 0.27, 0.0), vec3(-0.30, 0.43, 0.0), 0.085, 0.026), 0.07);
    vec3 w = vec3(h.xy, abs(h.z));
    b = min(b, sdEll(w - vec3(-0.045, 0.245, 0.120), vec3(0.135, 0.085, 0.045)));
    add(r, b*1.30*0.9, 51.0);
    float k = sdCone(h, vec3(0.245, 0.474, 0.0), vec3(0.312, 0.458, 0.0), 0.022, 0.003);
    k = min(k, length(h - vec3(0.232, 0.538, 0.0)) - 0.022); k = min(k, length(h - vec3(0.200, 0.552, 0.0)) - 0.026); k = min(k, length(h - vec3(0.164, 0.540, 0.0)) - 0.021);
    k = min(k, sdEll(h - vec3(0.240, 0.420, 0.0), vec3(0.014, 0.030, 0.012)));
    k = min(k, sdCaps(w, vec3(0.0, 0.0, 0.055), vec3(-0.01, 0.12, 0.055), 0.011));
    k = min(k, sdCaps(w, vec3(0.0, 0.006, 0.055), vec3(0.065, 0.006, 0.075), 0.009));
    add(r, k*1.30*0.9, 52.0);
  } else add(r, (length(h - vec3(0.02, 0.30, 0.0)) - 0.42)*1.30, 51.0);
  vec3 t = p - vec3(1.27, 0.0, 1.18);
  float tb = sdCyl(t.xz, t.y - 0.70, 0.52, 0.028) - 0.006;
  tb = min(tb, sdCyl(t.xz, t.y - 0.35, 0.050, 0.34)); tb = min(tb, sdCyl(t.xz, t.y - 0.022, 0.27, 0.018) - 0.006);
  add(r, tb, 22.0);
  float ch = 1e3;
  if (length(t - vec3(0.0, 0.88, 0.0)) < 0.80) for (int i = 0; i < 7; i++){
    float a = float(i)*0.8976 + 0.3, H = PILE[i]*0.0135;
    vec2 q = t.xz - (i == 6 ? vec2(0.0) : vec2(cos(a), sin(a))*0.255);
    ch = min(ch, sdCyl(q, t.y - 0.735 - H, 0.094, H));
  } else ch = length(t - vec3(0.0, 0.88, 0.0)) - 0.60;
  add(r, ch, 53.0);
  vec2 b2; vec3 q = toPhone(p, b2); add(r, phone(q, b2), 44.0);
  return r;
}

// The small screen in the control room, above on the left
vec3 toScreen(vec3 p, out vec2 b){ b = vec2(0.36, 0.215); vec3 q = p - vec3(-1.54, 2.215, 0.86); q.xz = rot(0.42)*q.xz; return q; }

// Two big monitors, each other's mirror image: my desktop on the left, the engine on the right. Where they are is also in
// PictureWalk and PictureThings, because the page puts real things on top of them
const vec3 MON = vec3(-1.32, 1.47, 1.05); const vec2 MONB = vec2(0.68, 0.425);
vec3 toMonitor(vec3 p){ vec3 q = p - MON; q.xz = mat2(0.955336, 0.295520, -0.295520, 0.955336)*q.xz; return q; }

vec2 mapControl(vec3 p){
  vec2 r = vec2(1e3, 0.0);
  vec3 m = toMonitor(vec3(-abs(p.x), p.yz));                  // the glass is exactly at z = 0
  float ms = sdRBox(m + vec3(0.0, 0.0, 0.018), vec3(MONB + 0.020, 0.018), 0.008);
  add(r, ms, p.x < 0.0 ? 60.0 : 61.0);
  if (ms < 0.5){                                              // a bulge behind it, a neck and a foot on the desk
    float st = sdRBox(m + vec3(0.0, 0.02, 0.055), vec3(0.24, 0.17, 0.030), 0.02);
    st = min(st, sdRBox(m - vec3(0.0, -0.45, -0.085), vec3(0.070, 0.27, 0.012), 0.008));
    st = min(st, sdRBox(m - vec3(0.0, -0.700, 0.010), vec3(0.235, 0.010, 0.125), 0.008));
    add(r, st, 12.0);
  }
  if (p.x > 0.0) add(r, p.x + 0.40, 58.0);                    // everything on the other side is at least this far away
  else {
  add(r, 0.62 - p.x, 54.0);
  vec2 b; vec3 q = toScreen(p, b);
  add(r, sdRBox(q, vec3(b + 0.018, 0.022), 0.012), 54.0);
  add(r, sdCaps(q, vec3(0.0, 0.0, -0.03), vec3(0.0, 0.0, -0.55), 0.024), 12.0);              // on an arm from the wall
  add(r, sdCyl(p.xz - vec2(-1.74, 1.50), p.y - 0.815, 0.043, 0.055), 23.0);
  // the chair, pushed back, and low enough to see all of the monitor over it
  vec3 c = p - vec3(-0.78, 0.0, 1.98); float far = length(c - vec3(0.0, 0.48, 0.0)) - 0.62;
  if (far > 0.10) add(r, far, 58.0);
  else {
    c.xz = rot(0.95)*c.xz;
    float ce = sdRBox(c - vec3(0.0, 0.43, 0.0), vec3(0.225, 0.045, 0.215), 0.035);
    ce = min(ce, sdRBox(c - vec3(0.0, 0.76, 0.235 - 0.05*(c.y - 0.76)), vec3(0.200, 0.215, 0.032), 0.030));
    ce = min(ce, sdBox(c - vec3(0.0, 0.54, 0.245), vec3(0.030, 0.14, 0.014)));
    add(r, ce, 58.0);
    float cs = sdCyl(c.xz, c.y - 0.25, 0.026, 0.16);
    float an = atan(c.z, c.x); an = mod(an + 0.6283, 1.2566) - 0.6283; vec3 cl = vec3(length(c.xz)*cos(an), c.y, length(c.xz)*sin(an));
    cs = min(cs, sdCone(cl, vec3(0.0, 0.105, 0.0), vec3(0.255, 0.070, 0.0), 0.026, 0.017)); cs = min(cs, length(cl - vec3(0.262, 0.036, 0.0)) - 0.034);
    add(r, cs, 12.0);
  }
  }
  vec3 d = vec3(abs(p.x), p.yz);                              // a desk along both walls
  float ds = sdRBox(d - vec3(1.50, 0.735, 1.20), vec3(0.50, 0.026, 1.00), 0.012);
  ds = min(ds, sdBox(vec3(d.x - 1.07, d.y - 0.36, abs(d.z - 1.20) - 0.93), vec3(0.030, 0.35, 0.030)));
  add(r, ds, 22.0);
  vec3 k = d - vec3(1.30, 0.775, 1.52); k.x *= p.x > 0.0 ? 1.0 : -1.0; k.xz = rot(p.x > 0.0 ? -0.30 : 0.30)*k.xz;
  float kb = sdRBox(k, vec3(0.235, 0.014, 0.085), 0.008);
  add(r, kb, 57.0);
  add(r, sdEll(k - vec3(0.32, 0.0, p.x > 0.0 ? 0.02 : 9.0), vec3(0.036, 0.024, 0.056)), 12.0);
  add(r, sdRBox(p - vec3(1.70, 0.36, 2.02), vec3(0.17, 0.32, 0.24), 0.015), 59.0);
  return r;
}

bool gHands = false;                  // the drawn hands are there
bool gSolid = false;                  // for the shadows they throw, something of about their shape
bool gBare = false;                   // light without shadows
float sticks(vec3 p){                 // three of them, under the flame
  vec3 e = p - vec3(FIRE.x, 0.0, FIRE.z);
  float lg = length(e) - 0.24;
  if (lg < 0.05){ lg = sdCone(e, vec3(-0.150, 0.018, 0.050), vec3(0.060, 0.075, -0.020), 0.020, 0.014); lg = min(lg, sdCone(e, vec3(0.155, 0.018, 0.030), vec3(-0.050, 0.080, 0.000), 0.021, 0.014)); lg = min(lg, sdCone(e, vec3(0.020, 0.018, 0.110), vec3(-0.010, 0.085, -0.030), 0.019, 0.013)); }
  return lg;
}
vec2 mapHands(vec3 p){                // assets/hands/room.py puts them where they are, and these follow
  vec2 r = vec2(sticks(p), 66.0); if (!gSolid) return r;
  vec3 q = vec3(abs(p.x), p.yz); float d = sdTorus((q.xy - uLens.xy)*vec2(1.0, uLens.z/uLens.w), q.z - 1.48, uLens.z + 0.018, 0.022)*0.85;
  d = min(d, sdCaps(q, vec3(0.629, 1.132, 1.472), vec3(0.609, 1.124, 1.082), 0.030));
  if (p.x < 0.0){                                             // the magus
    d = min(d, sdCone(p, vec3(-1.634, 1.095, 1.930), vec3(-3.933, 0.345, 2.080), 0.487, 0.654));
    d = min(d, sdCone(p, vec3(-1.910, 1.223, 1.898), vec3(-1.164, 1.481, 1.643), 0.193, 0.223));
    d = min(d, sdCone(p, vec3(-1.110, 1.533, 1.657), vec3(-0.697, 1.414, 1.493), 0.095, 0.073));
    d = min(d, sdCone(p, vec3(-0.670, 1.414, 1.493), vec3(-0.644, 1.162, 1.460), 0.069, 0.053));
    d = min(d, sdCone(p, vec3(-1.338, 1.259, 1.745), vec3(-0.630, 1.097, 1.513), 0.111, 0.060));
    d = min(d, sdCone(p, vec3(-1.167, 1.665, 1.594), vec3(-0.474, 1.972, 1.346), 0.092, 0.048));
    d = min(d, sdCone(p, vec3(-1.299, 1.718, 1.601), vec3(-0.886, 2.118, 1.371), 0.082, 0.045));
  } else {                                                    // the smith
    d = min(d, sdCone(p, vec3(1.784, 0.962, 1.813), vec3(4.005, 0.365, 1.930), 0.259, 0.384));
    d = min(d, sdCone(p, vec3(1.850, 1.001, 1.805), vec3(1.317, 1.258, 1.686), 0.234, 0.262));
    d = min(d, sdCone(p, vec3(1.216, 1.428, 1.643), vec3(0.827, 1.494, 1.533), 0.158, 0.132));
    d = min(d, sdCone(p, vec3(0.801, 1.481, 1.526), vec3(0.658, 1.162, 1.467), 0.112, 0.066));
    d = min(d, sdCone(p, vec3(1.310, 1.064, 1.760), vec3(0.669, 1.097, 1.513), 0.150, 0.073));
    d = min(d, sdCone(p, vec3(1.180, 1.703, 1.832), vec3(1.545, 1.359, 2.083), 0.037, 0.042));
    d = min(d, sdCone(p, vec3(1.414, 0.326, 1.818), vec3(2.164, 0.502, 1.908), 0.037, 0.042));
  }
  add(r, d, 62.0); return r;
}

vec2 mapJourney(vec3 p){              // two hands that hold a pair of glasses, until the real ones are there
  if (gHands) return mapHands(p);
  vec2 r = vec2(1e3, 0.0);
  vec3 q = vec3(abs(p.x), p.y - 0.77, p.z - 1.78);
  // the Frame: round lenses, a thick rim
  float rim = sdTorus((q.xy - vec2(0.325, 0.0))*vec2(1.0, 1.04), q.z, 0.262, 0.036);
  float up = max(abs(length((q.xy - vec2(0.325, 0.0))*vec2(1.0, 1.04)) - 0.272) - 0.034, max(abs(q.z) - 0.032, 0.06 - q.y));
  float f = smin(rim, up*0.9, 0.03);
  f = smin(f, sdCaps(q, vec3(0.0, 0.098, 0.018), vec3(0.075, 0.072, 0.010), 0.030), 0.05);
  f = smin(f, sdRBox(q - vec3(0.585, 0.125, -0.020), vec3(0.048, 0.052, 0.045), 0.02), 0.05);
  f = min(f, sdRBox(q - vec3(0.610, 0.125, -0.36), vec3(0.018, 0.040, 0.34), 0.014));
  f = min(f, sdCone(q, vec3(0.610, 0.120, -0.69), vec3(0.600, -0.10, -0.95), 0.036, 0.026));
  add(r, f, 61.0);
  // one hand, seen twice in a mirror
  float side = p.x < 0.0 ? 62.0 : 63.0;
  if (length(q - vec3(1.30, -0.02, -0.05)) < 1.02){
    vec3 pq = q - vec3(1.085, 0.015, -0.035); pq.xy = rot(0.13)*pq.xy; pq.xz = rot(-0.22)*pq.xz;
    float b = sdRBox(pq, vec3(0.150, 0.178, 0.052), 0.050);                          // the back of the hand
    b = smin(b, sdCone(q, vec3(1.17, -0.02, -0.02), vec3(1.40, -0.08, -0.05), 0.108, 0.086), 0.08);
    b = smin(b, sdCone(q, vec3(1.40, -0.08, -0.05), vec3(1.66, -0.15, -0.08), 0.086, 0.100), 0.04);
    for (int i = 0; i < 4; i++){                              // fingers: the first two hold the rim, the others hang free
      float k = float(i), y = 0.165 - 0.100*k;
      vec3 A = vec3(0.985 + 0.012*k*(3.0 - k), y, -0.030), B, C, E;
      if (i == 0){ B = vec3(0.835, 0.250, 0.015); C = vec3(0.715, 0.235, 0.060); E = vec3(0.640, 0.190, 0.068); }
      else if (i == 1){ B = vec3(0.810, 0.085, 0.055); C = vec3(0.690, 0.095, 0.088); E = vec3(0.608, 0.070, 0.080); }
      else if (i == 2){ B = vec3(0.850, -0.075, 0.055); C = vec3(0.745, -0.110, 0.035); E = vec3(0.690, -0.120, -0.020); }
      else { B = vec3(0.895, -0.200, 0.045); C = vec3(0.815, -0.245, 0.020); E = vec3(0.775, -0.250, -0.030); }
      float g = sdCone(q, A, B, 0.050, 0.044); g = smin(g, sdCone(q, B, C, 0.045, 0.038), 0.012); g = smin(g, sdCone(q, C, E, 0.038, 0.031), 0.010);
      b = smin(b, g, 0.014);
    }
    float th = sdCone(q, vec3(1.08, 0.115, -0.090), vec3(0.880, 0.165, -0.130), 0.066, 0.050);  // the thumb is behind
    th = smin(th, sdCone(q, vec3(0.880, 0.165, -0.130), vec3(0.690, 0.135, -0.085), 0.050, 0.036), 0.02);
    b = smin(b, th, 0.04);
    // a sleeve, for now only a drawing of one
    float sl = sdCone(q, vec3(1.50, -0.108, -0.062), vec3(2.42, -0.35, -0.22), 0.150, 0.235);
    sl = max(sl, -sdCone(q, vec3(1.30, -0.06, -0.03), vec3(1.62, -0.14, -0.08), 0.118, 0.124));
    sl += 0.007*sin(q.x*34.0 + q.y*13.0)*smoothstep(1.52, 1.75, q.x);
    add(r, sl*0.8, side + 2.0);
    add(r, b*0.93, side);
  } else add(r, length(q - vec3(1.30, -0.02, -0.05)) - 0.90, side);
  add(r, sticks(p), 66.0);
  return r;
}

vec2 map(vec3 P){
  vec3 p = vec3(P.x, P.y - Y0, -P.z);
  if (gRoom == LIBRARY) return mapGallery(p);
  if (gRoom == GYM) return mapGym(p);
  if (gRoom == WORKSHOP) return mapWorkshop(p);
  if (gRoom == WORK) return mapWork(p);
  if (gRoom == CONTROL) return mapControl(p);
  return mapJourney(p);
}

// Boxes around the furniture, six for every room. The library has its own, see GC
const vec3 BC[ROOMS*6] = vec3[ROOMS*6](
  vec3(0.0,9.0,0.0), vec3(0.0,9.0,0.0), vec3(0.0,9.0,0.0), vec3(0.0,9.0,0.0), vec3(0.0,9.0,0.0), vec3(0.0,9.0,0.0),
  vec3(-0.78,0.57,1.49), vec3(1.35,1.08,1.72), vec3(-1.78,0.65,1.26), vec3(0.70,0.26,0.32), vec3(-0.12,2.37,1.90), vec3(-0.33,0.25,1.88),
  vec3(-1.20,1.00,1.22), vec3(1.38,0.66,1.02), vec3(1.88,1.95,1.00), vec3(0.10,2.62,1.05), vec3(1.735,1.87,0.07), vec3(0.0,9.0,0.0),
  vec3(-1.28,0.68,1.28), vec3(1.27,0.60,1.18), vec3(-0.66,2.30,1.05), vec3(0.0,9.0,0.0), vec3(0.0,9.0,0.0), vec3(0.0,9.0,0.0),
  vec3(-1.32,1.33,1.05), vec3(1.32,1.33,1.05), vec3(-1.50,0.43,1.20), vec3(1.50,0.43,1.22), vec3(-0.78,0.50,1.98), vec3(-1.62,2.215,0.55),
  vec3(0.0,0.77,1.40), vec3(-1.34,0.72,1.70), vec3(1.34,0.72,1.70), vec3(0.0,0.06,2.12), vec3(-0.99,0.93,1.89), vec3(0.99,0.86,1.68));
const vec3 BH[ROOMS*6] = vec3[ROOMS*6](
  vec3(0.01), vec3(0.01), vec3(0.01), vec3(0.01), vec3(0.01), vec3(0.01),
  vec3(0.60,0.59,0.61), vec3(0.65,1.09,0.45), vec3(0.26,0.69,0.62), vec3(0.42,0.33,0.24), vec3(0.48,0.57,0.08), vec3(0.42,0.27,0.42),
  vec3(0.46,1.06,0.46), vec3(0.50,0.74,0.97), vec3(0.18,0.44,0.44), vec3(0.36,0.38,0.36), vec3(0.20,0.78,0.10), vec3(0.01),
  vec3(0.56,0.70,0.50), vec3(0.56,0.62,0.56), vec3(0.54,0.44,0.20), vec3(0.01), vec3(0.01), vec3(0.01),
  vec3(0.72,0.60,0.30), vec3(0.72,0.60,0.30), vec3(0.54,0.46,1.04), vec3(0.54,0.46,1.06), vec3(0.42,0.52,0.42), vec3(0.40,0.27,0.60),
  vec3(0.68,0.34,0.62), vec3(0.78,0.44,0.40), vec3(0.78,0.44,0.40), vec3(0.20,0.07,0.14), vec3(1.03,1.26,0.86), vec3(1.03,0.90,0.65));

// The stretch of a ray worth walking along, or nothing
bool span(vec3 ro, vec3 rd, inout float t0, inout float t1){
  vec3 o = vec3(ro.x, ro.y - Y0, -ro.z), d = vec3(rd.xy, -rd.z);
  vec3 inv = 1.0/(d + vec3(lessThan(abs(d), vec3(1e-6)))*1e-5);
  float a = 1e9, b = -1e9;
  for (int i = 0; i < 6; i++){
    if (gRoom == JOURNEY && (gHands ? i != 3 : i > 3)) continue;
    vec3 m = (BC[gRoom*6 + i] - o)*inv, k = abs(inv)*BH[gRoom*6 + i];
    float n = max(max(m.x - k.x, m.y - k.y), m.z - k.z), f = min(min(m.x + k.x, m.y + k.y), m.z + k.z);
    if (f > max(n, 0.0)){ a = min(a, n); b = max(b, f); }
  }
  t0 = max(t0, a); t1 = min(t1, b);
  return t1 > t0;
}

vec3 normalAt(vec3 p, float e){
  vec3 n = vec3(0.0);
  for (int i = 0; i < 4; i++){
    vec3 k = 0.5773*(2.0*vec3((((i + 3) >> 1) & 1), ((i >> 1) & 1), (i & 1)) - 1.0);
    n += k*map(p + k*e).x;
  }
  return normalize(n);
}

// ---------------------------------------------------------------- lines

// Overlap of one device pixel with a line of half-width h at distance d
float bar(float d, float h){ return clamp(min(h, d + 0.5) - max(-h, d - 0.5), 0.0, 1.0); }

// Parallel lines that keep the same spacing on paper however far you zoom in:
// as they spread apart, new ones grow between them.
float hatch(float c, float g, float T){
  if (T <= 0.0) return 0.0;
  float sp = uLine*uPxr;
  float lod = clamp(-log2(max(g, 1e-7)*sp), -6.0, 14.0);
  float n = floor(lod), f = lod - n, k = exp2(n);
  float u = c*k, px = 1.0/(max(g, 1e-7)*k);
  float b = smoothstep(0.0, 1.0, f);
  float tot = T*px*0.5;
  float i1 = bar(abs(fract(u + 0.5) - 0.5)*px, tot/(1.0 + b));
  float i2 = bar(abs(fract(u) - 0.5)*px, tot*b/(1.0 + b));
  return max(i1, i2);
}

// Tone T as ink: one set of lines, and a second across it in the darks
float engrave(float T, float c1, float g1, float c2, float g2){
  T = clamp(T, 0.0, 1.0);
  T = max(0.0, (T - 0.045)/0.955);
  float T2 = 0.62*smoothstep(0.60, 0.97, T);
  float T1 = clamp(1.0 - (1.0 - T)/(1.0 - T2), 0.0, 1.0);
  float a = hatch(c1, g1, T1), b = hatch(c2, g2, T2);
  return max(1.0 - (1.0 - a)*(1.0 - b), smoothstep(0.95, 0.995, T));
}

// How fast a surface coordinate (direction a) changes per device pixel
float rate(vec3 a, vec3 n, vec3 r, float t){
  float nr = dot(n, r); nr = abs(nr) < 0.04 ? (nr < 0.0 ? -0.04 : 0.04) : nr;
  vec3 dx = vec3(1,0,0) - r*n.x/nr, dy = vec3(0,1,0) - r*n.y/nr;
  return t*W/D*gPx*length(vec2(dot(a, dx), dot(a, dy)));
}

float lineAt(float d, float g, float w){ return bar(d/max(g, 1e-7), w*0.5*uPxr); }

// ---------------------------------------------------------------- rays

// Where a ray goes in and out of a group of the library. o, d: as in map(), and inv: 1/d
vec3 over1(vec3 d){ return 1.0/(d + vec3(lessThan(abs(d), vec3(1e-6)))*1e-5); }
vec2 inBox(vec3 o, vec3 inv, vec3 c, vec3 h){ vec3 m = (c - o)*inv, k = abs(inv)*h; return vec2(max(max(m.x - k.x, m.y - k.y), m.z - k.z), min(min(m.x + k.x, m.y + k.y), m.z + k.z)); }
vec2 through(vec3 o, vec3 d, vec3 inv, int i, float more){
  if (i >= FLIGHTS) return inBox(o, inv, GC[i - FLIGHTS], GH[i - FLIGHTS] + 0.006 + more);
  float n, wide, high = gRails ? 0.35 : 0.0; vec3 q = onFlight(o, i, n, wide), e = onFlight(o + d, i, n, wide) - q;
  vec3 lo = vec3(-0.01, RISE - 0.18, -wide - 0.006) - more, hi = vec3(n*RUN + 0.01, n*RISE + 0.01 + high, wide + 0.006) + more;
  vec2 way = inBox(q, over1(e), 0.5*(lo + hi), 0.5*(hi - lo));
  float s = e.y*RUN - e.x*RISE, m = -(q.y*RUN - q.x*RISE + 0.18062*(0.0185 - 0.5*high)); s = 1.0/(abs(s) < 1e-6 ? 1e-6 : s); m *= s; s = abs(s)*0.18062*(0.114 + 0.5*high + more);
  return vec2(max(way.x, m - s), min(way.y, m + s));
}

float marchGallery(vec3 ro, vec3 rd, float L, float t0, float t1, out float edge){
  edge = 1e9; vec3 o = vec3(ro.x, ro.y - Y0, -ro.z), d3 = vec3(rd.xy, -rd.z), inv = over1(d3);
  float k = W/D*gPx, found = -1.0, near = 1e9, t = 0.0, end = -1.0, prev, low = 1e9, at = 0.0;      // near: how far away the nearest outline is
  int j = -1, hit = -1, many = gFront ? 1 : GROUPS;
  for (int i = 0; i < 110; i++){
    if (t > end){                                                // on to the next group
      if (low < edge){ edge = low; near = at; } low = prev = 1e9;
      while (t >= end && ++j < many){ vec2 way = through(o, d3, inv, j, 0.0); t = max(t0, way.x); end = min(t1, way.y); }
      if (j >= many) break; gOnly = j;
    }
    float d = mapGallery(o + d3*t).x, ratio = d/(k*t);
    if (d < 0.0006*t || ratio < 0.12){ found = t1 = t; hit = j; low = 1e9; end = -1.0; continue; }
    if (d > prev){ if (low < edge){ edge = low; near = at; } low = 1e9; } else if (ratio < low){ low = ratio; at = t; }
    prev = d; t += d/L*0.96;
  }
  if (found > 0.0 && near > found) edge = 1e9;
  gOnly = hit; return found;
}

// A thing only gets the shadow of who stands on it. The walls get all of them
float shadowGallery(vec3 p, vec3 l, float maxd){
  float s = 1.0; int keep = gOnly, from = 0, to = GROUPS; if (keep >= 0){ from = over(keep); to = from + 1; if (from < 0) return 1.0; }
  vec3 o = vec3(p.x, p.y - Y0, -p.z), d3 = vec3(l.xy, -l.z), inv = over1(d3);
  for (int j = from; j < to; j++){
    vec2 way = through(o, d3, inv, j, 0.05); float t = max(0.03, way.x), end = min(maxd, way.y); if (end <= t || s < 0.01) continue; gOnly = j;
    for (int i = 0; i < 26; i++){
      float d = mapGallery(o + d3*t).x; s = min(s, 9.0*d/t); t += clamp(d, 0.02, 0.35);
      if (s < 0.01 || t > end) break;
    }
  }
  gOnly = keep; return clamp(s, 0.0, 1.0);
}

float march(vec3 ro, vec3 rd, float L, float t0, float t1, out float edge){
  if (gRoom == LIBRARY) return marchGallery(ro, rd, L, t0, t1, edge);
  edge = 1e9;
  if (!span(ro, rd, t0, t1)) return -1.0;
  float t = t0, prev = 1e9, low = 1e9;
  float k = W/D*gPx;
  for (int i = 0; i < 84; i++){
    float d = map(ro + rd*t).x;
    float ratio = d/(k*t);
    if (d < 0.0006*t || ratio < 0.12) return t;
    if (d > prev){ edge = min(edge, low); low = 1e9; } else low = min(low, ratio);
    prev = d;
    t += d/L*0.96;
    if (t > t1) break;
  }
  edge = min(edge, low);
  return -1.0;
}

float shadow(vec3 p, vec3 l, float maxd){
  if (gRoom == LIBRARY) return shadowGallery(p, l, maxd);
  float t = 0.03, s = 1.0;
  for (int i = 0; i < 26; i++){
    float d = map(p + l*t).x;
    s = min(s, 9.0*d/t);
    t += clamp(d, 0.02, 0.35);
    if (s < 0.01 || t > maxd) break;
  }
  return clamp(s, 0.0, 1.0);
}

// The balustrades. Each one is a row of round rods in one plane, so where a ray meets that plane is all it takes: no walking
// along the ray, and however small they get, they turn to grey and don't flicker. ink, and how much of the pixel they cover
vec2 rails(vec3 ro, vec3 rd, float tmax){
  vec2 all_ = vec2(0.0); float front = 1e9;
  vec3 o = vec3(ro.x, ro.y - Y0, -ro.z), d3 = vec3(rd.xy, -rd.z);
  float l = length(vec2(RUN, RISE)); vec2 way = vec2(RUN, RISE)/l;
  for (int k = 0; k < (gFront ? 1 : FLIGHTS); k++){
    float n, wide; vec3 a = onFlight(o, k, n, wide), e = onFlight(o + d3, k, n, wide) - a; if (abs(e.z) < 1e-5) continue;
    vec3 fore = sqrt(vec3(e.x*e.x, pow(dot(e.xy, vec2(-way.y, way.x)), 2.0), e.y*e.y) + e.z*e.z)/abs(e.z);      // how much wider a rod looks on the plane
    for (int s = 0; s < 2; s++){
      if (k == 2 && s == 1) continue;                            // open on the side of the viewer
      float t = ((s == 0 ? -1.0 : 1.0)*(wide - 0.022) - a.z)/e.z; if (t < 1.9 || t > tmax) continue;
      vec2 q = a.xy + e.xy*t; float g = W/D*gPx*t;
      if (q.x < -0.1 || q.x > n*RUN + 0.1 || abs((q.y*RUN - q.x*RISE)/0.18062 - 0.21) > 0.15) continue;
      float i = clamp(floor(q.x/RUN), 0.0, n - 1.0), u = (q.x - (i + 0.5)*RUN)/fore.x, y = q.y - (i + 1.0)*RISE, r = 0.0085;
      vec2 c = vec2(0.0);                                        // ink and cover of this one
      if (y > 0.0 && y < 0.325 && abs(u) < 0.5*RUN/fore.x + g){
        float flat_ = smoothstep(0.35, 0.8, g*fore.x/RUN), b = mix(clamp(0.5 - (abs(u) - r)/g, 0.0, 1.0)*min(1.0, 2.0*r/g + 0.5), min(2.0*r*fore.x/RUN, 1.0), flat_);
        c = vec2(mix(0.80, max(lineAt(r - abs(u), g, 1.0), 0.85*smoothstep(-0.2, 0.8, u/r)), smoothstep(1.5, 3.0, 2.0*r/g/uPxr*1.0)), b);
      }
      float e1 = q.x*2.0 > n*RUN ? n - 1.0 : 0.0; vec2 m = vec2((q.x - (e1 + 0.5)*RUN)/fore.x, q.y - (e1 + 1.0)*RISE);      // the posts at the ends
      float h = m.y < 0.0 ? 1.0 : (m.y < 0.36 ? abs(m.x) - 0.019 : 1.0), ball = length(vec2(m.x, m.y - 0.385)) - 0.032; h = min(h, ball);
      vec2 v = q - vec2(0.5*RUN, RISE + 0.315); float along = dot(v, way), w = dot(v, vec2(-way.y, way.x))/fore.y;       // the rail
      float bar_ = max(abs(w) - 0.019, max(-along, along - (n - 1.0)*l));
      float d = min(h, bar_), cover = clamp(0.5 - d/g, 0.0, 1.0), x = h < bar_ ? m.x/0.022 : -w/0.019;
      if (cover > 0.0){ float ink = max(lineAt(abs(d), g, 1.5), hatch(h < bar_ ? m.y : along, g, 0.72*smoothstep(-0.25, 1.0, x))); c = vec2(mix(c.x, ink, cover), max(c.y, cover)); }
      if (c.y <= 0.0) continue;
      float sum = all_.y + c.y - all_.y*c.y;
      all_.x = (t < front ? c.x*c.y + all_.x*all_.y*(1.0 - c.y) : all_.x*all_.y + c.x*c.y*(1.0 - all_.y))/max(sum, 1e-4); all_.y = sum; front = min(front, t);
    }
  }
  return all_;
}

// ---------------------------------------------------------------- the ball of fire

// The picture on the far wall really is an opening. The next room goes on behind it: its z is this room's
// plus NEXT. So a ball in the room before or after this one shines in here too, through that opening.
const float NEXT = 3.35062;           // D - D*S
const vec3 HOT = vec3(1.000, 0.965, 0.840), GOLD = vec3(1.000, 0.800, 0.360), SOOT = vec3(0.300, 0.095, 0.025);

int   gBallAt = 9;                    // where the ball is seen from here: 0 in this room, 1 in the one before, -1 in the next, 9 nowhere near
vec3  gBall;                          // and its place, measured from this room
float gDim = 0.0;                     // the other lights seem weaker next to it
float gLit = 0.0;                     // the ball's light at this spot, and the way to it.
vec3  gTo;
float gNear = 0.0;                    // its light at this spot if nothing were in the way
float gWarm = 0.0;                    // how much of the light at this spot is the ball's

void findBall(){
  gBallAt = 9; gDim = 0.0; gWarm = 0.0; gLit = 0.0;
  if (uBallRoom < -0.5 || uBallLight <= 0.0) return;
  float d = mod(float(gRoom) - uBallRoom + 0.5, NR) - 0.5;
  if (d < 0.5) gBallAt = 0; else if (d < 1.5) gBallAt = 1; else if (d > NR - 1.5) gBallAt = -1; else return;
  vec3 b = uBall;
  if (uBurst >= 0.0) b += normalize(vec3(0.0, 1.35, 2.3) - b)*0.24*smoothstep(-0.03, 0.06, uBurst);   // the flames are in front of what it hit
  b.z += NEXT*float(gBallAt); gBall = vec3(b.x, b.y + Y0, -b.z);
  gDim = min(uBallLight, 1.0)*(gBallAt == 0 ? 1.0 : gBallAt == 1 ? 1.0 - smoothstep(0.0, 1.5, uBall.z) : smoothstep(1.7, NEXT, uBall.z));
}

float ballShadow(vec3 P, vec3 l, float L){   // as soft as a light of that size makes it
  float t1 = L - 0.11, s = 1.0, wide = 0.085/L, t = 0.02, was = 0.0, went = 0.0;
  // where the ray goes through the boxes around the furniture, the rest of the way is empty
  vec3 o = vec3(P.x, P.y - Y0, -P.z), d = vec3(l.xy, -l.z), inv = 1.0/(d + vec3(lessThan(abs(d), vec3(1e-6)))*1e-5);
  vec2 way[6];
  for (int i = 0; i < 6; i++){
    vec3 m = (BC[gRoom*6 + i] - o)*inv, k = abs(inv)*(BH[gRoom*6 + i] + 0.06);
    way[i] = vec2(max(max(m.x - k.x, m.y - k.y), m.z - k.z), min(min(m.x + k.x, m.y + k.y), min(m.z + k.z, t1)));
  }
  float end = 0.0; bool out_ = true;
  for (int i = 0; i < 22; i++){
    if (out_){                                                 // out of a box: on to the next one
      float next = 1e9; for (int j = 0; j < 6; j++) if (way[j].y > max(way[j].x, t + 1e-3)) next = min(next, way[j].x);
      if (next > 1e8) break;
      if (next > t){ t = next; went = 0.0; }
      for (int j = 0; j < 6; j++) if (way[j].x <= t) end = max(end, way[j].y);
      out_ = false;
    }
    float h = map(P + l*t).x, near = h, at = t;
    if (went > 0.0 && h > 0.0){                               // it came closest somewhere between this step and the last, not at either
      float y = (h*h + went*went - was*was)/(2.0*went); if (y > 0.0 && y < went && y < h){ near = sqrt(h*h - y*y); at = t - y; }
    }
    s = min(s, near/(wide*at)); if (s < -0.30) break;
    if (t > end - 1e-3){ out_ = true; continue; }
    was = h; went = min(clamp(h, 0.024 + 0.022*t, 0.45), end - t); t += went;          // the last step ends where the box does, or there would be rings
  }
  return smoothstep(-0.30, 1.0, s);                           // dark well before the middle, thin things have hardly any
}

float ballLit(vec3 P, vec3 n, out vec3 l){
  gNear = 0.0; l = gBall - P; float d2 = dot(l, l), L = sqrt(d2); l /= max(L, 1e-3);
  float I = uBallLight*3.1*max(dot(n, l), 0.0)/(0.55 + 1.15*d2) - 0.02;
  if (I <= 0.0) return 0.0;
  if (gBallAt != 0){                                          // only what comes through the opening
    float za = gBallAt == 1 ? -NEXT : 0.0, f = (za - P.z)/(gBall.z - P.z);
    if (f <= 0.0 || f >= 1.0) return 0.0;
    vec2 x = mix(P.xy, gBall.xy, f)/(W*S), c = 0.5*(VMIN + VMAX), e = abs(x - c) - 0.5*(VMAX - VMIN);
    float soft = clamp(0.10*f/(1.0 - f), 0.02, 0.35)/(W*S)*(1.0 - f) + 0.02;
    I *= 1.0 - smoothstep(-soft, soft, max(e.x, e.y));
    if (I < 0.006) return 0.0;
  }
  gNear = I; if (gBare) return I;
  gSolid = true; int keep = gOnly; gOnly = -1; I *= ballShadow(P + n*0.015, l, L); gOnly = keep; gSolid = false; return I;
}
// Brightness on the way to white, so that the shapes stay even next to the ball
float bright(float x){ float y = x < 0.62 ? x : 0.60 + 0.31*(1.0 - exp(-(x - 0.60)/0.31)); return mix(x, y, clamp(uBallLight*4.0, 0.0, 1.0)); }
void warmUp(float I){                 // only the text shows it in colour, and the Journey room, which has its own lines
  gWarm = 1.0 - exp(-I*1.9 - gNear*0.42);                     // the lit walls throw a little of it into the shadows
}
float glint(vec3 P, vec3 dir){        // the ball in something shiny
  vec3 b = gBall - P; float t = dot(b, dir), R = 0.13 + 0.25*max(uBurst, 0.0); return t < 0.0 ? 0.0 : min(uBallLight, 1.0)*exp(-(dot(b, b) - t*t)/(R*R));
}

vec3 lightPos(){
  if (gRoom == LIBRARY) return vec3(0.30, Y0 + 2.45, -3.30);
  if (gRoom == GYM) return vec3(0.35, Y0 + 2.75, -2.75);
  if (gRoom == WORKSHOP) return vec3(0.10, Y0 + 2.36, -1.05);
  if (gRoom == CONTROL) return vec3(0.0, Y0 + 2.62, -1.75);
  if (gRoom == JOURNEY) return vec3(FIRE.x, Y0 + FIRE.y, -FIRE.z);
  return vec3(0.05, Y0 + 2.70, -2.60);
}

float lit(vec3 P, vec3 n, float sh){
  vec3 lp = lightPos() - P; float dl = length(lp); lp /= dl;
  float la = max(dot(n, lp), 0.0);
  float fall = 1.0/(1.0 + 0.12*dl*dl);
  return (gRoom == WORKSHOP ? 0.40 : gRoom == CONTROL ? 0.18 : 0.30) + 1.62*la*fall*mix(0.10, 1.0, sh);
}

vec3 onSurface(int k, vec2 u, out vec3 n){
  float x = mix(-RX, RX, u.x), z = -u.y*ZM;
  if (k == 0){ n = vec3(0,1,0);  return vec3(x, Y0, z); }
  if (k == 1){ n = vec3(0,-1,0); return vec3(x, Y1, z); }
  if (k == 2){ n = vec3(1,0,0);  return vec3(-RX, mix(Y0, Y1, u.x), z); }
  if (k == 3){ n = vec3(-1,0,0); return vec3( RX, mix(Y0, Y1, u.x), z); }
  n = vec3(0,0,-1); return vec3(x, mix(Y0, Y1, u.y), 0.0);
}

vec2 shade(vec3 P, vec3 n){           // shadows on a surface: light, contact
  gRails = true; vec3 l = lightPos() - P; float dl = length(l);
  return vec2(shadow(P + n*0.015, l/dl, min(dl - 0.10, 3.0)), clamp(0.30 + 0.70*map(P + n*0.09).x/0.09, 0.0, 1.0));
}

vec2 shadeAt(vec3 P, vec3 n){         // the same, read back from the sheet
  vec2 u; float k;
  if (abs(n.y) > 0.5){ u = vec2((P.x + RX)/(2.0*RX), -P.z/ZM); k = n.y > 0.0 ? 0.0 : 1.0; }
  else if (abs(n.x) > 0.5){ u = vec2((P.y - Y0)/(Y1 - Y0), -P.z/ZM); k = n.x > 0.0 ? 2.0 : 3.0; }
  else { u = vec2((P.x + RX)/(2.0*RX), (P.y - Y0)/(Y1 - Y0)); k = 4.0; }
  u = clamp(u, 0.6/TILE, 1.0 - 0.6/TILE);
  return textureLod(uShade, (vec2(k, float(gRoom)) + u)/vec2(5.0, NR), 0.0).rg;
}

float corner(vec3 P){                 // rooms are darker where planes meet
  float a = 1.0;
  a *= 1.0 - 0.34*exp(-(RX - abs(P.x))*3.2);
  a *= 1.0 - 0.34*exp(-(P.y - Y0)*3.6);
  a *= 1.0 - 0.30*exp(-(Y1 - P.y)*3.2);
  a *= 1.0 - 0.26*exp(P.z*3.2);
  return a;
}

float aaBox(vec2 q, vec2 b, float g){ vec2 d = abs(q) - b; return clamp(0.5 - max(d.x, d.y)/g, 0.0, 1.0); }

// Screen of the phone: a grid of icons, no real app
float phoneInk(vec3 q, vec2 b, float g, out float line){
  vec2 u = q.xy; vec2 s = b - vec2(0.022);
  float inS = aaBox(u, s, g);
  line = lineAt(max(abs(u.x) - s.x, abs(u.y) - s.y), g, 1.0);
  float k = b.x/0.33; vec2 v = u/k; float h = s.y/k; g /= k;
  float a = 0.0;
  float notch = aaBox(v - vec2(0.0, h - 0.035), vec2(0.055, 0.012), g);
  vec2 c = (v - vec2(0.0, 0.02))/0.185; vec2 id = clamp(floor(c + 0.5), vec2(-1.0,-2.0), vec2(1.0,2.0));
  vec2 f = (c - id)*0.185;
  float r = length(max(abs(f) - 0.040, 0.0)) - 0.026;
  a = max(a, clamp(0.5 - r/g, 0.0, 1.0)*(mod(id.x + id.y, 2.0) == 0.0 ? 1.0 : 0.38));
  return max(a, notch)*inS;
}

// Books on shelves. q: across and up from the lowest board, rd: the ray in the same way and into the wall, g: a pixel there
float shelves(vec2 q, vec3 rd, float g, out float extra, out float upright){
  const float H = 0.225, B = 0.022, V = 0.74, U = 0.028, T = 0.043, DEEP = 0.055;
  vec2 c = q/vec2(V, H), id = floor(c), f = fract(c)*vec2(V, H); extra = 0.0; upright = 0.0; float px = g*max(uPxr, 1.0);
  float rows = 1.0 - smoothstep(0.045, 0.110, px), each = 1.0 - smoothstep(0.0095, 0.021, px);
  if (f.y < B || f.x < U){ extra = max(lineAt(f.y < B ? min(f.y, B - f.y) : 1.0, g, 1.1), lineAt(f.x < U ? min(f.x, U - f.x) : 1.0, g, 1.1))*each*0.8; return mix(0.52, 1.10, rows); }
  if (uTone > 0.5) return f.y < 0.055 || f.x < 0.055 ? 0.95 : 0.26;                  // as text only the boards count
  vec2 e = f + rd.xy/max(rd.z, 0.12)*DEEP; float alb;
  if (e.y < B) alb = 0.80; else if (e.y > H) alb = 0.10; else if (e.x < U || e.x > V) alb = 0.30;
  else {
    float u = (e.x - U)/T, s = id.x*17.0 + id.y*41.0, i = floor(u), a = hash1(i + s), b = 0.0; if (u < i + 0.62*a){ i -= 1.0; b = a; a = hash1(i + s); } else b = hash1(i + 1.0 + s);
    float lo = i + 0.62*a, hi = i + 1.0 + 0.62*b, h = fract(a*31.7), h2 = fract(a*173.3), high = B + (H - B)*(0.66 + 0.26*h2);
    float mean = e.y < B + (H - B)*0.80 ? 0.62 : 0.14;
    if (e.y > high || h < 0.04){ alb = 0.13; }
    else {
      float m = (u - lo)/(hi - lo), y = (e.y - B)/(high - B); upright = h2;
      alb = (h < 0.30 ? 0.24 : (h < 0.62 ? 0.62 : 1.10))*(1.0 - 0.55*pow(abs(2.0*m - 1.0), 3.0));
      if (h2 > 0.66 && abs(y - 0.74) < 0.085) alb = h < 0.62 ? 1.10 : 0.30;       // a label
      if (h2 < 0.50 && (abs(y - 0.16) < 0.022 || abs(y - 0.86) < 0.022)) alb = h < 0.62 ? 1.10 : 0.25;
      extra = max(lineAt(min(u - lo, hi - u)*T, g, 1.0), lineAt(high - e.y, g, 1.0))*each;
    }
    alb = mix(mean, alb, each)*(1.0 - 0.55*smoothstep(0.55, 1.0, (e.y - B)/(H - B)));
  }
  return mix(0.52, alb, rows);
}

// A doorway with a round arch and stairs behind it. q: across and up from its threshold
float doorway(vec2 q, float g, float alb, inout float extra){
  const float HW = 0.185, UP = 0.70;
  if (q.y < 0.0) return alb;
  float d = q.y < UP ? abs(q.x) - HW : length(q - vec2(0.0, UP)) - HW; if (d > 0.075) return alb;
  extra = max(lineAt(abs(d), g, 1.6), lineAt(abs(d - 0.074), g, 1.4));
  if (d > 0.0){ float a = q.y < UP ? q.y/0.115 : atan(q.y - UP, abs(q.x))*3.0; extra = max(extra, lineAt(min(fract(a), 1.0 - fract(a))*0.115, g, 1.0)*0.8); return 1.75; }
  float s = q.y/0.062, i = floor(s), k = 0.060*i; if (i > 8.0) return 0.05;      // steps that go up into the dark
  return fract(s) > 0.70 ? max(1.10 - k*1.9, 0.12) : max(0.36 - k*0.7, 0.06);
}

// Walls, floor and ceiling. Returns the tone and picks the direction of the lines.
float wallTone(vec3 P, vec3 n, vec3 r, float t, out vec3 a1, out vec3 a2, out float extra){
  vec3 p = vec3(P.x, P.y - Y0, -P.z);
  float alb = 0.95; extra = 0.0;
  float gx = rate(vec3(1,0,0), n, r, t), gy = rate(vec3(0,1,0), n, r, t), gz = rate(vec3(0,0,1), n, r, t);
  if (n.y > 0.5){                                  // floor
    a1 = vec3(0,0,1); a2 = vec3(0.80,0,0.60);
    if (gRoom == CONTROL){                               // raised floor
      alb = 0.40; vec2 u = p.xz/0.50; vec2 f = min(fract(u), 1.0 - fract(u))*0.50;
      extra = max(lineAt(f.x, gx, 1.4), lineAt(f.y, gz, 1.4)); extra = max(extra, clamp(0.5 - (abs(length(f - 0.05) - 0.012) - 0.004)/max(gx, gz), 0.0, 1.0));
    } else if (gRoom == LIBRARY){
      vec2 u = vec2(p.x + 0.25, p.z)/0.50; vec2 id = floor(u);
      alb = mod(id.x + id.y, 2.0) < 0.5 ? 1.12 : 0.16;
    } else if (gRoom == GYM){
      alb = 0.56; vec2 u = p.xz/0.62; vec2 f = abs(fract(u) - 0.5)*0.62;
      extra = max(lineAt(abs(f.x - 0.31), gx, 1.6), lineAt(abs(f.y - 0.31), gz, 1.6));
      alb = mix(alb, 1.3, step(0.985, hash2(floor(p.xz/0.026))));
    } else if (gRoom == WORKSHOP){
      a1 = vec3(1,0,0); a2 = vec3(0.60,0,0.80);
      float bx = p.x/0.235; float id = floor(bx);
      alb = 0.80 + 0.30*hash1(id + 3.0);
      extra = lineAt(abs(fract(bx) - 0.5)*0.235 - 0.1175, gx, 1.8);
      extra = max(extra, lineAt(min(fract(bx), 1.0 - fract(bx))*0.235, gx, 1.8));
      float jz = (p.z + 1.9*hash1(id + 9.0))/1.9;
      extra = max(extra, lineAt(min(fract(jz), 1.0 - fract(jz))*1.9, gz, 1.6));
    } else {
      alb = 0.97;
      vec2 u = p.xz/0.62; extra = max(lineAt(min(fract(u.x), 1.0 - fract(u.x))*0.62, gx, 1.0), lineAt(min(fract(u.y), 1.0 - fract(u.y))*0.62, gz, 1.0));
    }
  } else if (n.y < -0.5){                          // ceiling
    a1 = vec3(1,0,0); a2 = vec3(0.60,0,0.80); alb = 0.86;
    if (gRoom == WORK){                               // the night sky, with the Milky Way across it
      vec2 u = p.xz; float band = exp(-pow((u.y - 1.35 + 0.42*u.x)*1.9, 2.0)), cloud = noise(u*5.0 + 3.0)*0.65 + noise(u*13.0)*0.35;
      alb = 0.06 + band*smoothstep(0.32, 0.85, cloud)*0.95;
      for (int i = 0; i < 2; i++){ vec2 c = u*(i == 0 ? 9.0 : 21.0), id = floor(c); vec2 o = vec2(hash2(id + 1.0), hash2(id + 9.0))*0.7 + 0.15; float m = hash2(id + 17.0);
        if (m > (i == 0 ? 0.45 : 0.40 - 0.35*band)) alb = max(alb, 9.0*clamp(1.0 - (length(fract(c) - o) - 0.055*m)/max(max(gx, gz)*(i == 0 ? 9.0 : 21.0), 0.02), 0.0, 1.0)); }
    }
    if (gRoom == CONTROL){ float f = max(abs(p.x) - 0.42, abs(p.z - 1.75) - 0.10); alb = f < 0.0 ? 9.0 : 0.38; extra = lineAt(abs(f), max(gx, gz), 1.4); }
    if (gRoom == WORKSHOP){ float z = p.z/0.55; float f = abs(fract(z) - 0.5)*0.55; alb = f < 0.055 ? 0.30 : 0.80; }
    if (gRoom == LIBRARY){                         // the floor of those who walk up there
      vec2 u = vec2(p.x + 0.25, p.z)/0.50, id = floor(u); alb = mod(id.x + id.y, 2.0) < 0.5 ? 1.55 : 0.50; if (uTone > 0.5) alb = 0.42;      // as text the stairs need a quiet background
      alb = doorway(vec2(p.z - 0.32, p.x + 1.52), max(gx, gz), alb, extra);
    }
    if (gRoom == GYM){ float z = abs(fract(p.x/1.3 + 0.5) - 0.5)*1.3; alb = (z < 0.10 && p.z > 0.35) ? 1.6 : 0.52; }
  } else {                                         // walls
    bool far = n.z < -0.5;
    a1 = vec3(0,1,0); a2 = far ? vec3(0.80,0.60,0) : vec3(0,0.60,0.80);
    if (far && gRoom == LIBRARY){ a1 = vec3(1,0,0); a2 = vec3(0.60,0.80,0); }
    float hx = far ? p.x : p.z, gh = far ? gx : gz;
    if (gRoom == LIBRARY){
      vec3 rd = vec3(r.xy, -r.z); float up;
      if (far){
        vec2 u = vec2(p.x/0.36, p.y/0.18); u.x += 0.5*mod(floor(u.y), 2.0); vec2 f = min(fract(u), 1.0 - fract(u))*vec2(0.36, 0.18);
        extra = max(lineAt(f.x, gx, 0.8), lineAt(f.y, gy, 0.8))*0.6; alb = 0.98;
        alb = doorway(p.x < 0.0 ? vec2(p.x + 1.73, p.y - 0.48) : vec2(p.x - 1.72, p.y - 1.56), max(gx, gy), alb, extra);
      } else if (P.x < 0.0){
        alb = shelves(vec2(p.z, p.y - 0.02), vec3(rd.z, rd.y, -rd.x), max(gz, gy), extra, up); a1 = up > 0.5 ? vec3(0,0,1) : vec3(0,1,0);
      } else {                                     // the floor of the reading desk
        vec2 u = vec2(p.y - 0.10, p.z)/0.50, id = floor(u); alb = mod(id.x + id.y, 2.0) < 0.5 ? 1.10 : 0.34; if (uTone > 0.5) alb = 0.30;
      }
    } else if (gRoom == GYM){
      a1 = vec3(0,1,0);
      vec2 u = vec2(hx/0.42, p.y/0.145); u.x += 0.5*mod(floor(u.y), 2.0);
      vec2 f = min(fract(u), 1.0 - fract(u))*vec2(0.42, 0.145);
      extra = max(lineAt(f.x, gh, 0.9), lineAt(f.y, gy, 0.9))*0.75;
      alb = 0.92 + 0.20*hash2(floor(u) + 5.0);
    } else if (gRoom == WORKSHOP){
      if (p.y < 0.92){ float b = hx/0.17; extra = lineAt(min(fract(b), 1.0 - fract(b))*0.17, gh, 1.1); alb = 0.70; }
      extra = max(extra, max(lineAt(abs(p.y - 0.92), gy, 1.8), lineAt(abs(p.y - 0.99), gy, 1.2)));
      if (!far && P.x < 0.0){                       // templates pinned to the wall
        for (int i = 0; i < 4; i++){
          float f = float(i);
          vec2 q = vec2(p.z, p.y) - vec2(0.42 + 0.60*f, 1.36 + 0.07*mod(f*1.7, 2.0)); q = rot(0.05*sin(f*4.0))*q;
          float g = max(gz, gy); vec2 b = vec2(0.24, 0.30);
          float m = max(abs(q.x) - b.x, abs(q.y) - b.y);
          if (m < 0.0){
            alb = 1.75; extra = 0.0;
            float sh = i==0 ? max(length(q - vec2(0,-0.05)) - 0.19, -(length(q - vec2(0,-0.17)) - 0.115))
                     : i==1 ? max(abs(q.x) + 0.45*q.y - 0.12, abs(q.y) - 0.21)
                     : i==2 ? length(q*vec2(1.0,0.62)) - 0.125
                     : max(length(q - vec2(0.13,0)) - 0.25, length(q + vec2(0.13,0)) - 0.25);
            extra = max(extra, lineAt(abs(sh), g, 1.7));
            float an = atan(q.y, q.x);
            extra = max(extra, lineAt(abs(sh + 0.026), g, 1.2)*step(0.5, fract(an*9.0)));
            extra = max(extra, clamp(0.5 - (length(q - vec2(0.0, 0.265)) - 0.012)/g, 0.0, 1.0));
          }
          extra = max(extra, lineAt(abs(m), g, 1.4));
          if (m > 0.0 && max(abs(q.x - 0.020) - b.x, abs(q.y + 0.024) - b.y) < 0.0) alb *= 0.35;
        }
      }
    } else if (gRoom == CONTROL){                        // dark panels, with a row of small lights
      vec2 u = vec2(hx/0.62, p.y/0.725); vec2 f = min(fract(u), 1.0 - fract(u))*vec2(0.62, 0.725);
      extra = max(lineAt(f.x, gh, 1.6), lineAt(f.y, gy, 1.6)); alb = 0.42 + 0.10*hash2(floor(u) + 2.0);
      if (abs(p.y - 2.62) < 0.05){ vec2 l = vec2(fract(hx/0.075) - 0.5, (p.y - 2.62)/0.075); if (length(l) < 0.24) alb = hash1(floor(hx/0.075) + floor(uT*0.25 + hash1(floor(hx/0.075))*9.0)) > 0.35 ? 9.0 : 0.1; }
    } else {
      // interlocking tiles: squares whose edges have been pushed about
      vec2 u = vec2(hx, p.y)/0.52;
      vec2 v = u + vec2(0.17*sin(u.y*PI*2.0), 0.17*sin(u.x*PI*2.0));
      vec2 id = floor(v); vec2 f = fract(v);
      float ck = mod(id.x + id.y, 2.0);
      alb = ck < 0.5 ? 1.05 : 0.50;
      vec2 e = min(f, 1.0 - f)*0.52;
      extra = max(lineAt(e.x, gh, 1.3), lineAt(e.y, gy, 1.3));
      float eye = length((f - vec2(0.66, 0.62))*0.52);
      extra = max(extra, clamp(0.5 - (eye - 0.026)/max(gh, gy), 0.0, 1.0));
    }
  }
  return alb;
}

struct Px { float ink; float tone; };

// The big monitors show real pictures, not lines. Where they lie is worked out
// from the ray itself, so they stay put to a fraction of a pixel.
vec3 deskAt(bool engine, vec2 uv, vec2 dx, vec2 dy){
  vec2 px = uv*vec2(1280.0, 800.0), f = max(abs(dx) + abs(dy), 1e-6)*vec2(1280.0, 800.0);
  vec2 i = floor(px - 0.5) + 0.5;                             // closer than life size: keep the edges of its pixels crisp
  vec2 s = clamp((px - i - 0.5)/min(f, 1.0) + 0.5, 0.0, 1.0);
  uv = (i + s)/vec2(1280.0, 800.0); dx *= 0.85; dy *= 0.85;
  return engine ? textureGrad(uEngine, uv, dx, dy).rgb : textureGrad(uDesk, uv, dx, dy).rgb;
}
float drawnDesk(vec2 q, float g, float gn){                   // a drawing of a desktop, until the real one is there
  float y0 = MONB.y - 0.030, a = 0.0;
  if (q.y > y0) return 0.55 + 0.35*step(abs(q.x), 0.05);
  bool right = q.x > 0.10; float lo = right ? 0.10 : -MONB.x, hi = right ? MONB.x : 0.10, mid = -0.02;
  float top = right && q.y < mid ? mid : y0, bot = right && q.y >= mid ? mid : -MONB.y;
  vec2 c = vec2(lo + hi, top + bot)*0.5, h = vec2(hi - lo, top - bot)*0.5 - 0.016;
  float w = max(abs(q.x - c.x) - h.x, abs(q.y - c.y) - h.y);
  a = w < 0.0 ? 0.10 : 0.34; a = max(a, lineAt(abs(w), g, 1.2)*0.7);
  float ln = floor((top - q.y - 0.045)/0.040), fy = fract((top - q.y - 0.045)/0.040), fx = (q.x - lo - 0.045)/(hi - lo - 0.09);
  if (w < -0.02 && fx > 0.0 && fx < 0.2 + 0.6*hash1(ln*3.1 + lo*7.0 + bot*3.0) && abs(fy - 0.5) < 0.18) a = max(a, 0.5);
  return a;
}
bool monitor(vec3 C, vec3 r, bool engine, out Px o){
  // the one on the right is worked out in the mirror, only its picture isn't
  float side = engine ? -1.0 : 1.0, there = engine ? uEngineOn : uDeskOn;
  vec3 c = toMonitor(vec3(C.x*side, C.y - Y0, -C.z)), d = toMonitor(MON + vec3(r.x*side, r.y, -r.z));
  float t = -c.z/d.z; vec3 q = c + d*t;
  vec2 e = abs(q.xy) - MONB; if (max(e.x, e.y) > 0.021 || abs(q.z) > 0.01) return false;
  // one device pixel to the side and up, on the glass
  float k = t*W/D*gPx; vec2 ax = vec2(0.955336, 0.0), nd = vec2(0.295520, 0.0)/d.z;       // the glass turns away along x only
  vec2 dx = (ax - d.xy*nd.x)*k, dy = vec2(0.0, 1.0)*k;
  float g = max(length(dx), length(dy)), on = clamp(0.5 - max(e.x, e.y)/g, 0.0, 1.0);
  q.x *= side; vec2 sc = vec2(0.5, -0.5)/MONB, uv = clamp(vec2(0.5) + q.xy*sc, 0.0, 1.0);
  vec3 s = vec3(0.0);
  if (there > 0.0){
    s = deskAt(engine, uv, dx*sc, dy*sc);
    // from afar it shines, close by its colours are exactly those of the desktop
    float far = smoothstep(0.0011, 0.0045, g*uPxr);
    vec3 b = max(mix(vec3(dot(s, vec3(0.30, 0.59, 0.11))), s, 1.22), 0.0); s = mix(s, 1.0 - pow(1.0 - min(b, 1.0), vec3(1.50)), far);
  }
  if (there < 1.0){
    float a = drawnDesk(q.xy, g, g);
    vec3 dr = mix(INK, PAPER, max(engrave(a, q.y, g, q.x*0.8 + q.y*0.6, g), 0.0)); if (uTone > 0.5) dr = vec3(a);
    s = mix(dr, s, there);
  }
  if (BALL && gBallAt == 0) s += PAPER*0.60*glint(C + r*t, reflect(normalize(r), normalize(vec3(0.295520*side, 0.0, -0.955336))));
  gGround = mix(INK, s, on); gLine = INK; o.ink = 0.0;
  o.tone = 1.0 - clamp(dot(gGround, vec3(0.30, 0.59, 0.11))*2.3 - 0.28, 0.0, 1.0);
  return true;
}
// What they throw on the room: a glow on the wall behind, and light on the desk in front. The desktop's has its colours, the
// engine's is grey
vec2 glowOf(vec3 P, vec3 n, out vec3 q){
  q = toMonitor(vec3(P.x, P.y - Y0, -P.z)); vec2 e = max(abs(q.xy) - MONB, 0.0);
  float back = 1.15*exp(-length(e)*3.4)*(1.0 - smoothstep(-0.10, 0.55, q.z))*(0.35 + 0.65*abs(n.z));
  vec3 l = vec3(-e*sign(q.xy), -q.z); float d2 = dot(l, l) + 0.02;
  vec3 m = vec3(n.x, n.y, -n.z); m.xz = mat2(0.955336, 0.295520, -0.295520, 0.955336)*m.xz;
  return vec2(back, max(q.z, 0.0)/sqrt(d2)*max(dot(m, l + vec3(0.0, 0.10, 0.0)), 0.0)/sqrt(d2)/(1.0 + 2.2*d2));
}
float spill(vec3 P, vec3 n){
  vec3 q; vec2 g = glowOf(vec3(-P.x, P.yz), vec3(-n.x, n.yz), q); float grey = (g.x*0.7 + g.y)*mix(0.45, 1.0, uEngineOn);
  g = glowOf(P, n, q); float back = g.x, front = g.y;
  float a = (back*0.7 + front)*mix(0.45, 1.0, uDeskOn);
  if (uDeskOn > 0.0 && a > 0.001){                            // the part of the desktop in front of this spot
    vec3 c = textureLod(uDesk, clamp(vec2(0.5) + q.xy*vec2(0.5, -0.5)/MONB, 0.1, 0.9), 7.0).rgb; c /= max(max(c.r, c.g), max(c.b, 0.05));
    // Only a tint: the soft limit keeps even a desktop of one glaring colour from painting the paper
    vec3 less = (1.0 - c)*0.34*(1.0 - exp(-front*2.2 - back*0.9))*uDeskOn;
    gGround = PAPER*(1.0 - less/(1.0 + less*5.0));
  }
  return a + grey;
}

// ---------------------------------------------------------------- the Journey room, at night

// Here lines are light and the paper is dark, so T is brightness. Warm light is the fire's, cool the sky's.
Px glowing(float T, float warm, float cool, float c1, float g1, float c2, float g2, float extra, vec3 ground){
  Px o; float e = engrave(T, c1, g1, c2, g2);
  float k = warm/max(warm + cool, 1e-3);
  gGround = ground; gLine = mix(mix(ICE, PALE, 0.35)*0.86, mix(EMBER, vec3(1.0, 0.86, 0.62), smoothstep(0.35, 1.1, warm)), k);
  o.ink = max(e, extra); o.tone = 1.0 - clamp(max(T*1.55, extra*0.55), 0.0, 1.0);
  return o;
}
float flicker(){ return 1.0 + 0.10*(noise(vec2(uT*2.3, 4.0)) - 0.5); }

Px nightThing(vec3 P, vec3 n, vec3 r, float t, float id){
  vec3 p = vec3(P.x, P.y - Y0, -P.z), l = lightPos() + vec3(0.0, 0.06, 0.0) - P; float d2 = dot(l, l); l /= sqrt(d2);
  float ndv = max(dot(n, -normalize(r)), 0.0), rim = pow(1.0 - ndv, 3.0);
  float wrap = clamp((dot(n, l) + 0.25)/1.25, 0.0, 1.0), sh = wrap > 0.0 ? shadow(P + n*0.012, l, sqrt(d2)) : 0.0;
  float ao = clamp(0.35 + 0.65*map(P + n*0.10).x/0.10, 0.0, 1.0);
  float warm = flicker()*2.6*wrap*mix(0.25, 1.0, sh)/(1.0 + 0.62*d2), cool = 0.07 + 0.20*max(n.y, 0.0) + 0.34*rim*(0.5 + 0.5*n.y);
  if (BALL && gBallAt < 9){ vec3 lb = gTo; float b = gLit; gWarm = 1.0 - exp(-b*1.9); warm += b*1.15 + (id < 61.5 ? 1.6*b*pow(max(dot(reflect(normalize(r), n), lb), 0.0), 18.0) : 0.0); }
  float extra = 0.0, alb = 1.0; vec3 a1 = normalize(vec3(0.35, 1.0, 0.1)), a2 = normalize(vec3(n.z, 0.35, -n.x) + 1e-4);
  if (id < 61.5){
    alb = 0.27; a1 = normalize(vec3(0.2, 1.0, 0.0)); warm += 1.5*pow(max(dot(reflect(normalize(r), n), l), 0.0), 18.0); cool += 0.22*rim;
  } else if (id > 65.5){ alb = 0.55; a1 = vec3(0.0, 1.0, 0.0); }
  else {                                                      // the hands: one of screens, one of circuits
    float g = max(rate(vec3(1,0,0), n, r, t), rate(vec3(0,1,0), n, r, t)), ink = 0.0;
    vec2 u = p.xy; u = rot(p.x < 0.0 ? 0.12 : -0.12)*u;
    if (id > 63.5) alb = 0.62;                                // sleeves
    else if (id < 62.5){
      vec2 c = u/vec2(0.098, 0.150); c.y += 0.5*mod(floor(c.x), 2.0); vec2 id2 = floor(c), f = (fract(c) - 0.5)*vec2(0.098, 0.150);
      float w = length(max(abs(f) - vec2(0.030, 0.056), 0.0)) - 0.010; ink = lineAt(abs(w), g, 1.5);
      float h = hash2(id2 + 3.0); alb = w < 0.0 ? 0.34 : 0.95;
      if (w < -0.004){ float a = h < 0.34 ? step(abs(length(f - vec2(0.0, 0.015)) - 0.019), 0.005) : (h < 0.67 ? step(f.y, 0.010 + 0.016*sin(f.x*90.0 + h*20.0))*step(-0.030, f.y)*mix(step(0.5, fract(f.y/0.0068)), 0.5, smoothstep(0.0016, 0.0032, g)) : step(fract(f.y/0.020), 0.45)*step(f.x, 0.012 + 0.018*hash1(floor(f.y/0.020) + h*9.0))); ink = max(ink, a*0.85); ink = max(ink, step(abs(f.y + 0.050), 0.005)*step(abs(f.x), 0.022)); }
    } else {
      vec2 c = u/0.062, id2 = floor(c), f = fract(c) - 0.5; float h = hash2(id2 + 11.0); alb = 0.50;
      float d = h < 0.40 ? abs(f.y) : (h < 0.62 ? abs(f.x) : (h < 0.81 ? abs(abs(f.x + f.y) - 0.5)*0.7071 : abs(abs(f.x - f.y) - 0.5)*0.7071));
      ink = lineAt(d*0.062, g, 2.4); float pad = hash2(id2 + 23.0) > 0.72 ? length(f) : 9.0; ink = max(ink*step(0.20, pad), clamp(0.5 - (abs(pad - 0.17) - 0.055)*0.062/g, 0.0, 1.0));
      vec2 b2 = u/0.31, i3 = floor(b2), f3 = (fract(b2) - 0.5)*0.31; if (hash2(i3 + 5.0) > 0.62){ float w = max(abs(f3.x) - 0.056, abs(f3.y) - 0.042); float leg = max(abs(abs(f3.y) - 0.050) - 0.010, abs(f3.x) - 0.052); if (w < 0.0) ink = w > -0.007 ? 1.0 : 0.0; else if (leg < 0.0) ink = step(0.5, fract(f3.x/0.021)); }
    }
    extra = ink*clamp(0.55 + 1.1*warm, 0.0, 1.0)*mix(0.5, 1.0, ao);
  }
  if (uTone > 0.5 && id > 61.5 && id < 63.5){ alb = 0.85; cool += 0.10; extra *= 0.35; }     // in the terminal the hands' shape counts, not what is on them
  float I = (warm + cool)*alb*ao;
  float wob = (noise(P.xy*3.0 + P.z*2.1) - 0.5)*0.010 + (noise(P.yz*19.0 + P.x*7.0) - 0.5)*0.0045;
  return glowing(min(I, 0.90), warm, cool, dot(P, a1) + wob, rate(a1, n, r, t), dot(P, a2) - wob, rate(a2, n, r, t), extra, mix(NIGHT, EARTH, clamp(warm*1.5, 0.0, 1.0)));
}

// Stars are so far away that they stand still in the picture, whatever wall they are on
float stars(vec2 w){
  float a = 0.0;
  for (int i = 0; i < 2; i++){
    float s = i == 0 ? 7.0 : 17.0; vec2 c = w*s + 3.7, id = floor(c); float m = hash2(id + 17.0); if (m > (i == 0 ? 0.42 : 0.30)) continue;
    vec2 o = vec2(hash2(id + 1.0), hash2(id + 9.0))*0.7 + 0.15; float b = hash2(id + 31.0), rad = (i == 0 ? 0.0024 : 0.0014)*(0.6 + 0.8*b);
    float R = max(rad, 0.55*gPx*uPxr), d = length(fract(c) - o)/s;         // never smaller than a pixel, but fainter
    a = max(a, clamp((R - d)/gPx + 0.5, 0.0, 1.0)*min(1.0, 0.25 + 0.75*rad/R)*(0.45 + 0.55*b)*(1.0 - 0.35*noise(vec2(uT*0.6, b*90.0))));
  }
  return a;
}
// The crest of a row of dunes, with one sharp peak in every stretch. d: how far past the peak
float dune(float x, float k, out float d){
  float P = 2.05 - 0.22*k, u = x/P + 0.37*k + 0.18*(k - 1.0)*(k - 1.0), i = floor(u + 0.5); d = u - i;
  float s = 1.0 - abs(2.0*d); d *= P;
  return 1.12 - 0.27*k + (0.36 - 0.035*k)*(0.65 + 0.5*hash1(i + 7.0*k + 2.0))*s*sqrt(s) + 0.035*sin(x*1.9 + k*2.0);
}
float frameLit(vec3 P, bool side, vec2 w, float m, float ball){       // the moulding catches the light on the side it turns to
  vec3 l = normalize(gBall - P), n = side ? vec3(sign(w.x), 0.0, 0.0) : vec3(0.0, sign(w.y), 0.0);
  return m < 0.40 || m > 0.86 ? ball : ball*clamp((m < 0.74 ? 1.0 : -0.8)*dot(n, l)*1.3 + 0.75, 0.10, 1.9);
}
Px nightAround(vec3 P, vec3 n, vec3 r, float t, vec2 w, float outline){
  vec3 p = vec3(P.x, P.y - Y0, -P.z); Px o; o.ink = 0.0; o.tone = 1.0; gGround = NIGHT; gLine = PALE;
  float gy = rate(vec3(0,1,0), n, r, t), wob = (noise(P.xy*3.0 + P.z*2.1) - 0.5)*0.012, ball = 0.0;
  if (BALL && gBallAt < 9){ ball = gLit; gWarm = 1.0 - exp(-ball*1.9); }
  if (n.z < -0.5){                                            // the frame around the next picture, lit from below
    float f = rectNorm(w)/S; vec2 e = vec2(w.x > 0.0 ? w.x/VMAX.x : w.x/VMIN.x, w.y > 0.0 ? w.y/VMAX.y : w.y/VMIN.y);
    bool side = e.x > e.y; float ext = side ? abs(w.x > 0.0 ? VMAX.x : VMIN.x) : abs(w.y > 0.0 ? VMAX.y : VMIN.y), dW = (f - 1.0)*S*ext;
    if (dW < 0.062){
      float m = dW/0.062, up = side ? 0.42*(1.0 - smoothstep(-0.25, 0.35, w.y)) + 0.10 : (w.y > 0.0 ? 0.12 : 0.62); if (BALL && gBallAt < 9) up = min(up + frameLit(P, side, w, m, ball)*0.7, 0.92);
      float T = m < 0.30 ? 0.0 : (m < 0.40 ? 0.35 + 0.5*up : (m < 0.74 ? up : (m < 0.86 ? 0.5*up + 0.08 : 0.03)));
      float ex = max(lineAt(abs(dW - 0.062*0.30), gPx, 1.2), lineAt(0.062 - dW, gPx, 1.4))*(0.35 + 0.6*up);
      o = glowing(T, up*0.8, 0.16, dW*W, gPx*W, (side ? w.y : w.x)*W, gPx*W, ex, NIGHT);
      o.ink *= (1.0 - outline)*(1.0 - lineAt(dW, gPx, 1.6)); return o;
    }
  }
  if (n.y > 0.5){                                             // sand, rippled by the wind
    vec2 f = p.xz - FIRE.xz; float d2 = dot(f, f), gz = rate(vec3(0,0,1), n, r, t);
    float c = p.z + 0.075*sin(p.x*2.3 + 0.8) + 0.045*sin(p.x*5.1 + p.z*1.7) + 0.02*sin(p.x*11.0 + p.z*4.0), v = c/0.105;
    float rip = mix(0.5, 0.5 + 0.5*sin(v*2.0*PI), (1.0 - smoothstep(0.15, 0.55, gz/0.105)));
    float warm = flicker()*0.95/(1.0 + 2.1*d2)*(0.30 + 0.85*rip)*shadeAt(P, n).y, cool = 0.035 + 0.05*rip; if (BALL && gBallAt < 9) warm += ball*(0.22 + 0.62*rip);
    o = glowing(min(warm + cool, 0.92), warm, cool, c + wob*0.6, gz*1.05, dot(p.xz, vec2(0.8, 0.6)), rate(vec3(0.8,0,0.6), n, r, t), 0.0, mix(NIGHT, EARTH, clamp(warm*2.0, 0.0, 1.0)));
  } else {
    // dunes go around the corners of the room as if there were none
    float x = n.z < -0.5 ? p.x : sign(P.x)*(RX + p.z), warm = 0.0, cool = 0.0, T = 0.0, extra = 0.0, c = p.y, lay = 0.0;
    if (n.y > -0.5) for (int i = 0; i < 4; i++){
      float k = float(i), d, y = dune(x, k, d), e = y - p.y; float ln = lineAt(abs(e), gy, 1.3)*(0.26 + 0.12*k);
      if (e > 0.0){
        lay = k + 1.0; extra = 0.0; c = p.y - 0.75*y;
        float to = x > d ? -1.0 : 1.0, ridge = (0.30*sin(e*5.5 + k) + 0.16)*e*2.0*to;
        float face = smoothstep(-0.012, 0.012, (d - ridge)*to)*smoothstep(0.0, 0.45, 1.0 - 2.0*abs(d)/(2.05 - 0.22*k));   // the crest comes down the dune in a curve
        float near = 1.0/(1.0 + 0.55*x*x);
        warm = (0.03 + 0.13*k)*(0.12 + 0.88*face)*exp(-e*1.2)*near; cool = (0.055 + 0.23*face)*exp(-e*2.0);
      }
      extra = max(extra, ln);
    }
    if (lay < 0.5){                                           // sky: hardly anything, a little lighter low down
      cool = n.y < -0.5 ? 0.0 : 0.21*exp(-max(p.y - 0.95, 0.0)*1.9); extra = max(extra, stars(w));
      if (extra > 0.0) cool += 1e-3;
    }
    if (BALL && gBallAt < 9) warm += ball*(lay < 0.5 ? 0.26 : (0.34 + 0.07*lay)*(0.45 + 1.6*cool));     // even the sky is a little hazy
    if (gBallAt < 9 && n.y < -0.5){ c = p.z; gy = rate(vec3(0,0,1), n, r, t); }
    T = BALL && gBallAt < 9 ? min(warm + cool, 0.90) : warm + cool;
    o = glowing(T, warm, cool, c + wob, gy*1.08, dot(P, vec3(0.6, 0.8, 0.6)), gy, extra, mix(NIGHT, EARTH, clamp(warm*2.5, 0.0, 0.8)));
    if (lay < 0.5) gLine = mix(BALL && gBallAt < 9 ? mix(ICE*0.72, EMBER, gWarm) : ICE*0.72, PALE, extra);
  }
  o.ink *= 1.0 - outline; o.tone = max(o.tone, outline);
  return o;
}

// ---------------------------------------------------------------- the two hands

// They have far too many triangles for map(). So assets/hands/room.py drew them once, from where you stand, and here
// they are lit and engraved from that: how covered a pixel is and a drawing (uLines), the normal and the flame's shadow
// (uForm), the depth (uDepth), and what it is made of (uKind). Their first row is the top.
struct Hand { float a; vec3 col; float tone; float warm; float t; };

float handDepth(vec2 u, float lod){   // coarse, and a zigzag that says it 12 times as finely
  vec2 d = textureLod(uDepth, u, lod).rg; float f = d.x*12.0, m = floor(f + 0.5);
  float v = m + (f > m ? 0.5 : -0.5)*d.y; return mix(v, f, smoothstep(2.0, 3.5, lod))/12.0*2.40 + 0.60;
}

struct Skin { vec4 drawn; vec3 f, k, n, r, P; float alb, t; };      // what they are like in one place, before any light

bool skinAt(vec2 w, float px, out Skin s){
  s.drawn = vec4(0.0); s.t = 1e3;
  if (w.x < uHandsBox.x || w.y < uHandsBox.y || w.x > uHandsBox.x + uHandsBox.z || w.y > uHandsBox.y + uHandsBox.w) return false;
  float lod = max(log2(px*float(textureSize(uLines, 0).x)/uHandsBox.z), 0.0);
  // your head moves a little, and what is close moves more. The depth is smoothed for this, so that nothing tears
  vec2 wb = w, u; float z = 1.75;
  for (int i = 0; i < 2; i++){
    wb = w + uCam/W*z/(D - z); u = (wb - uHandsBox.xy)/uHandsBox.zw; u.y = 1.0 - u.y;
    if (i == 0) z = textureLod(uDepth, u, max(lod - 1.0, 4.5)).r*2.40 + 0.60;
  }
  wb = w + uCam/W*z/(D - z); u = (wb - uHandsBox.xy)/uHandsBox.zw; u.y = 1.0 - u.y;
  s.drawn = textureLod(uLines, u, max(lod - 0.35, 0.0));
  if (s.drawn.a < 0.004) return false;

  float fine = max(lod - 1.0, 0.0); s.f = textureLod(uForm, u, fine).rgb; s.k = textureLod(uKind, u, max(lod - 2.0, 0.0)).rgb;
  s.alb = textureLod(uDepth, u, fine).b*1.5; z = handDepth(u, fine + 1.0);
  vec2 nn = s.f.xy*2.0 - 1.0; s.n = normalize(vec3(nn, -sqrt(max(1.0 - dot(nn, nn), 0.03))));
  s.t = D - z; s.r = vec3(wb*W, D)/D; s.P = vec3(s.r.xy*s.t, -z); return true;
}
// Lines around an arm, a finger or a cable, or along it
float wayOf(Skin s, out vec3 a1, out vec3 a2){
  float side = s.P.x < 0.0 ? 1.0 : -1.0; bool wound = s.k.y > 0.5;
  vec3 along = normalize(vec3(0.86*side, 0.34, 0.42)), over = normalize(vec3(-0.30*side, 1.0, 0.38));
  a1 = wound ? along : over; a2 = wound ? over : along;
  return (noise(s.P.xy*3.0 + s.P.z*2.1) - 0.5)*0.010;
}

Hand handsAt(vec2 w, float px){
  Hand h; h.a = 0.0; h.tone = 1.0; h.warm = 0.0; h.t = 1e3; h.col = NIGHT; Skin skin;
  if (!skinAt(w, px, skin)) return h;
  vec4 drawn = skin.drawn; vec3 f = skin.f, k = skin.k, n = skin.n, r = skin.r, P = skin.P, v = -normalize(r); float alb = skin.alb; h.a = drawn.a; h.t = skin.t;

  gRoom = JOURNEY; float keep = gPx; gPx = px;
  vec3 l = lightPos() + vec3(0.0, 0.06, 0.0) - P; float d2 = dot(l, l); l /= sqrt(d2);
  float ndv = max(dot(n, v), 0.0), rim = pow(1.0 - ndv, 3.0), wrap = clamp((dot(n, l) + 0.18)/1.18, 0.0, 1.0);
  float warm = flicker()*3.1*wrap*mix(0.10, 1.0, f.z)/(1.0 + 0.62*d2), cool = 0.17 + 0.40*max(n.y*0.8 + 0.2, 0.0) + 0.45*rim*(0.5 + 0.5*n.y);
  // what is smooth mirrors the flame, and a pale patch of the sky
  float s = k.x*warm*0.9*pow(max(dot(reflect(-v, n), l), 0.0), 14.0), c = k.x*0.55*smoothstep(0.72, 0.95, dot(reflect(-v, n), normalize(vec3(-0.35, 0.80, -0.50))));
  gWarm = 0.0; gBallAt = 9;
  if (BALL){
    findBall();
    if (gBallAt < 9){ gBare = true; float b = ballLit(P, n, gTo); gBare = false; warm += b*1.15; s += k.x*2.0*b*pow(max(dot(reflect(-v, n), gTo), 0.0), 18.0); gWarm = 1.0 - exp(-b*1.9); }
  }

  float I = (warm + cool)*alb + s + c*(0.35 + alb), light_ = max(drawn.r - 0.5, 0.0)*2.0, dark = max(0.5 - drawn.r, 0.0)*2.0;
  vec3 a1, a2; float wob = wayOf(skin, a1, a2);
  float extra = light_*clamp(0.40 + 1.2*(warm + cool*0.6) + s, 0.0, 1.0), hue = warm*(0.30 + 0.70*k.z) + s;
  if (uTone > 0.5){ I = I*1.25 + 0.05; extra *= 1.5; }        // as text the shape counts
  if (uTone < 0.5) I = I < 0.55 ? I : 0.55 + 0.27*(1.0 - exp(-(I - 0.55)/0.27));   // one family of lines, or the light parts turn into dots
  Px o = glowing(min(I, 0.92), hue, cool + c, dot(P, a1) + wob, rate(a1, n, r, h.t), dot(P, a2) - wob, rate(a2, n, r, h.t), extra, mix(NIGHT, EARTH, clamp(hue*1.5, 0.0, 1.0)));
  if (uTone < 0.5) o.ink = max(hatch(dot(P, a1) + wob, rate(a1, n, r, h.t), max((I - 0.045)/0.955, 0.0)), extra);
  h.col = mix(gGround, gLine, o.ink*(1.0 - 0.96*dark)); h.tone = mix(o.tone, 1.0, 0.8*dark); if (alb < 0.10) h.tone = max(h.tone, 0.92); h.warm = gWarm;
  gPx = keep; return h;
}

// ---------------------------------------------------------------- the flame and the lightning

// The body of the flame. f is measured from where it burns
float tongue(vec2 f, float g, out vec3 c){
  c = EMBER; if (abs(f.x) > 0.16 || f.y < -0.04 || f.y > 0.46) return 0.0;
  float y = f.y/0.40, sway = (noise(vec2(y*2.4 - uT*1.7, 2.0)) - 0.5)*0.13*max(y, 0.0) + 0.018*sin(y*7.0 - uT*2.6)*max(y, 0.0);
  float x = abs(f.x - sway), wd = 0.088*sqrt(clamp(y*3.2 + 0.18, 0.0, 1.0))*pow(clamp(1.0 - y, 0.0, 1.0), 0.85);
  float core = clamp(1.0 - x/max(wd, 1e-4), 0.0, 1.0)*(1.0 - smoothstep(0.35, 1.0, y));
  c = mix(EMBER, vec3(1.0, 0.93, 0.72), smoothstep(0.10, 0.62, core));
  c = mix(c, vec3(0.48, 0.21, 0.05), hatch(x/0.088 + 0.55*y, g/0.088, 0.40*(1.0 - smoothstep(0.05, 0.60, core))));
  return clamp(0.5 + (wd - x)/g*0.8, 0.0, 1.0)*step(y, 1.0);
}

#ifdef LIVE
// The bare ends of the smith's cables: where the strands leave the cable, the tips of four of them, and two places an arc
// can jump to, metal or another end. Then how far each is from the wall. Metres, y from the floor. See uLines for the drawing
const int ENDS = 6;
const vec2 WIRES[ENDS*7] = vec2[ENDS*7](
  vec2(1.215,1.759), vec2(1.144,1.710), vec2(1.168,1.697), vec2(1.228,1.663), vec2(1.218,1.699), vec2(1.253,1.629), vec2(1.057,1.697),
  vec2(1.504,1.373), vec2(1.417,1.360), vec2(1.422,1.302), vec2(1.486,1.319), vec2(1.522,1.269), vec2(1.361,1.378), vec2(1.529,1.226),
  vec2(1.469,0.369), vec2(1.379,0.334), vec2(1.403,0.309), vec2(1.455,0.298), vec2(1.438,0.265), vec2(1.659,0.488), vec2(1.724,0.456),
  vec2(0.753,1.677), vec2(0.700,1.660), vec2(0.706,1.606), vec2(0.749,1.598), vec2(0.720,1.637), vec2(0.791,1.592), vec2(0.661,1.558),
  vec2(1.061,0.564), vec2(1.004,0.592), vec2(1.033,0.623), vec2(1.081,0.637), vec2(1.008,0.567), vec2(1.229,0.475), vec2(1.307,0.738),
  vec2(1.158,1.339), vec2(1.247,1.339), vec2(1.221,1.316), vec2(1.195,1.282), vec2(1.176,1.292), vec2(1.249,1.254), vec2(1.153,1.235));
const float FROM_WALL[ENDS] = float[ENDS](1.83, 2.03, 1.82, 1.70, 1.72, 1.95);
const vec3 BLUE = vec3(0.302, 0.651, 1.0), PALEBLUE = vec3(0.749, 0.890, 1.0), HOTTEST = vec3(0.96, 0.985, 1.0);

void over(vec3 c, float a, inout vec4 o){ o = vec4(mix(o.rgb, c, a), o.a + a*(1.0 - o.a)); }

// An arc is a chain of straight pieces. Its corners lean the same way for a while, or it would be a scribble
float jag(float x, float seed){ float i = floor(x); return mix(hash1(i*1.37 + seed), hash1(i*1.37 + 1.37 + seed), x - i) - 0.5; }
vec2 corner(vec2 a, vec2 b, float seed, float i, float many){
  if (i < 0.5) return a; if (i > many - 0.5) return b;
  float s = (i + (hash1(seed + i*3.3) - 0.5)*0.7)/many, m = 0.62*jag(s*2.6, seed + 17.3) + 0.24*(hash1(seed + i*5.1 + 2.0) - 0.5);
  vec2 d = b - a; return a + d*s + vec2(-d.y, d.x)*m*min(min(s, 1.0 - s)*4.0, 1.0);
}
// near: how much of this pixel is the white core, the blue around it, and light in the air
void arc(vec2 q, vec2 a, vec2 b, float seed, int many, float r, float g, inout vec3 near){
  vec2 from = a; float best = 1e3, R = r;
  for (int i = 1; i <= many; i++){
    vec2 to = corner(a, b, seed, float(i), float(many)), d = to - from; float h = clamp(dot(q - from, d)/max(dot(d, d), 1e-8), 0.0, 1.0), l = length(q - from - d*h);
    if (l < best){ best = l; R = r*(1.0 - 0.6*(float(i) - 1.0 + h)/float(many)); }
    from = to;
  }
  R = max(R, 0.42*g*uPxr);
  near = max(near, vec3(clamp(0.5 + (R - best)/g, 0.0, 1.0), clamp(0.5 + (R*1.8 + 0.6*g*uPxr - best)/g, 0.0, 1.0), exp(-best/0.013)*min(r/0.0026, 1.0)));
}

void lightning(vec2 w, float px, inout vec4 o){
  // only near the hand
  if (w.x < 0.10 || w.x > 1.10 || w.y < -0.75 || w.y > 0.42) return;
  float lit[ENDS], all = 0.0;
  for (int e = 0; e < ENDS; e++){
    lit[e] = 0.0; float k = float(e), t = D - FROM_WALL[e], g = W/D*px*t;
    vec2 q = uCam + (w*W - uCam)/D*t; q.y -= Y0; vec2 root = WIRES[e*7], away = q - root;
    if (abs(away.x) > 0.50 || away.y > 0.42 || away.y < -0.75) continue;
    for (int j = 0; j < 2; j++){
      float n = uBolts[e*2 + j].x, since = uBolts[e*2 + j].y, lasts = uBolts[e*2 + j].z;      // see PicturePainter::planBolts
      if (since < 0.0) continue;
      float goal = hash1(n + 2.3); vec2 first = WIRES[e*7 + 1 + int(hash1(n + 9.0)*3.99)];
      if (since < lasts && dot(away, away) < 0.50*0.50){
        // 2 to 4 shapes, one after the other
        float many = 2.0 + floor(hash1(n + 3.1)*2.99), shape = floor(since/lasts*many), seed = n + shape*7.7;
        lit[e] = 1.0 - 0.55*since/lasts; all = 1.0;
        vec2 a = shape < 0.5 ? first : WIRES[e*7 + 1 + int(hash1(seed + 4.0)*3.99)], out_ = normalize(a - root), b;
        if (goal < 0.42) b = WIRES[e*7 + (goal < 0.26 ? 5 : 6)];                   // it jumps
        else { float h = (hash1(seed + 5.0) - 0.5)*1.9; b = a + rot(h)*out_*(0.075 + 0.095*hash1(seed + 6.0)); }
        vec3 near = vec3(0.0);
        if (dot(q - a, q - a) < 0.32*0.32){
          arc(q, a, b, seed, 8, 0.0027, g, near);
          for (int i = 0; i < 2; i++){                         // two forks
            float m = float(i), at = 2.0 + 2.0*m + floor(hash1(seed + m + 8.0)*1.99); vec2 c = corner(a, b, seed, at, 8.0);
            vec2 to = rot((hash1(seed + 9.0) < 0.5 ? m*2.0 - 1.0 : 1.0 - m*2.0)*(0.45 + 0.55*hash1(seed + m + 10.0)))*(b - a);
            arc(q, c, c + to*(0.28 + 0.26*hash1(seed + m + 11.0)), seed + 20.0 + m*9.0, 4, 0.0014, g, near);
          }
          // now and then one from strand to strand
          vec2 c = WIRES[e*7 + 1 + int(hash1(seed + 12.0)*3.99)]; if (hash1(seed + 13.0) < 0.6 && distance(c, a) > 0.02) arc(q, a, c, seed + 51.0, 4, 0.0014, g, near);
          near.z += 0.9*exp(-dot(q - a, q - a)*3000.0);
          o.rgb += BLUE*0.42*near.z*(1.0 - o.a); if (uTone > 0.5) over(BLUE, min(near.z*1.3, 1.0), o);
          over(mix(BLUE, PALEBLUE, 0.15), near.y*0.92, o); over(uTone > 0.5 ? PALEBLUE : HOTTEST, near.x, o);
        }
      }
      // sparks that fall and go out
      for (int i = 0; i < 4; i++){
        float m = float(i), h1 = hash1(n + m*1.9 + 13.0), h2 = hash1(n + m*2.7 + 15.0), age = since - 0.03*m, life = 0.32 + 0.34*h1; if (age < 0.0 || age > life) continue;
        vec2 v = normalize(first - root)*0.25 + vec2((h1 - 0.5)*1.1, 0.10 + 0.75*h2), at = first + v*age - vec2(0.0, 2.4*age*age), sp = v - vec2(0.0, 4.8*age); if (at.y < 0.02) continue;
        vec2 tail = sp*0.022; float hh = clamp(dot(at - q, tail)/max(dot(tail, tail), 1e-8), 0.0, 1.0), left = 1.0 - age/life, d = length(q - at + tail*hh);
        over(mix(BLUE, HOTTEST, left*left*(1.0 - 0.7*hh)), clamp(0.5 + (max(0.0024*(1.0 - 0.8*hh), 0.42*g*uPxr) - d)/g, 0.0, 1.0)*min(left*2.2, 1.0), o);
      }
    }
  }
  if (all < 0.5) return;

  // for that moment it lights the hand, in the lines that are already there
  Skin s; if (!skinAt(w, px, s)) return;
  vec3 a1, a2; float wob = wayOf(s, a1, a2), b = 0.0, c = 0.0; gPx = px; vec3 to = reflect(normalize(s.r), s.n);
  for (int e = 0; e < ENDS; e++) if (lit[e] > 0.0){
    vec2 m = 0.25*(WIRES[e*7 + 1] + WIRES[e*7 + 2] + WIRES[e*7 + 3] + WIRES[e*7 + 4]);
    vec3 l = vec3(m.x, m.y + Y0, -FROM_WALL[e] - 0.07) - s.P; float d = length(l), i = lit[e]*1.5*(1.0 - smoothstep(0.14, 0.38, d))/(1.0 + 34.0*d*d); l /= max(d, 1e-3);
    b += i*(0.30 + 0.70*max(dot(s.n, l), 0.0)); c += i*pow(max(dot(to, l), 0.0), 10.0)*s.k.x;
  }
  float I = min(b*(0.55 + 0.75*s.alb) + c*0.8, 1.0); if (I < 0.02) return;
  float ink = uTone > 0.5 ? 1.0 : max(hatch(dot(s.P, a1) + wob, rate(a1, s.n, s.r, s.t), min(I*1.05, 0.78)), max(s.drawn.r - 0.5, 0.0)*2.0*I);
  vec4 under = vec4(mix(BLUE, PALEBLUE, smoothstep(0.35, 0.95, I)), 1.0)*ink*s.drawn.a*clamp(I*1.9, 0.0, 1.0);
  o += under*(1.0 - o.a);
}
#endif

// Light that lies over the lines: pale blue in the lenses, the flame and its glow
void light(vec2 w, float px, float solid, bool inside, inout vec3 col, inout float tone){
  float keep = gPx; gPx = px;
  vec3 r = vec3(w*W - uCam, D)/D;
  vec3 C = gHands ? vec3(uLens.xy, 1.50) : LENS; float big = gHands ? uLens.z/0.250 : 1.0;
  float t = D - C.z; vec2 q = uCam + r.xy*t - vec2(0.0, Y0 + C.y); float g = W/D*gPx*t, s = sign(q.x);
  if (gT > t){
    vec2 v = vec2(abs(q.x) - C.x, q.y*(gHands ? uLens.z/uLens.w : 1.04))/big; g /= big; float a = clamp(0.5 - ((gHands ? pow(pow(abs(v.x)/(1.0 + 0.72*v.y), 2.35) + pow(abs(v.y), 2.35), 1.0/2.35) - 0.003 : length(v)) - 0.250)/g, 0.0, 1.0)*solid;
    if (a > 0.0){
      float z = v.x*s*0.62 + v.y*0.785, band = smoothstep(0.030, 0.045, z)*(1.0 - smoothstep(0.12, 0.135, z)) + smoothstep(0.150, 0.160, z)*(1.0 - smoothstep(0.175, 0.185, z));
      float h = hatch(v.y*0.62 - v.x*s*0.785, g, 0.42)*band;
      col = mix(col, ICE*0.92, a*(0.12 + 0.12*smoothstep(-0.2, 0.25, v.y) + 0.42*h)); tone = mix(tone, 0.2, a*(0.10 + 0.25*band)); if (gHands && uTone > 0.5) tone = mix(tone, 0.25, a*0.70);     // as text: light lenses in a dark rim
      if (BALL && isRoom(uBallRoom, JOURNEY) && uBallLight > 0.0){ vec2 c = (uBall.xy - vec2(C.x*s, C.y))*0.10, m = vec2(v.x*s, v.y); float e = length(m - c*min(1.0, 0.15/max(length(c), 1e-3))); col += EMBER*min(uBallLight, 1.5)*a*(0.55*exp(-e*e*700.0) + 0.16*exp(-e*e*40.0)); }
    }
  }
  t = D - FIRE.z;
  if (inside && gT > t){
    vec2 f = uCam + r.xy*t - vec2(FIRE.x, Y0 + 0.055); float g2 = W/D*gPx*t;
    col += EMBER*0.13*exp(-dot(f - vec2(0.0, 0.12), f - vec2(0.0, 0.12))*9.0)*(1.0 - col);
    if (uFlame > 0.5 || uTone > 0.5){ vec3 c; float a = tongue(f, g2, c); col = mix(col, c, a); tone = mix(tone, 0.0, a); }
  }
  gPx = keep;
}


// The ball itself, or what is left of it. It is drawn on the plane it is in, over everything behind that:
// w is where we look in its room, front how far away the nearest thing there is.
void put(vec3 c, float a, float light, float hot, inout vec3 col, inout float tone){ col = mix(col, c, a); tone = mix(tone, 1.0 - light, a); gWarm = mix(gWarm, hot, a); }

float ember(vec2 q, vec2 a, vec2 b, float r, float g){ vec2 ba = b - a, pa = q - a; float h = clamp(dot(pa, ba)/max(dot(ba, ba), 1e-9), 0.0, 1.0); return clamp(0.5 + (r*(1.0 - 0.75*h) - length(pa - ba*h))/g, 0.0, 1.0); }

bool gInk = false;                    // fire in ink on paper: only the Journey room and the text have colours
const vec3 WHITE = vec3(0.985, 0.980, 0.955);

vec3 flame(float f, float lines){     // f: 0 in the middle, 1 at the edge
  if (gInk) return mix(mix(WHITE, PAPER, smoothstep(0.4, 1.0, f)), INK, lines);
  vec3 c = f < 0.5 ? mix(HOT, GOLD, smoothstep(0.22, 0.5, f)) : mix(GOLD, EMBER, smoothstep(0.5, 0.95, f));
  return mix(c, SOOT, lines);
}

void flying(vec2 q, float g, float tb, float front, float solid, inout vec3 col, inout float tone){
  float R = uBallSize*(uTone > 0.5 ? 1.35 : 1.0), v = length(uBallMove), time = uT + dot(uBall, vec3(0.31, 0.17, -0.23));
  vec3 back = v > 1e-3 ? -uBallMove/v*R*min(v*1.5, 7.0) : vec3(0.0);
  float sc = min(tb/max(tb - back.z, 0.30*tb), 2.2); vec2 c = vec2(uBall.x, uBall.y + Y0) - uCam;
  vec2 tail = (c + back.xy)*sc - c + vec2(0.0, R*2.1/(1.0 + 0.5*v)); float len = max(length(tail), 1e-4);
  float reach = R*2.4*max(sc, 1.0) + len; if (dot(q, q) > reach*reach*2.6) return;
  // a warm glow in the air around it
  if (!gInk && front > tb - R){ float halo = exp(-length(q)/(R*2.6))*0.62*solid; col = mix(col, col*vec3(1.0, 0.80, 0.52) + EMBER*0.20, halo); gWarm = max(gWarm, halo); tone = max(tone - halo*0.10, 0.0); }
  vec2 y = tail/len, x = vec2(-y.y, y.x); vec2 p = vec2(dot(q, x), dot(q, y))/R; float l = len/R, px = g/R, beat = floor(time*13.0);
  float wide = mix(1.0, sc, clamp(p.y/l, 0.0, 1.0)), d = length(p), an = atan(p.x, p.y);
  float shown = solid*clamp(0.5 + (front - tb + R*sqrt(max(1.0 - dot(p, p)*0.45, 0.0)))/(R*0.12), 0.0, 1.0);
  if (uTone > 0.5){                                           // for characters: a dark seam around it
    float seam = (1.0 - smoothstep(1.35, 2.1, length(vec2(p.x, min(p.y, 0.0) + max(p.y - l*0.5, 0.0)))))*shown; tone = mix(tone, max(tone, 0.80), seam*0.85);
  }
  if (gInk && shown > 0.0 && p.y < 1.2 && d < 2.6){
    float u = an/(2.0*PI)*30.0, z = abs(fract(u) - 0.5), h = hash1(mod(floor(u), 30.0) + mod(beat, 4.0)*7.0), up = 1.0 - smoothstep(0.2, 1.2, p.y);
    float clear = (1.0 - smoothstep(1.25, 1.75 + 0.7*h, d))*up; col = mix(col, WHITE, clear*shown*0.92);
    float in1 = 1.45 + 0.10*h, in2 = in1 + 0.28 + 0.75*h*h; put(INK, clamp(0.5 + (0.030*(1.0 - (d - in1)/(in2 - in1)) + 0.25*px - z/30.0*2.0*PI*d)/px, 0.0, 1.0)*step(in1, d)*step(d, in2)*shown*up, 0.0, 0.0, col, tone);
  }
  // tongues of flame, the long ones in the middle, one over the other
  if (p.y > -1.2 && shown > 0.0) for (int i = 0; i < 9; i++){
    float k = float(i), h = hash1(k + 3.0), m = (k < 4.5 ? k : 8.0 - k)/4.0, side = k < 4.5 ? -1.0 : 1.0;      // from the outside to the middle, left and right
    float beatlen = noise(vec2(time*7.0 + k*5.0, k)), from = side*0.80*(1.0 - m)*(1.0 + 0.1*h), L = (0.9 + l*(0.42 + 0.62*m))*(0.72 + 0.55*beatlen);
    float u = (p.y + 0.25)/L; if (u < 0.0 || u > 1.0) continue;
    float mid = from*(1.0 - 0.55*u*(1.0 - m)) + (0.20 + 0.10*h)*sin(u*5.5 - time*(12.0 + 3.0*h) + k*2.1)*u*(1.0 + 0.10*l) + side*0.10*u*u*l*(1.0 - m)*0.6;
    float w = (0.34 + 0.16*m)*pow(1.0 - u, 0.80)*(0.62 + 0.62*sin(min(u*1.9, 1.0)*PI*0.75))*wide, e = p.x - mid*wide;
    float inside = w - abs(e), a = clamp(0.5 + inside/px, 0.0, 1.0)*shown; if (a <= 0.0) continue;
    float f = clamp(0.38 + 0.50*u + 0.34*abs(e)/max(w, 1e-3), 0.0, 1.0);
    float ln = hatch(e/max(w, 0.05)*0.42 + 0.25, px/max(w, 0.05)*0.42, (gInk ? 0.55 : 0.40)*smoothstep(0.45, 0.95, f)); ln = max(ln, bar(inside/px, 0.80*uPxr)*0.92);
    put(flame(f, uTone > 0.5 ? 0.0 : ln), a, uTone > 0.5 ? mix(1.0, 0.72, f) : 1.0, 0.5 + 0.5*f, col, tone);
  }
  // the ball: a fringe of small flames, and a white middle with strokes that curl into it
  {
    float n = 11.0, u = (an - 0.75*max(d - 0.6, 0.0)*sin(an) + 0.16*sin(an*3.0 + beat*2.0))/(2.0*PI)*n, id = mod(floor(u), n), z = fract(u) - 0.5, h = hash1(id + beat*3.0);
    float o = 0.90 + (0.08 + 0.46*h*h)*pow(max(1.0 - 2.0*abs(z), 0.0), 1.0 + h), joined = smoothstep(0.25, 0.85, p.y/max(d, 1e-3));     // the tail grows out of it, with no line between them
    o = mix(o, 0.90 + 0.10*sin(an*9.0 + beat*2.0), joined);
    float w = (o - d)/1.5, a = clamp(0.5 + w/px, 0.0, 1.0)*(1.0 - joined*smoothstep(0.62, 0.92, d))*shown;
    if (a > 0.0){
      float curl = an/(2.0*PI)*7.0 + d*2.9 - time*1.6 + 0.5*sin(an*2.0 + 1.0), cz = abs(fract(curl) - 0.5), which = hash1(mod(floor(curl), 7.0) + 2.0);
      float ln = bar(cz/7.0*2.0*PI*d/px, (0.014 + 0.034*which)*smoothstep(0.66 - 0.34*which, 0.80, d)*(1.0 - smoothstep(0.82, 1.05, d))/px)*step(0.3, d)*0.75;
      ln = max(ln, bar(w/px, 0.80*uPxr)*0.92*(1.0 - joined));
      put(flame(clamp(0.02 + 0.80*d*d*d, 0.0, 1.0), uTone > 0.5 ? 0.0 : ln), a, 1.0, smoothstep(0.3, 1.0, d)*0.7 + 0.2, col, tone);
    }
  }
  // embers it leaves behind
  if (p.y > 0.6 && front > tb - R) for (int i = 0; i < 3; i++){
    float k = float(i), n = 1.15 + 0.5*k, u = p.y/n - time*(3.0 + k*1.3) + k*0.37, id = floor(u), h = hash1(id + k*17.0), h2 = hash1(id*1.7 + k*5.0 + 3.0);
    float far = p.y/(l*1.5 + 2.0), across = (h - 0.5)*(1.5 + 1.5*far)*min(wide, 1.3); if (far > 1.0 || h2 < 0.25) continue;
    float e = ember(vec2(p.x - across, (fract(u) - 0.35)*n), vec2(0.0), vec2(0.0, 0.08 + 0.26*h2)*min(1.0 + v*0.2, 1.7), max(0.062*(1.0 - far)*(0.5 + h2), 0.55*uPxr*px), px)*solid;
    put(gInk ? INK : mix(vec3(0.80, 0.33, 0.06), GOLD, h2*0.7), e, 0.9, 1.0, col, tone);
  }
}

void bursting(vec2 q, float g, float tb, float front, float solid, inout vec3 col, inout float tone){
  float t = uBurst/0.8, size = 0.78; if (t > 1.0 || dot(q, q) > size*size*2.6) return;
  float out_ = 1.0 - pow(1.0 - t, 3.0), px = g/size; vec2 p = q/size; float d = length(p), an = atan(p.y, p.x), beat = floor(uBurst*18.0);
  // it is round: in front of what is behind its surface
  float round_ = sqrt(max(1.0 - d*d*0.55, 0.0)); solid *= clamp(0.5 + (front - tb + 0.62*size*round_)/(0.10*size), 0.0, 1.0); if (solid <= 0.0) return;
  bool night = gRoom == JOURNEY && uTone < 0.5;

  float glow = exp(-d*2.0)*(1.0 - smoothstep(0.15, 0.85, t))*0.75*solid; if (!gInk) col = mix(col, col*vec3(1.0, 0.82, 0.55) + EMBER*0.28, glow); gWarm = max(gWarm, glow); tone *= 1.0 - 0.25*glow;

  if (uTone > 0.5){ float edge = 0.45 + 0.80*out_; tone = mix(tone, max(tone, 0.86), solid*(1.0 - smoothstep(edge - 0.10, edge + 0.22, d))*(1.0 - smoothstep(0.75, 1.0, t))); }

  // smoke, in rings of thin lines, that rises and falls to pieces
  float seen = smoothstep(0.10, 0.28, t);
  if (seen > 0.0) for (int i = 0; i < 11; i++){
    float k = float(i), h = hash1(k + 7.0), h2 = hash1(k*2.3 + 1.0), b = (k + 0.7*h)/11.0*2.0*PI;
    vec2 c = vec2(cos(b), 0.9*sin(b))*(0.42 + 0.40*h2)*out_ + vec2(0.05*sin(k*3.0 + t*4.0), 0.46*t*t);
    float R = (0.15 + 0.13*h)*seen*(1.0 + 0.45*t), e = length(p - c); if (e > R*1.15) continue;
    vec2 z = (p - c)/R; float rag = R*(1.0 + 0.10*sin(atan(z.y, z.x)*5.0 + k*2.0));
    float left = 1.0 - smoothstep(0.52 + 0.22*h2, 0.98, t), torn = smoothstep(-0.12, 0.12, left*1.3 - 0.15 - noise(z*2.3 + k*4.0));
    float a = clamp(0.5 + (rag - e)/px, 0.0, 1.0)*torn*solid; if (a <= 0.0) continue;
    float shade_ = clamp(0.40 - 0.36*dot(z, vec2(-0.45, 0.80)) + 0.10*sin(e/R*9.0), 0.05, 0.80), warm = (1.0 - smoothstep(0.15, 0.55, t))*(1.0 - smoothstep(0.2, 1.0, d));
    float turn = atan(z.y, z.x)/(2.0*PI), ln = hatch(e/R*0.50 + turn*0.25, px/R*0.50, shade_); ln = max(ln, bar((rag - e)/px, 0.7*uPxr));
    vec3 body = gInk ? PAPER : night ? mix(EARTH*0.8, EMBER*0.45, warm*0.6) : mix(PAPER*0.94, vec3(0.98, 0.70, 0.40), warm*0.8), ink = gInk ? INK : night ? mix(PALE*0.62, EMBER, warm) : mix(INK, SOOT, warm);
    put(mix(body, ink, ln), a, uTone > 0.5 ? mix(0.30, 0.74, 1.0 - shade_) : 0.5, warm*0.8, col, tone);
  }

  // two stars of flame, that open into a ring
  float grow = smoothstep(-0.10, 0.16, t)*(0.86 + 0.30*out_), gone = smoothstep(0.20, uTone > 0.5 ? 0.78 : 0.62, t);
  if (gone < 1.0) for (int i = 0; i < 2; i++){
    float k = float(i), n = i == 0 ? 19.0 : 12.0, R = grow*(i == 0 ? 1.0 : 0.63);
    float u = (an + (0.16 + 0.35*k)*sin(d*5.0 + k*2.0) + k)/(2.0*PI)*n, id = mod(floor(u), n), x = fract(u) - 0.5;
    float h = hash1(id + k*31.0 + floor(beat*0.5)*3.0), h2 = hash1(id*1.9 + 4.0 + k*7.0);
    x += (h2 - 0.5)*0.5*smoothstep(0.45, 1.0, d/R)*(1.0 - 4.0*x*x);
    float tip = R*(0.70 + 0.42*h), low = R*0.46, o = low + (tip - low)*pow(max(1.0 - 2.0*abs(x), 0.0), 1.35);
    float in2 = R*1.02*gone*smoothstep(0.03, 0.25, gone) + 0.10*gone*(noise(vec2(u*1.3, beat)) - 0.5);       // the hole in it
    float slope = 1.0 + 1.6*step(low, d), w = min((o - d)/slope, in2 > 0.03 ? d - in2 : 1.0), a = clamp(0.5 + w/px, 0.0, 1.0)*solid; if (a <= 0.0) continue;
    float f = clamp((d - in2)/max(o - in2, 1e-3), 0.0, 1.0); f = i == 0 ? 0.42 + 0.58*f : 0.15 + 0.70*f; f = mix(f, 0.60 + 0.4*f, gone);
    float ln = hatch(u*0.5, px/max(d, 0.05)/(2.0*PI)*n*0.5, (gInk ? 0.62 : 0.46)*smoothstep(0.35, 1.0, f)); ln = max(ln, bar(w/px, (i == 0 ? 0.95 : 0.7)*uPxr)*0.92);
    put(flame(f, uTone > 0.5 ? 0.0 : ln), a, uTone > 0.5 ? mix(1.0, 0.70, smoothstep(0.5, 1.0, f)) : 1.0, 0.45 + 0.55*f, col, tone);
  }
  // sparks that fly out and fall, in ink not across the white middle
  float solid2 = solid;
  for (int i = 0; i < 22; i++){
    float k = float(i), b = (k + hash1(k + 11.0))/22.0*2.0*PI, h = hash1(k + 12.0), sp = (0.75 + 0.75*h)*1.02; vec2 dir = vec2(cos(b), sin(b));
    vec2 at = dir*sp*out_ - vec2(0.0, 0.62*t*t); if (dot(p - at, p - at) > 0.04) continue;
    vec2 was = dir*sp*(1.0 - pow(1.0 - max(t - 0.11, 0.0), 3.0)) - vec2(0.0, 0.62*max(t - 0.11, 0.0)*max(t - 0.11, 0.0));
    float left = 1.0 - smoothstep(0.55 + 0.25*h, 1.0, t), e = ember(p, at, was, max((uTone > 0.5 ? 0.045 : 0.024)*left*(0.6 + h), 0.8*uPxr*px*step(0.05, left)), px)*solid;
    if (gInk){ float clear = smoothstep(0.50, 0.85, d/max(grow, 0.2)); if (gone < 1.0) solid2 = solid*clear; else solid2 = solid; e *= gone < 1.0 ? clear : 1.0; }
    if (gInk) put(PAPER, ember(p, at, was, max(0.024*left*(0.6 + h), 0.8*uPxr*px*step(0.05, left)) + 1.4*uPxr*px*step(0.05, left), px)*solid2, 0.0, 0.0, col, tone);
    put(gInk ? INK : mix(vec3(0.82, 0.32, 0.05), GOLD, h*(1.0 - t)), e, 0.95, 1.0, col, tone);
  }
  // the flash
  float flash = (1.0 - smoothstep(0.02, 0.22, t))*(1.0 - smoothstep(0.10, 0.75, d)); put(gInk ? WHITE : HOT, flash*solid, 1.0, 0.35, col, tone);
}

void fire(vec2 w, float px, float front, float solid, inout vec3 col, inout float tone){
  float tb = D - uBall.z; if (tb < 0.06 || solid <= 0.0) return;
  vec2 q = uCam + (w*W - uCam)/D*tb - vec2(uBall.x, uBall.y + Y0); float g = W/D*px*tb;
  gInk = uTone < 0.5 && !isRoom(uBallRoom, JOURNEY);
  if (uBurst >= 0.0) bursting(q, g, tb, front, solid, col, tone); else if (uBallSize > 0.0) flying(q, g, tb, front, solid, col, tone);
}

// What there is at picture point w in gRoom, without the balustrades of the library
Px lookAt(vec2 w, bool objectsOnly, out bool hit){
  Px o; o.ink = 0.0; o.tone = 0.0; hit = false; gGround = PAPER; gLine = INK; gT = 1e3;
  if (BALL) findBall();
  vec3 C = vec3(uCam, -D);
  vec3 r = (vec3(w*W, 0.0) - C)/D;
  float L = length(r);
  // where the ray leaves the room
  float tx = (r.x > 0.0 ? RX - C.x : -RX - C.x)/(abs(r.x) < 1e-6 ? (r.x > 0.0 ? 1e-6 : -1e-6) : r.x);
  float ty = (r.y > 0.0 ? Y1 - C.y : Y0 - C.y)/(abs(r.y) < 1e-6 ? (r.y > 0.0 ? 1e-6 : -1e-6) : r.y);
  float tw = min(min(tx, ty), D);
  float edge; float t = march(C, r, L, 1.9, tw, edge);
  float outline = edge < 1e8 ? clamp(1.0 - (edge - 0.65*uPxr), 0.0, 1.0) : 0.0;
  vec3 a1, a2, n, P; float T, extra = 0.0;

  if (t > 0.0){
    hit = true; gT = t;
    P = C + r*t;
    gThing = gRoom == GYM && all(lessThan(abs(vec3(P.x, P.y - Y0, -P.z) - uThing), uThingHalf)) ? 1.0 : 0.0;
    float id = map(P).y; int group = gGroup;
    if (gRoom == CONTROL && id > 59.8 && id < 61.2){ if (!monitor(C, r, id > 60.5, o)){ gGround = INK; o.ink = 0.0; o.tone = 0.9; } return o; }
    n = normalAt(P, max(0.0007, 0.6*W/D*gPx*t));
    if (BALL && gBallAt < 9) gLit = ballLit(P, n, gTo);
    if (gRoom == JOURNEY) return nightThing(P, n, r, t, id);
    float ndv = max(dot(n, -r/L), 0.0);
    vec3 ld = normalize(lightPos() - P);
    float sh = shadow(P + n*0.012, ld, 2.2);
    float ao = clamp(0.35 + 0.65*map(P + n*0.10).x/0.10, 0.0, 1.0);
    if (gRoom == LIBRARY && over(gOnly) > 0){ int keep = gOnly; gOnly = over(keep); ao = min(ao, clamp(0.35 + 0.65*map(P + n*0.10).x/0.10, 0.0, 1.0)); gOnly = keep; }
    float I = lit(P, n, sh)*ao; if (gRoom == CONTROL) I += spill(P, n)*ao;
    float alb = 1.0;
    a1 = abs(n.y) > 0.80 ? vec3(0,0,1) : vec3(0,1,0); a2 = abs(n.y) > 0.80 ? vec3(1,0,0) : normalize(vec3(n.z, 0.35, -n.x) + 1e-4);
    float spec = pow(max(dot(reflect(r/L, n), ld), 0.0), 24.0);
    if (id < 1.5){ a1 = normalize(vec3(0.12,1.0,0.10)); alb = uTone > 0.5 && gRoom == LIBRARY ? 1.9 : 1.02; }
    else if (id < 2.5){ a1 = abs(n.y) > 0.7 ? vec3(0,0,1) : vec3(0,1,0); alb = 1.0; }
    else if (id < 3.5) alb = 0.80;
    else if (id < 4.5) alb = 0.62;
    else if (id < 11.5){ alb = 0.36; I += spec*2.2; a1 = normalize(vec3(0.25,1.0,0.0)); }
    else if (id < 12.5){ alb = 0.62; I += spec*0.8; }
    else if (id < 13.5){ alb = 0.30; I += spec*3.0; a1 = normalize(vec3(0.10,1.0,0.15)); }
    else if (id < 14.5){ alb = 0.80; a1 = normalize(vec3(0.8,0.6,0.0)); }
    else if (id < 15.5){                           // loaded bars: light, with a dark hole in the plates, or they are lost in the text
      alb = 0.80; I = max(I, 0.42) + spec*1.5; a1 = normalize(vec3(0.25,1.0,0.0));
    }
    else if (id < 21.5){ alb = 0.86; I = I*0.9 + spec*3.0; a1 = normalize(vec3(0.05,1.0,0.10)); }
    else if (id < 22.5){ alb = 0.78; a1 = abs(n.x) > 0.7 ? vec3(0,1,0) : vec3(1,0,0); a2 = vec3(0,0.7,0.7); }
    else if (id < 23.5) alb = 0.80;
    else if (id < 24.5){ alb = 0.66; a1 = normalize(vec3(0,1,1)); a2 = normalize(vec3(0,1,-1)); }
    else if (id < 25.5){ alb = 0.36; I = max(I, n.y < -0.05 ? 2.6 : 0.0); }
    else if (id < 26.5) I = 9.0;
    else if (id > 69.5){                           // the library
      vec3 p = vec3(P.x, P.y - Y0, -P.z), up = upOf(group), m = vec3(n.xy, -n.z);
      float g = max(max(rate(vec3(1,0,0), n, r, t), rate(vec3(0,1,0), n, r, t)), rate(vec3(0,0,1), n, r, t)), high = dot(m, up);
      a1 = abs(n.y) > 0.7 ? vec3(0,0,1) : vec3(0,1,0); a2 = abs(n.y) > 0.7 ? vec3(1,0,0) : normalize(vec3(n.z, 0.8, -n.x));
      if (id < 70.5 && uTone > 0.5){ alb = high > 0.7 ? 1.6 : 0.42; I = high > 0.7 ? max(I, 0.55) : I; }
      else if (id < 70.5) alb = high > 0.7 ? 1.15 : (high < -0.7 ? 0.80 : (abs(m.z) > 0.7 && group != 0 && group != 1 && group != 4 && group != 5 ? 0.62 : 0.86));
      else if (id < 71.5){ alb = 0.62; I += spec*0.8; a1 = normalize(vec3(0.3,1.0,0.0)); }
      else if (id < 72.2){                         // a bookcase: across, up from its lowest board, and out of it
        vec3 q = group == 8 ? vec3(p.x + 0.25, 2.88 - p.y, p.z) : vec3(p.y - 1.01, 1.98 - p.x, p.z), rd = vec3(r.xy, -r.z); alb = 0.62;
        if (m.z > 0.7){ float w; alb = shelves(q.xy, group == 8 ? vec3(rd.x, -rd.y, -rd.z) : vec3(rd.y, -rd.x, -rd.z), g, extra, w); a1 = (w > 0.5) == (group == 8) ? vec3(1,0,0) : vec3(0,1,0); }
      }
      else if (id < 73.0){ alb = 0.35 + 0.75*hash1(floor(p.y/0.045)*3.1 + 2.0); if (abs(n.y) < 0.7) extra = lineAt(min(fract(p.y/0.045), 1.0 - fract(p.y/0.045))*0.045, g, 1.2); }
      else if (id < 73.5) alb = 0.60;
      else if (id < 74.5){ alb = 1.35; a1 = vec3(1,0,0); }
      else { alb = 0.95; I = max(I, 0.75); }
      if (group == 9 || (group == 16 && id < 74.5)) I += 0.075/(0.05 + dot(p - vec3(1.30, 2.27, 1.49), p - vec3(1.30, 2.27, 1.49)));    // the lamp
    }
    else if (id > 50.0){
      vec3 p = vec3(P.x, P.y - Y0, -P.z);
      if (id < 51.5){ alb = 0.98; a1 = normalize(vec3(0.5,1.0,0.2)); vec2 u = vec2(p.x + p.z, p.y)/0.075; u.x += 0.5*mod(floor(u.y), 2.0); vec2 f = fract(u) - vec2(0.5, 0.9); extra = lineAt(abs(length(f) - 0.62)*0.075, rate(vec3(0,1,0), n, r, t), 0.9)*step(f.y, 0.0)*0.8; }
      else if (id < 52.5) alb = 0.45;
      else if (id < 53.5){                        // poker chips
        a1 = vec3(0,1,0); alb = 0.95; float y = (p.y - 0.735)/0.027, g = rate(vec3(0,1,0), n, r, t);
        if (abs(n.y) < 0.5){ extra = lineAt(min(fract(y), 1.0 - fract(y))*0.027, g, 1.3); float w = atan(n.x, n.z)*8.0/(2.0*PI) + hash1(floor(y))*3.0; alb = fract(w) < 0.42 ? 0.14 : (mod(floor(y*0.31 + p.x*3.0), 2.0) < 0.5 ? 1.05 : 0.55); }
        else { vec3 c = p - vec3(1.27, 0.0, 1.18); float best = 9.0; for (int i = 0; i < 7; i++){ float a = float(i)*0.8976 + 0.3; best = min(best, length(c.xz - (i == 6 ? vec2(0.0) : vec2(cos(a), sin(a))*0.255))); } extra = lineAt(abs(best - 0.058), rate(vec3(1,0,0), n, r, t), 1.3); }
      }
      else if (id < 56.5){                        // the small screen: tiled windows and a bar
        vec2 b; vec3 q = toScreen(p, b), q2 = toScreen(p + vec3(n.x, n.y, -n.z)*0.01, b);
        alb = 0.20; I += spec;
        if ((q2 - q).z > 0.009){
          float g = max(rate(vec3(0,1,0), n, r, t), 1e-6); vec2 u = q.xy; a1 = vec3(0,1,0);
          float in_ = aaBox(u, b - 0.008, g), glow = 0.0, y0 = -b.y + 0.075;
          float split = 0.08;
          bool right = u.x > split; vec2 lo = vec2(right ? split : -b.x, y0), hi = vec2(right ? b.x : split, b.y);
          if (right){ float m = 0.02; if (u.y > m) lo.y = m; else hi.y = m; }
          vec2 c = 0.5*(lo + hi), hs = 0.5*(hi - lo) - 0.014;
          float w = max(abs(u.x - c.x) - hs.x, abs(u.y - c.y) - hs.y);
          glow = w < 0.0 ? 0.08 : 0.26;           // windows on a lighter wallpaper
          glow = max(glow, lineAt(abs(w), g, 1.3)*(right ? 0.55 : 1.0));
          if (w < -0.018 && u.y > y0){ float ln = floor((hi.y - u.y - 0.03)/0.034), len = 0.25 + 0.65*hash1(ln*3.1 + lo.x*7.0 + lo.y*3.0); float fx = (u.x - lo.x - 0.03)/(hi.x - lo.x - 0.06), fy = fract((hi.y - u.y - 0.03)/0.034); if (hash1(ln + 7.0) > 0.16 && fx > 0.0 && fx < len && fy > 0.30 && fy < 0.72) glow = right ? 0.36 : 0.52; }
          if (u.y < y0){ glow = 0.06; float px = (u.x + b.x)/0.115; float pf = fract(px), pn = floor(px); if (pn < 5.0 && pf > 0.12 && pf < 0.88 && abs(u.y - y0 + 0.036) < 0.019) glow = pn == 2.0 ? 0.62 : 0.34; }
          alb = 1.0; I = mix(0.10, glow, in_);
        }
      }
      else if (id < 57.5){ alb = 0.50; extra = abs(n.y) > 0.7 ? max(lineAt(abs(fract(p.x/0.034) - 0.5)*0.034, rate(vec3(1,0,0), n, r, t), 0.9), lineAt(abs(fract(p.z/0.034) - 0.5)*0.034, rate(vec3(0,0,1), n, r, t), 0.9))*0.8 : 0.0; }
      else if (id < 58.5){ alb = 0.40; a1 = normalize(vec3(0.3,1.0,0.0)); }
      else if (id < 59.5){ alb = 0.34; if (n.z < -0.0 || abs(n.x) > 0.7){ float y = p.y/0.105; extra = lineAt(min(fract(y), 1.0 - fract(y))*0.105, rate(vec3(0,1,0), n, r, t), 1.3); if (abs(fract(y) - 0.5) < 0.13 && abs(p.z - 2.16) < 0.014) alb = 6.0; } }
    }
    else {
      vec2 b; vec3 p = vec3(P.x, P.y - Y0, -P.z); vec3 q = toPhone(p, b);
      vec3 nq = vec3(0.0); { vec2 bb; vec3 q2 = toPhone(p + vec3(n.x, n.y, -n.z)*0.01, bb); nq = (q2 - q)/0.01; }
      alb = 0.16; I += spec*0.8;
      if (nq.z > 0.9){
        float g = rate(vec3(1,0,0), n, r, t)*0.9; float ln;
        float a = phoneInk(q, b, max(g, 1e-6), ln);
        float inS = step(max(abs(q.x) - b.x, abs(q.y) - b.y), -0.022);
        alb = 1.0; I = inS > 0.5 ? mix(1.15, 0.03, a) : 0.10; extra = ln;
        vec2 e = vec2(1,0);
      }
      a1 = vec3(0,1,0);
    }
    float rim = 1.0 - smoothstep(0.0, 0.26, ndv);
    if (BALL && gBallAt < 9){
      vec3 lb = gTo; float b = gLit*ao; bool glass = (id > 53.5 && id < 56.5 && alb > 0.9) || (id > 40.0 && id < 50.0);
      float shiny = id > 10.5 && id < 21.5 ? 1.0 : (glass ? 0.6 : 0.10), s = shiny*b*3.0*pow(max(dot(reflect(r/L, n), lb), 0.0), 22.0);
      I = I*(1.0 - 0.42*gDim) + (glass ? 0.12 : 1.0)*b; T = 1.0 - clamp(bright(I*alb + s), 0.0, 1.0);
      T = max(T, rim*0.75*(1.0 - 0.5*min(b, 1.0))); warmUp(b*(glass ? 0.35 : 1.0) + s + gWarm*1.5);
    } else {
    T = 1.0 - clamp(I*alb, 0.0, 1.0);
    T = max(T, rim*0.75);
    }
  } else {
    if (objectsOnly && outline < 0.01) return o;
    if (objectsOnly){ hit = true; if (gRoom == CONTROL) gGround = NIGHT; o.ink = outline; o.tone = gRoom == CONTROL ? 1.0 : outline; return o; }
    t = tw; P = C + r*t; gT = t;
    n = tw == D ? vec3(0,0,-1) : (tw == tx ? vec3(-sign(r.x),0,0) : vec3(0,-sign(r.y),0));
    if (BALL && gBallAt < 9) gLit = ballLit(P, n, gTo);
    if (gRoom == JOURNEY) return nightAround(P, n, r, t, w, outline);
    float alb = wallTone(P, n, r, t, a1, a2, extra);
    vec2 sa = shadeAt(P, n);
    float I = lit(P, n, sa.x)*corner(P)*sa.y; if (gRoom == CONTROL) I += spill(P, n);
    float ball = gLit;
    // the frame of the picture on the far wall
    if (n.z < -0.5){
      float f = rectNorm(w)/S;
      vec2 e = vec2(w.x > 0.0 ? w.x/VMAX.x : w.x/VMIN.x, w.y > 0.0 ? w.y/VMAX.y : w.y/VMIN.y);
      bool side = e.x > e.y;
      float ext = side ? abs(w.x > 0.0 ? VMAX.x : VMIN.x) : abs(w.y > 0.0 ? VMAX.y : VMIN.y);
      float g = gPx/(S*ext);
      float dW = (f - 1.0)*S*ext;                  // distance from the picture, in picture units
      float gd = gPx;
      if (dW < 0.062){
        float m = dW/0.062;
        float lightSide = side ? (w.x > 0.0 ? 0.35 : 0.85) : (w.y > 0.0 ? 0.95 : 0.22);
        float tone = m < 0.30 ? 0.0 : (m < 0.40 ? 0.95 : (m < 0.74 ? 1.0 - lightSide*0.75 : (m < 0.86 ? 0.30 : 0.96)));
        T = tone; extra = 0.0; gGround = PAPER;      // no tint here, on the white mat it would be a coloured strip
        if (BALL && gBallAt < 9){ float b = frameLit(P, side, w, m, ball); T = mix(T, 1.0 - (1.0 - T)*0.62, gDim); T *= 1.0 - 0.80*(1.0 - exp(-b*1.5)); warmUp(b); }
        extra = max(extra, lineAt(abs(dW - 0.062*0.30), gd, 1.2));
        extra = max(extra, lineAt(abs(dW - 0.062), gd, 1.4));
        extra = max(extra, lineAt(abs(dW), gd, 1.6));
        o.tone = max(T, extra*0.8);
        o.ink = max(engrave(T, dW*W, gd*W, (side ? w.y : w.x)*W, gd*W), extra);
        o.ink = max(o.ink, outline); o.tone = max(o.tone, outline);
        return o;
      }
      // its shadow on the wall
      vec2 ws = w - vec2(0.020, -0.034); float fs = rectNorm(ws)/S;
      vec2 es = vec2(ws.x > 0.0 ? ws.x/VMAX.x : ws.x/VMIN.x, ws.y > 0.0 ? ws.y/VMAX.y : ws.y/VMIN.y);
      float exs = es.x > es.y ? abs(ws.x > 0.0 ? VMAX.x : VMIN.x) : abs(ws.y > 0.0 ? VMAX.y : VMIN.y);
      I *= mix(0.30, 1.0, smoothstep(0.050, 0.085, (fs - 1.0)*S*exs));
    }
    if (BALL && gBallAt < 9){ T = 1.0 - clamp(bright((I*(1.0 - 0.42*gDim) + ball*mix(0.65, 1.0, sa.y))*alb*1.16), 0.0, 1.0); warmUp(ball); }
    else
    T = 1.0 - clamp(I*alb*1.16, 0.0, 1.0);
    // edges of the room
    float g = W/D*gPx*t;
    float cr = max(max(lineAt(RX - abs(P.x), rate(vec3(1,0,0), n, r, t), abs(n.x) > 0.5 ? 0.0 : 1.5),
                       lineAt(min(P.y - Y0, Y1 - P.y), rate(vec3(0,1,0), n, r, t), abs(n.y) > 0.5 ? 0.0 : 1.5)),
                       lineAt(-P.z, rate(vec3(0,0,1), n, r, t), abs(n.z) > 0.5 ? 0.0 : 1.5));
    extra = max(extra, cr);
  }

  // a hand cut these lines
  float wob = (noise(P.xy*3.0 + P.z*2.1) - 0.5)*0.010 + (noise(P.yz*19.0 + P.x*7.0) - 0.5)*0.0045;
  float g1 = rate(a1, n, r, t), g2 = rate(a2, n, r, t);
  o.tone = max(max(T, extra*(uTone > 0.5 ? 0.25 : 0.7)), outline);
  o.ink = max(max(engrave(T, dot(P, a1) + wob, g1, dot(P, a2) - wob, g2), extra), outline);
  return o;
}

// Shade the inside of gRoom at picture point w
Px look(vec2 w, bool objectsOnly, out bool hit){
  gFront = objectsOnly; Px o = lookAt(w, objectsOnly, hit); if (gRoom != LIBRARY) return o;
  vec3 C = vec3(uCam, -D); vec2 b = rails(C, (vec3(w*W, 0.0) - C)/D, min(gT, D));
  if (b.y > 0.0){ o.ink = mix(o.ink, b.x, b.y); o.tone = mix(o.tone, 0.72, b.y*0.9); hit = hit || (objectsOnly && b.y > 0.35); }
  return o;
}

// How far outside the hole in the paper, in CSS pixels, and how wide the torn edge is there
float beyondHole(vec2 p, out float torn){
  vec2 h = p - uHole.xy; float a = atan(h.y, h.x); vec2 c = vec2(cos(a), sin(a));
  float rag = 0.60*(noise(c*1.7 + 3.0) - 0.5) + 0.34*(noise(c*4.6 + 11.0) - 0.5) + 0.16*(noise(c*13.0 + 5.0) - 0.5) + 0.07*(noise(c*37.0) - 0.5);
  torn = 2.0 + 7.5*smoothstep(0.25, 0.80, noise(c*2.6 + 21.0)) + 2.2*(noise(c*19.0 + 7.0) - 0.5);
  return (length(h) - uHole.z*(1.0 + rag*0.34))*uPlate.w/uPxr;
}

// From the screen to a place in a room: how many rooms further in than uBase, where on its picture, and how close to the edge
float placeAt(vec2 p, out vec2 w, out float rn){
  vec2 q = vec2(1.0, 0.0) + cmul(p - uPa, cdiv(uDc, cmul(uAl, uWa)));
  float lr = 0.5*log(max(dot(q, q), 1e-20)), th = atan(q.y, q.x);
  vec2 e = cmul(uAl, vec2(lr, th));
  w = cmul(uWa, exp(e.x)*vec2(cos(e.y), sin(e.y)));
  gPx = length(uDc)*exp(e.x - lr)/uPlate.w;
  rn = rectNorm(w);
  float lv = floor(-log(rn)/LS), k = exp(lv*LS);
  w *= k; gPx *= k; rn *= k;
  return lv;
}

// How solid the things in front of the picture are, one room further out than this one, or two
float solidAt(float lv){ return lv < 0.5 && lv > -0.5 ? uPass.x : (lv > 0.5 && lv < 1.5 ? uPass.y : 1.0); }
float solidTwice(float lv){ return lv < 0.5 ? uPass.x*smoothstep(0.0, 1.0, abs(uAl.y)) : (lv < 1.5 ? uPass.x : (lv < 2.5 ? uPass.y : 1.0)); }

#ifdef LIVE
void main(){
  outColor = vec4(0.0);
  vec2 p = (gl_FragCoord.xy - uPlate.xy)/uPlate.w, pe = (abs(gl_FragCoord.xy - uPlate.xy) - uPlate.zw)/uPxr;
  if (uTone < 0.5 && max(pe.x, pe.y) > -1.2) return;
  if (uHole.z > 0.0){ float torn; if (beyondHole(p, torn) < torn + 1.5) return; }

  vec2 w; float rn, lv = placeAt(p, w, rn), room = mod(uBase + lv, NR), outer = mod(room + NR - 1.0, NR), px = gPx, solid = 1.0;
  bool inside = isRoom(room, JOURNEY); vec2 here = w;
  if (isRoom(outer, JOURNEY)){ w *= S; px *= S; solid = solidAt(lv); }         // the hands reach over the library, and the gym in it
  else if (isRoom(outer, LIBRARY)){ w *= S*S; px *= S*S; solid = solidTwice(lv); }
  else if (!inside) return;

  vec4 o = vec4(0.0);
  if (inside && uFlame > 0.5 && uTone < 0.5){
    float t = D - FIRE.z; vec3 c; float a = tongue(uCam + (w*W - uCam)/D*t - vec2(FIRE.x, Y0 + 0.055), W/D*px*t, c);
    if (a > 0.0){ Skin s; if (uHands > 0.999 && skinAt(w, px, s) && s.t < t) a *= 1.0 - s.drawn.a; over(c, a, o); }
  }
  if (uHands > 0.999) lightning(w, px, o);
  if (max(o.a, max(o.r, o.b)) < 0.002) return;

  // the desks and monitors of the control room can stand in front of it
  if (inside && rn > 0.55){
    vec2 wo = here*S; gRoom = CONTROL; gPx = px*S; vec3 C = vec3(uCam, -D), r = (vec3(wo*W, 0.0) - C)/D; float edge, hides = solidAt(lv);
    bool hit = march(C, r, length(r), 1.9, D, edge) > 0.0; if (!hit) o *= 1.0 - clamp(1.0 - (edge - 0.65*uPxr), 0.0, 1.0);
    if (hit && (hides >= 0.999 || hides > hash2(floor(gl_FragCoord.xy/(uPxr*1.5)) + 0.37))) return;
  }
  float dimmed = uHover.x < -0.5 || isRoom(uHover.x, JOURNEY) ? 0.0 : uHover.y;
  outColor = mix(o, vec4(PAPER*o.a, o.a), 0.72*max(dimmed, 0.83*uThingOn))*solid;
}
#else
void main(){
  if (uBake > 0.5){
    vec2 g = gl_FragCoord.xy/TILE; ivec2 c = ivec2(floor(g));
    gRoom = c.y; vec3 n; vec3 P = onSurface(c.x, fract(g), n);
    outColor = vec4(shade(P, n), 0.0, 1.0);
    return;
  }
  vec2 fc = gl_FragCoord.xy + uJit;
  vec2 p = (fc - uPlate.xy)/uPlate.w;

  float hr = 1e3, torn = 0.0;
  if (uHole.z > 0.0){ hr = beyondHole(p, torn); if (hr < -0.5){ outColor = vec4(0.0); return; } }

  vec3 paper = PAPER;
  float grain = noise(gl_FragCoord.xy/uPxr*0.9) - 0.5, fibre = noise(gl_FragCoord.xy/uPxr*vec2(0.035, 0.21)) - 0.5;
  float sheet = 1.0 + 0.022*grain + 0.018*fibre; paper *= sheet;
  vec2 pe = (abs(fc - uPlate.xy) - uPlate.zw)/uPxr;
  float out_ = max(pe.x, pe.y);
  vec3 col; float al = 1.0;
  if (out_ > 0.0 && uTone < 0.5){
    col = paper*(1.0 - 0.075*exp(-abs(out_ - 5.0)*0.9)*(0.5 + 0.5*step(out_, 5.0)));
  } else {
  vec2 w; float rn, lv = placeAt(p, w, rn), room = mod(uBase + lv, NR);

  // something in the room outside may stand in front of this picture
  Hand hand; hand.a = 0.0; gHands = uHands > 0.999 || uHands > hash2(floor(gl_FragCoord.xy/uPxr) + 0.71);
  Px o; bool hit = false; vec2 wj = w; float glass = isRoom(room, JOURNEY) ? 1.0 : 0.0, inner = gPx, hpx = gPx;
  float outer = mod(room + NR - 1.0, NR);
  if (gHands && isRoom(outer, JOURNEY)){                                 // the hands and the glasses in front of the library
    wj = w*S; hpx = gPx*S; glass = solidAt(lv);
    if (glass > 0.0){ hand = handsAt(wj, hpx); hand.a *= glass; }
  } else if (rn > (isRoom(outer, JOURNEY) || isRoom(outer, GYM) ? 0.33 : 0.55)){
    gRoom = int(outer + 0.5);
    float keep = gPx; gPx *= S;
    vec2 wo = w*S;
    if (gRoom == LIBRARY ? wo.x < -0.19 && wo.y < -0.10 : gRoom == GYM ? wo.x < -0.32 || wo.x > 0.28 || wo.y < -0.19 || wo.y > 0.19 || (wo.x < -0.05 && wo.y < -0.01) : gRoom == JOURNEY || wo.x < -0.13 || wo.x > 0.13 || wo.y < -0.10 || wo.y > 0.10) o = look(wo, true, hit);
    float solid = solidAt(lv);
    if (gRoom == JOURNEY){ wj = wo; glass = solid; hpx = gPx; }
    if (hit){
      if (solid < 0.999 && solid <= hash2(floor(gl_FragCoord.xy/(uPxr*1.5)) + 0.37)) hit = false;
    }
    if (!hit) gPx = keep; else room = float(gRoom);
  }
  if (gHands && isRoom(outer, LIBRARY)){                                 // and they reach in front of the picture in the library, where the gym is
    wj = w*S*S; hpx = inner*S*S; glass = solidTwice(lv);
    if (glass > 0.0){ hand = handsAt(wj, hpx); hand.a *= glass; }
  }
  if (gHands && isRoom(room, JOURNEY) && !hit) hand = handsAt(w, gPx);
  if (hand.a > 0.996){ o.ink = 0.0; o.tone = 1.0; gGround = NIGHT; gLine = PALE; gT = hand.t; }
  else if (!hit){ gRoom = int(room + 0.5); bool dummy; o = look(w, false, dummy); }

  // rooms you are not pointing at step back
  float dimmed = uHover.x < -0.5 ? 0.0 : (abs(uHover.x - room) < 0.5 ? 0.0 : uHover.y);
  col = mix(gGround*sheet, gLine, o.ink*(0.955 + 0.06*grain));
  if (glass > 0.0){ float far = gT; if (gHands && !isRoom(room, JOURNEY)) gT = 1e3; light(wj, hpx, glass, isRoom(room, JOURNEY), col, o.tone); gT = far; }
  // the line around a picture lies half on this side, so light and dark rooms meet without steps
  if (!hit){
    vec2 e2 = vec2(w.x > 0.0 ? w.x/VMAX.x : w.x/VMIN.x, w.y > 0.0 ? w.y/VMAX.y : w.y/VMIN.y);
    float ext = e2.x > e2.y ? abs(w.x > 0.0 ? VMAX.x : VMIN.x) : abs(w.y > 0.0 ? VMAX.y : VMIN.y);
    float ed = lineAt((1.0 - rn)*ext, gPx, 1.6); col = mix(col, INK, ed); o.tone = max(o.tone, ed*0.8);
  }
  if (gHands && glass > 0.0){
    if (hand.a > 0.0){ col = mix(col, hand.col*sheet, hand.a); o.tone = mix(o.tone, hand.tone, hand.a); gWarm = mix(gWarm, hand.warm, hand.a); }
    if (hand.a > 0.5){ gT = hand.t; if (!isRoom(room, JOURNEY)){ hit = true; room = float(JOURNEY); gRoom = JOURNEY; if (uHover.x > -0.5) dimmed = isRoom(uHover.x, JOURNEY) ? 0.0 : uHover.y; } }
  }
  if (BALL){
    // It can be in this room, or in one that this one hangs in: then it is in front of all of this
    float up = floor(mod(room - uBallRoom + 0.5, NR)), at = lv - (hit ? 1.0 : 0.0) - up;
    float seen = uAl.y != 0.0 ? (up < 3.5 ? 1.0 : 0.0) : (at < -1.5 ? 0.0 : 1.0); if (at < -0.5 && at > -1.5) seen *= uPass.x; else if (at < 0.5 && at > -0.5) seen *= uPass.y;
    float z = pow(S, up); if (uTone > 0.5) o.tone = max(o.tone, 0.30*gWarm); fire((hit ? w*S : w)*z, gPx*z, up < 0.5 ? gT : 1e3, seen, col, o.tone);
    if (uTone > 0.5){                                         // grey, and the colour of fire where the ball lights
      float v = clamp(1.0 - o.tone, 0.0, 1.0); vec3 c = mix(vec3(1.0, 0.42, 0.08), vec3(1.0, 0.70, 0.30), v*v); c /= dot(c, vec3(0.299, 0.587, 0.114));
      c = mix(vec3(1.0), c, clamp(gWarm, 0.0, 1.0))*v; outColor = vec4(min(c, 1.0), 1.0); return;
    }
  }
  if (uTone > 0.5){ outColor = vec4(vec3(1.0 - o.tone), 1.0); return; }
  if (uThingOn > 0.0) dimmed = max(dimmed, 0.60*uThingOn*(1.0 - (hit || isRoom(room, GYM) ? gThing : 0.0)));
  col = mix(col, paper, 0.72*dimmed);
  col = mix(col, INK, bar(-out_*uPxr, 1.1*uPxr));
  }
  if (uHole.z > 0.0){
    float lip = smoothstep(torn + 0.7, torn - 0.7, hr + 1.6*grain);         // where the sheet tore, its white core shows
    col = mix(col, paper*(1.045 + 0.05*grain - 0.10*(1.0 - smoothstep(0.0, 1.6, hr))), lip);
    al = clamp(hr + 0.5, 0.0, 1.0);
  }
  outColor = vec4(col*al, al);
}
#endif
