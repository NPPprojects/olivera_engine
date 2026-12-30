#version 330 core

// Puts the finished picture on the screen, stretched if it was drawn coarser

out vec4 FragColor;

in vec2 TexCoords;

uniform sampler2D screenTexture;

void main()
{
    FragColor = texture(screenTexture, TexCoords);
}
