#version 330 core
out vec4 FragColor;

in vec2 TexCoords;

uniform sampler2D source;
uniform vec2 pixel;
uniform int stage;

void main()
{
    vec3 color = vec3(0.0);
    if(stage == 2)
    {
        // Up again: a soft tent, a share of every size
        for(int y = -1; y <= 1; y++)
        {
            for(int x = -1; x <= 1; x++)
            {
                float weight = (2.0 - abs(float(x))) * (2.0 - abs(float(y))) / 16.0;
                color += texture(source, TexCoords + vec2(x, y) * pixel).rgb * weight;
            }
        }
        FragColor = vec4(color * 0.82, 1.0);
        return;
    }

    for(int i = 0; i < 4; i++)
    {
        vec3 part = texture(source, TexCoords + (vec2(i & 1, i >> 1) * 2.0 - 1.0) * pixel).rgb;
        if(stage == 0)
        {
            // Only what is really bright, and no single pixel may outshine all the others
            float bright = max(part.r, max(part.g, part.b));
            part *= max(bright - 0.55, 0.0) / max(bright, 0.001);
            part /= 1.0 + bright * 0.12;
        }
        color += part * 0.25;
    }
    FragColor = vec4(min(color, 40.0), 1.0);
}
