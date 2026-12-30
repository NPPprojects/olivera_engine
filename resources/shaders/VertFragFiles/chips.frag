#version 330 core
out vec4 FragColor;

in vec3 FragPos;
in vec3 Normal;
in vec3 Local;
in vec3 LocalNormal;
flat in vec2 Look;

uniform samplerCube depthMap;
uniform vec3 lightPos;
uniform vec3 viewPos;
uniform float far_plane;
uniform float pixelRatio;
uniform vec3 paper;
uniform vec3 ink;

const float TURN = 6.2831853;
const float LINES = 2.6;     // space between two lines, in pixels of the page
const float SPOT = 0.2;      // half of a spot on the edge, in radians
const float RING = 0.76;     // where the ring of the face ends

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

// 1 where something is smaller than 0
float inside(float distance, float r)
{
    return clamp(0.5 - distance / r, 0.0, 1.0);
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

float ShadowCalculation(vec3 normal)
{
    vec3 fragToLight = FragPos + normal * 0.03 - lightPos;
    float currentDepth = length(fragToLight), lit = 0.0;
    for(int i = 0; i < 8; ++i)
    {
        float turned = float(i) * 2.39996, radius = sqrt((float(i) + 0.5) / 8.0) * 0.10;
        lit += currentDepth - 0.05 < texture(depthMap, fragToLight + vec3(cos(turned), 0.0, sin(turned)) * radius).r * far_plane ? 1.0 : 0.0;
    }
    return lit / 8.0;
}

float heart(vec2 p)
{
    p.x = abs(p.x);
    if(p.y + p.x > 1.0)
        return length(p - vec2(0.25, 0.75)) - 0.35355;
    vec2 a = p - vec2(0.0, 1.0), b = p - 0.5 * max(p.x + p.y, 0.0);
    return sqrt(min(dot(a, a), dot(b, b))) * sign(p.x - p.y);
}

float stem(vec2 p)
{
    return max(abs(p.x) - 0.06 - 0.30 * clamp(-0.1 - p.y, 0.0, 1.0), max(p.y - 0.1, -1.0 - p.y));
}

float suitShape(vec2 p, float suit)
{
    if(suit < 0.5)
        return (abs(p.x) / 0.8 + abs(p.y) - 1.0) * 0.62;
    if(suit < 1.5)
        return heart(p * 0.56 + vec2(0.0, 0.54));
    if(suit < 2.5)
        return min(heart(vec2(p.x, -p.y) * 0.60 + vec2(0.0, 0.60)), stem(p));
    float leaves = min(length(p - vec2(0.0, 0.52)), length(vec2(abs(p.x) - 0.52, p.y + 0.22))) - 0.47;
    return min(leaves, stem(p));
}

void main()
{
    vec3 norm = normalize(Normal);
    float kind = Look.x, away = length(Local.xz), angle = atan(Local.z, Local.x);

    // how fast things change, before any branch. The angle jumps where the circle closes, so its rate comes from the place
    vec2 along = vec2(-Local.z, Local.x) / max(away * away, 0.0001);
    float angleRate = max(length(vec2(dot(along, dFdx(Local.xz)), dot(along, dFdy(Local.xz)))), 0.0000001);
    float awayRate = rate(away), heightRate = rate(Local.y);
    float shape = suitShape(Local.xz / 0.36, Look.y), shapeRate = rate(shape);
    float wave = 0.09 * cos(angle * 10.0);
    float firstWave = away - 0.575 - wave, secondWave = away - 0.575 + wave;
    float firstRate = rate(firstWave), secondRate = rate(secondWave);
    vec2 floorRate = vec2(rate(FragPos.x * 0.72 - FragPos.z * 0.70), rate(FragPos.y + (FragPos.x + FragPos.z) * 0.4));

    float light = max(dot(norm, normalize(lightPos - FragPos)), 0.0);
    float lit = light > 0.0 ? ShadowCalculation(norm) : 0.0;
    float spot = abs(fract(angle * 6.0 / TURN + 0.5) - 0.5) * TURN / 6.0 - SPOT;
    float isSpot = inside(spot, angleRate), isGap = kind < 1.5 ? inside(spot - 0.07, angleRate) : isSpot;
    float result;

    if(abs(LocalNormal.y) < 0.9)
    {
        // The edge. Its lines run up and down, closer together where it turns away
        // the room is lighter on this side of the table and to the left, or every edge would be in the dark
        float bright = max(dot(norm, vec3(-0.64, 0.20, 0.74)), 0.0);
        float dim = 0.62 * (1.0 - smoothstep(0.08, 0.52, bright));
        float shade = hatch(angle * 4.0, angleRate * 4.0, dim);
        float shine = hatch(angle * 4.0, angleRate * 4.0, 0.34 * smoothstep(0.86, 1.0, bright));
        float lines = hatch(angle * 4.0, angleRate * 4.0, max(0.36, dim + 0.08));

        if(kind < 0.5)
            result = mix(1.0 - shine, shade, isSpot);
        else if(kind < 1.5)
            result = max(mix(lines, 0.0, isGap), isSpot);
        else
            result = max(shade, isSpot);

        // two dark edges on top of each other keep a line of paper between them
        float side = 0.155 - abs(Local.y);
        result = min(result, 1.0 - edge(side - 1.35 * pixelRatio * heightRate, heightRate, 1.0));
        result = max(result, edge(side, heightRate, 1.3));
    }
    else
    {
        float dim = 0.42 * (1.0 - lit);
        float shade = hatch(FragPos.x * 0.72 - FragPos.z * 0.70, floorRate.x, dim);
        float isRing = inside(RING - away, awayRate);
        float ring = isSpot;
        if(kind < 0.5)
            ring = 1.0 - isSpot;
        else if(kind < 1.5)
            ring = max(mix(cover(abs(fract(angle * 72.0 / TURN) - 0.5) * TURN / 72.0 / angleRate, 0.5 * pixelRatio) * step(away, 0.99) * step(0.785, away), 0.0, isGap), isSpot);

        result = mix(max(edge(firstWave, firstRate, 0.8), edge(secondWave, secondRate, 0.8)), ring, isRing);
        result = max(result, inside(shape, shapeRate));
        result = max(result, max(edge(away - RING, awayRate, 1.0), shade));
        result = max(result, edge(away - 0.965, awayRate, 1.0));
    }
    FragColor = vec4(mix(paper, ink, clamp(result, 0.0, 1.0)), 1.0);
}
