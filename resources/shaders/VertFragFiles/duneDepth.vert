#version 330 core
layout (location = 0) in vec3 aPos;

uniform mat4 model;
uniform mat4 lightView;
uniform bool isRound;
uniform vec3 flamePos;

void main()
{
    vec4 place = model * vec4(aPos, 1.0);
    if(isRound)
    {
        // Everything above the flame, on one circle. The same as in duneSolid.frag
        vec3 there = place.xyz - flamePos;
        float away = length(there);
        there /= max(away, 0.0001);
        gl_Position = vec4(there.xz / max(1.0 + there.y, 0.05) * 0.78, away / 12.0 * 2.0 - 1.0, 1.0);
    }
    else
    {
        gl_Position = lightView * place;
    }
}
