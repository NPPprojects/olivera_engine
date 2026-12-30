#version 330 core
// Has no inputs: a point is known by its number, and a ridge by the number of its copy, the lowest pitch first
out vec2 Slope;     // pixels of the page to the right, and below the top of the ridge
out float Loud;
out float Fall;     // how steeply the ridge goes down here, from left to right
out float Marked;   // 1 inside a sneeze once it's shown, but only for the high ridges that give it away

uniform mat4 projection;
uniform mat4 view;
uniform vec2 viewSize;      // in pixels of the screen
uniform float pixelRatio;
uniform bool isLine;        // the line along the top, or the slope under it

uniform int columns;
uniform int lineCount;
uniform float rowStart;
uniform float rowLength;    // seconds
uniform float depth;
uniform float peak;
uniform float time;
uniform float reveal;
uniform vec3 sneezes[3];    // start and end

uniform sampler2D loudness;
uniform int frameCount;
uniform float frameLength;
uniform float firstFrame;

float loudAt(float moment)
{
    if(frameCount == 0)
        return 0.0;
    float f = clamp((moment - firstFrame) / frameLength, 0.0, float(frameCount - 1));
    int first = int(f);
    float before = texelFetch(loudness, ivec2(first, gl_InstanceID), 0).r;
    float after = texelFetch(loudness, ivec2(min(first + 1, frameCount - 1), gl_InstanceID), 0).r;

    // the ground rises just behind the moment that is heard now
    return mix(before, after, f - float(first)) * smoothstep(0.0, 0.07, time - moment);
}

// Pixels of the page, and the depth
vec3 place(float column, float loud, float z)
{
    vec4 seen = projection * view * vec4(column / float(columns) * rowLength, loud * peak, z, 1.0);
    return vec3((seen.xy * 0.5 + 0.5) * viewSize / pixelRatio, seen.z);
}

void main()
{
    float column = float(gl_VertexID / 2), side = float(gl_VertexID % 2);
    float z = -float(gl_InstanceID) / float(lineCount - 1) * depth;
    float moment = rowStart + column / float(columns) * rowLength, onePixel = rowLength / float(columns);

    float loud = loudAt(moment), loudBefore = loudAt(moment - onePixel), loudAfter = loudAt(moment + onePixel);
    vec3 top = place(column, loud, z), ground = place(column, 0.0, z);
    vec2 along = place(column + 1.0, loudAfter, z).xy - place(column - 1.0, loudBefore, z).xy;

    // flat lines sit on whole pixels, so that they are all equally dark
    vec2 toPixel = vec2(0.0, (floor(ground.y * pixelRatio + 0.3) + 0.5) / pixelRatio - ground.y);

    Marked = 0.0;
    for(int i = 0; i < 3; i++)
        Marked = max(Marked, step(sneezes[i].x - 0.008, moment) * step(moment, sneezes[i].y + 0.008) * reveal);

    Marked *= step(0.62, float(gl_InstanceID) / float(lineCount));

    float thin = max(1.0, floor(pixelRatio)) / pixelRatio;
    vec2 point;
    if(isLine)
    {
        float width = mix(thin, 3.1, loud * mix(1.0, 0.55, reveal * (1.0 - Marked)));
        point = top.xy + normalize(vec2(-along.y, along.x)) * (side - 0.5) * width;
        top.z -= 0.0002;
    }
    else
        point = mix(ground.xy, top.xy, side);

    Slope = vec2(ground.x, top.y - point.y);
    Loud = loud;
    Fall = -along.y / max(along.x, 0.001);
    gl_Position = vec4((point + toPixel) * pixelRatio / viewSize * 2.0 - 1.0, top.z, 1.0);
}
