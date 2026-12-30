#version 330 core
out vec4 FragColor;

in vec3 FragPos;
in vec3 Normal;
in vec2 TexCoords;    // how far it is along the surface, the lines follow the first and cross with the second
in vec2 Pattern;      // where it is on a hem, on a wall of bricks or on the frame of the screen
in float Shade;
flat in vec2 Material; // 0 cloth, 1 lining, 2 skin, 3 wood, 4 metal, 5 the screen, 6 bricks, 7 land, 8 fir, 9 ink, 10 rock

uniform vec3 paper;
uniform vec3 ink;
uniform float pixelRatio;
uniform vec3 viewPos;

uniform vec3 moonDirection;
uniform float moonLight;
uniform mat4 moonMatrix;
uniform sampler2D moonMap;

uniform vec3 lightPos;
uniform float lightStrength;
uniform float lightReach;
uniform float far_plane;
uniform samplerCube depthMap;

uniform float unit;     // pixels of the page in one unit of the world
uniform vec2 frameSize;
uniform sampler2D display;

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

// One line, that starts where it gets dark enough and swells from there
float line(float away, float px, float more)
{
    float width = (mix(0.80, 1.60, smoothstep(0.0, 0.42, more)) + 3.2 * smoothstep(0.55, 1.1, more)) * smoothstep(0.0, 0.05, more);
    return more <= 0.0 ? 0.0 : cover(away * px, width * 0.5 * pixelRatio);
}

// Lines that keep their distance on paper however far away the surface is, new ones grow in between
float hatch(float c, float r, float gap, float tone)
{
    float level = clamp(-log2(r * gap * pixelRatio), -8.0, 14.0);
    float n = floor(level), grown = level - n, k = exp2(n), px = 1.0 / (r * k);
    float at = c * k + 0.5, i = floor(at);
    float even = 1.0 - mod(i, 2.0);
    float first = line(abs(fract(at) - 0.5), px, tone - (even > 0.5 ? 0.10 : mix(0.46, 0.10, grown)));
    float second = line(abs(fract(at + 0.5) - 0.5), px, tone - mix(1.25, 0.46, grown));
    return max(first, second);
}

float moonShadow(vec3 normal)
{
    vec3 place = (moonMatrix * vec4(FragPos + normal * 0.05, 1.0)).xyz * 0.5 + 0.5;
    if(any(lessThan(place, vec3(0.0))) || any(greaterThan(place, vec3(1.0))))
        return 1.0;
    float lit = 0.0;
    for(int i = 0; i < 8; ++i)
    {
        float turn = float(i) * 2.39996, radius = sqrt((float(i) + 0.5) / 8.0) * 0.0016;
        lit += place.z - 0.0006 < texture(moonMap, place.xy + vec2(cos(turn), sin(turn)) * radius).r ? 0.125 : 0.0;
    }
    return lit;
}

float magicShadow(vec3 normal, float distance)
{
    vec3 fragToLight = FragPos + normal * 0.03 - lightPos;
    float currentDepth = length(fragToLight);
    vec3 side = normalize(cross(fragToLight, vec3(0.31, 0.95, 0.12))), up = normalize(cross(fragToLight, side));
    float lit = 0.0;
    for(int i = 0; i < 12; ++i)
    {
        float turn = float(i) * 2.39996, radius = sqrt((float(i) + 0.5) / 12.0) * 0.012 * currentDepth;
        lit += currentDepth - 0.03 < texture(depthMap, fragToLight + (side * cos(turn) + up * sin(turn)) * radius).r * far_plane ? 1.0 / 12.0 : 0.0;
    }
    return lit;
}

// The frame of the little screen and what it shows, in pixels of the page from its top left corner
float drawDevice(vec2 p, float r, float light)
{
    vec2 q = min(p, frameSize - p);
    float inside = min(q.x, q.y);
    float drawn = max(edge(inside - 0.4, r, 2.0), edge(inside - 9.0, r, 1.1));
    float along = q.x < q.y ? p.y : p.x;

    // a twisted cord all around
    drawn = max(drawn, edge(inside - 3.2, r, 1.0));
    if(inside > 3.2 && inside < 9.0)
        drawn = max(drawn, edge((fract((along + inside * 0.55) / 2.9) - 0.5) * 2.9, r, mix(1.55, 0.65, clamp(light, 0.0, 1.0))));

    // a screw in each corner
    vec2 screw = q - 6.5;
    float away = length(screw);
    if(away < 6.4)
    {
        drawn = edge(away - 5.0, r, 1.4);
        if(away < 4.4)
            drawn = edge(dot(screw, vec2(0.707, -0.707)), r, 1.5);
    }

    // 128 by 64 pixels of 2 by 2
    vec2 dots = (p - 10.0) / 2.0;
    if(all(greaterThanEqual(dots, vec2(0.0))) && all(lessThan(dots, vec2(128.0, 64.0))))
    {
        float on = texelFetch(display, ivec2(dots), 0).r;
        vec2 cell = abs(fract(dots) - 0.40) * 2.0 / r;
        float square = clamp(0.80 / r - cell.x + 0.5, 0.0, 1.0) * clamp(0.80 / r - cell.y + 0.5, 0.0, 1.0);
        drawn = 1.0 - on * square;
    }
    return drawn;
}

