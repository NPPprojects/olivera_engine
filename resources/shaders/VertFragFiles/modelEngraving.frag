#version 330 core
out vec4 FragColor;

in vec3 FragPos;
in vec3 Normal;

uniform highp sampler2DShadow sunMap;
uniform highp sampler2DShadow skyMap;
uniform sampler2D sunDepth; // the same as sunMap, to read how far away something is
uniform mat4 sunView;
uniform mat4 skyView;
uniform vec3 toSun;
uniform vec3 viewPos;
uniform vec3 viewFront;
uniform vec3 viewRight;
uniform vec3 viewUp;
uniform vec2 screenSize;
uniform float pixelSize;  // of a pixel, at a distance of 1
uniform float pixelRatio;
uniform float lineSpace;  // between two lines, in pixels of the page
uniform float wobbleSize;
uniform vec3 paper;
uniform vec3 ink;
uniform bool isWire;
uniform bool isGround;

float random(vec3 p)
{
    p = fract(p * vec3(0.1031, 0.1130, 0.0973));
    p += dot(p, p.yzx + 33.33);
    return fract((p.x + p.y) * p.z);
}

float noise(vec3 p)
{
    vec3 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    vec2 e = vec2(0.0, 1.0);
    float low = mix(mix(random(i), random(i + e.yxx), f.x), mix(random(i + e.xyx), random(i + e.yyx), f.x), f.y);
    float high = mix(mix(random(i + e.xxy), random(i + e.yxy), f.x), mix(random(i + e.xyy), random(i + e.yyy), f.x), f.y);
    return mix(low, high, f.z);
}

// How much of a pixel a line covers, for a line of that half width at that distance
float cover(float distance, float halfWidth)
{
    return clamp(min(halfWidth, distance + 0.5) - max(-halfWidth, distance - 0.5), 0.0, 1.0);
}

// Parallel lines that keep their spacing on paper however close you get, new ones grow in between.
// The smooth rate picks the spacing, the one of this very pixel keeps the lines sharp.
float hatch(float c, float smoothRate, float pixelRate, float tone)
{
    if(tone <= 0.0)
        return 0.0;
    float level = clamp(-log2(max(smoothRate, 0.0000001) * lineSpace * pixelRatio), -6.0, 16.0);
    float n = floor(level), k = exp2(n);
    float px = 1.0 / (clamp(pixelRate, smoothRate * 0.4, smoothRate * 2.5) * k + 0.000000001);
    float grown = smoothstep(0.0, 1.0, level - n), width = tone * px * 0.5;
    float first = cover(abs(fract(c * k + 0.5) - 0.5) * px, width / (1.0 + grown));
    float second = cover(abs(fract(c * k) - 0.5) * px, width * grown / (1.0 + grown));
    return max(first, second);
}

// Lines across a direction in the model, so that they stay where they are while it turns
float engrave(vec3 across, vec3 norm, vec3 ray, float depth, float wobble, float tone)
{
    float facing = dot(norm, ray);
    facing = abs(facing) < 0.05 ? (facing < 0.0 ? -0.05 : 0.05) : facing;
    vec3 right = viewRight - ray * dot(norm, viewRight) / facing, up = viewUp - ray * dot(norm, viewUp) / facing;
    float smoothRate = depth * pixelSize * length(vec2(dot(across, right), dot(across, up)));
    float pixelRate = length(vec2(dot(across, dFdx(FragPos)), dot(across, dFdy(FragPos))));
    return hatch(dot(FragPos, across) + wobble, smoothRate, pixelRate, tone);
}

vec2 disc(int i, int count)
{
    float turn = float(i) * 2.39996 + 0.4;
    return vec2(cos(turn), sin(turn)) * sqrt((float(i) + 0.5) / float(count));
}

float sunlight(vec3 p, float radius, int count)
{
    float light = 0.0;
    for(int i = 0; i < count; ++i)
        light += texture(sunMap, vec3(p.xy + disc(i, count) * radius, min(p.z, 0.9999)));
    return light / float(count);
}

float skylight(vec3 p, float radius, int count)
{
    float light = 0.0;
    for(int i = 0; i < count; ++i)
        light += texture(skyMap, vec3(p.xy + disc(i, count) * radius, min(p.z, 0.9999)));
    return light / float(count);
}

