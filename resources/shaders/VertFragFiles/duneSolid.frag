#version 330 core
out vec4 FragColor;

in vec3 FragPos;
centroid in vec3 Normal;
in vec2 TexCoords;
in vec3 place;
in vec3 facing;
in float seen;
in float shade;
flat in int material;

uniform mat4 model;
uniform vec3 viewPos;
uniform vec3 moon;
uniform vec3 flamePos;
uniform float flameLight;
uniform vec4 spark[6];
uniform mat4 moonView;
uniform sampler2D flameShadow;
uniform sampler2D moonShadow;
uniform float solid;
uniform float size;
uniform float held;
uniform float time;
uniform int detail;
uniform bool hasSkin;
uniform bool hasCloth;
uniform bool hasMetal;
uniform sampler2D metalColor;
uniform sampler2D metalNormal;
uniform sampler2D metalShade;
uniform sampler2D skinColor;
uniform sampler2D skinNormal;
uniform sampler2D skinShade;
uniform sampler2D clothColor;
uniform sampler2D clothNormal;
uniform sampler2D clothShade;

// The same numbers as in DuneGeometry.h
const int ACETATE = 0;
const int LENS = 1;
const int HINGE = 2;
const int SKIN = 3;
const int NAIL = 4;
const int RING = 5;
const int STONE = 6;
const int VELVET = 7;
const int HEM = 8;
const int CUFF = 9;
const int PLATE = 10;
const int EDGE = 11;
const int LEATHER = 12;
const int CABLE = 13;
const int COPPER = 14;
const int RUBBER = 15;
const int BOARD = 16;
const int GLOW = 17;
const int BOLT = 18;
const int PAD = 19;
const int MARK = 20;

const float PI = 3.14159;

struct Surface
{
    vec3 color;
    vec3 shine;      // how much it reflects head on, and in which color
    float rough;
    vec3 sheen;      // the light on the tips of the hairs
    vec3 soft;       // how far light creeps around a corner, for red, green and blue
    vec3 through;    // how fast light dies inside, for each centimetre
    float coat;      // lacquer over it
    vec3 glow;
    float studio;    // how strongly it mirrors the soft lights, for things that would be lost in the dark
};

float random(vec3 p)
{
    p = fract(p * 0.1031);
    p += dot(p, p.zyx + 31.32);
    return fract((p.x + p.y) * p.z);
}

float noise(vec3 p)
{
    vec3 i = floor(p);
    vec3 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    float low = mix(mix(random(i), random(i + vec3(1.0, 0.0, 0.0)), f.x), mix(random(i + vec3(0.0, 1.0, 0.0)), random(i + vec3(1.0, 1.0, 0.0)), f.x), f.y);
    float high = mix(mix(random(i + vec3(0.0, 0.0, 1.0)), random(i + vec3(1.0, 0.0, 1.0)), f.x), mix(random(i + vec3(0.0, 1.0, 1.0)), random(i + vec3(1.0, 1.0, 1.0)), f.x), f.y);
    return mix(low, high, f.z);
}

float clouds(vec3 p)
{
    float sum = noise(p) * 0.55 + noise(p * 2.13 + 7.0) * 0.28;
    if(detail > 0)
    {
        sum += noise(p * 4.41 + 3.0) * 0.17;
    }
    else
    {
        sum += 0.085;
    }
    return sum;
}

// Turns a height in the model's own centimetres into a tilt of the surface
vec3 bump(vec3 normal, float height, float strength)
{
    vec3 dx = dFdx(FragPos);
    vec3 dy = dFdy(FragPos);
    vec3 a = cross(dy, normal);
    vec3 b = cross(normal, dx);
    float turn = dot(dx, a);
    vec3 slope = sign(turn) * (dFdx(height) * a + dFdy(height) * b);
    float limit = max(abs(turn), 0.00000001);
    slope = slope / limit * size * strength;
    float steep = length(slope);
    return normalize(normal - slope * min(1.0, 1.2 / max(steep, 0.0001)));
}

