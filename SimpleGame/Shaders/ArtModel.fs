#version 330 core
in vec3 v_Normal;
in vec4 v_Color;
in vec3 v_Emission;
uniform bool u_Linear;
uniform float u_Opacity;
out vec4 o_Color;
void main()
{
    vec3 n = v_Normal / max(length(v_Normal),0.00001);
    float lighting = 0.48 + 0.52*max(dot(n,normalize(vec3(-0.35,-0.5,1))),0.0);
    vec3 color = v_Color.rgb*lighting + v_Emission;
    if (!u_Linear)
    {
        color = color/(vec3(1)+color);
        color = mix(color*12.92,1.055*pow(color,vec3(1.0/2.4))-0.055,step(vec3(0.0031308),color));
    }
    o_Color = vec4(color,v_Color.a*u_Opacity);
}
