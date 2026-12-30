#version 330 core
out vec4 FragColor;

in float Tone;

uniform vec3 paper;
uniform vec3 ink;

void main()
{
    FragColor = vec4(mix(paper, ink, Tone), 1.0);
}