float flameLit(vec3 normal, out float thick)
{
    vec3 there = FragPos + normal * 0.012 - flamePos;
    float away = length(there);
    there /= away;
    vec2 at = there.xz / max(1.0 + there.y, 0.05) * 0.39 + 0.5;
    float turn = random(vec3(gl_FragCoord.xy, 1.0)) * 6.283;
    int count = detail > 1 ? 10 : detail > 0 ? 6 : 4;
    float sum = 0.0;
    float first = 0.0;
    for(int i = 0; i < count; i++)
    {
        float angle = turn + float(i) * 2.4;
        vec2 apart = vec2(cos(angle), sin(angle)) * sqrt((float(i) + 0.5) / float(count)) * 0.0045;
        float before = texture(flameShadow, at + apart).r * 12.0;
        sum += step(away - 0.018, before);
        first += min(before, away);
    }
    // How much of the hand the light has to go through to get here
    thick = max(length(FragPos - flamePos) - first / float(count), 0.0) / size;
    return sum / float(count);
}

float moonLit(vec3 normal)
{
    vec3 at = (moonView * vec4(FragPos + normal * 0.02, 1.0)).xyz * 0.5 + 0.5;
    if(any(lessThan(at.xy, vec2(0.0))) || any(greaterThan(at.xy, vec2(1.0))))
    {
        return 1.0;
    }
    float turn = random(vec3(gl_FragCoord.xy, 2.0)) * 6.283;
    float sum = 0.0;
    for(int i = 0; i < 5; i++)
    {
        float angle = turn + float(i) * 2.4;
        sum += step(at.z - 0.0014, texture(moonShadow, at.xy + vec2(cos(angle), sin(angle)) * 0.0016 * sqrt(float(i) + 0.5)).r);
    }
    return sum / 5.0;
}

// The night as a mirror sees it: a pale sky, two soft bright patches high up, and the sand around the flame
vec3 around(vec3 d, float rough, float studio)
{
    vec3 color = mix(vec3(0.010, 0.014, 0.022), vec3(0.030, 0.044, 0.072), smoothstep(-0.15, 0.9, d.y));
    float soft = 0.04 + rough * 0.5;
    float left = dot(d, normalize(vec3(-0.62, 0.62, 0.48)));
    float right = dot(d, normalize(vec3(0.75, 0.42, 0.34)));
    color += vec3(0.56, 0.70, 0.92) * 0.62 * studio * smoothstep(0.86 - soft, 0.90 + soft, left);
    color += vec3(0.42, 0.56, 0.80) * 0.34 * studio * smoothstep(0.90 - soft, 0.94 + soft, right);
    // A line of light along the horizon behind
    color += vec3(0.42, 0.56, 0.80) * 0.16 * (studio - 1.0) * smoothstep(0.10, 0.0, abs(dot(d, normalize(vec3(0.1, 0.80, 0.60))) - 0.80) - 0.03 - rough * 0.12);
    color += vec3(0.20, 0.28, 0.42) * 0.55 * sqrt(studio) * exp(-abs(d.y - 0.06) / (0.05 + rough * 0.4)) * smoothstep(0.25, -0.6, d.z);
    float down = smoothstep(0.12 + rough * 0.4, -0.5, d.y);
    vec3 toFlame = normalize(flamePos - FragPos);
    float near = max(dot(d, toFlame), 0.0);
    color += vec3(0.62, 0.23, 0.06) * flameLight * (down * 0.16 + 0.42 * down * near * near);
    return color;
}

float spread(float nh, float rough)
{
    float a = rough * rough;
    float d = nh * nh * (a * a - 1.0) + 1.0;
    return a * a / (PI * d * d);
}

vec3 shineOf(Surface s, vec3 n, vec3 v, vec3 l, float rough)
{
    vec3 h = normalize(v + l);
    float nl = max(dot(n, l), 0.0);
    float nv = max(dot(n, v), 0.02);
    float nh = max(dot(n, h), 0.0);
    float vh = max(dot(v, h), 0.0);
    float k = (rough + 1.0) * (rough + 1.0) / 8.0;
    float hidden = 1.0 / ((nl * (1.0 - k) + k) * (nv * (1.0 - k) + k)) * 0.25;
    vec3 mirror = s.shine + (1.0 - s.shine) * pow(max(1.0 - vh, 0.0), 5.0) * (1.0 - rough * 0.6);
    return mirror * spread(nh, rough) * hidden * nl;
}

