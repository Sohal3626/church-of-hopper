#version 410 core
out vec4 FragColor;

in vec3 FragPos;
in vec3 Normal;
in vec2 TexCoords;

struct Material {
    vec3 ambient;
    vec3 diffuse;
    vec3 specular;
    vec3 emission;
    float shininess;
    float dissolve;
    float opticalDensity;
    int illumination;
};

uniform sampler2D texture_diffuse;
uniform bool useTexture;
uniform Material material;

uniform samplerCubeShadow shadowMap;
uniform vec3 lightPos;
uniform vec3 viewPos;
uniform float shadowFarPlane;

uniform vec3 ambientColor;
uniform float ambientIntensity;
uniform float emissionIntensity;

// Coloured Shadow Mapping (docs/color_shadow.md)
uniform samplerCube transmissionMap;  // unit 4: RGB = tau * Kd, A = distance(light, glass) / far
uniform int useTransmission;          // 0: no transmission map, T = 1 (plain white light)
uniform vec3 lightColor;              // light colour before the glass
uniform float lightIntensity;         // light intensity

// 라이터 / 촛불 근거리 점광원 유니폼
uniform bool torchLit;
uniform vec3 torchPos;
uniform vec3 torchColor;
uniform float torchIntensity;

// Visibility V: is the point occluded by opaque geometry? (0 = shadow, 1 = lit)
float lightVisibility(vec3 fromLight, float distanceToLight, float diffuseFactor) {
    if (distanceToLight >= shadowFarPlane || diffuseFactor <= 0.0)
        return 1.0;

    float bias = max(0.045 * (1.0 - diffuseFactor), 0.012);
    float referenceDepth = (distanceToLight - bias) / shadowFarPlane;
    return texture(shadowMap, vec4(fromLight, referenceDepth));
}

// Transmittance T: colour of the glass the light passed through before reaching this point
vec3 lightTransmittance(vec3 fromLight, float distanceToLight) {
    if (useTransmission == 0)
        return vec3(1.0);

    vec4 glass = texture(transmissionMap, fromLight);
    if (glass.a <= 0.0)
        return vec3(0.0);   // no glass in this direction -> not light from the window

    float normalizedDistance = distanceToLight / shadowFarPlane;
    if (normalizedDistance <= glass.a)
        return vec3(1.0);   // surface is between light and glass -> light has not passed the glass yet

    return glass.rgb;       // light that passed the glass: tau * Kd
}

void main() {
    vec3 baseColor = material.diffuse;
    float alpha = material.dissolve;
    if (useTexture) {
        vec4 texColor = texture(texture_diffuse, TexCoords);
        baseColor = texColor.rgb;
        alpha *= texColor.a;
    }

    // d 0.0인 꺼진 양초 불꽃 서브메시는 렌더링에서 제외
    if (alpha <= 0.01) discard;

    vec3 norm = normalize(Normal);

    vec3 skyColor = vec3(1.0, 1.0, 1.0);
    float skyIntensity = 0.8;

    vec3 groundColor = vec3(1.0, 1.0, 1.0);
    float groundIntensity = 0.8;

    vec3 fillColor = vec3(1.0, 1.0, 1.0);
    float fillIntensity = 0.6;
    vec3 fillDir = normalize(vec3(0.5, 1.0, 0.5));

    float hemi = norm.y * 0.5 + 0.5;
    vec3 ambient = mix(groundColor * groundIntensity, skyColor * skyIntensity, hemi);

    float fillDiff = max(dot(norm, fillDir), 0.0);
    vec3 fill = fillDiff * fillColor * fillIntensity;

    vec3 fromLight = FragPos - lightPos;
    float distanceToLight = length(fromLight);
    vec3 lightDir = -fromLight / max(distanceToLight, 0.0001);
    float diff = max(dot(norm, lightDir), 0.0);

    vec3 transmittance = lightTransmittance(fromLight, distanceToLight);

    float attenuation = 1.0 / max(distanceToLight * distanceToLight, 0.0001);
    float mediumT = exp(-0.03 * distanceToLight);

    vec3 incomingLight = lightColor * lightIntensity * transmittance * attenuation * mediumT;
    vec3 diffuse = diff * incomingLight;

    vec3 specular = vec3(0.0);
    if (diff > 0.0 && material.shininess > 0.0) {
        vec3 viewDir = normalize(viewPos - FragPos);
        vec3 halfwayDir = normalize(lightDir + viewDir);
        float spec = pow(max(dot(norm, halfwayDir), 0.0), material.shininess);
        specular = spec * material.specular * incomingLight;
    }

    float visibility = lightVisibility(fromLight, distanceToLight, diff);

    vec3 result = ((ambient + fill) * ambientColor * ambientIntensity + visibility * diffuse)
                * baseColor + visibility * specular + material.emission * emissionIntensity;

    // 라이터 또는 촛불이 켜져 있을 때 따뜻한 근거리 조명 합산
    if (torchLit) {
    vec3 toTorch = torchPos - FragPos;
    float distTorch = length(toTorch);
    vec3 torchDir = toTorch / max(distTorch, 0.0001);
    float diffTorch = max(dot(norm, torchDir), 0.0);
    float torchAttenuation = 1.0 / (1.0 + 0.9 * distTorch + 2.2 * distTorch * distTorch);
    result += diffTorch * torchColor * torchIntensity * torchAttenuation * baseColor;
}

    FragColor = vec4(result, alpha);
}