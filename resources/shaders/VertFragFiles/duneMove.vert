#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aVelocity;
layout (location = 2) in vec3 aHome;
layout (location = 3) in vec3 aNormal;
layout (location = 4) in vec4 aSeed;

out vec3 movedPos;
out vec3 movedVelocity;

uniform mat4 frame;
uniform mat4 magusHand;
uniform mat4 smithHand;
uniform mat4 frameBefore;
uniform mat4 magusBefore;
uniform mat4 smithBefore;
uniform float size;
uniform mat4 viewProjection;
uniform vec3 cameraRight;
uniform vec3 cameraUp;
uniform float aspect;
uniform vec3 wind;
uniform vec2 pointer;
uniform vec2 push;
uniform float burst;
uniform vec2 gather;
uniform float time;
uniform float deltaTime;
uniform float mapSize;
uniform bool isSettling;
uniform sampler2D heightMap;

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

float ground(vec2 p)
{
    vec2 size = vec2(textureSize(heightMap, 0) - 1);
    vec2 place = clamp(p / mapSize * 0.5 + 0.5, 0.0, 0.9999) * size;
    ivec2 i = ivec2(place);
    vec2 f = fract(place);
    float back = mix(texelFetch(heightMap, i, 0).r, texelFetch(heightMap, i + ivec2(1, 0), 0).r, f.x);
    float front = mix(texelFetch(heightMap, i + ivec2(0, 1), 0).r, texelFetch(heightMap, i + ivec2(1, 1), 0).r, f.x);
    return mix(back, front, f.y);
}

// Air that turns around itself
vec3 swirl(vec3 p)
{
    vec3 q = p * 1.3 + vec3(-time * 0.5, time * 0.13, time * 0.2);
    vec3 a = vec3(sin(q.y * 1.7 + q.z), sin(q.z * 1.5 + q.x * 1.2), sin(q.x * 1.6 - q.y));
    q = q * 2.3 + 4.0;
    return a + 0.5 * vec3(sin(q.z * 1.3 - q.y), sin(q.x * 1.4 + q.z), sin(q.y * 1.5 + q.x));
}

void main()
{
    vec3 p = aPos;
    vec3 v = aVelocity;
    float kind = aSeed.w;

    // How much this grain belongs to the shape now. The side the wind comes from goes first
    float all = kind < 0.5 ? gather.x : kind < 1.5 ? gather.y : 0.0;
    float turn = clamp(aHome.x * (kind < 0.5 ? 0.07 : 0.02) + 0.5, 0.0, 1.0) * 0.38 + aSeed.x * 0.27;
    float held = smoothstep(turn, turn + 0.35, all);

    vec3 turns = swirl(p);
    mat4 whole = kind < 0.5 ? frame : aSeed.z < 0.0 ? magusHand : smithHand;
    vec3 home = (whole * vec4(aHome, 1.0)).xyz;
    mat4 before = kind < 0.5 ? frameBefore : aSeed.z < 0.0 ? magusBefore : smithBefore;
    p += (home - (before * vec4(aHome, 1.0)).xyz) * held;

    float floorHeight = ground(p.xz) + 0.006;
    float above = p.y - floorHeight;
    float gust = smoothstep(0.38, 0.85, noise(p.xz * vec2(0.55, 1.1) - vec2(time * 0.9, 0.0)));
    vec3 air = wind * (0.55 + 1.1 * gust) * (0.4 + 0.6 * smoothstep(0.0, 1.0, above)) + turns * vec3(0.32, 0.22, 0.32);

    // A hand that moves past takes along what is near it on the screen
    vec4 place = viewProjection * vec4(p, 1.0);
    vec2 apart = (place.xy / max(place.w, 0.01) - pointer) * vec2(aspect, 1.0);
    float near = exp(-dot(apart, apart) * 11.0);
    vec3 shove = (cameraRight * push.x * aspect + cameraUp * push.y) * near * 9.0;
    shove += (cameraRight * apart.x + cameraUp * (apart.y + 0.12)) * burst * exp(-dot(apart, apart) * 5.0) * 230.0;

    // Some grains are loose and others hold on, so that a shape frays instead of bending
    float light = 0.15 + 2.3 * aSeed.y * aSeed.y * aSeed.y + 0.5 * aSeed.x;
    shove = (shove + turns * length(shove) * 0.35) * light;

    if(above <= 0.012 && held < 0.02)
    {
        // Lying still, until the wind picks it up for a hop
        p.y = floorHeight;
        v = vec3(wind.x * 0.05, 0.0, 0.0) * gust;
        float chance = deltaTime * (0.10 + 1.7 * gust * gust) * abs(wind.x) + dot(shove, shove) * deltaTime * 0.12;
        if(random(vec2(aSeed.x * 977.0 + time * 61.0, aSeed.y * 613.0)) < chance)
        {
            float jump = random(vec2(aSeed.y * 331.0, time * 37.0));
            v = air * 0.8 + vec3(0.0, 0.35 + 1.25 * jump * jump, 0.0) + shove * 0.2;
        }
    }
    else
    {
        v += (air - v) * min(1.6 * deltaTime, 1.0) * (1.0 - held);
        v.y -= 1.6 * deltaTime * (1.0 - held);
        float apartFromHome = smoothstep(0.08, 0.7, distance(home, p));
        v += ((home - p) * mix(17.0, 7.5, apartFromHome) - v * mix(6.2, 4.2, apartFromHome) + turns * apartFromHome * 1.6) * held * deltaTime;
        v += turns * held * (1.0 - smoothstep(0.0, 0.9, distance(home, p)) ) * 0.05 * deltaTime;
    }
    v += shove * deltaTime * (1.0 - 0.25 * held);
    p += v * deltaTime;

    floorHeight = ground(p.xz) + 0.006;
    if(p.y < floorHeight && held < 0.5)
    {
        p.y = floorHeight;
    }

    // What leaves on one side comes back on the other
    if(held < 0.02 && abs(p.x) > 8.5)
    {
        p.x -= sign(p.x) * 17.0;
        p.z = 5.5 - 13.0 * random(vec2(aSeed.x * 71.0, time));
        p.y = ground(p.xz) + 0.006;
        v = vec3(0.0);
    }
    if(p.z > 7.0 || p.z < -9.0)
    {
        p.z = 5.5 - 13.0 * random(vec2(aSeed.y * 71.0, time));
        p.y = ground(p.xz) + 0.006;
        v = vec3(0.0);
    }

    if(isSettling)
    {
        if(held > 0.5)
        {
            p = home;
        }
        else
        {
            p.x = (aSeed.x * 2.0 - 1.0) * 8.0;
            float drift = fract(aSeed.y * 37.0);
            p.y = ground(p.xz) + 0.006 + drift * drift * drift * drift * drift * drift * 0.7;
        }
        v = vec3(0.0);
    }

    movedPos = p;
    movedVelocity = v;
    gl_Position = vec4(0.0, 0.0, 0.0, 1.0);
}
