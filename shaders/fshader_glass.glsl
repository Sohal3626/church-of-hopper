
#version 410 core

in vec3 FragPos;
in vec3 Normal;

out vec4 FragColor;

struct Material {
    vec3 diffuse;
    vec3 emission;
};

uniform Material material;

uniform vec3 lightPos;
uniform vec3 lightColor;
uniform float lightIntensity;
uniform float glassTransmittance;
uniform vec3 viewPos;
uniform float ambientIntensity;

const float kF0 = 0.04;

void main() {
    vec3 N = normalize(Normal);
    vec3 V = normalize(viewPos - FragPos);
    vec3 toLight = lightPos - FragPos;
    float d = length(toLight);
    vec3 L = toLight / max(d, 0.0001);

    float attenuation = 1.0 / max(d * d, 0.0001);
    float mediumT = exp(-0.03 * d);

    vec3 incomingLight = lightColor * lightIntensity * attenuation * mediumT;

    // 법선이 관찰자를 향하도록 보정
    if (dot(N, V) < 0.0)
        N = -N;

    // Procedural surface bump
    const float bumpFrequency = 35.0;
    const float bumpStrength = 0.06;

    vec3 p = FragPos * bumpFrequency;

    vec3 bump = vec3(
        sin(p.y + sin(p.z)),
        sin(p.z + sin(p.x)),
        sin(p.x + sin(p.y))
    );

    bump -= N * dot(N, bump);
    N = normalize(N + bump * bumpStrength);

    // Fresnel
    float cosTheta = clamp(dot(N, V), 0.0, 1.0);

    float fresnel =
        kF0 + (1.0 - kF0)
        * pow(1.0 - cosTheta, 5.0);

    // Backlighting
    float backLight = max(dot(-N, L), 0.0);

    float tau = clamp(
        glassTransmittance, 0.0, 1.0
    );

    // 유리를 통과하는 색상광
    vec3 transmission = material.diffuse * incomingLight * tau * (1.0 - fresnel) * backLight * 0.5;
    // 표면의 불균일한 밝기
    float variation = 0.90 + 0.10 * sin(p.x + sin(p.y) + sin(p.z));

    transmission *= variation;

    // Environment reflection
    vec3 R = reflect(-V, N);

    float skyGradient =
        clamp(R.y * 0.5 + 0.5, 0.0, 1.0);

    vec3 envReflection = mix(
        vec3(0.05, 0.08, 0.12),
        vec3(0.8, 0.9, 1.0),
        skyGradient
    );

    vec3 reflection =
        envReflection * fresnel * 0.6;

    // 전면에서만 직접 정반사 적용
    vec3 H = normalize(L + V);

    float spec = pow(
        max(dot(N, H), 0.0), 128.0
    );

    spec *= max(dot(N, L), 0.0);

    vec3 specular = incomingLight * spec * fresnel * 0.05;

    // Ambient + emission
    vec3 ambient = material.diffuse * 0.08;
    vec3 emission = material.emission * 0.15;

    vec3 Ht = normalize(V - L);

    float transmissionSpec = pow(
        max(dot(N, Ht), 0.0),
        64.0
    );

    transmissionSpec *= backLight;

    vec3 transmissionHighlight = incomingLight * material.diffuse * transmissionSpec * tau * (1.0 - fresnel) * 0.05;

    vec3 color = transmission + specular + transmissionHighlight + (reflection + ambient + emission) * ambientIntensity;

    float baseOpacity = mix(0.98, 0.65, tau);

    float alpha = mix(
        baseOpacity, 1.0, fresnel
    );

    FragColor = vec4(color, alpha);
}
