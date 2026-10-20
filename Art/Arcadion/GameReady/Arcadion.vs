#version 330 core
layout(location=0) in vec3 aPosition;
layout(location=1) in vec3 aNormal;
layout(location=2) in vec2 aUV;
layout(location=3) in vec4 aColor;
layout(location=4) in float aEmission;
uniform mat4 uMVP;
uniform mat3 uNormalMatrix; // transpose(inverse(mat3(model)))
out vec3 vNormal;
out vec3 vColor;
out float vEmission;
void main() {
    gl_Position = uMVP * vec4(aPosition, 1.0);
    vNormal = uNormalMatrix * aNormal;
    vColor = aColor.rgb;
    vEmission = aEmission;
}
