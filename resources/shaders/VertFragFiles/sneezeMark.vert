#version 330 core
layout (location = 0) in vec3 aPos; // x and y on the page, and how much ink

out float Tone;

uniform mat4 projection;

void main()
{
    Tone = aPos.z;
    gl_Position = projection * vec4(aPos.xy, 0.0, 1.0);
}
