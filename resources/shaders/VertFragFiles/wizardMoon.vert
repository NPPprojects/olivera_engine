#version 330 core
layout (location = 0) in vec3 aPos;

uniform mat4 moonMatrix;

void main()
{
    gl_Position = moonMatrix * vec4(aPos, 1.0);
}
