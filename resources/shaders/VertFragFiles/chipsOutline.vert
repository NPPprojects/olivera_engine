#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;
layout (location = 2) in vec3 aPlace;
layout (location = 3) in vec4 aTurn;

uniform mat4 projection;
uniform mat4 view;
uniform vec2 lineSize;

vec3 turn(vec3 v)
{
    return v + 2.0 * cross(aTurn.xyz, cross(aTurn.xyz, v) + aTurn.w * v);
}

void main()
{
    // away from the middle of the chip, so that the hull stays closed at its sharp edges
    vec3 out_ = vec3(aPos.x, sign(aPos.y) * 0.35 * length(aPos.xz), aPos.z);
    vec4 clip = projection * view * vec4(aPlace + turn(aPos), 1.0);
    vec4 further = projection * view * vec4(aPlace + turn(aPos + out_ * 0.01), 1.0);
    vec2 direction = (further.xy / further.w - clip.xy / clip.w) / lineSize;
    clip.xy += direction / max(length(direction), 0.0001) * lineSize * clip.w;
    clip.z += 0.0004 * clip.w;
    gl_Position = clip;
}