// One lamp on the surface. The lamp has a size, so its reflection does too
vec3 lampOn(Surface s, vec3 n, vec3 v, vec3 l, vec3 light, float lit, float wide)
{
    float nl = dot(n, l);
    vec3 creep = max((vec3(nl) + s.soft) / (1.0 + s.soft), 0.0);
    vec3 color = s.color * creep * mix(vec3(lit), vec3(1.0), s.soft * 0.08) / PI;
    float rough = min(s.rough + wide, 1.0);
    color += shineOf(s, n, v, l, rough) * lit;
    if(s.coat > 0.0)
    {
        vec3 h = normalize(v + l);
        color += vec3(s.coat * 0.05 * spread(max(dot(n, h), 0.0), 0.22 + wide) * max(nl, 0.0)) * lit;
    }
    if(s.sheen.b > 0.0)
    {
        vec3 h = normalize(v + l);
        float side = sqrt(max(1.0 - dot(n, h) * dot(n, h), 0.0));
        color += s.sheen * pow(side, 3.2) * 0.55 * max(nl * 0.8 + 0.2, 0.0) / (0.4 + 0.6 * max(dot(n, v), 0.0)) * lit;
    }
    return color * light;
}

// Thin layers of rust and oil turn hot steel yellow, purple and blue
vec3 heatColor(float heat)
{
    vec3 color = mix(vec3(0.62, 0.60, 0.58), vec3(0.78, 0.60, 0.30), smoothstep(0.15, 0.4, heat));
    color = mix(color, vec3(0.52, 0.24, 0.34), smoothstep(0.4, 0.58, heat));
    color = mix(color, vec3(0.16, 0.26, 0.56), smoothstep(0.58, 0.78, heat));
    return mix(color, vec3(0.30, 0.42, 0.50), smoothstep(0.78, 1.0, heat));
}

// A tilt that was painted in the model's own directions. The back of the cloth has its own side
vec3 painted(sampler2D map, vec3 n)
{
    // Where nothing was painted there is no direction either
    vec3 paint = texture(map, TexCoords).rgb * 2.0 - 1.0;
    if(length(paint) < 0.5)
    {
        return n;
    }
    vec3 tilt = normalize(mat3(model) * paint);
    return dot(tilt, n) < 0.0 ? reflect(tilt, n) : tilt;
}

// A tilt along the directions of the texture itself
vec3 tilted(sampler2D map, vec3 n, float strength)
{
    vec3 tilt = texture(map, TexCoords).rgb * 2.0 - 1.0;
    vec3 dx = dFdx(FragPos);
    vec3 dy = dFdy(FragPos);
    vec2 ux = dFdx(TexCoords);
    vec2 uy = dFdy(TexCoords);
    vec3 a = cross(dy, n);
    vec3 b = cross(n, dx);
    vec3 alongU = a * ux.x + b * uy.x;
    vec3 alongV = a * ux.y + b * uy.y;
    float longest = max(dot(alongU, alongU), dot(alongV, alongV));
    if(longest < 1e-20)
    {
        return n;
    }
    float turn = sign(dot(dx, a));
    return normalize((alongU * tilt.x + alongV * tilt.y) * turn / sqrt(longest) * strength + n * max(tilt.z, 0.2));
}

