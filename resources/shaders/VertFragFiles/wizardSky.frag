#version 330 core
out vec4 FragColor;

uniform float pixelRatio;
uniform vec3 paper;
uniform vec3 ink;
uniform vec2 shift;     // how far the sky has moved, everything here is in pixels of the page
uniform vec2 size;
uniform float scale;
uniform float horizon;
uniform vec3 moon;      // where it is and its radius
uniform vec3 rune;
uniform float hush;     // how far the sky clears around the rune
uniform vec4 magic;     // where its light is, how far it reaches and how strong it is

float random(vec2 p)
{
    // whole numbers again: two neighbours work out their shared corner in two ways, and a hair's difference here can turn 1 into 0 below
    p = fract(floor(p + 0.5) * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

float noise(vec2 p)
{
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(random(i), random(i + vec2(1.0, 0.0)), f.x), mix(random(i + vec2(0.0, 1.0)), random(i + vec2(1.0, 1.0)), f.x), f.y);
}

float cover(float distance, float halfWidth)
{
    return clamp(min(halfWidth, distance + 0.5) - max(-halfWidth, distance - 0.5), 0.0, 1.0);
}

// The lines of a family don't all start at the same darkness
float ruled(float c, float gap, float tone)
{
    float i = floor(c), away = abs(fract(c) - 0.5) * gap * pixelRatio;
    float order = mod(i, 4.0);
    float start = order < 0.5 ? 0.10 : (order < 1.5 ? 0.56 : (order < 2.5 ? 0.32 : 0.76));
    float more = tone - start;
    float width = mix(0.80, 1.55, smoothstep(0.0, 0.42, more)) * smoothstep(0.0, 0.035, more);
    return cover(away, width * 0.5 * pixelRatio) * step(0.0, more);
}

void main()
{
    vec2 screen = vec2(gl_FragCoord.x / pixelRatio, size.y - gl_FragCoord.y / pixelRatio);
    vec2 p = screen - shift;

    // night, with long bands of cloud
    vec2 q = p / scale;
    float cloud = smoothstep(0.52, 0.72, noise(vec2(q.x * 0.0042 + 3.0, q.y * 0.019 + noise(vec2(q.x * 0.008, 4.0)) * 1.3)) * 0.8 + 0.2 * noise(vec2(q.x * 0.013, q.y * 0.06)));
    float tone = 1.12 - 0.36 * smoothstep(size.y * 0.16, horizon, p.y) + (noise(vec2(p.x * 0.012, p.y * 0.05)) - 0.5) * 0.14 - cloud * 0.5;

    // rings of light around the moon
    vec2 toMoon = p - moon.xy;
    float m = length(toMoon) / moon.z;
    tone -= 0.85 * (1.0 - smoothstep(1.0, 4.6, m)) * (0.72 + 0.28 * cos(m * 5.2));

    // it leaves room for the rune
    vec2 r = screen - rune.xy;
    float path = min(abs(length(r) - rune.z), length(vec2(r.x, r.y - clamp(r.y, -1.9 * rune.z, rune.z))));
    float clear = (1.0 - smoothstep(rune.z * 0.15, rune.z * 0.30, path)) * hush;

    float d = min(dot(screen - magic.xy, screen - magic.xy) / (magic.z * magic.z), 1.0);
    float light = magic.w * (1.0 - d) * (1.0 - d) * 1.5;

    float wave = 5.0 * scale * sin(q.x * 0.0075 + p.y * 0.012) + 3.0 * scale * sin(q.x * 0.019 - p.y * 0.02);
    float lines = ruled((p.y - wave) / 2.9 + 40.0, 2.9, tone * (1.0 - clear) - light);

    float dark = (tone - 0.74) * 1.9 * smoothstep(0.0, 1.0, length((screen - rune.xy) / size) * 1.75);
    float crossed = ruled(dot(p, vec2(0.8134, 0.5817)) / 4.2 + 400.0, 4.2, dark * (1.0 - clear) - light);
    float drawn = max(lines, crossed);

    // the moon, with its dark side in curved lines
    if(m < 1.1)
    {
        float inside = cover((m - 1.0) * moon.z * pixelRatio, 0.6 * pixelRatio);
        float side = length(toMoon + moon.z * vec2(0.45, 0.20)) / moon.z;
        float curved = length(toMoon + vec2(moon.z * 0.02, 0.0));
        float shade = ruled(curved / 2.6, 2.6, side > 0.93 ? 0.62 + 0.4 * smoothstep(0.93, 1.3, side) - light : 0.0);
        drawn = mix(drawn, m < 1.0 ? shade : drawn, clamp((1.0 - m) * moon.z * pixelRatio + 0.5, 0.0, 1.0));
        drawn = max(drawn, inside);
    }

    FragColor = vec4(mix(paper, ink, drawn), 1.0);
}
