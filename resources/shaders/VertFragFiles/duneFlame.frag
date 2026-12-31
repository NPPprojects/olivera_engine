#version 330 core
out vec4 FragColor;

in vec2 TexCoords;
in float foot;

uniform float lean;
uniform float light;
uniform float time;
uniform float fade;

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

float turbulence(vec2 p)
{
    return noise(p) * 0.55 + noise(p * 2.1 + 5.0) * 0.29 + noise(p * 4.3 + 11.0) * 0.16;
}

void main()
{
    vec2 p = TexCoords;
    float tall = 1.02;
    float y = p.y / tall;

    // The air rises, and pulls the flame along further up
    float rise = time * 1.55;
    float up = clamp(y, 0.0, 1.4);
    float x = p.x - lean * up * up * 0.75;
    x += (turbulence(vec2(p.x * 1.6 + 3.0, p.y * 1.9 - rise)) - 0.5) * 0.34 * up * (0.35 + up);
    x += sin(p.y * 5.0 - time * 5.2) * 0.022 * up;

    // A drop, wide at a third of its height
    float body = pow(max(up, 0.0001), 0.52) * pow(max(1.0 - up, 0.0), 0.92) * 0.40;
    float tongues = turbulence(vec2(x * 5.2, p.y * 3.1 - rise * 1.55));
    float edge = body * (0.72 + 0.62 * tongues) - abs(x);
    edge -= smoothstep(0.55, 1.0, up) * (0.55 - tongues) * 0.16;
    float inside = smoothstep(0.0, 0.05, edge) * smoothstep(-0.015, 0.05, y) * (1.0 - smoothstep(0.9, 0.98, up));
    float heat = clamp(edge / 0.145, 0.0, 1.0) * (1.0 - 0.55 * up) + (tongues - 0.5) * 0.24 * inside;

    vec3 color = mix(vec3(0.78, 0.17, 0.02), vec3(1.0, 0.50, 0.10), smoothstep(0.0, 0.28, heat));
    color = mix(color, vec3(1.0, 0.80, 0.38), smoothstep(0.22, 0.52, heat));
    color = mix(color, vec3(1.0, 0.96, 0.82), smoothstep(0.50, 0.82, heat));

    // Blue and thin where it starts
    float root = 1.0 - smoothstep(0.02, 0.17, y);
    color = mix(color, vec3(0.16, 0.36, 0.85), root * 0.62 * (1.0 - smoothstep(0.1, 0.7, heat)));
    float cover = inside * mix(0.95, 0.5, root);

    // Light in the air around it, gone before the edge of the square
    vec2 middle = vec2(x * 0.92, p.y - 0.42);
    float away = length(middle);
    float glow = exp(-away * 3.1) * 0.34 + exp(-away * 1.25) * 0.085;
    glow *= light * (1.0 - smoothstep(1.7, 2.6, length(vec2(p.x, p.y - 0.42))));
    glow *= mix(1.0, smoothstep(0.0, 0.2, foot), fade);

    // Much brighter than white in the middle, the rest is up to the film
    float power = mix(1.0, 2.7, smoothstep(0.15, 0.95, heat));
    FragColor = vec4(toLight(color) * cover * light * power + vec3(1.0, 0.36, 0.08) * glow * glow * 2.6 + vec3(1.0, 0.42, 0.12) * glow * 0.10, cover * 0.9);
}
