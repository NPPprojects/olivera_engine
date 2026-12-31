#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;
layout (location = 2) in vec2 aTexCoords;
layout (location = 3) in float aMaterial;
layout (location = 4) in float aSeen;

out vec3 FragPos;
out vec3 Normal;
out vec2 TexCoords;
out vec3 place;
out vec3 facing;
out float seen;
flat out int material;

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;

void main()
{
    vec4 world = model * vec4(aPos, 1.0);
    FragPos = world.xyz;
    Normal = mat3(model) * aNormal;
    TexCoords = aTexCoords;
    place = aPos;
    facing = aNormal;
    seen = aSeen;
    material = int(floor(aMaterial + 0.5));
    gl_Position = projection * view * world;
}
