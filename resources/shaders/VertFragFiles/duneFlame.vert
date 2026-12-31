#version 330 core
layout (location = 0) in vec2 aPos;

out vec2 TexCoords;
out float foot;

uniform mat4 view;
uniform mat4 projection;
uniform vec3 position;
uniform float size;

void main()
{
    // Three units around the flame, always turned to the camera
    TexCoords = vec2(aPos.x * 3.0, aPos.y * 3.0 + 0.5);
    vec3 right = vec3(view[0][0], view[1][0], view[2][0]);
    vec3 corner = position + (right * TexCoords.x + vec3(0.0, 1.0, 0.0) * TexCoords.y) * size;
    gl_Position = projection * view * vec4(corner, 1.0);
    foot = gl_Position.y / gl_Position.w * 0.5 + 0.5;
}
