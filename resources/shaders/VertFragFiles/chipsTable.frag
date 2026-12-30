#version 330 core
out vec4 FragColor;

in vec3 FragPos;
in vec3 Normal;
in vec3 TexCoords;

uniform samplerCube depthMap;
uniform vec3 lightPos;
uniform vec3 viewPos;
uniform float far_plane;
uniform float pixelRatio;
uniform vec2 size;          // of the cloth, from the middle to its edge
uniform bool isRoom;
uniform vec3 paper;
uniform vec3 ink;

const float LINES = 3.2;    // space between two lines, in pixels of the page

float random(vec2 p)
{
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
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

// Lines that stay where they are on paper, for what is too far away to matter
float ruled(vec2 direction, float gap, float width)
{
    float c = dot(gl_FragCoord.xy / pixelRatio, normalize(direction));
    return cover((abs(fract(c / gap) - 0.5) * gap) * pixelRatio, width * 0.5 * pixelRatio);
}

// How much of the lamp shows
float ShadowCalculation(vec3 position)
{
    vec3 fragToLight = position - lightPos;
    float currentDepth = length(fragToLight), lit = 0.0;
    if(-fragToLight.y < max(abs(fragToLight.x), abs(fragToLight.z)) + 0.2)
        return 1.0;
    for(int i = 0; i < 12; ++i)
    {
        float turned = float(i) * 2.39996, radius = sqrt((float(i) + 0.5) / 12.0) * 0.09;
        float closest = texture(depthMap, fragToLight + vec3(cos(turned), 0.0, sin(turned)) * radius).r * far_plane;
        lit += currentDepth - 0.05 < closest ? 1.0 : 0.0;
    }
    return lit / 12.0;
}

void main()
{
    if(isRoom)
    {
        FragColor = vec4(mix(paper, ink, max(ruled(vec2(0.82, -0.57), 4.0, 1.2), ruled(vec2(0.82, 0.57), 4.0, 1.0))), 1.0);
        return;
    }

    // coordinates and how fast they change, before any branch so that they are right at its edges
    vec3 norm = normalize(Normal);
    float part = TexCoords.z, across = TexCoords.y, acrossRate = rate(across);
    float first = FragPos.x * 0.72 - FragPos.z * 0.70, second = FragPos.x * 0.62 + FragPos.z * 0.78;
    float firstRate = rate(first), secondRate = rate(second);
    float row = FragPos.z / 0.34, rowRate = rate(row);
    float outer = length(FragPos.xz / (size - 1.9)), inner = length(FragPos.xz / (size - 2.15)), rim = length(FragPos.xz / size);
    float outerRate = rate(outer), innerRate = rate(inner), rimRate = rate(rim);
    float columnRate = rate(FragPos.x);
    float turned = TexCoords.x * 24.0, turnedRate = rate(turned);
    float facing = dot(norm, normalize(viewPos - FragPos)), facingRate = rate(facing);
    float shadow = ShadowCalculation(FragPos + norm * 0.02);
    vec3 fromLamp = FragPos - lightPos;
    float core = 1.0 - ShadowCalculation(FragPos + vec3(fromLamp.x, 0.0, fromLamp.z) * 0.055);
    float result = 0.0;

    if(part > 1.5)
    {
        // the floor around it, where a little of the light still falls
        result = ruled(vec2(0.82, 0.57), 4.0, 1.2);
    }
    else if(part > 0.5)
    {
        // the padded rail, with short strokes across it where it turns away from the lamp
        float light = max(dot(norm, normalize(lightPos - FragPos)), 0.0);
        float dim = clamp(0.76 - 1.05 * light, 0.0, 0.55) + 0.35 * (1.0 - shadow);
        result = hatch(turned, turnedRate, dim);
        result = max(result, edge(min(across, 1.0 - across), acrossRate, 1.6));
        result = max(result, edge(facing, facingRate, 2.6));
    }
    else
    {
        // broken lines along the cloth, more of them near its edge
        float line = floor(row), start = random(vec2(line, 3.0)) * 9.0;
        float place = FragPos.x / 0.95 + start, cell = floor(place);
        float chance = random(vec2(cell, line)), longer = random(vec2(line + 7.0, cell));
        float reach = (0.05 + 0.44 * longer * pow(min(rim, 1.0), 4.0)) * 0.95;
        float dash = clamp((reach - abs(fract(place) - 0.5) * 0.95) / columnRate + 0.5, 0.0, 1.0);
        result = chance < 0.10 + 0.8 * pow(min(rim, 1.0), 5.0) ? dash * edge(fract(row) - 0.5, rowRate, 1.0) : 0.0;
        result = max(result, max(edge(outer - 1.0, outerRate, 1.0), edge(inner - 1.0, innerRate, 1.0)));
        result = max(result, edge(rim - 1.0, rimRate, 1.6));

        // a shadow is darker where it starts: there it goes on when you step away from the lamp
        float hidden = 1.0 - shadow;
        core *= hidden;
        result = mix(result, 0.0, smoothstep(0.2, 0.8, hidden));
        result = max(result, max(hatch(first, firstRate, 0.42 * smoothstep(0.1, 0.9, hidden)), hatch(second, secondRate, 0.38 * smoothstep(0.3, 1.0, core))));
    }
    FragColor = vec4(mix(paper, ink, clamp(result, 0.0, 1.0)), 1.0);
}
