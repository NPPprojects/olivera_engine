#version 330 core
out vec4 FragColor;

// A frame of a film, engraved or as a photograph or somewhere in between, in the colors of the page.

uniform sampler2D film;
uniform vec4 frame;         // where the film is in the window: its top left corner and its size, in pixels of the window
uniform float windowHeight;
uniform float pixelRatio;
uniform float gap;          // from one line to the next, in pixels of the window
uniform float photo;        // 0 is the engraving, 1 the photograph
uniform bool isCalm;
uniform float seed;
uniform vec3 paper;
uniform vec3 ink;

float random(vec2 p)
{
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

float noise(vec2 p)
{
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(random(i), random(i + vec2(1.0, 0.0)), f.x), mix(random(i + vec2(0.0, 1.0)), random(i + vec2(1.0, 1.0)), f.x), f.y);
}

float brightness(vec3 color)
{
    return dot(color, vec3(0.2126, 0.7152, 0.0722));
}

// A smaller copy of the film, without the corners that plain filtering leaves in it: the lines would bend at each
float smoothCopy(vec2 uv, int level)
{
    vec2 size = vec2(textureSize(film, level));
    vec2 p = uv * size - 0.5, i = floor(p), f = p - i;
    vec2 w0 = (1.0 - f) * (1.0 - f) * (1.0 - f) / 6.0, w1 = (4.0 - 6.0 * f * f + 3.0 * f * f * f) / 6.0;
    vec2 w2 = (1.0 + 3.0 * f + 3.0 * f * f - 3.0 * f * f * f) / 6.0, w3 = f * f * f / 6.0;
    vec2 g0 = w0 + w1, g1 = w2 + w3;
    vec2 a = (i - 0.5 + w1 / g0) / size, b = (i + 1.5 + w3 / g1) / size;
    float lod = float(level);
    vec3 top = textureLod(film, a, lod).rgb * g0.x + textureLod(film, vec2(b.x, a.y), lod).rgb * g1.x;
    vec3 bottom = textureLod(film, vec2(a.x, b.y), lod).rgb * g0.x + textureLod(film, b, lod).rgb * g1.x;
    return brightness(top * g0.y + bottom * g1.y);
}

// The film blurred over that many pixels of the window
float blurred(vec2 uv, float radius)
{
    float level = clamp(log2(max(radius * float(textureSize(film, 0).x) / frame.z, 1.0)), 0.0, 8.0);
    int low = int(floor(level));
    return mix(smoothCopy(uv, low), smoothCopy(uv, low + 1), level - float(low));
}

// How much of a pixel the lines cover. c counts the lines, px is how far apart they are here, dark is how much of the
// space they should take up. A line that is seen through a wider and wider window melts into plain grey
float lines(float c, float px, float dark, float melt)
{
    float away = (fract(c) - 0.5) * px, reach = dark * px * 0.5, opening = mix(1.0, px, melt), covered = 0.0;
    for(int k = -1; k < 2; ++k)
    {
        float d = away + float(k) * px;
        covered += max(min(reach, d + opening * 0.5) - max(-reach, d - opening * 0.5), 0.0);
    }
    return covered / opening;
}

float rate(float c)
{
    return max(length(vec2(dFdx(c), dFdy(c))), 0.0000001);
}

void main()
{
    vec2 screen = vec2(gl_FragCoord.x, windowHeight - gl_FragCoord.y), p = screen - frame.xy, uv = p / max(frame.zw, vec2(1.0));

    // a line around the film, and paper next to it
    vec2 past = max(-p, p - frame.zw);
    float outside = max(past.x, past.y);
    float border = frame.z > 0.0 && outside < ceil(1.5 * pixelRatio) ? 1.0 : 0.0;

    // the engraving. All of it is worked out before anything ends early, so the rates are right at every edge
    float tone = blurred(uv, gap * 0.38), around = blurred(uv, frame.w * 0.075), form = blurred(uv, max(frame.w * 0.018, gap * 2.0));
    float fine = blurred(uv, pixelRatio * 0.7), wide = blurred(uv, pixelRatio * 2.4);

    // an engraver leaves out most of the light in a room, and works on what stands out in it: walls and floors get few
    // lines, so a person in front of them is easy to see
    float room = mix(around, 0.78, 0.60), light = clamp(room + (tone - around) * 1.35, 0.0, 1.0);
    float crisp = clamp(room + (fine - around) * 1.35, 0.0, 1.0);
    float dark = clamp(1.0 - light, 0.0, 1.0);

    // lines that rise over what is light and sink where it's dark, so they run around a leg and over a plate
    vec2 q = p / gap;
    float wobble = (noise(q * 0.045) - 0.5) * 0.7;
    float c = q.y * 0.956 + q.x * 0.292 + form * 7.0 + wobble;
    float crossed = q.y * 0.52 - q.x * 0.854 + form * 5.0 - wobble;
    float cRate = rate(c), crossedRate = rate(crossed);

    FragColor = vec4(mix(paper, ink, border), 1.0);
    if(frame.z <= 0.0 || outside > 0.0)
        return;

    // the lines go where it's dark last, and not everywhere at once
    float gone = photo;
    if(!isCalm)
        gone = clamp(photo * 1.7 - 0.7 * mix(noise(p / frame.w * 9.0), dark, 0.5), 0.0, 1.0);
    float melt = smoothstep(0.0, 0.65, gone), developed = smoothstep(0.30, 1.0, gone);

    float drawn = 0.0;
    if(developed < 1.0)
    {
        // no lines on what is nearly white, and hardly any paper left in what is nearly black
        float amount = smoothstep(0.05, 0.22, dark) * mix(0.16, 1.0, dark);
        float second = 0.70 * smoothstep(0.50, 0.95, dark);
        float first = clamp(1.0 - (1.0 - amount) / (1.0 - second), 0.0, 1.0);
        drawn = 1.0 - (1.0 - lines(c, 1.0 / cRate, first, melt)) * (1.0 - lines(crossed, 1.0 / crossedRate, second, melt));
        drawn = max(drawn, smoothstep(0.80, 0.90, 1.0 - crisp) * (1.0 - melt));

        // outlines, on the dark side of an edge
        float outline = smoothstep(0.022, 0.050, wide - fine) * (1.0 - 0.85 * melt);
        drawn = max(drawn, outline);
    }

    // the photograph, printed on the same paper
    float seen = brightness(texture(film, uv).rgb);
    seen = clamp(seen + (seen - wide) * 0.35, 0.0, 1.0);
    vec2 grid = floor(p / pixelRatio);
    float grain = random(grid + seed * 7.13) + random(grid * 1.31 + seed * 3.7 + 11.0) - 1.0 + (random(grid * 0.73 + 5.0) - 0.5) * 0.5;
    float printed = clamp(1.0 - seen + grain * 0.045 * (0.35 + 2.6 * seen * (1.0 - seen)), 0.0, 1.0);

    FragColor = vec4(mix(paper, ink, mix(drawn, printed, developed)), 1.0);
}