Surface surfaceOf(inout vec3 n, inout float open)
{
    Surface s;
    s.color = vec3(0.1);
    s.shine = vec3(0.04);
    s.rough = 0.5;
    s.sheen = vec3(0.0);
    s.soft = vec3(0.0);
    s.through = vec3(100.0);
    s.coat = 0.0;
    s.glow = vec3(0.0);
    s.studio = 1.0;
    vec3 p = place;

    if(material >= PLATE && material <= BOLT && hasMetal)
    {
        // Painted by hand: how worn, how rusty and how bare every spot is
        vec3 paint = pow(texture(metalColor, TexCoords).rgb, vec3(2.2));
        vec3 kind = texture(metalShade, TexCoords).rgb;
        open = min(kind.r * shade, seen * 1.3);
        s.rough = clamp(kind.g, 0.16, 1.0);
        s.color = paint * (1.0 - kind.b);
        s.shine = mix(vec3(0.04), min(paint * 1.25, 0.95), kind.b);
        s.studio = 1.0 + 1.6 * kind.b;
        if(material != GLOW)
        {
            // Beaten by hand, and where the torch was the steel has turned blue
            if(material == PLATE && kind.b > 0.2)
            {
                n = bump(n, (noise(p * 1.55) * 0.6 + noise(p * 3.1 + 5.0) * 0.4) * 0.07, 1.0);
                float heat = smoothstep(0.52, 0.86, noise(p * 0.42 + 17.0)) * 0.9;
                s.shine = mix(s.shine, s.shine * heatColor(heat) * 1.6, smoothstep(0.1, 0.35, heat) * kind.b * 0.75);
            }
            n = tilted(metalNormal, n, 1.15);
        }
        else
        {
            s.glow = vec3(4.6, 1.5, 0.30) * (0.72 + 0.28 * sin(time * 2.1 + floor(p.x) * 2.0));
        }
        if(material == LEATHER)
        {
            s.sheen = vec3(0.03, 0.02, 0.012);
        }
    }
    else if(material == ACETATE || material == MARK)
    {
        // Black, matte, with a trace of tumbling left on it
        float close = 1.0 - smoothstep(0.004, 0.014, length(fwidth(p)));
        n = bump(n, noise(p * 38.0) * 0.0018 * close, 1.0);
        s.color = vec3(0.0075, 0.0078, 0.0085);
        s.shine = vec3(0.045);
        s.rough = 0.25 + 0.05 * noise(p * 2.0);
        s.studio = 5.5;
        if(material == MARK)
        {
            // Pressed into the temple: the same black, only smoother
            s.color = vec3(0.030, 0.032, 0.036);
            s.shine = vec3(0.11);
            s.rough = 0.20;
        }
    }
    else if(material == HINGE)
    {
        s.color = vec3(0.0);
        s.shine = vec3(0.50, 0.48, 0.45);
        s.rough = 0.30;
    }
    else if(material == SKIN)
    {
        float tone = clouds(p * 0.55);
        float fine = clouds(p * vec3(5.0, 7.0, 5.0));
        float lines = noise(p * vec3(3.2, 12.0, 9.0));
        n = bump(n, fine * 0.03 + lines * 0.010, hasSkin ? 0.5 : 1.0);
        s.color = mix(vec3(0.50, 0.33, 0.25), vec3(0.68, 0.51, 0.41), smoothstep(0.3, 0.7, tone));
        s.color = mix(s.color, vec3(0.36, 0.20, 0.13), smoothstep(0.66, 0.78, noise(p * 1.7 + 20.0)) * 0.45);
        s.color *= 0.82 + 0.3 * fine;
        if(hasSkin)
        {
            s.color = texture(skinColor, TexCoords).rgb;
            n = normalize(mix(n, painted(skinNormal, n), 1.1));
            open = texture(skinShade, TexCoords).r;
        }
        s.shine = vec3(0.034);
        s.rough = 0.44 + 0.16 * fine;
        s.soft = vec3(0.20, 0.12, 0.09);
        s.through = vec3(0.55, 1.9, 3.4);
    }
    else if(material == NAIL)
    {
        s.color = vec3(0.70, 0.48, 0.41);
        s.shine = vec3(0.045);
        s.rough = 0.32;
        s.soft = vec3(0.35, 0.18, 0.12);
        s.through = vec3(0.5, 1.4, 2.2);
    }
    else if(material == RING)
    {
        // Old silver, rubbed bright where it sticks out
        float dirt = clouds(p * 6.0);
        n = bump(n, noise(p * 14.0) * 0.008, 1.0);
        s.color = vec3(0.0);
        s.shine = mix(vec3(0.22, 0.215, 0.21), vec3(0.62, 0.61, 0.58), smoothstep(0.35, 0.62, dirt * 0.6 + seen * 0.35));
        s.rough = mix(0.48, 0.28, smoothstep(0.4, 0.8, seen));
    }
    else if(material == STONE)
    {
        float inner = noise(p * 5.0 + viewPos * 0.8);
        // A pale moonstone, with a little of the sky in it
        s.color = vec3(0.50, 0.54, 0.58) * (0.85 + 0.3 * inner);
        s.shine = vec3(0.045);
        s.rough = 0.12;
        s.coat = 1.0;
        s.glow = vec3(0.03, 0.05, 0.08) * (0.4 + inner);
        s.through = vec3(1.2, 0.5, 0.25);
    }
    else if(material == VELVET || material == HEM)
    {
        // The pile lies a little differently everywhere
        float pile = clouds(p * 1.3);
        float thread = noise(p * 42.0);
        n = bump(n, thread * 0.006 + pile * 0.05, 1.0);
        s.color = mix(vec3(0.020, 0.013, 0.055), vec3(0.042, 0.024, 0.092), pile);
        s.shine = vec3(0.02);
        s.rough = 0.9;
        s.sheen = vec3(0.34, 0.27, 0.44) * (0.55 + 0.35 * pile);
        s.soft = vec3(0.1);
        if(hasCloth)
        {
            // Gold and silver thread, laid by hand: it shines, and the velvet around it doesn't
            vec3 dye = texture(clothColor, TexCoords).rgb;
            dye = max(mix(vec3(dot(dye, vec3(0.33))), dye, 1.35), 0.0);
            vec2 shade = texture(clothShade, TexCoords).rg;
            n = painted(clothNormal, n);
            // Black spots in the bake are cloth that touches itself
            open = max(shade.r, clamp(seen * 0.8, 0.3, 0.7));
            s.color = mix(dye * 0.36, dye * 0.16, shade.g);
            s.shine = mix(s.shine, dye * dye * 1.9, shade.g);
            s.rough = mix(s.rough, 0.36, shade.g);
            s.sheen *= 1.0 - shade.g;
        }
    }
    else if(material == CUFF)
    {
        float weave = sin(p.x * 34.0 + p.y * 8.0) * sin((p.y + p.z) * 34.0);
        n = bump(n, weave * 0.006, 1.0);
        s.color = vec3(0.50, 0.45, 0.36) * (0.86 + 0.14 * weave);
        s.shine = vec3(0.03);
        s.rough = 0.9;
        s.sheen = vec3(0.12, 0.10, 0.16);
        s.soft = vec3(0.3, 0.26, 0.2);
        s.through = vec3(3.0, 3.5, 3.0);
        if(hasCloth)
        {
            s.color = texture(clothColor, TexCoords).rgb * 0.75;
            n = painted(clothNormal, n);
            open = texture(clothShade, TexCoords).r;
        }
    }
    else if(material == PLATE || material == EDGE || material == BOLT)
    {
        // Beaten cold: shallow dents all over. Then years of scratches, soot in the corners, and colors near the welds
        float dents = noise(p * 1.55) * 0.6 + noise(p * 3.1 + 5.0) * 0.4;
        float wear = clouds(p * 0.9 + 11.0);
        float scratch = noise(vec3(p.x * 1.2 + p.y * 3.0, p.y * 34.0 - p.x * 9.0, p.z * 30.0));
        float cross_ = noise(vec3(p.x * 26.0, p.y * 2.0 + p.z * 3.0, p.z * 22.0) + 40.0);
        float cuts = smoothstep(0.80, 0.93, scratch) + smoothstep(0.83, 0.95, cross_) * 0.8;
        n = bump(n, dents * 0.15, 1.0);
        float soot = smoothstep(0.75, 0.25, seen) * 0.8 + smoothstep(0.55, 0.75, wear) * 0.4;
        s.color = vec3(0.020, 0.017, 0.015) * soot;
        s.shine = mix(vec3(0.52, 0.51, 0.50), vec3(0.16, 0.14, 0.13), clamp(soot, 0.0, 0.85));
        s.rough = mix(0.30, 0.56, clamp(soot + wear * 0.35, 0.0, 1.0));
        float heat = 0.0;
        if(material == EDGE)
        {
            // Where the torch has been
            heat = 0.35 + 0.65 * noise(p * 0.8 + 3.0);
            float bead = noise(p * 5.0);
            n = bump(n, bead * 0.09, 1.0);
            s.rough = mix(0.30, 0.44, bead);
        }
        else
        {
            heat = smoothstep(0.56, 0.86, noise(p * 0.42 + 17.0)) * 0.9;
        }
        s.shine = mix(s.shine, s.shine * heatColor(heat) * 1.7, smoothstep(0.1, 0.3, heat) * 0.8);
        s.shine = mix(s.shine, vec3(0.66, 0.65, 0.64), clamp(cuts, 0.0, 1.0) * 0.6);
        // Rust, a little, where water stays
        float rust = smoothstep(0.60, 0.80, clouds(p * 1.9 + 60.0)) * smoothstep(0.95, 0.45, seen);
        s.color = mix(s.color, vec3(0.20, 0.070, 0.022), rust);
        s.shine = mix(s.shine, vec3(0.03), rust);
        s.rough = mix(s.rough, 0.85, rust);
        if(material == BOLT)
        {
            s.shine = mix(s.shine, vec3(0.40, 0.38, 0.35), 0.5);
            s.rough = 0.34;
        }
    }
    else if(material == LEATHER)
    {
        float grain = clouds(p * 7.0);
        float crease = 1.0 - abs(noise(p * vec3(2.4, 4.0, 3.0)) * 2.0 - 1.0);
        n = bump(n, grain * 0.03 - pow(crease, 8.0) * 0.018, 1.0);
        s.color = mix(vec3(0.060, 0.028, 0.013), vec3(0.150, 0.075, 0.034), grain * smoothstep(0.2, 0.9, seen));
        s.shine = vec3(0.04);
        s.rough = 0.46 + 0.25 * grain;
        s.sheen = vec3(0.03, 0.02, 0.012);
    }
    else if(material == CABLE)
    {
        // Every cable has its own color, the color doesn't change along it
        float which = noise(vec3(p.y * 0.16 + p.x * 0.09, p.z * 0.34, 2.0));
        s.color = mix(vec3(0.016, 0.016, 0.018), vec3(0.20, 0.028, 0.016), smoothstep(0.56, 0.60, which));
        s.color = mix(s.color, vec3(0.22, 0.13, 0.03), smoothstep(0.38, 0.34, which));
        s.color *= 0.6 + 0.5 * clouds(p * 3.0);
        s.shine = vec3(0.04);
        s.rough = 0.42;
    }
    else if(material == COPPER)
    {
        float strands = sin(p.x * 60.0 + p.y * 40.0 + p.z * 46.0);
        n = bump(n, strands * 0.004, 1.0);
        s.color = vec3(0.0);
        s.shine = mix(vec3(0.95, 0.50, 0.30), vec3(0.42, 0.20, 0.13), smoothstep(0.45, 0.75, clouds(p * 4.0)));
        s.rough = 0.27;
    }
    else if(material == RUBBER)
    {
        s.color = vec3(0.013) * (0.6 + 0.8 * clouds(p * 4.0));
        s.shine = vec3(0.035);
        s.rough = 0.55;
    }
    else if(material == BOARD)
    {
        vec3 q = abs(fract(p * 2.6) - 0.5);
        float path = smoothstep(0.045, 0.02, min(q.x, min(q.y, q.z))) * step(0.45, noise(floor(p * 2.6) + 8.0));
        s.color = mix(vec3(0.012, 0.060, 0.032), vec3(0.030, 0.135, 0.070), path);
        s.shine = mix(vec3(0.045), vec3(0.30, 0.22, 0.10), path * 0.5);
        s.rough = 0.30;
        s.coat = 0.6;
    }
    else if(material == GLOW)
    {
        s.color = vec3(0.3, 0.12, 0.03);
        s.glow = vec3(4.6, 1.5, 0.30) * (0.72 + 0.28 * sin(time * 2.1 + floor(p.x) * 2.0));
        s.rough = 0.3;
    }
    return s;
}

