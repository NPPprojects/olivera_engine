#version 330 core
out vec4 FragColor;

in vec3 FragPos;
in vec3 Normal;
in vec2 TexCoords;
in vec2 Size;
flat in float Material;

uniform vec3 paper;
uniform vec3 ink;
uniform float pixelRatio;
uniform float board;     // half the width of the board that the maze stands on
uniform float thickness; // of that board
uniform float cellSize;  // in pixels of the canvas

const float LINES = 3.3; // space between two lines, in pixels of the page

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

// Parallel lines that keep their spacing on paper, new ones grow in between when there is room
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

// 1 where the board keeps the light off the table. It comes from the left, from behind the mazes
float shade(vec2 p)
{
    vec2 way = vec2(0.75, 0.55) * thickness;
    vec2 enter = (p - board) / way, leave = (p + board) / way;
    return max(max(enter.x, enter.y), 0.0) < min(min(leave.x, leave.y), 1.0) ? 1.0 : 0.0;
}

void main()
{
    // coordinates and how fast they change, before any branch so that they are right at its edges
    vec3 perPixel = vec3(rate(FragPos.x), rate(FragPos.y), rate(FragPos.z));
    vec2 inside = min(TexCoords, 1.0 - TexCoords) * Size;
    vec2 insideRate = vec2(rate(TexCoords.x * Size.x), rate(TexCoords.y * Size.y));
    float border = max(edge(inside.x, insideRate.x, 2.6), edge(inside.y, insideRate.y, 2.6));

    // across the whole canvas and not from each maze, so that the grain goes on where the next maze begins
    float along = gl_FragCoord.x / cellSize;
    float wobble = noise(vec2(along * 0.55, FragPos.z * 1.3 + FragPos.y * 5.0)) - 0.5;
    float grainLine = FragPos.z * 2.6 + wobble * 1.1, grainRate = rate(grainLine);
    float amount = 0.0;

    if(Material < 0.5)
    {
        // planks along the table, with a little grain in them
        float plank = abs(fract(FragPos.z / 3.4 + 0.5) - 0.5) * 3.4;
        float grain = edge(abs(fract(grainLine) - 0.5), grainRate, 0.8) * step(0.60, noise(vec2(along * 0.33 + floor(grainLine) * 7.3, floor(grainLine) * 3.1)));
        amount = max(border, max(edge(plank, perPixel.z, 1.1), grain * 0.8));
        amount = max(amount, hatch(FragPos.z + wobble * 0.02, perPixel.z, 0.62) * shade(FragPos.xz));
    }
    else if(Material < 1.5)
        amount = max(border, hatch(FragPos.y + wobble * 0.02, perPixel.y, 0.50));
    else if(Material < 2.5)
        amount = max(border, hatch(FragPos.x, perPixel.x, 0.36));
    else if(Material < 3.5)
        amount = 1.0;
    else if(Material < 4.5)
    {
        // the light comes from the left and from behind, so that side of a wall is the lighter one
        float tone = Normal.z > 0.5 ? 0.52 : (Normal.x > 0.5 ? 0.80 : 0.26);
        amount = max(hatch(FragPos.y, perPixel.y, tone), edge(FragPos.y, perPixel.y, 1.6));
    }
    else
        amount = border;

    FragColor = vec4(mix(paper, ink, amount), 1.0);
}
