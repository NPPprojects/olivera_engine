#version 330 core
layout (location = 0) in vec2 aPos;

out vec3 direction;

uniform mat4 unproject;

void main()
{
    vec4 far = unproject * vec4(aPos, 1.0, 1.0);
    direction = far.xyz / far.w;
    gl_Position = vec4(aPos, 0.0, 1.0);
}
