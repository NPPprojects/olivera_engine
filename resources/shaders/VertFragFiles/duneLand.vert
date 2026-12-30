#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;
layout (location = 2) in float aMoonlight;

out vec3 FragPos;
out vec3 Normal;
out float Moonlight;

uniform mat4 view;
uniform mat4 projection;

void main()
{
    FragPos = aPos;
    Normal = aNormal;
    Moonlight = aMoonlight;
    gl_Position = projection * view * vec4(aPos, 1.0);
}
