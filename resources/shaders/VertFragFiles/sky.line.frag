#version 330 core
out vec4 FragColor;

in vec2 Inside;
flat in vec2 Shape;

uniform float pixelRatio;
uniform vec3 paper;

void main()
{
    float distance = length(vec2(Inside.x - clamp(Inside.x, 0.0, Shape.x), Inside.y)) - Shape.y;
    FragColor = vec4(paper, clamp(0.5 - distance * pixelRatio, 0.0, 1.0));
}
