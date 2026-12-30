#version 330 core
layout (location = 0) in vec2 aPos;  // 0 or 1 along the line, -1 or 1 across
layout (location = 1) in vec4 aEnds; // where it starts and ends on the floor

out vec2 Along; // in pixels, and how long the whole line is
out float Across;

uniform mat4 projection;
uniform mat4 view;
uniform vec2 screen;
uniform float lineWidth;
uniform float pixelRatio;

void main()
{
    vec4 from = projection * view * vec4(aEnds.x, 0.0, aEnds.y, 1.0);
    vec4 to = projection * view * vec4(aEnds.z, 0.0, aEnds.w, 1.0);
    vec2 way = (to.xy / to.w - from.xy / from.w) * screen * 0.5;
    float far = max(length(way), 0.0001);
    vec2 side = vec2(-way.y, way.x) / far;

    // half a pixel more on both sides, for a soft edge
    float reach = lineWidth * pixelRatio * 0.5 + 0.5;
    vec4 clip = mix(from, to, aPos.x);
    clip.xy += side * aPos.y * reach / screen * 2.0 * clip.w;
    gl_Position = clip;
    Along = vec2(aPos.x * far, far);
    Across = aPos.y * reach;
}