void main()
{
    float material = floor(Material.x + 0.5);

    // how fast everything changes, before any branch so that it is right at its edges
    float alongRate = rate(TexCoords.x), acrossRate = rate(TexCoords.y);
    vec2 patternRate = vec2(rate(Pattern.x), rate(Pattern.y));

    vec3 norm = normalize(Normal);
    vec3 viewDir = normalize(viewPos - FragPos);
    float facing = dot(norm, viewDir), facingRate = rate(facing);

    if(material == 9.0)
    {
        FragColor = vec4(ink, 1.0);
        return;
    }

    // light
    float moonShare = max(dot(norm, moonDirection), 0.0);
    if(moonShare > 0.0)
        moonShare *= mix(0.12, 1.0, moonShadow(norm));
    vec3 toLight = lightPos - FragPos;
    float distance = length(toLight);
    toLight /= distance;
    float magic = 0.0;
    if(lightStrength > 0.01)
    {
        float near = distance / lightReach;
        magic = lightStrength * 1.5 / (1.0 + 1.1 * near * near) * max(dot(norm, toLight) * 0.92 + 0.08, 0.0);
        magic *= mix(0.05, 1.0, magicShadow(norm, distance));
    }
    float sky = 0.5 + 0.5 * norm.y;
    float light = moonLight * (0.20 + 0.10 * sky + 0.86 * moonShare) + magic;

    if(material == 5.0)
    {
        if(norm.z > 0.5)
        {
            FragColor = vec4(mix(paper, ink, drawDevice(Pattern * unit, patternRate.x * unit, light)), 1.0);
            return;
        }
        light *= 0.8;
    }

    float albedo = Material.y, drawn = 0.0, gap = 2.75, shade = Shade, crossing = 0.70;

    if(material == 0.0)
    {
        // the embroidered hem: two borders, diamonds, and a knot in each
        float h = Pattern.x;
        if(h < 0.34)
        {
            float r = patternRate.x;
            drawn = max(edge(h - 0.035, r, 1.3), max(edge(h - 0.285, r, 1.3), edge(h - 0.315, r, 1.0)));
            if(h > 0.035 && h < 0.285)
            {
                vec2 cell = vec2((h - 0.16) / 0.125, (fract(Pattern.y / 0.24) - 0.5) * 2.0);
                float diamond = abs(cell.x) + abs(cell.y);
                float stitches = edge((fract(Pattern.y / 0.030) - 0.5) * 0.030, patternRate.y, 1.25);
                drawn = max(drawn, diamond > 1.0 ? stitches : edge((diamond - 1.0) * 0.08, min(r, patternRate.y), 1.0));
                float knot = length(vec2(h - 0.16, (fract(Pattern.y / 0.24) - 0.5) * 0.24));
                drawn = max(drawn, edge(knot - 0.022, max(r, patternRate.y), 1.2));
            }
            FragColor = vec4(mix(paper, ink, max(drawn, hatch(TexCoords.y, acrossRate, 3.0, (1.0 - light) * 0.8 - 0.25))), 1.0);
            return;
        }
    }
    else if(material == 3.0)
    {
        // grain, and a few knots
        shade += (noise(vec2(TexCoords.y * 2.2, TexCoords.x * 22.0)) - 0.5) * 0.75;
        gap = 2.4;
    }
    else if(material == 6.0)
    {
        // bricks, and two windows
        float row = Pattern.y * 15.0, brick = Pattern.x * 2.9 + 0.5 * mod(floor(row), 2.0);
        vec2 joint = (vec2(fract(brick), fract(row)) - 0.5);
        joint = 0.5 - abs(joint);
        float seam = max(edge(joint.x, patternRate.x * 2.9, 1.1), edge(joint.y, patternRate.y * 15.0, 1.1));
        drawn = seam * step(0.30, random(floor(vec2(brick, row)) + 3.0)) * step(0.02, albedo - 0.6);
        albedo *= 0.88 + 0.24 * random(floor(vec2(brick, row)) + 5.0);
        for(int i = 0; i < 2; ++i)
        {
            vec2 w = (Pattern - (i == 0 ? vec2(1.25, 0.64) : vec2(1.95, 0.29))) * vec2(49.0, 178.0) / vec2(8.0, 12.0);
            float window = w.y < 0.3 ? max(abs(w.x), -w.y) : length(vec2(w.x, w.y - 0.3));
            if(window < 1.35 && albedo > 0.6)
            {
                drawn = 0.0;
                drawn = max(edge(window - 1.0, max(patternRate.x * 6.0, patternRate.y * 15.0), 1.5), edge(window - 1.32, max(patternRate.x * 6.0, patternRate.y * 15.0), 1.1));
                if(window < 1.0)
                    light *= 0.12;
            }
        }
    }
    else if(material == 7.0)
    {
        shade += (noise(vec2(FragPos.x * 0.9, FragPos.z * 1.6)) - 0.5) * 0.42 + 0.10 * (1.0 - smoothstep(-28.0, -10.0, FragPos.z));
        gap = 3.0;
        crossing = 0.86;
    }
    else if(material == 2.0)
    {
        shade -= 0.12;
        gap = 3.1;
    }
    else if(material == 1.0)
        shade += 0.25;
    else if(material == 4.0)
        light += 0.8 * pow(max(dot(reflect(-viewDir, norm), moonDirection), 0.0), 12.0);

    // the edge of a fold, where the surface turns away
    if(facing < 0.35 && material != 7.0)
        drawn = max(drawn, edge(max(facing, 0.0), facingRate, 1.6));

    float tone = clamp(1.0 - light * albedo + shade, 0.0, 1.25);

    // a hand cut these lines
    float wobble = (noise(FragPos.xy * 5.0 - FragPos.z * 3.1) - 0.5) * 0.9 * alongRate * pixelRatio;
    drawn = max(drawn, hatch(TexCoords.x + wobble, alongRate, gap, tone));
    drawn = max(drawn, hatch(TexCoords.y - TexCoords.x * 0.35, rate(TexCoords.y - TexCoords.x * 0.35), gap * 1.15, (tone - crossing) * 1.7));

    FragColor = vec4(mix(paper, ink, drawn), 1.0);
}
