#version 330 core
out vec3 FragPos;
out vec3 Normal;

uniform mat4 projection;
uniform mat4 view;
uniform float groundHeight;

// A square under the model, much bigger than it
void main()
{
    FragPos = vec3(vec2(gl_VertexID & 1, gl_VertexID >> 1) * 16.0 - 8.0, groundHeight);
    Normal = vec3(0.0, 0.0, 1.0);
    gl_Position = projection * view * vec4(FragPos, 1.0);
}
