#version 410 core
// Coloured Shadow Mapping - transmission cube map pass (PointShadowMap::renderTransmission)
//
// Renders ONLY the stained-glass mesh from the light into 6 cube faces and keeps,
// per direction, the glass fragment closest to the light:
//   RGB = T_g = tau * Kd                       (colour of light after passing the glass)
//   A   = distance(light, glass) / shadowFarPlane  (used to test "is the surface behind the glass?")
// Directions without glass keep the clear value (0, 0, 0, 0).
//
// Vertex stage: shaders/shadow_depth.vert (outputs worldPosition). See docs/color_shadow.md.

in vec3 worldPosition;

struct Material {
    vec3 diffuse;   // MTL Kd of the glass piece (set per SubMesh by Renderer::draw)
};
uniform Material material;

uniform vec3 lightPos;
uniform float shadowFarPlane;
uniform float glassTransmittance;   // tau (PointShadowMap::kGlassTransmittance)

out vec4 FragColor;

void main() {
    vec3 transmitted = glassTransmittance * material.diffuse;
    float glassDistance = length(worldPosition - lightPos) / shadowFarPlane;
    // A = 0 means "no glass", so keep a small minimum for glass very close to the light.
    FragColor = vec4(transmitted, max(glassDistance, 1e-4));
}
