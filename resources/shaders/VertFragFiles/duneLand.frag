#version 330 core
out vec4 FragColor;

in vec3 FragPos;
in vec3 Normal;
in float Moonlight;

uniform vec3 viewPos;
uniform vec3 moon;
uniform vec3 flamePos;
uniform float flameLight;
uniform vec3 pageColor;
uniform float fade;
uniform float screenHeight;
uniform float time;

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

// Ripples: long towards the wind, short behind it, and never quite straight
float ripple(vec2 p)
{
    float line = p.x * 1.0 + p.y * 0.22 + noise(p * 0.8) * 0.85 + noise(p * 2.7 + 9.0) * 0.16;
    float along = fract(line * 5.2);
    return along < 0.7 ? smoothstep(0.0, 0.7, along) : 1.0 - smoothstep(0.7, 1.0, along);
}

void main()
{
    vec3 normal = normalize(Normal);
    vec2 p = FragPos.xz;
    float away = length(viewPos - FragPos);

    // Ripples, until they are smaller than a pixel
    float pixel = max(length(dFdx(p)), length(dFdy(p)));
    float seen = 1.0 - smoothstep(0.02, 0.075, pixel);
    if(seen > 0.0)
    {
        float reach = 0.014 + pixel * 0.5;
        float here = ripple(p);
        vec2 slope = vec2(ripple(p + vec2(reach, 0.0)) - here, ripple(p + vec2(0.0, reach)) - here) / reach;
        float amount = seen * (0.5 + 0.7 * noise(p * 0.45 + 30.0)) * smoothstep(0.55, 0.95, normal.y);
        normal = normalize(normal - vec3(slope.x, 0.0, slope.y) * 0.013 * amount);
    }

    vec3 toView = normalize(viewPos - FragPos);
    float speck = random(floor(p * 190.0));
    vec3 sand = vec3(0.90, 0.80, 0.66) * (0.86 + 0.14 * noise(p * 1.4)) * mix(1.0, 0.72 + 0.56 * speck, 1.0 - smoothstep(0.004, 0.016, pixel));

    // Moon from behind on the left, so that crests get a rim and the near sides stay dark
    float lit = max(dot(normal, moon), 0.0) * Moonlight;
    float rim = pow(1.0 - max(dot(normal, toView), 0.0), 3.0) * Moonlight;
    vec3 color = sand * (vec3(0.30, 0.43, 0.60) * lit * 0.62 + vec3(0.38, 0.56, 0.80) * rim * 0.16 + vec3(0.021, 0.028, 0.044) * (0.6 + 0.4 * normal.y));

    // The flame: bright and short, it only reaches the sand around it
    vec3 toFlame = flamePos - FragPos;
    float distance = length(toFlame);
    float facing = max(dot(normal, toFlame / distance), 0.0);
    float strength = flameLight * 1.15 / (0.55 + distance * distance * 0.42);
    vec3 warm = mix(vec3(1.0, 0.36, 0.08), vec3(1.0, 0.66, 0.30), exp(-distance * 0.8));
    color += sand * warm * strength * (facing * 0.9 + 0.1);

    // Single grains catch the light
    float glint = step(0.9965, random(floor(p * 120.0) + 5.0)) * (1.0 - smoothstep(0.004, 0.02, pixel));
    color += glint * (warm * strength * 0.9 + vec3(0.25, 0.34, 0.44) * lit * 0.5);

    // Air
    vec3 air = vec3(0.074, 0.090, 0.116);
    color = mix(color, air, 1.0 - exp(-max(away - 9.0, 0.0) * 0.026));

    color = color / (1.0 + color * 0.35);
    float foot = 1.0 - smoothstep(0.0, 0.34, gl_FragCoord.y / screenHeight);
    color = mix(color, pageColor, foot * foot * (3.0 - 2.0 * foot) * fade);
    float grain = random(gl_FragCoord.xy + floor(time * 9.0) * 17.0) - 0.5;
    FragColor = vec4(color + grain * 0.022, 1.0);
}
