#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aVelocity;
layout (location = 2) in vec3 aHome;
layout (location = 3) in vec3 aNormal;
layout (location = 4) in vec4 aSeed;

out vec4 grainColor;

uniform mat4 view;
uniform mat4 projection;
uniform mat4 frame;
uniform mat4 magusHand;
uniform mat4 smithHand;
uniform vec2 solid;
uniform vec4 magus[3];
uniform vec4 spark[2];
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
    mat4 shape = kind < 0.5 ? frame : aSeed.z < 0.0 ? magusHand : smithHand;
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

    vec3 color = sand * (cool * fromMoon * 1.5 + warm * fromFlame * flameLight * 2.3 / (0.5 + away * away * 0.55));

    // Near the pointer the grains light up, as they do on Journey's own site
    vec2 apart = (screen - pointer) * vec2(aspect, 1.0);
    color += vec3(0.50, 0.83, 1.0) * exp(-dot(apart, apart) * 16.0) * 0.22;

    for(int i = 0; i < 3; i++)
    {
        vec3 there = magus[i].xyz - aPos;
        color += sand * vec3(0.4, 0.7, 1.0) * magus[i].w * 0.35 / (0.2 + dot(there, there) * 2.0);
    }
    for(int i = 0; i < 2; i++)
    {
        vec3 there = spark[i].xyz - aPos;
        color += sand * (i == 0 ? vec3(0.7, 0.85, 1.0) * 2.0 : vec3(1.0, 0.6, 0.25)) * spark[i].w / (0.3 + dot(there, there) * 1.6);
    }

    float height = aPos.y - ground(aPos.xz);
    float flying = smoothstep(0.015, 0.16, height);
    float alpha = mix(mix(0.12, 0.42, flying), 0.95, formed);
    alpha *= 1.0 - smoothstep(6.5, 8.4, abs(aPos.x)) * (1.0 - formed);
    float foot = 1.0 - smoothstep(-1.0, -0.4, screen.y);
    alpha *= 1.0 - foot * fade;
    // At the end of the page there are words where the hands blow away
    alpha *= 1.0 - 0.65 * smoothstep(0.8, 1.0, fade) * smoothstep(0.05, 0.45, screen.y);

    // Once the thing itself has come out of it, sand only shows where it flies off
    float done = kind < 0.5 ? solid.x : kind < 1.5 ? solid.y : 0.0;
    float resting = 1.0 - smoothstep(0.02, 0.09, distance(home, aPos));
    alpha *= 1.0 - done * mix(0.35, 1.0, resting) * step(0.01, all);

    float distance = length(viewPos - aPos);
    float size = (0.0072 + 0.0085 * aSeed.y * aSeed.y) * projection[1][1] * screenHeight * 0.5 / distance;
    float smallest = 1.05 * pixelRatio;
    alpha *= clamp(size / smallest, 0.35, 1.0);
    gl_PointSize = clamp(size, smallest, 7.0 * pixelRatio);

    // What is right in front of the camera is out of focus and nearly gone
    alpha *= smoothstep(0.8, 2.6, distance);
    grainColor = vec4(pow(max(color, 0.0), vec3(2.2)), alpha);
}
