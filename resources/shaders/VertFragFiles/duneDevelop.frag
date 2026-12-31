#version 330 core
out vec4 FragColor;

in vec2 TexCoords;

uniform sampler2D picture;
uniform sampler2D glow;
uniform float time;
uniform float sharpness;

float random(vec2 p)
{
    vec3 q = fract(vec3(p.xyx) * 0.1031);
    q += dot(q, q.yzx + 33.33);
    return fract((q.x + q.y) * q.z);
}

void main()
{
    vec3 color = texture(picture, TexCoords).rgb;
    if(sharpness > 0.05)
    {
        // Drawn smaller than it is shown, so give the edges back a little
        vec2 pixel = 1.0 / vec2(textureSize(picture, 0));
        vec3 around = texture(picture, TexCoords + vec2(pixel.x, 0.0)).rgb + texture(picture, TexCoords - vec2(pixel.x, 0.0)).rgb + texture(picture, TexCoords + vec2(0.0, pixel.y)).rgb + texture(picture, TexCoords - vec2(0.0, pixel.y)).rgb;
        vec3 sharper = color + (color - around * 0.25) * 0.35;
        color = clamp(sharper, color * 0.6, color * 1.5);
    }
    color += texture(glow, TexCoords).rgb * 0.055;

    // Like film: the dark stays exactly as it is, and bright light bends towards white without ever getting there.
    // The page around the canvas has the color of the darkest part, so nothing may move down there
    float light = max(color.r, max(color.g, color.b));
    vec3 shoulder = 0.42 + 0.58 * (1.0 - exp(-max(color - 0.42, 0.0) / 0.74));
    vec3 film = mix(color, shoulder, step(0.42, color));
    float over = smoothstep(1.0, 9.0, light);
    film = mix(film, vec3(dot(film, vec3(0.35, 0.5, 0.15))), over * 0.25);

    vec3 shown = pow(clamp(film, 0.0, 1.0), vec3(1.0 / 2.2));
    float grain = random(gl_FragCoord.xy + floor(time * 9.0) * 17.0) - 0.5;
    FragColor = vec4(shown + grain * 0.022, 1.0);
}
