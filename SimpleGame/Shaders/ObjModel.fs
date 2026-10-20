#version 330 core
in vec3 v_Normal;
in vec3 v_Color;
in vec3 v_Emission;
in vec3 v_Position;
uniform vec2 u_Viewport;
uniform bool u_LinearOutput;
uniform bool u_WeakSpot;
uniform bool u_FadePlayer;
uniform vec4 u_PlayerRect;
layout(location=0) out vec4 FragColor;
void main()
{
    vec3 normal=normalize(v_Normal);
    if(!gl_FrontFacing) normal=-normal;
    float light=0.36+0.64*max(dot(normal,normalize(vec3(-0.35,-0.5,1.0))),0.0);
    vec3 color=max(v_Color*light+v_Emission,vec3(0.0));
    if(u_WeakSpot && v_Position.x>5.0 && abs(v_Position.y)<3.0 && v_Position.z>7.0)
        color+=vec3(0.75,0.19,0.035);
    if(!u_LinearOutput)
    {
        color=clamp((color*(2.51*color+0.03))/(color*(2.43*color+0.59)+0.14),0.0,1.0);
        color=mix(12.92*color,1.055*pow(color,vec3(1.0/2.4))-0.055,step(vec3(0.0031308),color));
    }
    vec2 screen=vec2(gl_FragCoord.x,u_Viewport.y-gl_FragCoord.y);
    bool behindPlayer=all(greaterThanEqual(screen,u_PlayerRect.xy)) && all(lessThanEqual(screen,u_PlayerRect.zw));
    FragColor=vec4(color,u_FadePlayer && behindPlayer ? 0.22 : 1.0);
}