#version 410 core
// Stained-glass surface shader (rose_window.obj)
//
// The light sits OUTSIDE, behind the window, so the glass seen from inside the
// church shows the light that passes through it:
//   transmitted = tau * Kd * lightColor * lightIntensity
// This is the same tau * Kd used for the coloured shadow on the floor (fshader.glsl),
// so the glass and its projected pattern match. Lead came (Kd ~ 0.02) stays dark.
// See docs/color_shadow.md.

struct Material {
    vec3 diffuse;    // MTL Kd: glass colour
    vec3 emission;   // MTL Ke: team-defined emissive colour (kept as a weak extra term)
};

uniform Material material;
uniform vec3 lightColor;
uniform float lightIntensity;
uniform float glassTransmittance;   // tau (PointShadowMap::kGlassTransmittance)

out vec4 FragColor;

const float kGlassAmbient = 0.15;   // keeps the glass from going fully black
const float kEmissionScale = 0.25;  // how much of the MTL Ke is kept

void main() {
    vec3 transmitted = glassTransmittance * material.diffuse * lightColor * lightIntensity;
    vec3 color = transmitted
               + kGlassAmbient * material.diffuse
               + kEmissionScale * material.emission;
    FragColor = vec4(color, 1.0);
}
