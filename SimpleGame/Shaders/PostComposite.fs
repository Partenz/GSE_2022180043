#version 330 core
in vec2 v_UV;
layout(location = 0) out vec4 FragColor;
uniform sampler2D u_Scene;
uniform sampler2D u_Bloom;
uniform sampler2D u_WideBloom;
uniform sampler2D u_BlurredScene;
uniform float u_Exposure;
uniform bool u_ToneMapping;
uniform float u_BloomStrength;
uniform float u_VignetteStrength;
uniform float u_EdgeBlurStrength;

vec3 filmic(vec3 x)
{
    return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0);
}

vec3 toSRGB(vec3 linearColor)
{
    return mix(12.92 * linearColor,
               1.055 * pow(linearColor, vec3(1.0 / 2.4)) - 0.055,
               step(vec3(0.0031308), linearColor));
}

void main()
{
    // Normalized elliptical distance keeps the sharp center stable when resizing.
    float radius = length((v_UV - 0.5) * 2.0);
    float edge = smoothstep(0.55, 1.30, radius);
    vec3 color = texture(u_Scene, v_UV).rgb;
    color = mix(color, texture(u_BlurredScene, v_UV).rgb, edge * u_EdgeBlurStrength);
    vec3 bloom = texture(u_Bloom, v_UV).rgb * 0.65 + texture(u_WideBloom, v_UV).rgb * 0.35;
    color += bloom * u_BloomStrength;
    color = max(color * u_Exposure, vec3(0.0));
    color = u_ToneMapping ? filmic(color) : clamp(color, 0.0, 1.0);
    color *= 1.0 - u_VignetteStrength * smoothstep(0.35, 1.35, radius);
    // Output is SDR/sRGB. This is HDR scene processing, not an HDR monitor swapchain.
    FragColor = vec4(toSRGB(color), 1.0);
}
