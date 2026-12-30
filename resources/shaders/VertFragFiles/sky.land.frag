#version 330 core
out vec4 FragColor;

in vec3 FragPos;
flat in vec2 Surface;

uniform float focalLength;
uniform float pixelRatio;
uniform float coreAzimuth;  // the hills are lit from there
uniform float light;
uniform vec3 paper;
uniform vec3 ink;

const float PI = 3.14159265;
const float LINES = 3.2;    // space between two lines on a hill, in pixels of the page

float random(vec2 p)
{
    p = fract(p * vec2(0.12334, 0.45621));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

float noise(vec2 p, float line)
{
    vec2 i = floor(p) + line * 17.0, f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(random(i), random(i + vec2(1.0, 0.0)), f.x), mix(random(i + vec2(0.0, 1.0)), random(i + vec2(1.0, 1.0)), f.x), f.y);
}

float cover(float distance, float halfWidth)
{
    return clamp(min(halfWidth, distance + 0.5) - max(-halfWidth, distance - 0.5), 0.0, 1.0);
}

// Heights of the ridges, the same as in SkyLand.cpp
float farRidge(float a)
{
    return radians(4.6 + 1.9 * sin(3.0 * a + 0.6) + 1.5 * sin(7.0 * a + 2.0) + 0.75 * sin(17.0 * a + 1.0) + 0.4 * abs(sin(31.0 * a)) + 0.3 * sin(53.0 * a + 2.0));
}

float nearRidge(float a)
{
    return radians(0.4 + 1.1 * sin(2.0 * a + 4.0) + 0.7 * sin(5.0 * a + 1.0) + 0.16 * sin(23.0 * a));
}

// Lines that run down the side of the hill that faces the light
float hill(float azimuth, float altitude, float side)
{
    float gap = 2.0 * PI / floor(2.0 * PI * focalLength / LINES);
    float start = azimuth, below = farRidge(azimuth) - altitude;
    for(int i = 0; i < 3; ++i)
    {
        start = azimuth + side * 0.55 * below;
        below = max(farRidge(start) - altitude, 0.0);
    }
    float line = floor(start / gap + 0.5), height = farRidge(line * gap);
    float slope = (farRidge(line * gap + 0.01745) - farRidge(line * gap - 0.01745)) / 0.0349;
    float chance = random(vec2(mod(line + 4000.0, 6000.0), 3.0));
    float facing = smoothstep(0.02, 0.30, abs(sin(coreAzimuth - line * gap)));
    float lit = smoothstep(-0.02, 0.34, -slope * side) * (0.75 + 0.5 * chance) * facing;
    float reach = lit > 0.1 ? lit * (height + radians(1.5)) : 0.0;
    float width = 1.05 * smoothstep(0.0, 0.35, 1.0 - below / max(reach, 0.0001)) * step(below, reach);

    // on the dark side only a scratch here and there
    if(lit <= 0.1 && chance < 0.3)
        width = 0.9 * step(radians(0.3), below) * step(below, radians(0.6 + chance * 1.6));

    // across the lines, in pixels of the screen
    return cover(abs(start - line * gap) * focalLength * 0.876 * pixelRatio, width * 0.5 * pixelRatio);
}

// Lines across the fields, further apart towards your feet
float field(float azimuth, float altitude)
{
    float ridge = nearRidge(azimuth), row = 0.0;

    // they follow the ridge less and less, so search for the row that goes through here
    for(float step = 16.0; step > 0.0005; step *= 0.5)
        row += ridge * exp(-(row + step) / 7.0) - radians(0.9) * pow(1.17, row + step) > altitude ? step : 0.0;
    float line = floor(row + 0.5);
    float more = noise(vec2(sin(azimuth), cos(azimuth)) * 9.0 + 20.0, line) - 0.42 - 0.006 * line;
    float perPixel = max(length(vec2(dFdx(row), dFdy(row))), 0.0000001);
    return more > 0.0 && line > 0.5 ? cover(abs(row - line) / perPixel, 0.55 * smoothstep(0.0, 0.07, more) * pixelRatio) : 0.0;
}

void main()
{
    float azimuth = atan(FragPos.x, -FragPos.z), altitude = atan(FragPos.y, length(FragPos.xz)), drawn = 0.0;
    if(Surface.x < 0.5)
        drawn = hill(azimuth, altitude, sin(coreAzimuth - azimuth) > 0.0 ? 1.0 : -1.0);
    else if(Surface.x < 1.5)
        drawn = field(azimuth, altitude);
    else if(Surface.x > 2.5)
        drawn = smoothstep(Surface.y - 0.2, Surface.y + 0.2, light);
    FragColor = vec4(mix(ink, paper, drawn), 1.0);
}
