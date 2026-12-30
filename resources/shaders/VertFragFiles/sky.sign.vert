#version 330 core
layout (location = 0) in vec4 aPos;     // in pixels of the page, and where that is inside the shape
layout (location = 1) in vec4 aTexCoords;

out vec2 Inside;
flat out vec4 Shape;        // 0 solid, 1 stroke, 2 ring, 3 letters, 4 their rim. Two sizes, and 1 for paper

uniform vec2 size;

void main()
{
    Inside = aPos.zw;
    Shape = aTexCoords;
    gl_Position = vec4(aPos.x / size.x * 2.0 - 1.0, 1.0 - aPos.y / size.y * 2.0, 0.0, 1.0);
}
