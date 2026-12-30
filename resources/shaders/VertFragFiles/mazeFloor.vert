#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 2) in vec2 aTexCoords;
layout (location = 3) in vec2 aSize;

out vec2 Cell; // from the top left of the maze
out vec2 TexCoords;
out vec2 Size;

uniform mat4 projection;
uniform mat4 view;
uniform int size;

void main()
{
    Cell = aPos.xz + float(size) * 0.5;
    TexCoords = aTexCoords;
    Size = aSize;
    gl_Position = projection * view * vec4(aPos, 1.0);
}
