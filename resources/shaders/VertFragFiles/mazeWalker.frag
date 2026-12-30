#version 330 core
out vec4 FragColor;

in vec3 Normal;
flat in float Ink;

uniform vec3 paper;
uniform vec3 ink;
uniform float lineWidth;

void main()
{
    // the line around a figure of ink is paper, and the other way around
    bool isInk = (Ink > 0.5) != (lineWidth > 0.0);
    FragColor = vec4(isInk ? ink : paper, 1.0);
}
