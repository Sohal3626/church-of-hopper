//
// Created by Sohal03 on 26. 11. 19..
//

#ifndef CHURCH_OF_HOPPER_VOLUMETRICLIGHTING_H
#define CHURCH_OF_HOPPER_VOLUMETRICLIGHTING_H
#include <string>
#include <glad/glad.h>

#include "Shader.h"

class VolumetricLight {
public:
    explicit VolumetricLight(const std::string& fragPath, const std::string& vertPath);
    VolumetricLight(const VolumetricLight& v) = delete;
    VolumetricLight& operator=(const VolumetricLight& rhs) = delete;

    ~VolumetricLight();
    void render(GLuint sceneColorTexture, GLuint sceneDepthTexture) const;

private:
    GLuint quadVBO = 0;
    GLuint quadVAO = 0;
    Shader shader;
};


#endif //CHURCH_OF_HOPPER_VOLUMETRICLIGHTING_H