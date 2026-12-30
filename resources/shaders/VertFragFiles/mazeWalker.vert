#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;
layout (location = 2) in vec4 aPlace; // where somebody stands, and how big
layout (location = 3) in float aInk;  // 1 is a figure of ink, 0 one of paper

out vec3 Normal;
flat out float Ink;

uniform mat4 projection;
uniform mat4 view;
uniform vec2 screen;
uniform float lineWidth;
uniform float pixelRatio;

void main()
{
    vec3 position = aPlace.xyz + aPos * aPlace.w;
    vec4 clip = projection * view * vec4(position, 1.0);

    // the line around it has the same width whatever its size
    vec4 further = projection * view * vec4(position + aNormal * 0.01, 1.0);
    vec2 direction = (further.xy / further.w - clip.xy / clip.w) * screen;
    clip.xy += direction / max(length(direction), 0.0001) * lineWidth * pixelRatio * 2.0 / screen * clip.w;

    // the paper around a figure of ink stays behind all of it, so that its head and its body are one
    if(aInk > 0.5 && lineWidth > 0.0)
    {
        vec3 away = -vec3(view[0][2], view[1][2], view[2][2]);
        vec4 behind = projection * view * vec4(position + away * aPlace.w * 0.55, 1.0);
        clip.z = behind.z / behind.w * clip.w;
    }

    Normal = aNormal;
    Ink = aInk;
    gl_Position = clip;
}
