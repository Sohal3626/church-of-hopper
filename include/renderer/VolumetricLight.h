//
// Created by Sohal03 on 26. 11. 19..
//

#ifndef CHURCH_OF_HOPPER_VOLUMETRICLIGHTING_H
#define CHURCH_OF_HOPPER_VOLUMETRICLIGHTING_H
#include <string>
#include <glad/glad.h>

#include "renderer/ShadowMap.h"
#include "Shader.h"

class VolumetricLight {
public:
    explicit VolumetricLight(const std::string& fragPath, const std::string& vertPath);
    VolumetricLight(const VolumetricLight& v) = delete;
    VolumetricLight& operator=(const VolumetricLight& rhs) = delete;

    ~VolumetricLight();
    void render(GLuint sceneColorTexture, GLuint sceneDepthTexture,
    const glm::mat4& inverseViewProjection, const glm::vec3& cameraPos, const PointShadowMap& shadowMap,
    const glm::vec3& lightPos, const glm::vec3& lightColor, float screenBrightness = 1.0f) const;
private:
    GLuint quadVBO = 0;
    GLuint quadVAO = 0;
    Shader shader;
};


#endif //CHURCH_OF_HOPPER_VOLUMETRICLIGHTING_H