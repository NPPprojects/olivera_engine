#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aEnd;
layout (location = 2) in vec4 aTexCoords;   // which end, which side of the line, its width, and from where it is lit

out vec2 Inside;            // along and across, in pixels of the page
flat out vec2 Shape;        // length and half the width

uniform mat4 projection;
uniform mat4 view;
uniform vec2 size;
uniform float coreAzimuth;

void main()
{
    gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
    Inside = vec2(0.0);
    Shape = vec2(0.0);

    float lit = sin(coreAzimuth - atan(aPos.x, -aPos.z)) > 0.0 ? 1.0 : -1.0;
    if(aTexCoords.w * lit < -0.5)
        return;

    // a little closer than the surface it is on
    vec4 from = view * vec4(aPos * 0.996, 1.0), to = view * vec4(aEnd * 0.996, 1.0);
    if(from.z > -0.51 && to.z > -0.51)
        return;
    if(from.z > -0.51)
        from = mix(from, to, (from.z + 0.51) / (from.z - to.z));
    if(to.z > -0.51)
        to = mix(to, from, (to.z + 0.51) / (to.z - from.z));
    from = projection * from;
    to = projection * to;

    vec2 start = from.xy / from.w * size * 0.5, end = to.xy / to.w * size * 0.5;
    float along = length(end - start), halfWidth = aTexCoords.z * 0.5, room = halfWidth + 1.0;
    vec2 way = along > 0.001 ? (end - start) / along : vec2(1.0, 0.0);
    vec4 clip = aTexCoords.x < 0.5 ? from : to;
    vec2 position = (aTexCoords.x < 0.5 ? start - way * room : end + way * room) + vec2(-way.y, way.x) * aTexCoords.y * room;
    Inside = vec2(aTexCoords.x < 0.5 ? -room : along + room, aTexCoords.y * room);
    Shape = vec2(along, halfWidth);
    gl_Position = vec4(position / size * 2.0, clip.z / clip.w, 1.0);
}
