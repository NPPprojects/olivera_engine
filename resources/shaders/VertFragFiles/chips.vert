#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;
layout (location = 2) in vec3 aPlace;    // of the whole chip
layout (location = 3) in vec4 aTurn;
layout (location = 4) in vec2 aLook;     // its kind and its suit

out vec3 FragPos;
out vec3 Normal;
out vec3 Local;       // the same point and normal, as the chip itself sees them
out vec3 LocalNormal;
flat out vec2 Look;

uniform mat4 projection;
uniform mat4 view;

vec3 turn(vec3 v)
{
    return v + 2.0 * cross(aTurn.xyz, cross(aTurn.xyz, v) + aTurn.w * v);
}

void main()
{
    FragPos = aPlace + turn(aPos);
    Normal = turn(aNormal);
    Local = aPos;
    LocalNormal = aNormal;
    Look = aLook;
    gl_Position = projection * view * vec4(FragPos, 1.0);
}
