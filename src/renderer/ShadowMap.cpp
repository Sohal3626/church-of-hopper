#include "renderer/ShadowMap.h"

#include <glm/gtc/matrix_transform.hpp>

#include <array>
#include <stdexcept>

namespace {

constexpr int kShadowMapSize = 1024;
constexpr int kShadowTextureUnit = 1;
// 투과색 큐브맵 (Coloured Shadow Mapping). 유닛 0~3은 예약되어 있으므로 4를 사용한다.
constexpr int kTransmissionTextureUnit = 4;
constexpr int kTransmissionMapSize = 1024;
constexpr float kShadowNearPlane = 0.1f;
constexpr float kShadowFarPlane = 130.0f;

struct CubeFace {
    glm::vec3 direction;
    glm::vec3 up;
};

// Order and orientations match GL_TEXTURE_CUBE_MAP_POSITIVE_X through NEGATIVE_Z.
const std::array<CubeFace, 6> kCubeFaces = {{
    {{ 1,  0,  0}, {0, -1,  0}},
    {{-1,  0,  0}, {0, -1,  0}},
    {{ 0,  1,  0}, {0,  0,  1}},
    {{ 0, -1,  0}, {0,  0, -1}},
    {{ 0,  0,  1}, {0, -1,  0}},
    {{ 0,  0, -1}, {0, -1,  0}},
}};

} // namespace

PointShadowMap::PointShadowMap() {
    glGenTextures(1, &depthCube);
    glBindTexture(GL_TEXTURE_CUBE_MAP, depthCube);
    for (unsigned int face = 0; face < kCubeFaces.size(); ++face) {
        glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + face, 0, GL_DEPTH_COMPONENT24,
                     kShadowMapSize, kShadowMapSize, 0, GL_DEPTH_COMPONENT, GL_FLOAT, nullptr);
    }
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
    glBindTexture(GL_TEXTURE_CUBE_MAP, 0);

    glGenFramebuffers(1, &framebuffer);

    // --- 투과색 큐브맵: RGB = tau * Kd, A = 광원~유리 거리 / far plane ---
    // GL_LINEAR 필터링으로 유리 조각 경계와 창 가장자리가 부드럽게 섞인다.
    glGenTextures(1, &transmissionCube);
    glBindTexture(GL_TEXTURE_CUBE_MAP, transmissionCube);
    for (unsigned int face = 0; face < kCubeFaces.size(); ++face) {
        glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + face, 0, GL_RGBA16F,
                     kTransmissionMapSize, kTransmissionMapSize, 0, GL_RGBA, GL_FLOAT, nullptr);
    }
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_CUBE_MAP, 0);

    // 투과 패스용 depth 버퍼: 한 방향에 유리 면이 여러 장 겹칠 때 광원에 가장 가까운 면만 남긴다.
    // 면마다 clear 후 재사용하므로 2D renderbuffer 하나로 충분하다.
    glGenRenderbuffers(1, &transmissionDepth);
    glBindRenderbuffer(GL_RENDERBUFFER, transmissionDepth);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24,
                          kTransmissionMapSize, kTransmissionMapSize);
    glBindRenderbuffer(GL_RENDERBUFFER, 0);

    glGenFramebuffers(1, &transmissionFramebuffer);
    glBindFramebuffer(GL_FRAMEBUFFER, transmissionFramebuffer);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER,
                              transmissionDepth);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

PointShadowMap::~PointShadowMap() {
    glDeleteFramebuffers(1, &transmissionFramebuffer);
    glDeleteRenderbuffers(1, &transmissionDepth);
    glDeleteTextures(1, &transmissionCube);
    glDeleteFramebuffers(1, &framebuffer);
    glDeleteTextures(1, &depthCube);
}

