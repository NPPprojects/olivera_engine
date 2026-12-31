#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;
layout (location = 4) in float aSeen;

out float seen;

uniform mat4 lightView;
uniform vec3 direction;
uniform float share;
uniform float bias;
uniform sampler2D depthMap;

void main()
{
    float facing = dot(aNormal, direction);
    vec3 place = (lightView * vec4(aPos, 1.0)).xyz * 0.5 + 0.5;
    seen = aSeen;
    if(facing > 0.0)
    {
        float open = 0.0;
        for(int i = 0; i < 4; i++)
        {
            vec2 apart = (vec2(i & 1, i >> 1) - 0.5) * 0.0016;
            open += step(place.z - bias, texture(depthMap, place.xy + apart).r) * 0.25;
        }
        seen += open * facing * share;
    }
    gl_Position = vec4(0.0, 0.0, 0.0, 1.0);
}
