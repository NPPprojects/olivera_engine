#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;

uniform mat4 projection;
uniform mat4 view;
uniform vec2 lineSize;

void main()
{
    mat4 camera = projection * view;
    vec4 clip = camera * vec4(aPos, 1.0);
    vec4 further = camera * vec4(aPos + aNormal * 0.01, 1.0);
    vec2 direction = (further.xy / further.w - clip.xy / clip.w) / lineSize;

    // thinner far away, but never less than a thin line
    float width = mix(1.0, 0.72, smoothstep(14.0, 30.0, clip.w));
    clip.xy += direction / max(length(direction), 0.0001) * lineSize * width * clip.w;
    gl_Position = clip;
}
