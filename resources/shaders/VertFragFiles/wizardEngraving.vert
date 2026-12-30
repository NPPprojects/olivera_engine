#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;
layout (location = 2) in vec2 aTexCoords;
layout (location = 3) in vec3 aTangent;   // material, how light it is, how much it is in the shade
layout (location = 4) in vec3 aBitangent; // for what is drawn on it

out vec3 FragPos;
out vec3 Normal;
out vec2 TexCoords;
out vec2 Pattern;
out float Shade;
flat out vec2 Material;

uniform mat4 projection;
uniform mat4 view;

void main()
{
    FragPos = aPos;
    Normal = aNormal;
    TexCoords = aTexCoords;
    Pattern = aBitangent.xy;
    Shade = aTangent.z;
    Material = aTangent.xy;
    gl_Position = projection * view * vec4(aPos, 1.0);
}
