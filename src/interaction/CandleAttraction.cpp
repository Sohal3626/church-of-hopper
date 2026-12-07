#include "interaction/CandleAttraction.h"
#include "camera/Frustum.h"

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <algorithm>
#include <cmath>
#include <vector>

namespace {

    float smoothStep01(float t) {
        t = std::clamp(t, 0.0f, 1.0f);
        return t * t * (3.0f - 2.0f * t);
    }

} // namespace

CandleAttraction::CandleAttraction(float altarTopY) {
    candleTablePos = glm::vec3(-3.6f, altarTopY + 0.04f, -0.8f);
    candleTableModel = glm::translate(glm::mat4(1.0f), candleTablePos);

    lighterTablePos = glm::vec3(-3.6f, altarTopY + 0.04f, -0.15f);
    lighterTableModel = glm::translate(glm::mat4(1.0f), lighterTablePos)
        * glm::rotate(glm::mat4(1.0f), glm::radians(35.0f), glm::vec3(0.0f, 1.0f, 0.0f));

    currentCandleModel = candleTableModel;
    currentLighterModel = lighterTableModel;

    initFlameVisual();
}

CandleAttraction::~CandleAttraction() {
    if (flameEbo) glDeleteBuffers(1, &flameEbo);
    if (flameVbo) glDeleteBuffers(1, &flameVbo);
    if (flameVao) glDeleteVertexArrays(1, &flameVao);
    if (flameProgram) glDeleteProgram(flameProgram);
}

void CandleAttraction::initFlameVisual() {
    const char* vsSrc = R"(
        #version 410 core
        layout (location = 0) in vec3 aPos;
        out float vHeight;
        uniform mat4 projection;
        uniform mat4 view;
        uniform mat4 model;
        uniform float uTime;
        void main() {
            vHeight = aPos.y;
            vec3 pos = aPos;
            float sway = pos.y * pos.y * 0.25;
            pos.x += sin(uTime * 19.0 + pos.y * 12.0) * sway;
            pos.z += cos(uTime * 23.0 + pos.y * 10.0) * sway;
            gl_Position = projection * view * model * vec4(pos, 1.0);
        }
    )";
    const char* fsSrc = R"(
        #version 410 core
        out vec4 FragColor;
        in float vHeight;
        void main() {
            vec3 coreColor = vec3(1.0, 0.96, 0.72);
            vec3 tipColor  = vec3(1.0, 0.42, 0.05);
            vec3 color = mix(coreColor, tipColor, clamp(vHeight * 1.15, 0.0, 1.0));
            FragColor = vec4(color * 1.4, 0.92);
        }
    )";

    GLuint vs = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(vs, 1, &vsSrc, nullptr);
    glCompileShader(vs);

    GLuint fs = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(fs, 1, &fsSrc, nullptr);
    glCompileShader(fs);

    flameProgram = glCreateProgram();
    glAttachShader(flameProgram, vs);
    glAttachShader(flameProgram, fs);
    glLinkProgram(flameProgram);
    glDeleteShader(vs);
    glDeleteShader(fs);

    const int slices = 16;
    const int stacks = 10;
    std::vector<float> verts;
    std::vector<unsigned int> indices;

    for (int j = 0; j <= stacks; ++j) {
        float v = static_cast<float>(j) / stacks;
        float radius = 0.34f * std::sin(v * 3.1415926f) * (1.0f - 0.35f * v);
        for (int i = 0; i <= slices; ++i) {
            float u = (static_cast<float>(i) / slices) * 2.0f * 3.1415926f;
            verts.push_back(std::cos(u) * radius);
            verts.push_back(v);
            verts.push_back(std::sin(u) * radius);
        }
    }
    for (int j = 0; j < stacks; ++j) {
        for (int i = 0; i < slices; ++i) {
            unsigned int a = j * (slices + 1) + i;
            unsigned int b = a + (slices + 1);
            indices.insert(indices.end(), { a, b, a + 1, a + 1, b, b + 1 });
        }
    }
    flameIndexCount = static_cast<GLsizei>(indices.size());

    glGenVertexArrays(1, &flameVao);
    glGenBuffers(1, &flameVbo);
    glGenBuffers(1, &flameEbo);

    glBindVertexArray(flameVao);
    glBindBuffer(GL_ARRAY_BUFFER, flameVbo);
    glBufferData(GL_ARRAY_BUFFER, verts.size() * sizeof(float), verts.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, flameEbo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), indices.data(), GL_STATIC_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), nullptr);
    glBindVertexArray(0);
}

