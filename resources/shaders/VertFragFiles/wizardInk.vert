#version 330 core
layout (location = 0) in vec4 aPos; // and how much ink there is

out float Shade;

uniform mat4 projection;
uniform mat4 view;

void main()
{
    Shade = aPos.w;
    gl_Position = projection * view * vec4(aPos.xyz, 1.0);
}