void main()
{
    // Out of the sand: it closes from one side to the other, with a rim of grains where it isn't finished
    vec3 q = place * 0.55;
    float when = noise(q) * 0.45 + noise(q * 3.7) * 0.25 + noise(q * 13.0) * 0.18 + clamp(place.x * 0.012 + 0.5, 0.0, 1.0) * 0.12;
    float edge = solid * 1.12 - when;
    if(edge < 0.0)
    {
        discard;
    }

    vec3 v = normalize(viewPos - FragPos);
    vec3 n = normalize(Normal);
    if(!gl_FrontFacing && dot(n, v) < 0.0)
    {
        n = -n;
    }
    vec3 plain = n;

    if(material == PAD)
    {
        // Soft clear silicone: milky at the edge, and light from behind comes through
        float side = 1.0 - max(dot(n, v), 0.0);
        vec3 there = flamePos - FragPos;
        float far = length(there);
        vec3 light = vec3(0.10, 0.13, 0.17) * (0.5 + 0.5 * max(dot(n, normalize(vec3(-0.3, 0.9, 0.2))), 0.0));
        light += vec3(1.0, 0.55, 0.25) * flameLight * 0.55 / (1.6 + far * far) * (0.6 + 0.4 * max(dot(n, there / far), 0.0));
        float cover = mix(0.24, 0.72, pow(side, 1.6)) * smoothstep(0.0, 0.2, edge);
        float mirror = 0.04 + 0.5 * pow(side, 5.0);
        FragColor = vec4(light * cover + around(reflect(-v, n), 0.22, 2.5) * mirror * smoothstep(0.0, 0.2, edge), cover);
        return;
    }

    if(material == LENS)
    {
        // Nearly nothing, until the light comes from the side
        float side = 1.0 - clamp(dot(n, v), 0.0, 1.0);
        float mirror = 0.045 * (1.0 - 0.5 * held) + 0.75 * pow(side, 4.0);
        vec3 r = reflect(-v, n);
        vec3 color = around(r, 0.05, 1.6) * mirror * 1.5;
        // The green and purple of a coating
        color *= mix(vec3(0.75, 1.0, 1.05), vec3(1.05, 0.8, 1.2), smoothstep(0.1, 0.7, side));
        vec3 toFlame = normalize(flamePos - FragPos);
        color += vec3(1.0, 0.52, 0.18) * flameLight * mirror * pow(max(dot(r, toFlame), 0.0), 60.0) * 2.0;
        float cover = (0.10 - 0.05 * held + 0.25 * mirror) * smoothstep(0.0, 0.2, edge);
        FragColor = vec4(color * smoothstep(0.0, 0.2, edge) + vec3(0.004, 0.006, 0.009) * cover, cover);
        return;
    }

    float open = clamp(seen, 0.0, 1.0);
    Surface s = surfaceOf(n, open);
    float deep = open * open;

    // Fresh out of the sand it still has sand on it
    float sandy = 1.0 - smoothstep(0.02, 0.16, edge);
    if(sandy > 0.0)
    {
        s.color = mix(s.color, vec3(0.42, 0.30, 0.19) * (0.6 + 0.8 * random(floor(place * 16.0))), sandy);
        s.shine = mix(s.shine, vec3(0.02), sandy);
        s.rough = mix(s.rough, 1.0, sandy);
        s.sheen *= 1.0 - sandy;
        s.glow *= 1.0 - sandy;
    }

    vec3 color = s.glow;

    // The flame, from below
    vec3 toFlame = flamePos + vec3(0.0, 0.12, 0.0) - FragPos;
    float away = length(toFlame);
    toFlame /= away;
    float thick;
    float lit = flameLit(plain, thick);
    vec3 warm = mix(vec3(1.0, 0.50, 0.20), vec3(1.0, 0.62, 0.31), exp(-away * 0.35)) * flameLight * 17.0 / (1.6 + away * away * 0.85);
    if(material == ACETATE)
    {
        // Black has to stay black next to all that skin and steel
        warm *= mix(1.0, 0.3, held);
    }
    bool isMagus = material >= SKIN && material <= CUFF;
    if(isMagus)
    {
        // The flame stands below and behind this hand, and light from there makes anything look sinister. Most of its light
        // comes from the front instead: a fire beside whoever looks at it, as wide as a hearth, so it has no hard edge anywhere
        warm *= 0.35;
        vec3 hearth = normalize(vec3(-0.48, 0.58, 0.66));
        float creep = clamp((dot(n, hearth) + 0.30) / 1.30, 0.0, 1.0);
        creep *= creep * 0.4 + 0.6;
        float near = mix(1.0, 0.45, smoothstep(-12.0, -40.0, place.x)) * (0.55 + 0.3 * flameLight);
        vec3 light = vec3(1.0, 0.69, 0.46) * 2.7 * near;
        color += s.color * light / PI * creep * mix(0.35, 1.0, open);
        color += shineOf(s, n, v, hearth, min(s.rough + 0.22, 1.0)) * light * open;
        color += s.sheen * light * 0.10 * pow(1.0 - clamp(dot(n, v), 0.0, 1.0), 2.0) * open;
        if(s.through.r < 50.0)
        {
            // Blood under the skin: where the light ends it turns red, not grey
            color += s.color * vec3(0.55, 0.16, 0.07) * near * (1.0 - creep) * 0.30;
        }
    }
    color += lampOn(s, n, v, toFlame, warm, lit, 0.10 / (0.6 + away)) * mix(0.35, 1.0, open);
    if(s.through.r < 50.0)
    {
        // What comes out on the other side has turned red on its way
        vec3 inside = exp(-s.through * (thick + 0.25));
        float behind = max(dot(-n, toFlame) * 0.7 + 0.3, 0.0);
        color += (s.color + 0.12) * inside * warm * behind * 0.15;
    }

    // Lightning at the bare wires. It is short, so most of the time there is nothing to work out
    for(int i = 0; i < 6; i++)
    {
        if(isMagus || spark[i].w < 0.002)
        {
            continue;
        }
        vec3 there = spark[i].xyz - FragPos;
        float far = length(there) * 0.1 / size;
        there = normalize(there) * far;
        vec3 light = vec3(0.13, 0.46, 1.30) * 2.0 * spark[i].w / (0.05 + far * far * 3.6);
        color += lampOn(s, n, v, there / far, min(light, vec3(9.0)), mix(0.25, 1.0, deep), 0.03);
    }

    // The moon behind draws a line around everything
    float moonlight = moonLit(plain);
    color += lampOn(s, n, v, moon, vec3(0.46, 0.64, 0.95) * 1.25, moonlight, 0.05);

    // The band of stars overhead. It only grazes the back of a hand, and that is what shows bones and veins
    vec3 high = normalize(vec3(-0.30, 0.92, 0.10));
    color += lampOn(s, n, v, high, vec3(0.50, 0.68, 1.0) * (material == SKIN ? 0.36 : material == VELVET || material == HEM ? 0.22 : 0.65), open, 0.25);

    if(material == ACETATE || material == HINGE || material == MARK)
    {
        // What the two hands are here for: light runs along its edges, cold from the moon and warm from the flame
        // Where the whole round of an edge lies within one pixel, it is the edge's average. Or chance decides how bright each one is, and the edge glitters
        float turned = dot(plain, v);
        float edgeOn = mix(pow(1.0 - clamp(turned, 0.0, 1.0), 2.0), 0.33, smoothstep(0.35, 1.0, fwidth(turned)));
        vec3 cold = vec3(0.36, 0.56, 0.86) * mix(1.25, 0.7, smoothstep(-6.0, 6.0, place.x));
        vec3 around_ = mix(vec3(0.95, 0.42, 0.13) * 0.8, cold, smoothstep(-0.45, 0.35, plain.y));
        color += around_ * edgeOn * (0.10 + 0.72 * held) * mix(1.0, 0.12, smoothstep(-0.8, -3.0, place.z)) + around_ * 0.004 * held;
    }

    // The sky and the lit sand, as far as they get in
    vec3 above = mix(vec3(0.150, 0.056, 0.018) * flameLight / (0.5 + away * 0.35), vec3(0.030, 0.043, 0.070), smoothstep(-0.7, 0.6, n.y));
    float fromLeft = max(dot(n, normalize(vec3(-0.62, 0.62, 0.48))), 0.0);
    above += vec3(0.10, 0.128, 0.170) * fromLeft * fromLeft;
    color += s.color * above * deep;
    color += s.sheen * above * deep * pow(1.0 - clamp(dot(n, v), 0.0, 1.0), 2.5) * 1.6;
    float side = 1.0 - clamp(dot(n, v), 0.0, 1.0);
    vec3 mirror = s.shine + (max(vec3(1.0 - s.rough), s.shine) - s.shine) * pow(side, 5.0) / sqrt(s.studio);
    color += around(reflect(-v, n), s.rough, s.studio) * mirror * mix(deep, 1.0, 0.15) * (1.0 - 0.35 * s.rough);
    if(s.coat > 0.0)
    {
        color += around(reflect(-v, plain), 0.12, 1.0) * (0.04 + 0.5 * pow(side, 5.0)) * s.coat * deep;
    }

    FragColor = vec4(color, 1.0);
}
