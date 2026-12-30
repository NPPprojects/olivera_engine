#version 330 core
layout (location = 0) in vec2 aPos;
layout (location = 1) in vec3 aTexCoords;

out vec3 TexCoords;

uniform vec2 halfWindow;

void main()
{
    TexCoords = aTexCoords;
    gl_Position = vec4(aPos / halfWindow, 0.0, 1.0);
}
