#version 330 core
layout(location=0) in vec3 a_Position;
layout(location=1) in vec3 a_Normal;
layout(location=2) in vec4 a_Color;
layout(location=3) in vec3 a_Emission;
layout(location=4) in uvec4 a_Joints;
layout(location=5) in vec4 a_Weights;
layout(location=6) in int a_Role;
uniform samplerBuffer u_Pose;
uniform vec2 u_Viewport;
uniform vec2 u_Origin;
uniform float u_Zoom;
uniform float u_Yaw;
uniform vec3 u_Scale;
uniform vec3 u_ModelOffset;
uniform float u_Height;
uniform bool u_TopDown;
uniform bool u_UsePalette;
uniform vec4 u_Palette[4];
out vec3 v_Normal;
out vec4 v_Color;
out vec3 v_Emission;

mat4 bone(uint index)
{
    int start = int(index) * 4;
    return mat4(texelFetch(u_Pose,start), texelFetch(u_Pose,start+1),
                texelFetch(u_Pose,start+2), texelFetch(u_Pose,start+3));
}

void main()
{
    mat4 skin = bone(a_Joints.x)*a_Weights.x + bone(a_Joints.y)*a_Weights.y
              + bone(a_Joints.z)*a_Weights.z + bone(a_Joints.w)*a_Weights.w;
    vec3 p = (skin * vec4(a_Position,1)).xyz;
    mat3 basis = mat3(skin);
    vec3 n = abs(determinant(basis)) > 0.000001 ? transpose(inverse(basis))*a_Normal : a_Normal;
    // glTF Y-up, +Z forward -> game Z-up, -Y forward. Keep the authored origin.
    p = (vec3(p.x,-p.z,p.y) + u_ModelOffset) * u_Scale;
    n = vec3(n.x,-n.z,n.y) / u_Scale;
    mat2 yaw = mat2(cos(u_Yaw),sin(u_Yaw),-sin(u_Yaw),cos(u_Yaw));
    p.xy = yaw * p.xy;
    n.xy = yaw * n.xy;
    p.z += u_Height / 32.0;
    vec2 pixel = u_Origin + (u_TopDown ? p.xy*32.0 : vec2((p.x-p.y)*32.0,(p.x+p.y)*16.0-p.z*32.0)) * u_Zoom;
    float depth = u_TopDown ? -(p.z*32.0)/2048.0 : -dot(p,vec3(1,1,2))*0.002;
    gl_Position = vec4(pixel.x/u_Viewport.x*2.0-1.0, 1.0-pixel.y/u_Viewport.y*2.0, clamp(depth,-0.95,0.95), 1);
    v_Normal = n;
    v_Color = u_UsePalette && a_Role >= 0 && a_Role < 4 ? u_Palette[a_Role] : a_Color;
    v_Emission = a_Emission;
}
