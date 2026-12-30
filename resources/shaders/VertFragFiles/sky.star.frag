#version 330 core
out vec4 FragColor;

in vec2 Inside;
flat in vec2 Shape;

uniform float pixelRatio;
uniform vec3 paper;
uniform vec3 ink;

// Distance to a ray that ends in a point
float ray(vec2 p, float length, float width)
{
    p = abs(p);
    return (p.x * width + p.y * length - width * length) / sqrt(width * width + length * length);
}

void main()
{
    float distance = length(Inside) - Shape.x, halo = distance - 1.8;
    if(Shape.y > 0.5)
    {
        // four long rays and four short ones
        vec2 turned = vec2(Inside.x + Inside.y, Inside.x - Inside.y) * 0.70711;
        float width = Shape.x * 0.17;
        distance = min(ray(Inside, Shape.x, width), ray(Inside.yx, Shape.x, width));
        distance = min(distance, min(ray(turned, Shape.x * 0.55, width), ray(turned.yx, Shape.x * 0.55, width)));
        halo = length(Inside) - Shape.x * 0.62 - 1.8;
    }

    // a rim of ink keeps the lines of the sky away from it
    float star = clamp(0.5 - distance * pixelRatio, 0.0, 1.0), rim = clamp(0.5 - halo * pixelRatio, 0.0, 1.0);
    FragColor = vec4(mix(ink, paper, star), max(star, rim));
}
