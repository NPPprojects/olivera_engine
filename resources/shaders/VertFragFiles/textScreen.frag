#version 330 core
out vec4 FragColor;

in vec2 TexCoords;

uniform sampler2D screenTexture;
uniform sampler2D characters;    // 16 characters next to each other: 10 from dark to light, then / \\ | _ and two spares
uniform vec2 grid;               // columns and rows
uniform vec2 corner;             // where the picture starts in the window
uniform vec2 cellSize;           // in pixels

uniform vec3 backgroundColor;
uniform vec3 darkColor;
uniform vec3 lightColor;
uniform vec3 edgeColor;

void main()
{
    vec2 position = (gl_FragCoord.xy - corner) / cellSize;
    vec2 cell = min(floor(position), grid - 1.0);
    vec2 inside = clamp(position - cell, 0.0, 1.0);

    // 2 by 4 brightness values under this character
    float left = 0.0, right = 0.0, top = 0.0, bottom = 0.0;
    for(int y = 0; y < 4; ++y)
    {
        for(int x = 0; x < 2; ++x)
        {
            float seen = dot(texture(screenTexture, (cell + (vec2(float(x), float(y)) + 0.5) / vec2(2.0, 4.0)) / grid).rgb, vec3(0.299, 0.587, 0.114));
            left += x == 0 ? seen / 4.0 : 0.0;
            right += x == 1 ? seen / 4.0 : 0.0;
            bottom += y < 2 ? seen / 4.0 : 0.0;
            top += y > 1 ? seen / 4.0 : 0.0;
        }
    }
    float bright = (left + right) * 0.5;

    // a clear edge gets a character that runs along it, everything else one of the right weight
    float shown = pow(clamp(bright * 1.05 - 0.05, 0.0, 1.0), 0.9);
    float character = floor(shown * 9.0 + 0.5);
    vec3 color = mix(darkColor, lightColor, smoothstep(0.15, 0.85, shown));
    vec2 slope = vec2(right - left, top - bottom);
    if(length(slope) > 0.22)
    {
        vec2 along = normalize(vec2(-slope.y, slope.x));
        character = abs(along.x) > 0.90 ? (slope.y > 0.0 ? 3.0 : 13.0) : (abs(along.x) < 0.38 ? 12.0 : (along.x * along.y > 0.0 ? 10.0 : 11.0));
        color = mix(darkColor, edgeColor, smoothstep(0.1, 0.6, max(left, max(right, max(top, bottom)))));
    }

    float ink = textureLod(characters, vec2((character + inside.x) / 16.0, inside.y), max(log2(128.0 / cellSize.y), 0.0)).r;
    FragColor = vec4(mix(backgroundColor, color, clamp(ink * 1.25, 0.0, 1.0)), 1.0);
}