void CandleAttraction::update(GLFWwindow* window, const Camera& camera,
    const glm::mat4& projection, const glm::mat4& view,
    float deltaTime, float currentTime) {
    const glm::mat4 invView = glm::inverse(view);

    // 1. 상호작용 대상 판별
    activePrompt = 0;
    if (hasLighter && hasCandle && !candleLit && ignitePhase == IgnitePhase::Idle) {
        activePrompt = 4; // 'e: 불 붙이기'
    }
    else {
        const glm::vec3 camPos = camera.getPosition();
        const glm::vec3 camForward = glm::normalize(glm::vec3(invView * glm::vec4(0.0f, 0.0f, -1.0f, 0.0f)));
        const Frustum frustum(projection * view);
        float bestLookScore = 0.55f;

        auto checkTarget = [&](int promptId, const glm::vec3& targetPos) {
            const float horizDist = glm::distance(
                glm::vec2(camPos.x, camPos.z),
                glm::vec2(targetPos.x, targetPos.z)
            );
            if (horizDist <= 1.15f && frustum.containsPoint(targetPos)) {
                const glm::vec3 toTarget = glm::normalize(targetPos - camPos);
                const float lookScore = glm::dot(camForward, toTarget);
                if (lookScore > bestLookScore) {
                    bestLookScore = lookScore;
                    activePrompt = promptId;
                }
            }
        };

        if (ignitePhase == IgnitePhase::Idle) {
            if (grasshopperVisible) checkTarget(1, grasshopperPos);
            if (!hasLighter) checkTarget(2, lighterTablePos);
            if (!hasCandle) checkTarget(3, candleTablePos);
            else if (candleLit) checkTarget(5, candleTablePos);
        }
        glm::vec3 toDoor = doorPos - camera.getPosition();
        toDoor.y = 0.0f;

        glm::vec3 forward = camera.getFront();
        forward.y = 0.0f;

        const float doorDistance = glm::length(toDoor);

        if (doorDistance < 1.15f && doorDistance > 0.0001f && glm::length(forward) > 0.0001f) {
            const float lookScore = glm::dot(glm::normalize(forward), toDoor / doorDistance);
            if (lookScore > 0.55f) activePrompt = 6;
        }
    }

    // 2. E키 입력 처리
    bool currentE = glfwGetKey(window, GLFW_KEY_E) == GLFW_PRESS;

    if (currentE && !prevE) {
        if (activePrompt == 1) {
            if (isCandlePlacedOnAltar()) {
                grasshopperInteraction = true;
                grasshopperVisible = false;
            }
        }
        else if (activePrompt == 2) hasLighter = true;
        else if (activePrompt == 3) hasCandle = true;
        else if (activePrompt == 4) {
            ignitePhase = IgnitePhase::IgnitingLighter;
            igniteTimer = 0.0f;
        }
        else if (activePrompt == 5) {
            hasCandle = false;
        }else if (activePrompt == 6) {
            doorInteraction = true;
        }
    }

    prevE = currentE;

    // 3. 1인칭 양손 뷰모델 애니메이션 갱신
    const glm::vec3 leftHandRest(-0.22f, -0.17f, -0.44f);
    const glm::vec3 rightHandRest(0.22f, -0.23f, -0.48f);
    const glm::vec3 rightHandCandleTarget(0.15f, -0.19f, -0.46f);
    const glm::vec3 leftHandIgniteTarget(0.085f, -0.1f, -0.46f);

    glm::vec3 lighterLocalPos = leftHandRest;
    glm::vec3 candleLocalPos = rightHandRest;
    float lighterTiltZ = -8.0f;
    float lighterPitchX = 12.0f;

    if (ignitePhase != IgnitePhase::Idle) {
        igniteTimer += deltaTime;

        if (ignitePhase == IgnitePhase::IgnitingLighter) {
            float t = smoothStep01(igniteTimer / 0.45f);
            lighterLocalPos = glm::mix(leftHandRest, leftHandRest + glm::vec3(0.02f, 0.03f, -0.02f), t);
            lighterPitchX = glm::mix(12.0f, 24.0f, std::sin(t * 3.1415926f));
            if (igniteTimer >= 0.25f) lighterLit = true;
            if (igniteTimer >= 0.45f) {
                ignitePhase = IgnitePhase::MovingToCandle;
                igniteTimer = 0.0f;
            }
        }
        else if (ignitePhase == IgnitePhase::MovingToCandle) {
            float t = smoothStep01(igniteTimer / 0.70f);
            const glm::vec3 startPos = leftHandRest + glm::vec3(0.02f, 0.03f, -0.02f);
            lighterLocalPos = glm::mix(startPos, leftHandIgniteTarget, t);
            candleLocalPos = glm::mix(rightHandRest, rightHandCandleTarget, t);
            lighterTiltZ = glm::mix(-8.0f, -34.0f, t);
            lighterPitchX = glm::mix(12.0f, 18.0f, t);
            if (igniteTimer >= 0.70f) {
                ignitePhase = IgnitePhase::LightingCandle;
                igniteTimer = 0.0f;
            }
        }
        else if (ignitePhase == IgnitePhase::LightingCandle) {
            lighterLocalPos = leftHandIgniteTarget;
            candleLocalPos = rightHandCandleTarget;
            lighterTiltZ = -34.0f;
            lighterPitchX = 18.0f;
            if (igniteTimer >= 0.30f) candleLit = true;
            if (igniteTimer >= 0.50f) {
                ignitePhase = IgnitePhase::Returning;
                igniteTimer = 0.0f;
            }
        }
        else if (ignitePhase == IgnitePhase::Returning) {
            float t = smoothStep01(igniteTimer / 0.55f);
            lighterLocalPos = glm::mix(leftHandIgniteTarget, leftHandRest, t);
            candleLocalPos = glm::mix(rightHandCandleTarget, rightHandRest, t);
            lighterTiltZ = glm::mix(-34.0f, -8.0f, t);
            lighterPitchX = glm::mix(18.0f, 12.0f, t);
            if (igniteTimer >= 0.55f) {
                lighterLit = false;
                ignitePhase = IgnitePhase::Idle;
                igniteTimer = 0.0f;
            }
        }
    }

    // 4. 월드 변환 행렬 및 점광원 위치 계산
    currentLighterModel = lighterTableModel;
    if (hasLighter) {
        glm::mat4 localM = glm::translate(glm::mat4(1.0f), lighterLocalPos);
        localM = glm::rotate(localM, glm::radians(25.0f), glm::vec3(0.0f, 1.0f, 0.0f));
        localM = glm::rotate(localM, glm::radians(lighterTiltZ), glm::vec3(0.0f, 0.0f, 1.0f));
        localM = glm::rotate(localM, glm::radians(lighterPitchX), glm::vec3(1.0f, 0.0f, 0.0f));
        localM = glm::scale(localM, glm::vec3(0.85f));
        currentLighterModel = invView * localM;
    }

    currentCandleModel = candleTableModel;
    if (hasCandle) {
        glm::mat4 localM = glm::translate(glm::mat4(1.0f), candleLocalPos);
        localM = glm::rotate(localM, glm::radians(-15.0f), glm::vec3(0.0f, 1.0f, 0.0f));
        localM = glm::scale(localM, glm::vec3(0.55f));
        currentCandleModel = invView * localM;
    }

    lighterFlameWorldPos = glm::vec3(currentLighterModel * glm::vec4(0.0f, 0.085f, 0.0f, 1.0f));
    const glm::vec3 candleFlameWorldPos = glm::vec3(currentCandleModel * glm::vec4(0.0f, 0.316f, 0.0f, 1.0f));

    activeTorchPos = candleLit ? candleFlameWorldPos : lighterFlameWorldPos;
    const float flicker = 1.0f + 0.08f * std::sin(currentTime * 18.0f) + 0.05f * std::cos(currentTime * 31.0f);
    torchIntensity = (candleLit ? 1.65f : 0.95f) * flicker;
}

