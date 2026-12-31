#version 330 core
out vec4 FragColor;

in vec2 place;
in vec3 color;
flat in int kind;

float line(vec2 p, vec2 a, vec2 b)
{
    vec2 along = b - a;
    return length(p - a - along * clamp(dot(p - a, along) / dot(along, along), 0.0, 1.0));
}

float ring(vec2 p, vec2 middle, float size)
{
    return abs(length(p - middle) - size);
}

float dotted(vec2 p, vec2 middle)
{
    return max(length(p - middle) - 0.06, 0.0);
}

// Signs that nobody has ever read. None of them is a letter
float sign_(vec2 p, int number)
{
    if(number == 1)
    {
        // Three moons around a point
        float far = min(max(ring(p, vec2(0.0, 0.42), 0.26), -length(p - vec2(0.0, 0.56)) + 0.24), min(max(ring(p, vec2(-0.4, -0.28), 0.26), -length(p - vec2(-0.52, -0.36)) + 0.24), max(ring(p, vec2(0.4, -0.28), 0.26), -length(p - vec2(0.52, -0.36)) + 0.24)));
        return min(far, dotted(p, vec2(0.0)));
    }
    if(number == 2)
    {
        float moon = max(ring(p, vec2(0.0), 0.62), -p.x - 0.12);
        return min(moon, min(ring(p, vec2(-0.34, 0.0), 0.2), dotted(p, vec2(0.02, 0.0))));
    }
    if(number == 3)
    {
        // Two bows that close around a point
        float bows = max(min(ring(p, vec2(0.0, -0.5), 0.78), ring(p, vec2(0.0, 0.5), 0.78)), max(length(p - vec2(0.0, -0.5)), length(p - vec2(0.0, 0.5))) - 0.8);
        return min(min(bows, ring(p, vec2(0.0), 0.13)), line(p, vec2(0.0, 0.5), vec2(0.0, 0.82)));
    }
    if(number == 4)
    {
        float wave = abs(p.y - 0.17 * sin(p.x * 7.5)) * 0.75 + max(abs(p.x) - 0.66, 0.0);
        float second = abs(p.y + 0.38 - 0.17 * sin(p.x * 7.5)) * 0.75 + max(abs(p.x) - 0.42, 0.0);
        return min(min(wave, second), dotted(p, vec2(0.0, 0.52)));
    }
    if(number == 5)
    {
        vec2 q = p;
        float angle = atan(q.y, q.x);
        float turn = floor(angle / 1.2566 + 0.5) * 1.2566;
        q = mat2(cos(turn), -sin(turn), sin(turn), cos(turn)) * q;
        return min(ring(p, vec2(0.0), 0.27), line(q, vec2(0.46, 0.0), vec2(0.8, 0.0)));
    }
    if(number == 6)
    {
        // Three lights on one branch
        float branch = min(line(p, vec2(-0.66, -0.36), vec2(0.66, -0.36)), min(line(p, vec2(-0.5, -0.36), vec2(-0.5, 0.1)), min(line(p, vec2(0.0, -0.7), vec2(0.0, 0.34)), line(p, vec2(0.5, -0.36), vec2(0.5, 0.1)))));
        return min(branch, min(dotted(p, vec2(0.0, 0.62)), min(dotted(p, vec2(-0.5, 0.36)), dotted(p, vec2(0.5, 0.36)))));
    }
    if(number == 7)
    {
        float diamond = abs(abs(p.x) * 1.5 + abs(p.y - 0.15) - 0.55) * 0.56;
        return min(diamond, min(line(p, vec2(0.0, -0.4), vec2(0.0, -0.85)), min(line(p, vec2(-0.55, 0.75), vec2(-0.3, 0.6)), line(p, vec2(0.55, 0.75), vec2(0.3, 0.6)))));
    }
    float outer = max(ring(p, vec2(0.0), 0.68), p.y - 0.36);
    float inner = max(ring(p, vec2(0.0), 0.34), -p.y - 0.18);
    return min(min(outer, inner), min(dotted(p, vec2(0.0)), dotted(p, vec2(0.0, 0.74))));
}

void main()
{
    float light = 0.0;
    if(kind < 0)
    {
        // A thread: thin and bright, with a little haze around it
        float x = abs(place.x);
        light = exp(-x * x * 90.0) + 0.2 * exp(-x * x * 5.0) * (1.0 - x * x);
    }
    else if(kind == 9)
    {
        // Haze that holds the light, behind something dark
        float away = dot(place, place);
        light = exp(-away * 3.4) * (1.0 - smoothstep(0.5, 1.0, away));
    }
    else if(kind == 0)
    {
        vec2 p = abs(place);
        float away = length(place);
        float rays = exp(-p.y * 34.0) * exp(-p.x * 5.0) + exp(-p.x * 34.0) * exp(-p.y * 5.0);
        light = (exp(-away * away * 90.0) * 1.6 + rays * 0.7 + 0.12 * exp(-away * 6.0)) * (1.0 - smoothstep(0.7, 1.0, away));
    }
    else
    {
        float away = sign_(place * 1.12, kind);
        light = (1.0 - smoothstep(0.005, 0.07, away)) * (0.75 + 0.25 * sin(place.x * 9.0 + place.y * 7.0)) + 0.2 * exp(-away * 9.0) * (1.0 - smoothstep(0.75, 1.0, length(place)));
    }
    FragColor = vec4(color * light, 0.0);
}
