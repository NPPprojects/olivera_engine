#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;
layout (location = 2) in vec3 aTexCoords;

out vec3 FragPos;
out vec3 Normal;
out vec3 TexCoords;  // the angle around the table, how far across the rail, and the part: 0 cloth, 1 rail, 2 floor

uniform mat4 projection;
uniform mat4 view;
uniform bool isRoom;

void main()
{
    FragPos = aPos;
    Normal = aNormal;
    TexCoords = aTexCoords;
    gl_Position = isRoom ? vec4(aPos.xy, 0.0, 1.0) : projection * view * vec4(aPos, 1.0);
}
