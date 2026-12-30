#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aVelocity;
layout (location = 2) in vec3 aHome;
layout (location = 3) in vec3 aNormal;
layout (location = 4) in vec4 aSeed;

out vec4 grainColor;

uniform mat4 view;
uniform mat4 projection;
uniform mat4 shape;
uniform vec3 viewPos;
uniform vec3 flamePos;
uniform float flameLight;
uniform vec2 gather;
uniform vec2 pointer;
uniform float aspect;
uniform float screenHeight;
uniform float pixelRatio;
uniform float fade;
uniform float mapSize;
uniform sampler2D heightMap;

float ground(vec2 p)
{
    vec2 size = vec2(textureSize(heightMap, 0) - 1);
    return texelFetch(heightMap, ivec2(clamp(p / mapSize * 0.5 + 0.5, 0.0, 0.9999) * size + 0.5), 0).r;
}

void main()
{
    gl_Position = projection * view * vec4(aPos, 1.0);
    vec2 screen = gl_Position.xy / gl_Position.w;

    // Close to where it belongs, a grain is part of a surface that turns away from the light or towards it
    float kind = aSeed.w;
    vec3 home = (shape * vec4(aHome, 1.0)).xyz;
    float all = kind < 0.5 ? gather.x : kind < 1.5 ? gather.y : 0.0;
    float formed = (1.0 - smoothstep(0.05, 0.6, distance(home, aPos))) * step(0.01, all);
    vec3 normal = normalize(mat3(shape) * aNormal);

    vec3 toFlame = flamePos - aPos;
    float away = length(toFlame);
    float fromFlame = mix(0.5, max(dot(normal, toFlame / away) * 0.8 + 0.2, 0.0), formed);
    float fromMoon = mix(0.34, pow(max(dot(normal, normalize(vec3(-0.45, 0.72, 0.52))), 0.0), 1.3) + 0.05, formed);

    vec3 sand = mix(vec3(0.96, 0.90, 0.80), vec3(0.80, 0.66, 0.48), aSeed.x * 0.7);
    vec3 cool = vec3(0.62, 0.78, 0.96);
    vec3 warm = mix(vec3(1.0, 0.42, 0.10), vec3(1.0, 0.70, 0.34), exp(-away * 0.7));

    // The hand on the left is the app and the one on the right the firmware: pale blue and ember
    cool = mix(cool, vec3(0.45, 0.80, 1.0), max(-aSeed.z, 0.0) * 0.8);
    cool = mix(cool, vec3(1.0, 0.72, 0.42), max(aSeed.z, 0.0) * 0.75);
    vec3 color = sand * (cool * fromMoon * 1.5 + warm * fromFlame * flameLight * 2.3 / (0.5 + away * away * 0.55));

    // Near the pointer the grains light up, as they do on Journey's own site
    vec2 apart = (screen - pointer) * vec2(aspect, 1.0);
    color += vec3(0.50, 0.83, 1.0) * exp(-dot(apart, apart) * 16.0) * 0.22;

    float height = aPos.y - ground(aPos.xz);
    float flying = smoothstep(0.015, 0.16, height);
    float alpha = mix(mix(0.12, 0.42, flying), 0.95, formed);
    alpha *= 1.0 - smoothstep(6.5, 8.4, abs(aPos.x)) * (1.0 - formed);
    float foot = 1.0 - smoothstep(-1.0, -0.4, screen.y);
    alpha *= 1.0 - foot * fade;

    float distance = length(viewPos - aPos);
    float size = (0.0072 + 0.0085 * aSeed.y * aSeed.y) * projection[1][1] * screenHeight * 0.5 / distance;
    float smallest = 1.05 * pixelRatio;
    alpha *= clamp(size / smallest, 0.35, 1.0);
    gl_PointSize = clamp(size, smallest, 7.0 * pixelRatio);

    // What is right in front of the camera is out of focus and nearly gone
    alpha *= smoothstep(0.8, 2.6, distance);
    grainColor = vec4(color, alpha);
}
