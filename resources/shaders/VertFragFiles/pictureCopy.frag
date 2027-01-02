#version 330 core

// Puts the finished picture on the screen, stretched if it was drawn coarser

out vec4 FragColor;

in vec2 TexCoords;

uniform sampler2D screenTexture;
uniform vec2 fill; // how much of the texture the picture takes up, from its lower left corner

void main()
{
    FragColor = texture(screenTexture, min(TexCoords * fill, fill - 0.5 / vec2(textureSize(screenTexture, 0))));
}
