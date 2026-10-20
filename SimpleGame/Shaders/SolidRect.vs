#version 330 core
layout(location = 1) in vec3 a_Corner0;
layout(location = 2) in vec3 a_Corner1;
layout(location = 9) in vec3 a_Corner2;
layout(location = 10) in vec3 a_Corner3;
layout(location = 3) in vec4 a_Color;
layout(location = 4) in float a_Emission;
layout(location = 5) in vec4 a_Color1;
layout(location = 6) in vec4 a_Color2;
layout(location = 7) in vec4 a_Color3;
layout(location = 8) in int a_MeshKind;
uniform samplerBuffer u_MeshVertices;
uniform vec2 u_ViewportSize;
uniform bool u_TopDown;
out vec4 v_Color;
out float v_Emission;

void main()
{
    // MeshCache::SlotVertices = 60; padded triangles collapse to one point.
    vec2 a_Position = texelFetch(u_MeshVertices, a_MeshKind * 60 + gl_VertexID).xy;
    // Cached local-space mesh; placement, deformation and tint belong to each instance.
    vec3 top = mix(a_Corner0, a_Corner1, a_Position.x);
    vec3 bottom = mix(a_Corner3, a_Corner2, a_Position.x);
    vec3 projected = mix(top, bottom, a_Position.y);
    vec2 pixel = projected.xy;
    vec2 clip = pixel * 2.0 / u_ViewportSize - 1.0;
    float depth = u_TopDown ? -clamp(projected.z / 2048.0, -0.95, 0.95) : 0.0;
    gl_Position = vec4(clip.x, -clip.y, depth, 1.0);
    vec4 topColor = mix(a_Color, a_Color1, a_Position.x);
    vec4 bottomColor = mix(a_Color3, a_Color2, a_Position.x);
    v_Color = mix(topColor, bottomColor, a_Position.y);
    v_Emission = a_Emission;
}
