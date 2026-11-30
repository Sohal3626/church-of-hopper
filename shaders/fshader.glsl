#version 410 core
out vec4 FragColor;

in vec3 FragPos;
in vec3 Normal;
in vec2 TexCoords;

uniform sampler2D texture_diffuse;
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
        return vec3(0.0);   // no glass in this direction -> not light from the window

    float normalizedDistance = distanceToLight / shadowFarPlane;
    if (normalizedDistance <= glass.a)
        return vec3(1.0);   // surface is between light and glass -> light has not passed the glass yet

    return glass.rgb;       // light that passed the glass: tau * Kd
}

void main() {
    // Ambient
    float ambientStrength = 0.3;
    vec3 ambient = ambientStrength * vec3(1.0);

    // Diffuse
    vec3 norm = normalize(Normal);
    vec3 fromLight = FragPos - lightPos;
    float distanceToLight = length(fromLight);
    vec3 lightDir = -fromLight / max(distanceToLight, 0.0001);
    float diff = max(dot(norm, lightDir), 0.0);

    // L_result = L_d * T * V  (how_it_works.md, step 3)
    vec3 transmittance = lightTransmittance(fromLight, distanceToLight);
    vec3 diffuse = diff * lightColor * lightIntensity * transmittance;

    vec4 texColor = texture(texture_diffuse, TexCoords);
    float visibility = lightVisibility(fromLight, distanceToLight, diff);
    vec3 result = (ambient + visibility * diffuse) * texColor.rgb;
    FragColor = vec4(result, texColor.a);
}
