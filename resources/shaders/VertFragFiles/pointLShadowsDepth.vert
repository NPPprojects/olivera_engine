#version 330 core
layout (location = 0) in vec3 aPos;

uniform mat4 model;

#ifdef GL_ES
// without a geometry shader, each face is drawn by itself
uniform mat4 shadowMatrix;

out vec4 FragPos;
#endif

void main()
{
#ifdef GL_ES
    FragPos = model * vec4(aPos, 1.0);
    gl_Position = shadowMatrix * FragPos;
#else
    gl_Position = model * vec4(aPos, 1.0);
#endif
}