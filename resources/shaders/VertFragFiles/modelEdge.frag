#version 330 core
out vec4 FragColor;

in vec2 along;
flat in vec2 line;

uniform vec3 ink;

void main()
{
    // round at both ends, so that the edges of a curve join up
    float distance = length(vec2(max(max(-along.x, along.x - line.x), 0.0), along.y));
    float cover = clamp(min(line.y, distance + 0.5) - max(-line.y, distance - 0.5), 0.0, 1.0);
    if(cover <= 0.0)
        discard;
    FragColor = vec4(ink * cover, cover);
}
