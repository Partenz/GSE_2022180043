#version 330 core
in vec3 vNormal;
in vec3 vColor;
in float vEmission;
uniform vec3 uLightDirection; // direction from surface toward light, world space
out vec4 FragColor;
void main() {
    vec3 n = normalize(vNormal);
    if (!gl_FrontFacing) n = -n;
    float diffuse = max(dot(n, normalize(uLightDirection)), 0.0);
    vec3 linear = vColor * (0.35 + 2.2 * diffuse + vEmission);
    vec3 mapped = linear / (vec3(1.0) + linear);
    // This example writes display gamma itself. Disable GL_FRAMEBUFFER_SRGB.
    FragColor = vec4(pow(mapped, vec3(1.0 / 2.2)), 1.0);
}
