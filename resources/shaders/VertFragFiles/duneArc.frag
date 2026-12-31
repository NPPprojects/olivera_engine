#version 330 core
out vec4 FragColor;

in vec2 place;
in vec3 color;
flat in float kind;

void main()
{
    if(kind > 0.5)
    {
        // Light in the air, soft at its edge
        float away = dot(place, place);
        if(kind > 1.5)
        {
            float near = max(1.0 - sqrt(away), 0.0);
            FragColor = vec4(color * near * near * near * near, 0.0);
            return;
        }
        FragColor = vec4(color * exp(-away * 3.4) * (1.0 - smoothstep(0.5, 1.0, away)), 0.0);
        return;
    }
    // A thin core that is nearly white from heat, and its own color around it
    float x = abs(place.x);
    float bright = max(color.r, max(color.g, color.b));
    vec3 hot = mix(color, vec3(0.80, 0.92, 1.0) * bright, place.y * 0.85) * 3.0;
    FragColor = vec4(hot * exp(-x * x * 80.0) + color * 0.34 * exp(-x * x * 7.0) * (1.0 - x * x), 0.0);
}
