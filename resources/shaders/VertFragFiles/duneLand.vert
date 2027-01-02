#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;
layout (location = 2) in float aMoonlight;

out vec3 FragPos;
out vec3 Normal;
out float Moonlight;

uniform mat4 view;
uniform mat4 projection;
uniform vec4 foot; // Where an arm goes into the sand: x, z, how thick it is there, and how much of it has come

// The sand it pushed up around itself, never quite even
float heap(vec2 p)
{
    vec2 apart = (p - foot.xy) / foot.z;
    float uneven = 0.74 + 0.26 * sin(apart.x * 2.6 + 0.9) * cos(apart.y * 2.1 - apart.x * 1.2);
    return foot.w * foot.z * 0.48 * uneven * exp(-dot(apart, apart) * 0.5);
}

void main()
{
    vec2 p = aPos.xz;
    float reach = foot.z * 0.1;
    vec2 slope = vec2(heap(p + vec2(reach, 0.0)) - heap(p - vec2(reach, 0.0)), heap(p + vec2(0.0, reach)) - heap(p - vec2(0.0, reach))) / (2.0 * reach);
    FragPos = aPos + vec3(0.0, heap(p), 0.0);
    Normal = normalize(aNormal - vec3(slope.x, 0.0, slope.y) * aNormal.y);
    Moonlight = aMoonlight;
    gl_Position = projection * view * vec4(FragPos, 1.0);
}
