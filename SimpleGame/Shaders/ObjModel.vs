#version 330 core
layout(location=0) in vec3 a_Position;
layout(location=1) in vec3 a_Normal;
layout(location=2) in vec3 a_Color;
layout(location=3) in vec3 a_Emission;
uniform vec2 u_Viewport;
uniform vec2 u_Origin;
uniform float u_Scale;
uniform float u_DepthScale;
uniform float u_Time;
uniform float u_Zoom;
uniform int u_Quest;
uniform bool u_Flying;
uniform bool u_Dead;
uniform bool u_TopDown;
out vec3 v_Normal;
out vec3 v_Color;
out vec3 v_Emission;
out vec3 v_Position;
void main()
{
    vec3 p=a_Position;
    vec3 normal=a_Normal;
    // The supplied OBJ has no rig; this is a gentle procedural flight flex.
    float weight=smoothstep(7.0,16.0,abs(p.y))*smoothstep(5.0,9.0,p.z);
    float bend=u_Flying && !u_Dead ? 0.045*sin(u_Time*1.8) : 0.0;
    p.z+=abs(p.y)*weight*bend;
    normal.y-=sign(p.y)*weight*bend*normal.z;
    if(u_Dead) { p.z*=0.23; normal.z/=0.23; }
    float lift=u_Flying && !u_Dead ? 80.0+4.0*sin(u_Time*2.0) : 0.0;
    vec2 local=(u_TopDown ? p.xy : vec2((p.x-p.y)*0.82,(p.x+p.y)*0.35-p.z))*u_Scale;
    vec2 pixel=u_Origin+local-vec2(0.0,u_TopDown ? 0.0 : lift*u_Zoom);
    vec2 clip=pixel*2.0/u_Viewport-1.0;
    float depth=u_TopDown ? -clamp((p.z*u_Scale/u_Zoom+lift)/2048.0,-0.95,0.95)
                         : clamp(-dot(p,vec3(1.0,1.0,0.7))*u_DepthScale,-0.95,0.95);
    gl_Position=vec4(clip.x,-clip.y,depth,1.0);
    v_Normal=normalize(normal);
    v_Color=u_Quest>=38 ? mix(a_Color,vec3(0.60,0.56,0.45),0.85) : a_Color;
    v_Emission=u_Dead ? vec3(0.0) : a_Emission;
    v_Position=p;
}