void CandleAttraction::drawFlame(const glm::mat4& projection, const glm::mat4& view, float currentTime) const {
    if (!lighterLit) return;

    glUseProgram(flameProgram);
    glm::mat4 m = glm::translate(glm::mat4(1.0f), lighterFlameWorldPos);
    float pulse = 1.0f + 0.08f * std::sin(currentTime * 27.0f);
    m = glm::scale(m, glm::vec3(0.028f, 0.052f * pulse, 0.028f));

    glUniformMatrix4fv(glGetUniformLocation(flameProgram, "projection"), 1, GL_FALSE, glm::value_ptr(projection));
    glUniformMatrix4fv(glGetUniformLocation(flameProgram, "view"), 1, GL_FALSE, glm::value_ptr(view));
    glUniformMatrix4fv(glGetUniformLocation(flameProgram, "model"), 1, GL_FALSE, glm::value_ptr(m));
    glUniform1f(glGetUniformLocation(flameProgram, "uTime"), currentTime);

    glBindVertexArray(flameVao);
    glDrawElements(GL_TRIANGLES, flameIndexCount, GL_UNSIGNED_INT, nullptr);
    glBindVertexArray(0);
}

void CandleAttraction::drawHud(const int screenWidth, const int screenHeight) const {
    constexpr glm::vec3 white(1.0f, 1.0f, 1.0f);
    if (activePrompt == 1) textHopper.draw(screenWidth, screenHeight, white);
    else if (activePrompt == 2) textTakeLighter.draw(screenWidth, screenHeight, white);
    else if (activePrompt == 3) textTakeCandle.draw(screenWidth, screenHeight, white);
    else if (activePrompt == 4) textIgnite.draw(screenWidth, screenHeight, white);
    else if (activePrompt == 5) textPlaceCandle.draw(screenWidth, screenHeight, white);
    else if (activePrompt == 6) textDoor.draw(screenWidth, screenHeight, white);
}