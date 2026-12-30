#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec2 aTexCoords;

out vec3 FragPos;
flat out vec2 Surface;      // what it is: 0 hill, 1 field, 2 plain, 3 window. And from how much light a window shows

uniform mat4 projection;
uniform mat4 view;

void main()
{
    FragPos = aPos;
    Surface = aTexCoords;
    gl_Position = projection * view * vec4(aPos, 1.0);
}
