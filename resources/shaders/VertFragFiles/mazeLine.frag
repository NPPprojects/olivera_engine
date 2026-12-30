#version 330 core
out vec4 FragColor;

in vec2 Along;
in float Across;

uniform vec3 ink;
uniform float lineWidth;
uniform float pixelRatio;
uniform bool isDotted;

void main()
{
    float amount = clamp(lineWidth * pixelRatio * 0.5 + 0.5 - abs(Across), 0.0, 1.0);

    // one pixel of the page with ink, two without
    if(isDotted && mod(Along.x / pixelRatio, 3.0) > 1.0)
        discard;
    FragColor = vec4(ink, amount);
}
