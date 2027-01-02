#version 330 core
out vec4 FragColor;

in vec3 FragPos;
in vec3 Normal;
in vec2 TexCoords; // how light the material is, and which one it is: 0 wall, 1 iron, 2 steel, 3 kettlebell, 4 wood

uniform samplerCube depthMap;
uniform vec3 lightPos;
uniform float far_plane;
uniform float ambientLight;
uniform vec3 viewPos;
uniform float pictureSize;
uniform float pixelRatio;
uniform bool isPlain;       // brightness without the lines, for the text screen

const float WALL = 2.0;     // half the room's width
const float FLOOR = -1.28;
const float CEILING = 1.62;
const float OPENING = 3.6;  // metres of far wall per picture unit
const float SCALE = 0.329877;
const float LINES = 3.3;    // space between two lines, in pixels of the page

// the edges of the opening that the picture shows, from the vanishing point
const vec2 MINIMUM = vec2(-1.04, -0.70);
const vec2 MAXIMUM = vec2(0.96, 0.62);

float random(vec2 p)
{
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

float noise(vec2 p)
{
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(random(i), random(i + vec2(1.0, 0.0)), f.x), mix(random(i + vec2(0.0, 1.0)), random(i + vec2(1.0, 1.0)), f.x), f.y);
}

// How much a coordinate changes from one pixel to the next
float rate(float c)
{
    return max(length(vec2(dFdx(c), dFdy(c))), 0.0000001);
}

// How much of a pixel a line covers, for a line of that half width at that distance
float cover(float distance, float halfWidth)
{
    return clamp(min(halfWidth, distance + 0.5) - max(-halfWidth, distance - 0.5), 0.0, 1.0);
}

float edge(float distance, float r, float width)
{
    return cover(distance / r, width * 0.5 * pixelRatio);
}

// Parallel lines that keep their spacing on paper however close you get, new ones grow in between
float hatch(float c, float r, float tone)
{
    float level = clamp(-log2(r * LINES * pixelRatio), -6.0, 14.0);
    float n = floor(level), k = exp2(n), px = 1.0 / (r * k);
    float grown = smoothstep(0.0, 1.0, level - n);
    float width = tone * px * 0.5;
    float first = cover(abs(fract(c * k + 0.5) - 0.5) * px, width / (1.0 + grown));
    float second = cover(abs(fract(c * k) - 0.5) * px, width * grown / (1.0 + grown));
    return tone <= 0.0 ? 0.0 : max(first, second);
}

float engrave(float tone, float a, float b, float wobble)
{
    tone = max(0.0, (clamp(tone, 0.0, 1.0) - 0.045) / 0.955);
    float cross = 0.62 * smoothstep(0.60, 0.97, tone);
    float along = clamp(1.0 - (1.0 - tone) / (1.0 - cross), 0.0, 1.0);
    float ink = 1.0 - (1.0 - hatch(a + wobble, rate(a), along)) * (1.0 - hatch(b - wobble, rate(b), cross));
    return max(ink, smoothstep(0.95, 0.995, tone));
}

float ShadowCalculation(vec3 normal)
{
    vec3 fragToLight = FragPos + normal * 0.02 - lightPos;
    float currentDepth = length(fragToLight);
    vec3 side = normalize(cross(fragToLight, vec3(0.31, 0.95, 0.12))), up = normalize(cross(fragToLight, side));
    float lit = 0.0;
    for(int i = 0; i < 16; ++i)
    {
        float turn = float(i) * 2.39996, radius = sqrt((float(i) + 0.5) / 16.0) * 0.045;
        lit += currentDepth - 0.012 < texture(depthMap, fragToLight + (side * cos(turn) + up * sin(turn)) * radius).r * far_plane ? 1.0 : 0.0;
    }
    return lit / 16.0;
}

// 1 on the edge of the opening, smaller inside
vec2 toEdge(vec2 w)
{
    return vec2(w.x > 0.0 ? w.x / MAXIMUM.x : w.x / MINIMUM.x, w.y > 0.0 ? w.y / MAXIMUM.y : w.y / MINIMUM.y);
}

