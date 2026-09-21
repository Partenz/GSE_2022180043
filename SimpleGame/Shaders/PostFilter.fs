#version 330 core
in vec2 v_UV;
layout(location = 0) out vec4 FragColor;
uniform sampler2D u_Source;
uniform int u_Mode; // 0: bright extraction/downsample; 1: Gaussian blur; 2: scene downsample
uniform vec2 u_Direction;
uniform float u_Threshold;

vec3 extractBright(vec3 color)
{
    float brightness = max(max(color.r, color.g), color.b);
    // Start the knee above the threshold: ordinary (<= 1) surfaces do not glow.
    float knee = max(u_Threshold * 0.25, 0.0001);
    float soft = clamp(brightness - u_Threshold, 0.0, 2.0 * knee);
    soft = soft * soft / (4.0 * knee);
    return color * max(brightness - u_Threshold - knee, soft) / max(brightness, 0.0001);
}

void main()
{
    vec3 result;
    if (u_Mode == 1)
    {
        // Paired bilinear samples approximate a 9-tap separable Gaussian.
        result = texture(u_Source, v_UV).rgb * 0.2270270270;
        result += texture(u_Source, v_UV + u_Direction * 1.3846153846).rgb * 0.3162162162;
        result += texture(u_Source, v_UV - u_Direction * 1.3846153846).rgb * 0.3162162162;
        result += texture(u_Source, v_UV + u_Direction * 3.2307692308).rgb * 0.0702702703;
        result += texture(u_Source, v_UV - u_Direction * 3.2307692308).rgb * 0.0702702703;
    }
    else
    {
        vec2 texel = 1.0 / vec2(textureSize(u_Source, 0));
        result = vec3(0.0);
        for (int y = -1; y <= 1; y += 2)
        {
            for (int x = -1; x <= 1; x += 2)
            {
                vec3 sampleColor = texture(u_Source, v_UV + vec2(x, y) * texel * 0.5).rgb;
                // Extract before averaging so small flames survive downsampling.
                result += (u_Mode == 0 ? extractBright(sampleColor) : sampleColor) * 0.25;
            }
        }
    }
    FragColor = vec4(result, 1.0);
}
