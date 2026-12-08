#version 450

// Cook-Torrance GGX PBR with a single directional light and hemispheric
// ambient. The render target is sRGB, so no manual gamma is applied.

layout(location = 0) in vec3 vWorldPosition;
layout(location = 1) in vec3 vNormal;
layout(location = 2) in vec2 vUv;
layout(location = 3) in vec4 vTangent;
layout(location = 4) in vec4 vColor;
layout(location = 5) in vec4 vMaterial;

layout(set = 0, binding = 0) uniform CameraUbo {
    mat4 viewProj;
    vec4 cameraPosition;
    vec4 lightDirection;
    vec4 lightColor;
    vec4 ambient;
} ubo;

layout(location = 0) out vec4 outColor;

const float PI = 3.14159265359;

float distributionGGX(vec3 N, vec3 H, float roughness) {
    float a = roughness * roughness;
    float a2 = a * a;
    float NdotH = max(dot(N, H), 0.0);
    float NdotH2 = NdotH * NdotH;
    float denominator = (NdotH2 * (a2 - 1.0) + 1.0);
    return a2 / max(PI * denominator * denominator, 1e-6);
}

float geometrySchlickGGX(float NdotV, float roughness) {
    float r = roughness + 1.0;
    float k = (r * r) / 8.0;
    return NdotV / (NdotV * (1.0 - k) + k);
}

float geometrySmith(vec3 N, vec3 V, vec3 L, float roughness) {
    return geometrySchlickGGX(max(dot(N, V), 0.0), roughness) *
           geometrySchlickGGX(max(dot(N, L), 0.0), roughness);
}

vec3 fresnelSchlick(float cosTheta, vec3 F0) {
    return F0 + (1.0 - F0) * pow(clamp(1.0 - cosTheta, 0.0, 1.0), 5.0);
}

void main() {
    vec3 N = normalize(vNormal);
    if (!gl_FrontFacing) N = -N;
    vec3 V = normalize(ubo.cameraPosition.xyz - vWorldPosition);
    vec3 L = normalize(-ubo.lightDirection.xyz);
    vec3 H = normalize(V + L);

    vec3 albedo = pow(vColor.rgb, vec3(2.2)); // author colors in sRGB
    float metallic = clamp(vMaterial.x, 0.0, 1.0);
    float roughness = clamp(vMaterial.y, 0.04, 1.0);

    vec3 F0 = mix(vec3(0.04), albedo, metallic);
    vec3 radiance = ubo.lightColor.rgb * ubo.lightDirection.w;

    float NDF = distributionGGX(N, H, roughness);
    float G = geometrySmith(N, V, L, roughness);
    vec3 F = fresnelSchlick(max(dot(H, V), 0.0), F0);

    vec3 numerator = NDF * G * F;
    float denominator = 4.0 * max(dot(N, V), 0.0) * max(dot(N, L), 0.0) + 1e-4;
    vec3 specular = numerator / denominator;

    vec3 kS = F;
    vec3 kD = (vec3(1.0) - kS) * (1.0 - metallic);
    float NdotL = max(dot(N, L), 0.0);
    vec3 direct = (kD * albedo / PI + specular) * radiance * NdotL;

    // Hemispheric ambient: sky above, ground bounce below.
    vec3 skyAmbient = ubo.ambient.rgb;
    vec3 groundAmbient = ubo.ambient.rgb * vec3(0.45, 0.4, 0.35);
    vec3 ambient = mix(groundAmbient, skyAmbient, N.y * 0.5 + 0.5) * albedo;

    vec3 color = direct + ambient;
    color = color / (color + vec3(1.0)); // Reinhard tone mapping
    outColor = vec4(color, vColor.a);
}
