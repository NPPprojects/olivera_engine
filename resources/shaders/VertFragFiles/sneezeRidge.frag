#version 330 core
out vec4 FragColor;

in vec2 Slope;
in float Loud;
in float Fall;
in float Marked;

uniform bool isLine;
uniform float pixelRatio;
uniform float reveal;
uniform vec3 paper;
uniform vec3 ink;

// How much of a pixel a line covers, for a line of that half width at that distance
float cover(float distance, float halfWidth)
{
    return clamp(min(halfWidth, distance + 0.5) - max(-halfWidth, distance - 0.5), 0.0, 1.0);
}

void main()
{
    if(isLine)
    {
        FragColor = vec4(ink, 1.0);
        return;
    }

    // light comes from the left, so a slope that falls to the right is in the shade
    float shade = clamp(0.30 + Fall * 0.45, 0.12, 0.75) * smoothstep(0.18, 0.80, Loud) * mix(1.0, 0.5, reveal * (1.0 - Marked));
    shade = mix(shade, 1.0, Marked);

    // cut along the ridge, every line a bit lower than the last
    float away = abs(fract(Slope.y / 3.3) - 0.5) * 3.3;
    float tone = cover((1.65 - away) * pixelRatio, shade * 1.65 * pixelRatio);
    tone = max(tone, smoothstep(0.9, 1.0, shade));
    FragColor = vec4(mix(paper, ink, tone), 1.0);
}