float groundTone(vec3 sun, vec3 sky)
{
    // a shadow is softer when what throws it is high above the ground
    float height = 0.0, count = 0.0;
    for(int i = 0; i < 24; ++i)
    {
        float above = min(sun.z, 0.9999) - texture(sunDepth, sun.xy + disc(i, 24) * 0.05).r;
        float weight = smoothstep(0.0, 0.01, above);
        height += above * weight;
        count += weight;
    }
    float radius = count > 0.0 ? clamp(height / count * 0.16, 0.004, 0.05) : 0.02;
    float dark = 1.0 - sunlight(sun, radius, 40), near = 1.0 - skylight(sky, 0.075, 32);
    float tone = 1.0 - (1.0 - 0.62 * dark) * (1.0 - 0.42 * near);

    // it fades before the picture ends, and when you look along the ground
    vec2 toEdge = min(gl_FragCoord.xy, screenSize - gl_FragCoord.xy) / (pixelRatio * 46.0);
    return tone * smoothstep(0.0, 1.0, min(toEdge.x, toEdge.y)) * smoothstep(0.02, 0.20, -viewFront.z);
}

float surfaceTone(vec3 norm, vec3 viewDir, vec3 sun, vec3 sky)
{
    float facing = dot(norm, toSun);
    float lit = facing > 0.0 ? sunlight(sun, 0.0032, 16) : 0.0;
    float light = 0.10 + (0.18 + 0.20 * max(norm.z, 0.0)) * mix(0.22, 1.0, skylight(sky, 0.055, 24)) + 0.08 * (0.5 - 0.5 * norm.z);
    light += 0.66 * max(facing, 0.0) * lit;
    light += 0.5 * pow(max(dot(reflect(-viewDir, norm), toSun), 0.0), 22.0) * lit;

    // darker where it turns away
    return max(1.0 - clamp(light, 0.0, 1.0), 0.66 * (1.0 - smoothstep(0.0, 0.17, dot(norm, viewDir))));
}

void main()
{
    if(isWire)
    {
        FragColor = vec4(paper, 1.0);
        return;
    }

    vec3 ray = FragPos - viewPos;
    float depth = dot(ray, viewFront);
    ray /= depth;
    vec3 norm = normalize(Normal);
    if(!isGround && !gl_FrontFacing)
        norm = -norm;

    vec3 sun = (sunView * vec4(FragPos + norm * 0.012, 1.0)).xyz * 0.5 + 0.5;
    vec3 sky = (skyView * vec4(FragPos + norm * 0.02, 1.0)).xyz * 0.5 + 0.5;
    float tone = isGround ? groundTone(sun, sky) : surfaceTone(norm, normalize(-ray), sun, sky);
    tone = max(0.0, (clamp(tone, 0.0, 1.0) - 0.045) / 0.955);

    // level lines on what stands up, slanted ones on what lies flat, and a second set across them in the dark
    bool isFlat = abs(norm.z) > 0.92;
    vec3 first = isFlat ? vec3(0.80, 0.60, 0.0) : vec3(0.0, 0.0, 1.0);
    vec3 left = normalize(vec3(0.62, 0.30, 0.72)), right = normalize(vec3(0.30, -0.62, 0.72));
    vec3 second = isFlat ? vec3(-0.45, 0.893, 0.0) : (abs(dot(norm, left)) < abs(dot(norm, right)) ? left : right);

    // a hand cut these lines
    float wobble = ((noise(FragPos * 5.0) - 0.5) * 0.008 + (noise(FragPos * 31.0) - 0.5) * 0.0022) * wobbleSize;
    float cross = 0.62 * smoothstep(0.60, 0.97, tone);
    float along = clamp(1.0 - (1.0 - tone) / (1.0 - cross), 0.0, 1.0);
    float lines = 1.0 - (1.0 - engrave(first, norm, ray, depth, wobble, along)) * (1.0 - engrave(second, norm, ray, depth, -wobble, cross));
    lines = max(lines, smoothstep(0.95, 0.995, tone)) * 0.97;

    FragColor = isGround ? vec4(ink * lines, lines) : vec4(mix(paper, ink, lines), 1.0);
}
