#version 330 core
out vec4 FragColor;

in vec4 grainColor;

void main()
{
    vec2 p = gl_PointCoord * 2.0 - 1.0;
    if(dot(p, p) > 1.0)
    {
        discard;
    }
    if(grainColor.a < 0.004)
    {
        discard;
    }
    float alpha = grainColor.a * (1.0 - smoothstep(0.55, 1.0, dot(p, p)));
    FragColor = vec4(grainColor.rgb * alpha, alpha);
}