void main()
{
    // of the rooms in the picture, only what shows inside its frame
    if(pictureSize > 0.0)
    {
        vec2 seen = toEdge(FragPos.xy * 5.0 / (5.0 - FragPos.z) / OPENING);
        if(max(seen.x, seen.y) > 1.02)
            discard;
    }

    vec3 norm = normalize(Normal);
    float material = floor(TexCoords.y + 0.5), albedo = TexCoords.x;
    float height = FragPos.y - FLOOR, ink = 0.0;
    vec3 along = vec3(0.0, 1.0, 0.0), across = normalize(vec3(norm.z, 0.35, -norm.x) + 0.0001);

    // coordinates and how fast they change, before any branch so that they are right at its edges
    vec3 perPixel = vec3(rate(FragPos.x), rate(FragPos.y), rate(FragPos.z));

    // the hole in the far wall where the next room shows. That one is already there, and light is the slow part
    if(material < 0.5 && norm.z > 0.5 && (pictureSize == 0.0 || pictureSize > 0.005))
    {
        vec2 inside = toEdge(FragPos.xy / OPENING);
        if(max(inside.x, inside.y) < SCALE)
            discard;
    }

    // light
    vec3 toLight = lightPos - FragPos;
    float distance = length(toLight);
    toLight /= distance;
    float light = ambientLight + 1.62 * max(dot(norm, toLight), 0.0) / (1.0 + 0.12 * distance * distance) * mix(0.10, 1.0, ShadowCalculation(norm));

    if(material < 0.5)
    {
        float corner = (1.0 - 0.34 * exp((abs(FragPos.x) - WALL) * 3.2)) * (1.0 - 0.34 * exp(-height * 3.6)) * (1.0 - 0.30 * exp((FragPos.y - CEILING) * 3.2)) * (1.0 - 0.26 * exp(-FragPos.z * 3.2));
        light *= corner * 1.16;

        if(norm.y > 0.5)
        {
            along = vec3(0.0, 0.0, 1.0);
            across = vec3(0.80, 0.0, 0.60);
            vec2 tile = abs(abs(fract(FragPos.xz / 0.62) - 0.5) - 0.5) * 0.62;
            ink = max(edge(tile.x, perPixel.x, 1.6), edge(tile.y, perPixel.z, 1.6));
            albedo = mix(0.56, 1.3, step(0.985, random(floor(FragPos.xz / 0.026))));
        }
        else if(norm.y < -0.5)
        {
            along = vec3(1.0, 0.0, 0.0);
            across = vec3(0.60, 0.0, 0.80);
            float strip = abs(fract(FragPos.x / 1.3 + 0.5) - 0.5) * 1.3;
            albedo = strip < 0.10 && FragPos.z > 0.35 ? 1.6 : 0.52;
        }
        else
        {
            bool isFar = norm.z > 0.5;
            across = isFar ? vec3(0.80, 0.60, 0.0) : vec3(0.0, 0.60, 0.80);
            vec2 brick = vec2((isFar ? FragPos.x : FragPos.z) / 0.42, height / 0.145);
            brick.x += 0.5 * mod(floor(brick.y), 2.0);
            vec2 gap = min(fract(brick), 1.0 - fract(brick)) * vec2(0.42, 0.145);
            ink = max(edge(gap.x, isFar ? perPixel.x : perPixel.z, 0.9), edge(gap.y, perPixel.y, 0.9)) * 0.75;
            albedo = 0.92 + 0.20 * random(floor(brick) + 5.0);

            if(isFar)
            {
                // the picture, its frame and the shadow that the frame throws
                vec2 w = FragPos.xy / OPENING, e = toEdge(w);
                bool side = e.x > e.y;
                float reach = side ? (w.x > 0.0 ? MAXIMUM.x : -MINIMUM.x) : (w.y > 0.0 ? MAXIMUM.y : -MINIMUM.y);
                float outside = (max(e.x, e.y) - SCALE) * reach;
                float r = (side ? perPixel.x : perPixel.y) / OPENING;

                if(outside < 0.0)
                {
                    FragColor = isPlain ? vec4(0.2, 0.2, 0.2, 1.0) : vec4(0.45, 0.445, 0.43, 1.0);
                    return;
                }
                if(outside < 0.062)
                {
                    float m = outside / 0.062;
                    float facing = side ? (w.x > 0.0 ? 0.35 : 0.85) : (w.y > 0.0 ? 0.95 : 0.22);
                    light = 1.0 - (m < 0.30 ? 0.0 : (m < 0.40 ? 0.95 : (m < 0.74 ? 1.0 - facing * 0.75 : (m < 0.86 ? 0.30 : 0.96))));
                    albedo = 1.0;
                    along = side ? vec3(1.0, 0.0, 0.0) : vec3(0.0, 1.0, 0.0);
                    across = side ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0);
                    ink = max(edge(outside - 0.0186, r, 1.2), max(edge(outside - 0.062, r, 1.4), edge(outside, r, 1.6)));
                }
                else
                {
                    vec2 s = w - vec2(0.020, -0.034), es = toEdge(s);
                    float reachS = es.x > es.y ? (s.x > 0.0 ? MAXIMUM.x : -MINIMUM.x) : (s.y > 0.0 ? MAXIMUM.y : -MINIMUM.y);
                    light *= mix(0.30, 1.0, smoothstep(0.050, 0.085, (max(es.x, es.y) - SCALE) * reachS));
                }
            }
        }

        // where two walls meet
        if(abs(norm.x) < 0.5)
            ink = max(ink, edge(WALL - abs(FragPos.x), perPixel.x, 1.5));
        if(abs(norm.y) < 0.5)
            ink = max(ink, edge(min(height, CEILING - FragPos.y), perPixel.y, 1.5));
        if(abs(norm.z) < 0.5)
            ink = max(ink, edge(FragPos.z, perPixel.z, 1.5));
    }
    else
    {
        vec3 viewDir = normalize(viewPos - FragPos);
        float shine = pow(max(dot(reflect(-viewDir, norm), toLight), 0.0), 24.0);
        light += shine * (material < 1.5 ? 2.2 : (material < 2.5 ? 0.8 : (material < 3.5 ? 3.0 : 0.0)));
        if(abs(norm.y) > 0.8)
        {
            along = vec3(0.0, 0.0, 1.0);
            across = vec3(1.0, 0.0, 0.0);
        }
        else if(material < 1.5)
            along = normalize(vec3(0.25, 1.0, 0.0));
        else if(material > 2.5)
            along = material < 3.5 ? normalize(vec3(0.10, 1.0, 0.15)) : normalize(vec3(0.8, 0.6, 0.0));
    }

    if(isPlain)
    {
        // things stand out from the walls, which matters more here than what they are made of
        float bright = material < 0.5 ? light * albedo * 0.70 : 0.12 + light * max(albedo, 0.70) * 0.95;
        FragColor = vec4(vec3(clamp(bright, 0.0, 1.0)), 1.0);
        return;
    }

    // a hand cut these lines
    float wobble = (noise(FragPos.xy * 3.0 - FragPos.z * 2.1) - 0.5) * 0.010 + (noise(FragPos.yz * 19.0 + FragPos.x * 7.0) - 0.5) * 0.0045;
    ink = max(ink, engrave(1.0 - clamp(light * albedo, 0.0, 1.0), dot(FragPos, along), dot(FragPos, across), wobble));

    float grain = noise(gl_FragCoord.xy / pixelRatio * 0.9) - 0.5;
    vec3 paper = vec3(0.905, 0.900, 0.872) * (1.0 + 0.022 * grain);
    FragColor = vec4(mix(paper, vec3(0.075, 0.070, 0.062), ink * (0.955 + 0.06 * grain)), 1.0);
}
