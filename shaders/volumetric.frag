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

const int STEP_COUNT = 128;
const float SCATTERING = 1.00;
const float EXTINCTION = 0.2;
const float MAX_DISTANCE = 200.0;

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

void main() {
    vec3 color = texture(sceneColor, TexCoords).rgb;
    float depth = texture(sceneDepth, TexCoords).r;

    vec3 worldPos = reconstructWorldPosition(TexCoords, depth);
    vec3 ray = worldPos - cameraPos;
    vec3 rayDir = normalize(ray);

    float rayLength = min(length(ray), MAX_DISTANCE);
    float stepSize = rayLength / float(STEP_COUNT);

    vec3 scattering = vec3(0.0);
    float transmittance = 1.0;

    for (int i = 0; i < STEP_COUNT; i++) {
        float t = (float(i) + 0.5) * stepSize;
        vec3 samplePos = cameraPos + rayDir * t;

        float visibility = getVisibility(samplePos);
        float distanceToLight = length(samplePos - lightPos);
        float attenuation = 1.0 / (1.0 + 0.05 * distanceToLight * distanceToLight);

        scattering += lightColor * visibility * attenuation * SCATTERING * transmittance * stepSize;
        transmittance *= exp(-EXTINCTION * stepSize);
    }

    FragColor = vec4(color * transmittance + scattering, 1.0);
}