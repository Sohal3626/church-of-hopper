#version 410 core

in vec3 FragPos;
in vec3 Normal;

out vec4 FragColor;

struct Material {
    vec3 diffuse;
    vec3 emission;
};

uniform Material material;

uniform vec3 lightColor;
uniform float lightIntensity;
uniform float glassTransmittance;
uniform vec3 viewPos;

const float kF0 = 0.04;

void main() {
    vec3 N = normalize(Normal);

    const float bumpFrequency = 35.0;
    const float bumpStrength = 0.04; // 0.12 -> 0.04로 완화

    vec3 p = FragPos * bumpFrequency;
    vec3 bump = vec3(
        sin(p.y + sin(p.z)),
        sin(p.z + sin(p.x)),
        sin(p.x + sin(p.y))
    );
    bump -= N * dot(N, bump);
    N = normalize(N + bump * bumpStrength);

    vec3 V = normalize(viewPos - FragPos);
    vec3 L = normalize(vec3(0.5, 1.0, 0.3));

    float cosTheta = clamp(abs(dot(N, V)), 0.0, 1.0);
    float fresnel = kF0 + (1.0 - kF0) * pow(1.0 - cosTheta, 5.0);

    vec3 H = normalize(L + V);
    float spec = pow(max(dot(N, H), 0.0), 256.0);
    vec3 specular = lightColor * lightIntensity * spec * 1.5;

    vec3 R = reflect(-V, N);
    float skyGradient = clamp(R.y * 0.5 + 0.5, 0.0, 1.0);
    vec3 envReflection = mix(vec3(0.05, 0.08, 0.12), vec3(1.0, 1.0, 1.0), skyGradient);

    vec3 glassTint = material.diffuse * lightColor * lightIntensity * 0.45;
    vec3 emission = material.emission * 0.35;

    vec3 edgeHighlight = envReflection * pow(fresnel, 0.7) * 1.5;

    vec3 color = glassTint + edgeHighlight + specular + emission;

    float baseOpacity = mix(0.7, 0.65, 1.0 - clamp(glassTransmittance, 0.0, 1.0));
    float fresnelAlpha = pow(fresnel, 0.65) * 0.85;

    float alpha = clamp(baseOpacity + fresnelAlpha + spec, 0.22, 1.0);

    FragColor = vec4(color, alpha);
}