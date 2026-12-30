#version 330 core
out vec4 FragColor;

in vec3 TexCoords;  // a place on the sign, and which one it is: 0 paper, 1 ink, 2 digit, 3 tick, 4 label

uniform sampler2D digits;
uniform vec3 paper;
uniform vec3 ink;

float line(vec2 p, vec2 a, vec2 b)
{
    vec2 along = b - a;
    return length(p - a - along * clamp(dot(p - a, along) / dot(along, along), 0.0, 1.0));
}

void main()
{
    vec2 p = TexCoords.xy;
    float sign_ = floor(TexCoords.z + 0.5);
    float digit = texture(digits, p).r;
    float tick = min(line(p, vec2(-3.4, 0.2), vec2(-1.1, -2.0)), line(p, vec2(-1.1, -2.0), vec2(3.4, 2.4)));
    float tickRate = max(length(vec2(dFdx(p.x), dFdy(p.x))), 0.0001);
    float round_ = length(p), roundRate = max(length(vec2(dFdx(round_), dFdy(round_))), 0.0001);

    if(sign_ < 0.5)
        FragColor = vec4(paper, 1.0);
    else if(sign_ < 1.5)
        FragColor = vec4(ink, 1.0);
    else if(sign_ < 2.5)
        FragColor = vec4(ink, digit);
    else if(sign_ < 3.5)
        FragColor = vec4(mix(paper, ink, clamp(0.5 - (tick - 0.8) / tickRate, 0.0, 1.0)), clamp(0.5 - (tick - 2.4) / tickRate, 0.0, 1.0));
    else
        FragColor = vec4(mix(ink, paper, clamp(0.5 - (round_ - 0.965) / roundRate, 0.0, 1.0)), clamp(0.5 - (round_ - 1.0) / roundRate, 0.0, 1.0));
}
