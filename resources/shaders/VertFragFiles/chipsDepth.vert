#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 2) in vec3 aPlace;
layout (location = 3) in vec4 aTurn;

out vec4 FragPos;

uniform mat4 shadowMatrix;

void main()
{
    FragPos = vec4(aPlace + aPos + 2.0 * cross(aTurn.xyz, cross(aTurn.xyz, aPos) + aTurn.w * aPos), 1.0);
    gl_Position = shadowMatrix * FragPos;
}
