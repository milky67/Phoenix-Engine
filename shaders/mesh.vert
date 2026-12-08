#version 450

// Mesh vertex shader: transforms into world/clip space and forwards
// shading attributes for the PBR fragment shader.

layout(location = 0) in vec3 inPosition;
layout(location = 1) in vec3 inNormal;
layout(location = 2) in vec2 inUv;
layout(location = 3) in vec4 inTangent;

layout(set = 0, binding = 0) uniform CameraUbo {
    mat4 viewProj;
    vec4 cameraPosition;
    vec4 lightDirection;
    vec4 lightColor;
    vec4 ambient;
} ubo;

layout(push_constant) uniform Push {
    mat4 model;
    vec4 color;
    vec4 material; // x metallic, y roughness
} pc;

layout(location = 0) out vec3 vWorldPosition;
layout(location = 1) out vec3 vNormal;
layout(location = 2) out vec2 vUv;
layout(location = 3) out vec4 vTangent;
layout(location = 4) out vec4 vColor;
layout(location = 5) out vec4 vMaterial;

void main() {
    vec4 world = pc.model * vec4(inPosition, 1.0);
    vWorldPosition = world.xyz;
    // Inverse-transpose of the upper 3x3 for non-uniform scale.
    mat3 normalMatrix = mat3(transpose(inverse(pc.model)));
    vNormal = normalMatrix * inNormal;
    vTangent = vec4(mat3(pc.model) * inTangent.xyz, inTangent.w);
    vUv = inUv;
    vColor = pc.color;
    vMaterial = pc.material;
    gl_Position = ubo.viewProj * world;
}