void PointShadowMap::render(Renderer& renderer, const Mesh& mesh, const glm::mat4& model,
                            const glm::vec3& lightPos, const Shader& depthShader) const {
    const glm::mat4 projection = glm::perspective(glm::radians(90.0f), 1.0f,
                                                  kShadowNearPlane, kShadowFarPlane);
    depthShader.use();
    depthShader.setMat4("model", model);
    depthShader.setVec3("lightPos", lightPos);
    depthShader.setFloat("shadowFarPlane", kShadowFarPlane);

    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);
    glViewport(0, 0, kShadowMapSize, kShadowMapSize);
    for (unsigned int face = 0; face < kCubeFaces.size(); ++face) {
        const GLenum target = GL_TEXTURE_CUBE_MAP_POSITIVE_X + face;
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, target, depthCube, 0);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            throw std::runtime_error("Shadow map framebuffer is incomplete");
        }

        const CubeFace& orientation = kCubeFaces[face];
        const glm::mat4 view = glm::lookAt(lightPos, lightPos + orientation.direction,
                                            orientation.up);
        depthShader.setMat4("lightViewProjection", projection * view);
        glClear(GL_DEPTH_BUFFER_BIT);
        renderer.drawDepth(mesh);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void PointShadowMap::renderTransmission(Renderer& renderer, const Mesh& glassMesh,
                                        Material& glassMaterials, const glm::mat4& glassModel,
                                        const glm::vec3& lightPos, const Shader& glassShader) {
    // render()와 같은 투영과 같은 6면 방향을 써야 두 큐브맵이 같은 방향 벡터로 정렬된다.
    const glm::mat4 projection = glm::perspective(glm::radians(90.0f), 1.0f,
                                                  kShadowNearPlane, kShadowFarPlane);
    glassShader.use();
    glassShader.setMat4("model", glassModel);
    glassShader.setVec3("lightPos", lightPos);
    glassShader.setFloat("shadowFarPlane", kShadowFarPlane);
    glassShader.setFloat("glassTransmittance", kGlassTransmittance);

    GLfloat previousClearColor[4];
    glGetFloatv(GL_COLOR_CLEAR_VALUE, previousClearColor);
    const GLboolean cullWasEnabled = glIsEnabled(GL_CULL_FACE);
    const GLboolean depthTestWasEnabled = glIsEnabled(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);   // 유리 앞/뒷면 모두 기록 (얇은 판이라 어느 면이든 가장 가까운 것이 남음)
    glEnable(GL_DEPTH_TEST);   // 한 방향에 유리 면이 겹치면 광원에 가장 가까운 면만 남긴다

    glBindFramebuffer(GL_FRAMEBUFFER, transmissionFramebuffer);
    glDrawBuffer(GL_COLOR_ATTACHMENT0);
    glReadBuffer(GL_NONE);
    glViewport(0, 0, kTransmissionMapSize, kTransmissionMapSize);
    // (0,0,0,0) = 이 방향에는 유리가 없음 -> 셰이더에서 T = 0 (빛이 들어오지 않음)
    glClearColor(0.0f, 0.0f, 0.0f, 0.0f);

    for (unsigned int face = 0; face < kCubeFaces.size(); ++face) {
        const GLenum target = GL_TEXTURE_CUBE_MAP_POSITIVE_X + face;
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, target, transmissionCube, 0);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            throw std::runtime_error("Transmission map framebuffer is incomplete");
        }

        const CubeFace& orientation = kCubeFaces[face];
        const glm::mat4 view = glm::lookAt(lightPos, lightPos + orientation.direction,
                                            orientation.up);
        glassShader.use();
        glassShader.setMat4("lightViewProjection", projection * view);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        // Renderer::draw가 SubMesh마다 material.diffuse(Kd)를 설정해 준다.
        renderer.draw(glassMesh, glassMaterials, glassShader);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    glClearColor(previousClearColor[0], previousClearColor[1],
                 previousClearColor[2], previousClearColor[3]);
    if (cullWasEnabled)
        glEnable(GL_CULL_FACE);
    if (!depthTestWasEnabled)
        glDisable(GL_DEPTH_TEST);

    transmissionReady = true;
}

void PointShadowMap::bind() const {
    glActiveTexture(GL_TEXTURE0 + kShadowTextureUnit);
    glBindTexture(GL_TEXTURE_CUBE_MAP, depthCube);
    glActiveTexture(GL_TEXTURE0 + kTransmissionTextureUnit);
    glBindTexture(GL_TEXTURE_CUBE_MAP, transmissionCube);
    glActiveTexture(GL_TEXTURE0);
}

void PointShadowMap::applyUniforms(const Shader& shader, const glm::vec3& lightPos) const {
    shader.use();
    shader.setInt("shadowMap", kShadowTextureUnit);
    shader.setFloat("shadowFarPlane", kShadowFarPlane);
    shader.setVec3("lightPos", lightPos);
    shader.setInt("transmissionMap", kTransmissionTextureUnit);
    shader.setInt("useTransmission", transmissionReady ? 1 : 0);
}
