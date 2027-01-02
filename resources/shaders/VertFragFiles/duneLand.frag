#version 330 core
out vec4 FragColor;

in vec3 FragPos;
in vec3 Normal;
in float Moonlight;

uniform vec3 viewPos;
uniform vec3 moon;
uniform vec3 flamePos;
uniform float flameLight;
uniform vec4 spark[6];
uniform mat4 moonView;
uniform sampler2D moonShadow;
uniform vec3 pageColor;
uniform float fade;
uniform float height;
uniform vec4 foot; // Where an arm goes into the sand: x, z, how thick it is there, and how much of it has come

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

// Ripples: long towards the wind, short behind it, and never quite straight
float ripple(vec2 p)
{
    float line = p.x * 1.0 + p.y * 0.22 + noise(p * 0.8) * 0.85 + noise(p * 2.7 + 9.0) * 0.16;
    float along = fract(line * 5.2);
    return along < 0.7 ? smoothstep(0.0, 0.7, along) : 1.0 - smoothstep(0.7, 1.0, along);
}

// What the hands and the Frame leave of the moonlight, softer than it would be up close
float moonlight(vec3 place)
{
    vec4 seen = moonView * vec4(place, 1.0);
    vec3 at = seen.xyz * 0.5 + 0.5;
    if(any(lessThan(at.xy, vec2(0.0))) || any(greaterThan(at.xy, vec2(1.0))))
    {
        return 1.0;
    }
    float turn = random(gl_FragCoord.xy) * 6.283;
    float sum = 0.0;
    for(int i = 0; i < 9; i++)
    {
        float angle = turn + float(i) * 2.4;
        vec2 apart = vec2(cos(angle), sin(angle)) * sqrt((float(i) + 0.5) / 9.0) * 0.009;
        sum += step(at.z - 0.004, texture(moonShadow, at.xy + apart).r);
    }
    return sum / 9.0;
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
    float shade = moonlight(FragPos);
    float lit = max(dot(normal, moon), 0.0) * Moonlight * shade;
    float rim = pow(1.0 - clamp(dot(normal, toView), 0.0, 1.0), 3.0) * Moonlight * shade;
    vec3 color = sand * (vec3(0.30, 0.43, 0.60) * lit * 0.62 + vec3(0.38, 0.56, 0.80) * rim * 0.16 + vec3(0.021, 0.028, 0.044) * (0.6 + 0.4 * normal.y));

    // The flame: bright and short, it only reaches the sand around it
    vec3 toFlame = flamePos - FragPos;
    float distance = length(toFlame);
    float facing = max(dot(normal, toFlame / distance), 0.0);
    float strength = flameLight * 1.15 / (0.55 + distance * distance * 0.42);

    // An arm in the sand stands in the flame's light: how far beside the arm does it come past? And close to it little light gets down at all
    vec2 toFoot = foot.xy - p;
    float beyond = length(toFoot) / foot.z;
    float along = clamp(dot(toFoot, toFlame.xz) / dot(toFlame.xz, toFlame.xz), 0.0, 1.0);
    float beside = length(toFoot - toFlame.xz * along) / foot.z;
    strength *= 1.0 - 0.9 * foot.w * smoothstep(0.0, 0.12, along) * (1.0 - smoothstep(0.9 - min(beyond * 0.1, 0.5), 1.1 + beyond * 0.14, beside));
    float open = 1.0 - 0.72 * foot.w * (1.0 - smoothstep(0.8, 2.0, beyond));
    color *= open;
    strength *= open;
    vec3 warm = mix(vec3(1.0, 0.36, 0.08), vec3(1.0, 0.66, 0.30), exp(-distance * 0.8));
    color += sand * warm * strength * (facing * 0.9 + 0.1);

    // Lightning at the bare wires, and the sparks that fell. Near the flame its own light stays the stronger one
    for(int i = 0; i < 6; i++)
    {
        vec3 there = spark[i].xyz - FragPos;
        float far = dot(there, there);
        color += sand * vec3(0.16, 0.50, 1.35) * 0.75 / (1.0 + strength * 2.5) * spark[i].w * max(dot(normal, there) / sqrt(far) * 0.9 + 0.1, 0.0) / (0.22 + far * 1.5);
    }

    // Single grains catch the light
    float glint = step(0.9965, random(floor(p * 120.0) + 5.0)) * (1.0 - smoothstep(0.004, 0.02, pixel));
    color += glint * (warm * strength * 0.9 + vec3(0.25, 0.34, 0.44) * lit * 0.5);

    // Air
    vec3 air = vec3(0.074, 0.090, 0.116);
    color = mix(color, air, 1.0 - exp(-max(away - max(viewPos.z + 0.4, 9.0), 0.0) * 0.026));

    color = color / (1.0 + color * 0.35);
    float low = 1.0 - smoothstep(0.0, 0.34, gl_FragCoord.y / height);
    color = mix(color, pageColor, low * low * (3.0 - 2.0 * low) * fade);
    FragColor = vec4(toLight(color), 1.0);
}
