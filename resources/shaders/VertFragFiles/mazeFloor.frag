#version 330 core
out vec4 FragColor;

in vec2 Cell;
in vec2 TexCoords;
in vec2 Size;

uniform vec3 paper;
uniform vec3 ink;
uniform float pixelRatio;
uniform sampler2D cells; // red is how early a cell was looked at, green where the bold line goes from there
uniform int size;
uniform float cellSize;  // in pixels of the canvas
uniform bool isRoute;

const float HALF_WIDTH = 0.115; // of the bold line, in cells

float rate(float c)
{
    return max(length(vec2(dFdx(c), dFdy(c))), 0.0000001);
}

float cover(float distance, float halfWidth)
{
    return clamp(min(halfWidth, distance + 0.5) - max(-halfWidth, distance - 0.5), 0.0, 1.0);
}

float edge(float distance, float r, float width)
{
    return cover(distance / r, width * 0.5 * pixelRatio);
}

// 1 inside a small arrow that points to the right
float arrow(vec2 p, float r)
{
    float outside = max(max(-p.x, p.x + abs(p.y) * 1.8 - 0.42), abs(p.y) - 0.24);
    return clamp(0.5 - outside / r, 0.0, 1.0);
}

void main()
{
    vec2 perPixel = vec2(rate(Cell.x), rate(Cell.y));
    float diagonal = Cell.x + Cell.y;
    float diagonalRate = rate(diagonal);
    vec2 border = min(TexCoords, 1.0 - TexCoords) * Size;
    vec2 borderRate = vec2(rate(TexCoords.x * Size.x), rate(TexCoords.y * Size.y));

    ivec2 cell = ivec2(floor(Cell));
    bool isInside = cell.x >= 0 && cell.y >= 0 && cell.x < size && cell.y < size;
    ivec2 mark = isInside ? ivec2(texelFetch(cells, cell, 0).rg * 255.0 + 0.5) : ivec2(0);

    if(isRoute)
    {
        // how far it is to the bold line, which goes from the middle of the cell to the middle of some of its sides
        if(mark.y == 0)
            discard;
        vec2 p = fract(Cell) - 0.5;
        float distance = length(p);
        if((mark.y & 1) != 0)
            distance = min(distance, length(vec2(p.x - clamp(p.x, 0.0, 0.5), p.y)));
        if((mark.y & 2) != 0)
            distance = min(distance, length(vec2(p.x, p.y - clamp(p.y, 0.0, 0.5))));
        if((mark.y & 4) != 0)
            distance = min(distance, length(vec2(p.x - clamp(p.x, -0.5, 0.0), p.y)));
        if((mark.y & 8) != 0)
            distance = min(distance, length(vec2(p.x, p.y - clamp(p.y, -0.5, 0.0))));

        // a line of ink between two of paper
        float r = 0.5 * (perPixel.x + perPixel.y);
        float line = clamp(0.5 - (distance - HALF_WIDTH) / r, 0.0, 1.0);
        float around = clamp(0.5 - (distance - HALF_WIDTH) / r + 2.5 * pixelRatio, 0.0, 1.0);
        if(around <= 0.0)
            discard;
        FragColor = vec4(mix(paper, ink, line), around);
        return;
    }

    float amount = max(edge(border.x, borderRate.x, 2.6), edge(border.y, borderRate.y, 2.6));
    amount = max(amount, arrow(Cell - vec2(-0.62, 0.5), perPixel.x));
    amount = max(amount, arrow(Cell - vec2(float(size) + 0.20, float(size) - 0.5), perPixel.x));

    // the earlier a cell was looked at, the closer the lines
    if(mark.x > 0)
    {
        float gap = mark.x == 1 ? 2.0 : (mark.x == 2 ? 3.0 : (mark.x == 3 ? 4.0 : (mark.x == 4 ? 6.0 : 8.0)));
        gap *= 1.95 * pixelRatio / cellSize;
        amount = max(amount, edge(abs(fract(diagonal / gap + 0.5) - 0.5) * gap, diagonalRate, 1.0));
    }
    FragColor = vec4(mix(paper, ink, amount), 1.0);
}
