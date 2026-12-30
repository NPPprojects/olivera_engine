#version 330 core
layout (location = 0) in vec4 aPos;     // where it is along the Milky Way, and its magnitude
layout (location = 1) in vec2 aTexCoords;

out vec2 Inside;            // pixels of the page from the middle of the star
flat out vec2 Shape;        // half its size, and 1 for one with rays

uniform mat3 fromGalaxy;
uniform mat3 toFrame;
uniform vec2 size;
uniform vec2 center;
uniform float focalLength;
uniform float limit;        // magnitude of the faintest star that shows overhead

void main()
{
    vec3 direction = fromGalaxy * aPos.xyz;
    vec3 seen = toFrame * direction;

    // low in the sky there is more air in front of it. SkyDome::countStars does the same
    float magnitude = aPos.w + 0.2 * (1.0 / (max(direction.z, 0.0) + 0.025) - 1.0);
    float brighter = limit - magnitude;
    if(brighter <= 0.0 || seen.z < 0.3)
    {
        gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
        Inside = vec2(0.0);
        Shape = vec2(0.0);
        return;
    }

    bool hasRays = aPos.w < 4.0 && brighter > 1.6;
    float radius = hasRays ? min(4.5 + 2.2 * (brighter - 1.6), 12.0) : smoothstep(0.0, 0.4, brighter) * (0.65 + 0.42 * min(brighter, 3.0));
    float reach = radius + 3.0;
    vec2 position = center + vec2(seen.x, -seen.y) * focalLength / seen.z + aTexCoords * reach;
    Inside = aTexCoords * reach;
    Shape = vec2(radius, hasRays ? 1.0 : 0.0);
    gl_Position = vec4(position.x / size.x * 2.0 - 1.0, 1.0 - position.y / size.y * 2.0, 0.0, 1.0);
}
