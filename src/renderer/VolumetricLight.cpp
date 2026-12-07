//
// Created by Sohal03 on 26. 11. 19..
//
#include "../include/renderer/VolumetricLight.h"

#include "camera/Camera.h"
#include "camera/Camera.h"
#include "camera/Camera.h"
#include "camera/Camera.h"
#include "camera/Camera.h"
#include "camera/Camera.h"

using namespace std;
using namespace glm;

VolumetricLight::VolumetricLight(const string& vertPath, const string& fragPath)
:shader(vertPath,fragPath) {
constexpr float vertices[] = {
        // Position    // UV
        -1.f, -1.f,     0.f, 0.f,
         1.f, -1.f,     1.f, 0.f,
         1.f,  1.f,     1.f, 1.f,

        -1.f, -1.f,     0.f, 0.f,
         1.f,  1.f,     1.f, 1.f,
        -1.f,  1.f,     0.f, 1.f
    };

    glGenVertexArrays(1, &quadVAO);
    glGenBuffers(1, &quadVBO);

    glBindVertexArray(quadVAO);
    glBindBuffer(GL_ARRAY_BUFFER, quadVBO);

    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);
    glVertexAttribPointer(
        0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), static_cast<void*>(0)
    );
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(
        1, 2, GL_FLOAT, GL_FALSE,
        4 * sizeof(float), reinterpret_cast<void*>(2 * sizeof(float))
    );
    glEnableVertexAttribArray(1);
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

VolumetricLight::~VolumetricLight() {
    glDeleteVertexArrays(1, &quadVAO);
    glDeleteBuffers(1, &quadVBO);
}

void VolumetricLight::render(const GLuint sceneColorTexture, const GLuint sceneDepthTexture,
    const mat4& inverseViewProjection, const vec3& cameraPos, const PointShadowMap& shadowMap,
    const vec3& lightPos, const vec3& lightColor, const float screenBrightness) const {

    glDisable(GL_DEPTH_TEST);

    shader.use();

    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D, sceneColorTexture);
    shader.setInt("sceneColor", 2);

    glActiveTexture(GL_TEXTURE3);
    glBindTexture(GL_TEXTURE_2D, sceneDepthTexture);
    shader.setInt("sceneDepth", 3);

    shader.setMat4("inverseViewProjection", inverseViewProjection);
    shader.setVec3("cameraPos", cameraPos);

    shader.setVec3("lightColor", lightColor);
    shader.setFloat("screenBrightness", screenBrightness);

    shadowMap.bind();
    shadowMap.applyUniforms(shader, lightPos);

    glBindVertexArray(quadVAO);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glBindVertexArray(0);

    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D, 0);

    glActiveTexture(GL_TEXTURE3);
    glBindTexture(GL_TEXTURE_2D, 0);

    glActiveTexture(GL_TEXTURE0);

    glEnable(GL_DEPTH_TEST);
}