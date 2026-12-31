#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec2 aPlace;
layout (location = 2) in vec3 aColor;
layout (location = 3) in float aKind;

out vec2 place;
out vec3 color;
flat out float kind;

uniform mat4 viewProjection;

void main()
{
    place = aPlace;
    color = aColor;
    kind = aKind;
    gl_Position = viewProjection * vec4(aPos, 1.0);
}
