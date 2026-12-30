#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;
layout (location = 2) in vec2 aTexCoords;
layout (location = 3) in vec2 aSize;
layout (location = 4) in float aMaterial;

out vec3 FragPos;
out vec3 Normal;
out vec2 TexCoords;      // from 0 to 1 over a face
out vec2 Size;           // of the face, in cells
flat out float Material; // 0 table, 1 its side, 2 the side of a board, 3 top of a wall, 4 its side, 5 the chosen wall

uniform mat4 projection;
uniform mat4 view;

void main()
{
    FragPos = aPos;
    Normal = aNormal;
    TexCoords = aTexCoords;
    Size = aSize;
    Material = aMaterial;
    gl_Position = projection * view * vec4(aPos, 1.0);
}
