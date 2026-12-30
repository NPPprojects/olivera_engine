#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;
layout (location = 2) in vec2 aTexCoords;

out vec3 FragPos;
out vec3 Normal;
out vec2 TexCoords;

uniform mat4 projection;
uniform mat4 view;
uniform mat4 model;
uniform float pictureSize;

// Where a point of the room ends up on screen. With a pictureSize the room is first flattened
// onto the wall of the room around it, as seen from the start, and made that much smaller.
vec4 place(vec3 position)
{
    mat4 camera = projection * view;
    if(pictureSize == 0.0)
        return camera * vec4(position, 1.0);

    float away = 5.0 - position.z;
    vec4 clip = camera * vec4(position.xy * 5.0 * pictureSize, 0.0, away);
    // flat things have no depth of their own, so use the one from inside the picture
    clip.z = (1.12245 * away - 0.63673) * 0.5;
    return clip;
}

void main()
{
    FragPos = vec3(model * vec4(aPos, 1.0));
    Normal = aNormal;
    TexCoords = aTexCoords;
    gl_Position = place(FragPos);
}
