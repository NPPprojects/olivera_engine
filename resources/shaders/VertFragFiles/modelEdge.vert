#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aEnd;
layout (location = 2) in vec4 aNormal; // of one face, and what kind of edge it is
layout (location = 3) in vec3 aOtherNormal;

out vec2 along;
flat out vec2 line; // how long it is and half its width, in pixels

uniform mat4 projection;
uniform mat4 view;
uniform vec3 viewPos;
uniform vec2 screenSize;
uniform float pixelSize;
uniform float pixelRatio;
uniform bool isWire;

// A little towards you, or the surface hides it
vec4 place(vec3 position)
{
    vec3 toView = viewPos - position;
    float distance = length(toView);
    return projection * view * vec4(position + toView / distance * (0.0025 + 1.2 * pixelSize * pixelRatio * distance), 1.0);
}

// An edge is drawn when it is sharp, or when one of its two faces looks at you and the other doesn't
void main()
{
    int kind = int(aNormal.w + 0.5);
    bool isSharp = (kind & 1) > 0, isRim = (kind & 2) > 0, isOpen = (kind & 4) > 0;
    bool isSeen = dot(aNormal.xyz, viewPos - aPos) > 0.0, isOtherSeen = dot(aOtherNormal, viewPos - aPos) > 0.0;
    bool isOutline = isSeen != isOtherSeen;

    gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
    along = vec2(0.0);
    line = vec2(0.0);
    if(!(isSeen || isOtherSeen || isOpen) || !(isSharp || isOutline || isWire))
        return;

    float width = isOutline ? (isSharp ? 2.1 : 2.7) : (isRim ? 1.6 : (isSharp ? 1.15 : 0.7));
    vec4 start = place(aPos), end = place(aEnd);
    vec2 from = start.xy / start.w * 0.5 * screenSize, to = end.xy / end.w * 0.5 * screenSize;
    float size = length(to - from);
    vec2 direction = size > 0.0001 ? (to - from) / size : vec2(1.0, 0.0);

    // a very fine mesh is a tone, not a black spot
    if(width < 1.0)
        width *= clamp(size / (pixelRatio * 7.0), 0.12, 1.0);

    // a strip around the line, one pixel wider for the soft edge
    float halfWidth = width * 0.5 * pixelRatio, reach = halfWidth + 1.0;
    bool isEnd = (gl_VertexID & 1) > 0;
    float x = isEnd ? size + reach : -reach, y = (gl_VertexID & 2) > 0 ? reach : -reach;
    vec4 corner = isEnd ? end : start;
    vec2 position = from + direction * x + vec2(-direction.y, direction.x) * y;
    gl_Position = vec4(position / (0.5 * screenSize) * corner.w, corner.zw);
    along = vec2(x, y);
    line = vec2(size, halfWidth);
}
