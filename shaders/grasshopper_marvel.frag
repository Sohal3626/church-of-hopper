
#version 410 core
out vec4 FragColor;

in vec3 FragPos;
in vec3 Normal;
in vec2 TexCoords;

uniform samplerCubeShadow shadowMap;
uniform vec3 lightPos;
uniform vec3 viewPos;
uniform float shadowFarPlane;

// Coloured Shadow Mapping (docs/color_shadow.md)
uniform samplerCube transmissionMap;  // unit 4: RGB = tau * Kd, A = distance(light, glass) / far
uniform int useTransmission;          // 0: no transmission map, T = 1 (plain white light)
uniform vec3 lightColor;              // light colour before the glass
uniform float lightIntensity;         // light intensity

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
        return vec3(0.0);

    float normalizedDistance = distanceToLight / shadowFarPlane;
    if (normalizedDistance <= glass.a)
        return vec3(1.0);

    return glass.rgb;
}

// Procedural marble veins
vec3 marbleColor(vec3 pos) {
    const float frequency = 25.0;
    vec3 p = pos * frequency;

    float distortion = sin(p.y * 0.7) + 0.5 * sin(p.z * 1.7);
    float vein = sin(p.x + p.y * 0.5 + distortion * 2.5);
    vein = pow(1.0 - abs(vein), 10.0);

    vec3 baseColor = vec3(0.92, 0.90, 0.87);
    vec3 veinColor = vec3(0.35, 0.38, 0.42);

    return mix(baseColor, veinColor, vein * 0.65);
}

void main() {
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
    vec3 diffuse = diff * lightColor * lightIntensity * transmittance;

    float visibility = lightVisibility(fromLight, distanceToLight, diff);

    // Marble surface
    vec3 albedo = marbleColor(FragPos);
    vec3 viewDir = normalize(viewPos - FragPos);

    // Fresnel reflection
    float cosTheta = max(dot(norm, viewDir), 0.0);
    float fresnel = 0.04 + 0.96 * pow(1.0 - cosTheta, 5.0);

    // Direct specular
    vec3 halfwayDir = normalize(lightDir + viewDir);
    float spec = pow(max(dot(norm, halfwayDir), 0.0), 96.0);
    vec3 specular = spec * diff * lightColor * lightIntensity * transmittance * 0.8;

    // Fill light specular
    vec3 fillHalfway = normalize(fillDir + viewDir);
    float fillSpec = pow(max(dot(norm, fillHalfway), 0.0), 96.0);
    vec3 fillSpecular = fillSpec * fillDiff * fillColor * fillIntensity * 0.8;

    // Approximate environment reflection
    vec3 reflectionDir = reflect(-viewDir, norm);
    float reflectionFactor = reflectionDir.y * 0.5 + 0.5;
    vec3 environment = mix(vec3(0.08), vec3(0.45), reflectionFactor);
    vec3 reflection = environment * fresnel * 0.5;

    vec3 result = (ambient + fill + visibility * diffuse) * albedo;
    result += visibility * specular + fillSpecular + reflection;

    FragColor = vec4(result, 1.0);
}
