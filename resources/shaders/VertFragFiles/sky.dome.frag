#version 330 core
out vec4 FragColor;

uniform sampler2D galaxy;   // how bright the Milky Way is, along it and across it
uniform sampler2D clouds;
uniform mat3 frame;         // from the screen to the sky
uniform mat3 toGalaxy;
uniform vec2 size;          // of the canvas, in pixels of the page
uniform vec2 center;
uniform float focalLength;
uniform float pixelRatio;
uniform vec3 air;           // light at the horizon, how many degrees it reaches up, light above that
uniform float milk;         // how much of the Milky Way is left
uniform float light;        // from 1, a dark place, to 9, the middle of a city
uniform vec3 paper;
uniform vec3 ink;

const float PI = 3.14159265;
const float LINES = 2.9;                    // space between two lines, in pixels of the page
const float TOWN = 4.75;                    // where the village is, SkyLand.cpp puts it there

float random(vec2 p)
{
    p = fract(p * vec2(0.12334, 0.45621));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

// Smooth from left to right, and another one for every line
float noise(float x, float line)
{
    float i = floor(x), f = x - i;
    return mix(random(vec2(i, line)), random(vec2(i + 1.0, line)), f * f * (3.0 - 2.0 * f));
}

// How much of a pixel a line covers, for a line of that half width at that distance
float cover(float distance, float halfWidth)
{
    return clamp(min(halfWidth, distance + 0.5) - max(-halfWidth, distance - 0.5), 0.0, 1.0);
}

// Every second, fourth and eighth line needs less light than its neighbours, so it is longer
float need(float line, vec4 steps)
{
    float n = mod(line, 8.0);
    return n < 0.5 ? steps.x : (abs(n - 4.0) < 0.5 ? steps.y : (mod(n, 2.0) < 0.5 ? steps.z : steps.w));
}

float glow(float longitude, float latitude)
{
    float across = latitude / radians(52.0) + 0.5;
    float seen = textureLod(galaxy, vec2(longitude / (2.0 * PI) + 0.5, across), 0.0).r * 1.8;
    return seen * smoothstep(0.0, 0.06, across) * (1.0 - smoothstep(0.94, 1.0, across)) * milk;
}

// How light the air is, that many degrees up
float airTone(float azimuth, float height)
{
    float up = max(height, 0.0), fromTown = atan(sin(azimuth - TOWN), cos(azimuth - TOWN));
    float cloud = textureLod(clouds, vec2(azimuth / (2.0 * PI), (height + 10.0) / 100.0), 0.0).r - 0.5;
    return air.x * exp(-up / air.y) + air.z * exp(-up / 90.0) + 0.3 * cloud + 0.075 * light * exp(-fromTown * fromTown / 0.16) * exp(-up / (3.0 + 1.6 * light));
}

void main()
{
    vec2 position = vec2(gl_FragCoord.x, size.y * pixelRatio - gl_FragCoord.y) / pixelRatio - center;
    vec3 direction = normalize(frame * vec3(position.x, -position.y, focalLength));
    float gap = LINES / focalLength;

    vec3 inGalaxy = toGalaxy * direction;
    float latitude = asin(clamp(inGalaxy.z, -1.0, 1.0)), longitude = atan(inGalaxy.y, inGalaxy.x);
    float altitude = asin(clamp(direction.z, -1.0, 1.0)), azimuth = atan(direction.x, direction.y);

    // in a light sky only what is brighter than the air is left of the Milky Way
    float drowned = smoothstep(4.0, 5.0, light);
    float behind = airTone(azimuth, degrees(altitude)), milky = glow(longitude, latitude);

    // the Milky Way, with lines that run along it
    float line = floor(latitude / gap + 0.5);
    float perPixel = max(length(vec2(dFdx(latitude), dFdy(latitude))), 0.0000001);
    float tone = glow(longitude, line * gap), rough = 0.13 * (noise(longitude * 45.0 + 500.0, line) - 0.5);
    tone = (tone + drowned * behind + rough) * mix(1.0, smoothstep(0.0, 0.05, tone + rough - behind * 0.8), drowned);
    float more = milk > 0.0 ? tone - need(line, vec4(0.085, 0.16, 0.28, 0.44)) : 0.0;
    float width = 1.15 * smoothstep(0.0, 0.05, more) + 0.95 * smoothstep(0.70, 1.0, tone);
    float drawn = more > 0.0 ? cover(abs(latitude - line * gap) / perPixel, width * 0.5 * pixelRatio) : 0.0;

    // the air, with level lines. They stop where the Milky Way starts
    line = floor(altitude / gap + 0.5);
    perPixel = max(length(vec2(dFdx(altitude), dFdy(altitude))), 0.0000001);
    float height = degrees(line * gap);
    tone = airTone(azimuth, height) + 0.07 * (noise(azimuth * 40.0 + 300.0, line) - 0.5);
    float covered = smoothstep(0.08, 0.15, milky) * smoothstep(1.0, 9.0, max(height, 0.0));
    tone *= 1.0 - mix(covered, smoothstep(0.0, 0.05, milky - behind * 0.8), drowned);
    more = tone - need(line, vec4(0.03, 0.235, 0.42, 0.66));
    width = smoothstep(0.0, 0.03, more) + 0.95 * smoothstep(0.80, 1.7, tone);
    if(more > 0.0)
        drawn = max(drawn, cover(abs(altitude - line * gap) / perPixel, width * 0.5 * pixelRatio));

    FragColor = vec4(mix(ink, paper, drawn), 1.0);
}
