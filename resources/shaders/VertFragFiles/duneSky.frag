#version 330 core
out vec4 FragColor;

in vec3 direction;

uniform vec3 pageColor;
uniform float spread;
uniform float pixelAngle;
uniform float time;

// Colors were picked on a screen, light adds up in numbers of its own
vec3 toLight(vec3 color)
{
    return pow(max(color, 0.0), vec3(2.2));
}

float random(vec2 p)
{
    vec3 q = fract(vec3(p.xyx) * 0.1031);
    q += dot(q, q.yzx + 33.33);
    return fract((q.x + q.y) * q.z);
}

float noise(vec2 p)
{
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(random(i), random(i + vec2(1.0, 0.0)), f.x), mix(random(i + vec2(0.0, 1.0)), random(i + vec2(1.0, 1.0)), f.x), f.y);
}

float clouds(vec2 p)
{
    float sum = 0.0;
    float size = 0.5;
    for(int i = 0; i < 4; i++)
    {
        sum += size * noise(p);
        p = mat2(1.6, 1.2, -1.2, 1.6) * p + 3.1;
        size *= 0.5;
    }
    return sum;
}

// One star at most in every square, always at least as big as a pixel
vec3 stars(vec2 sky, float squares, float amount, float brightness)
{
    vec2 p = sky * squares;
    vec2 square = floor(p);
    float chance = random(square + squares);
    if(chance > amount)
    {
        return vec3(0.0);
    }
    vec2 center = 0.06 + 0.88 * vec2(random(square + 7.7), random(square + 19.3));
    float away = length(fract(p) - center) / squares;
    float kind = random(square + 41.0);
    float size = pixelAngle * (0.7 + 0.9 * kind * kind);
    float twinkle = 0.78 + 0.22 * sin(time * (0.6 + 1.7 * kind) + kind * 40.0);
    vec3 color = mix(vec3(0.72, 0.86, 1.0), vec3(1.0, 0.89, 0.74), random(square + 3.0));
    return color * exp(-away * away / (size * size)) * brightness * (0.25 + 0.75 * kind * kind * kind) * twinkle;
}

void main()
{
    vec3 d = normalize(vec3(direction.xy * spread, direction.z));
    float up = d.y;
    vec2 sky = vec2(atan(d.x, -d.z), asin(clamp(up, -1.0, 1.0)));

    // The color of the page above, and what is left of the day behind the dunes
    vec3 color = mix(vec3(0.075, 0.098, 0.128), pageColor, smoothstep(0.0, 0.30, up));
    color += vec3(0.06, 0.038, 0.018) * exp(-abs(up) * 16.0);

    // A pale band of stars too far away to tell apart
    float across = (sky.y - 0.30 - sky.x * 0.42);
    float band = exp(-across * across * 34.0) * smoothstep(0.02, 0.24, up);
    float dust = clouds(sky * vec2(5.0, 9.0) + 4.0);
    color += vec3(0.050, 0.062, 0.082) * band * smoothstep(0.30, 0.78, dust);

    float clear = smoothstep(0.015, 0.2, up);
    color += stars(sky, 30.0, 0.13, 1.15) * clear;
    color += stars(sky + 3.0, 74.0, 0.13 + 0.25 * band, 0.6) * clear;
    color += stars(sky + 9.0, 150.0, 0.13 + 0.55 * band, 0.36) * clear;

    FragColor = vec4(toLight(color), 1.0);
}
