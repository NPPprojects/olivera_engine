#version 330 core
out vec4 FragColor;

in vec2 Inside;
flat in vec4 Shape;

uniform sampler2D words;    // red is the letters, green is a rim around them
uniform float pixelRatio;
uniform vec3 paper;
uniform vec3 ink;

void main()
{
    vec4 letters = textureLod(words, Inside, 0.0);
    float shown = 1.0;
    if(Shape.x > 3.5)
        shown = letters.g;
    else if(Shape.x > 2.5)
        shown = letters.r;
    else if(Shape.x > 1.5)
        shown = clamp(0.5 - (abs(length(Inside) - Shape.y) - Shape.z) * pixelRatio, 0.0, 1.0);
    else if(Shape.x > 0.5)
        shown = clamp(0.5 - (abs(Inside.x) - Shape.y) * pixelRatio, 0.0, 1.0) * clamp(0.5 - (abs(Inside.y) - Shape.z) * pixelRatio, 0.0, 1.0);
    FragColor = vec4(mix(ink, paper, Shape.w), shown);
}
