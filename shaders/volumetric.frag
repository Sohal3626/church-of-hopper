#version 410 core

in vec2 TexCoords;
out vec4 FragColor;

uniform sampler2D sceneColor;
uniform sampler2D sceneDepth;
uniform samplerCubeShadow shadowMap;

uniform mat4 inverseViewProjection;
uniform vec3 cameraPos;
uniform vec3 lightPos;
uniform float shadowFarPlane;
uniform vec3 lightColor;
uniform float screenBrightness;
uniform float lightIntensity;

// Coloured Shadow Mapping (docs/color_shadow.md): set by PointShadowMap::bind()/applyUniforms()
uniform samplerCube transmissionMap;  // unit 4: RGB = tau * Kd, A = distance(light, glass) / far
uniform int useTransmission;          // 0: plain lightColor shafts (previous behaviour)

const float PI = 3.14159265359;

const int STEP_COUNT = 128;
const float MAX_DISTANCE = 200.0;

const float SIGMA_S = 0.025;
const float SIGMA_A = 0.005;
const float SIGMA_T = SIGMA_S + SIGMA_A;
const float VOLUMETRIC_GAIN = 5.0;
const float PHASE = 1.0 / (4.0 * PI);

vec3 reconstructWorldPosition(vec2 uv, float depth) {
    vec4 ndc = vec4(uv * 2.0 - 1.0, depth * 2.0 - 1.0, 1.0);
    vec4 world = inverseViewProjection * ndc;
    return world.xyz / world.w;
}

float getVisibility(vec3 position) {
    vec3 lightToSample = position - lightPos;
    float distanceToLight = length(lightToSample);

    if (distanceToLight >= shadowFarPlane)
        return 0.0;

    float depth = distanceToLight / shadowFarPlane;
    return texture(shadowMap, vec4(lightToSample, depth - 0.001));
}

// Colour of the glass the light passed through before reaching this air sample
// (same rule as lightTransmittance() in fshader.glsl)
vec3 getGlassTransmittance(vec3 lightToSample, float distanceToLight) {
    if (useTransmission == 0)
        return vec3(1.0);

    // Called inside the march loop (non-uniform control flow): sample mip 0 explicitly.
    vec4 glass = textureLod(transmissionMap, lightToSample, 0.0);
    if (glass.a <= 0.0)
        return vec3(0.0);   // no glass in this direction
    if (distanceToLight / shadowFarPlane <= glass.a)
        return vec3(1.0);   // sample is between light and glass
    return glass.rgb;       // light that passed the glass
}

void main() {
    vec3 color = texture(sceneColor, TexCoords).rgb;
    float depth = texture(sceneDepth, TexCoords).r;

    vec3 worldPos = reconstructWorldPosition(TexCoords, depth);
    vec3 ray = worldPos - cameraPos;

    float rayLength = min(length(ray), MAX_DISTANCE);
    vec3 rayDir = normalize(ray);

    float stepSize = rayLength / float(STEP_COUNT);

    vec3 scattering = vec3(0.0);

    for (int i = 0; i < STEP_COUNT; i++) {
        float t = (float(i) + 0.5) * stepSize;
        vec3 samplePos = cameraPos + rayDir * t;
        float visibility = getVisibility(samplePos);

        if (visibility <= 0.0) continue;

        vec3 lightToSample = samplePos - lightPos;
        float d = length(lightToSample);

        vec3 glassColor = getGlassTransmittance(lightToSample, d);

        // Point light inverse-square attenuation
        float attenuation = 1.0 / max(d * d, 0.0001);

        // Transmittance: light -> sample
        float lightT = exp(-SIGMA_T * d);

        // Transmittance: sample -> camera
        float viewT = exp(-SIGMA_T * t);

        // Incident light
        vec3 incidentLight = lightColor * 10000.0 * glassColor * visibility * attenuation * lightT;

        // Single scattering integration
        scattering += incidentLight * SIGMA_S * PHASE * viewT * stepSize;
}

     float sceneT = exp(-SIGMA_T * rayLength);

    vec3 hdr = color * sceneT + scattering * VOLUMETRIC_GAIN;
    const float exposure = 1.0;
    vec3 mapped = vec3(1.0) - exp(-hdr * exposure);

    FragColor = vec4(mapped * screenBrightness, 1.0);
}