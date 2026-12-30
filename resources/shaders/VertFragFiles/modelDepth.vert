#version 330 core
layout (location = 0) in vec3 aPos;

uniform mat4 lightView;

void main()
{
    gl_Position = lightView * vec4(aPos, 1.0);
}
