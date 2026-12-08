#version 450

// Colored line vertex shader: grid, axes, selection boxes and gizmos.

layout(location = 0) in vec3 inPosition;
layout(location = 1) in vec4 inColor;

layout(set = 0, binding = 0) uniform CameraUbo {
    mat4 viewProj;
    vec4 cameraPosition;
    vec4 lightDirection;
    vec4 lightColor;
    vec4 ambient;
} ubo;

layout(location = 0) out vec4 vColor;

void main() {
    vColor = inColor;
    gl_Position = ubo.viewProj * vec4(inPosition, 1.0);
}
