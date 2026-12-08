#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <iostream>
#include <string>
#include <filesystem>
#include <algorithm>
#include <cmath>
#include "camera/Frustum.h"

#include "camera/Camera.h"
#include "camera/CameraControl.h"
#include "camera/Collision.h"
#include "interaction/CandleAttraction.h"
#include "../include/resource/Mesh.h"
#include "../include/resource/Material.h"
#include "renderer/Renderer.h"
#include "renderer/Shader.h"
#include "renderer/ShadowMap.h"
#include "renderer/VolumetricLight.h"

// 경로 맞춰주는 매크로
#ifndef PROJECT_SOURCE_DIR
#define PROJECT_SOURCE_DIR "."
#endif

inline std::string getPath(const std::string& relativePath) {
    return std::string(PROJECT_SOURCE_DIR) + "/" + relativePath;
}

// 창 크기
constexpr unsigned int SCR_WIDTH = 1280;
constexpr unsigned int SCR_HEIGHT = 720;

bool firstMouse = true;
float lastX = SCR_WIDTH / 2.0f;
float lastY = SCR_HEIGHT / 2.0f;

// 프레임 시간
float deltaTime = 0.0f;
float lastFrame = 0.0f;

namespace {
    enum class ScenePhase {
        Normal,
        Darkness,
        Transition,
        Awakened
    };

    void runScene(GLFWwindow* window) {
        glEnable(GL_DEPTH_TEST);
        glEnable(GL_TEXTURE_CUBE_MAP_SEAMLESS);

        Camera camera;
        Renderer renderer(SCR_WIDTH, SCR_HEIGHT);

        Mesh altarMesh(getPath("data/altar.obj"));
        Mesh candleMesh(getPath("data/candle.obj"));
        Mesh lighterMesh(getPath("data/lighter.obj"));
        Material propsUnlit(getPath("data/props_unlit.mtl")); // 불 꺼진 양초용
        Material propsLit(getPath("data/props.mtl"));         // 불 켜진 양초용

        // 원본 장미창(창살+유리 188개 부품)을 뺀 성당. 그 자리에 rose_window.obj가 들어간다.
        // 원본 창이 남아 있으면 depth 패스에서 창 바깥 광원의 빛을 막는다. (docs/color_shadow.md)
        Mesh gothic(getPath("data/gothic_no_window.obj"));
        Material gothic_materials(getPath("data/gothic.mtl"));

        const std::string vsPath = getPath("shaders/vshader.glsl");
        Shader shader(vsPath, getPath("shaders/fshader.glsl"));

        Mesh grasshopper(getPath("data/grasshopper.obj"));
        Material grasshopper_material(getPath("data/grasshopper.mtl"));
        Shader grasshopperDefault(vsPath, getPath("shaders/grasshopper_default.frag"));
        Shader grasshopperMarvel(vsPath, getPath("shaders/grasshopper_marvel.frag"));

        const std::string glassShaderPath = getPath("shaders/fshader_glass.glsl");
        Shader glass_shader(vsPath, getPath("shaders/fshader_glass.glsl"));
        Mesh stgl(getPath("data/rose_window.obj"));
        Material stgl_material(getPath("data/rose_window.mtl"));

        glfwSetWindowUserPointer(window, &camera);

        constexpr glm::mat4 model(1.0f);

        // --- Coloured Shadow Mapping 조명 설정 (docs/color_shadow.md) ---
        // 장미창 중심 = 성당 벽 구멍의 중심. 유리 메시(glassModel)를 여기에 배치한다.
        constexpr glm::vec3 roseWindowCenter{ -4.0f, 5.35f, -0.46f };
        // 광원은 장미창 바깥(벽 뒤, 약간 위)에 둔다. 벽이 다른 방향을 막으므로
        // 성당 안에는 장미창을 통과한 빛만 들어온다. 카메라는 충돌 감지로 밖에 나갈 수 없다.
        // - x를 창(-4.0)에 가깝게 하면 바닥 무늬가 커지고, 멀게 하면 작아진다.
        // - y를 높이면 무늬가 창 쪽(제단 방향) 바닥으로 내려온다.
        constexpr glm::vec3 lightPos{ -10.0f, 10.0f, -0.46f };
        constexpr glm::vec3 lightColor{ 1.0f, 0.95f, 0.85f }; // 유리를 지나기 전의 햇빛 색
        constexpr float lightIntensity = 3.0f; // 바닥 색 그림자 + 유리 밝기

        auto glassModel = glm::translate(glm::mat4(1.0f), roseWindowCenter);
        glassModel = glm::rotate(glassModel, glm::radians(90.0f), glm::vec3(0.0f, 1.0f, 0.0f));
        glassModel = glm::scale(glassModel, glm::vec3(1.2f, 1.2f, 1.2f));

        const Shader depthShader(getPath("shaders/shadow_depth.vert"),
            getPath("shaders/shadow_depth.frag"));
        PointShadowMap shadowMap;
        // The light and its caster are static, so the depth pass runs once.
        shadowMap.render(renderer, gothic, model, lightPos, depthShader);

        // Coloured Shadow Mapping: 유리만 투과색 큐브맵에 렌더링한다. (역시 정적이므로 1회)
        // 유리는 위 depth 패스에 넣지 않는다. 넣으면 유리 뒤가 전부 그림자가 된다.
        const Shader glassShadowShader(getPath("shaders/shadow_depth.vert"),
            getPath("shaders/shadow_glass.frag"));
        shadowMap.renderTransmission(renderer, stgl, stgl_material, glassModel, lightPos,
            glassShadowShader);
        shadowMap.bind();

        shadowMap.applyUniforms(shader, lightPos);
        shader.setVec3("lightColor", lightColor);
        shader.setFloat("lightIntensity", lightIntensity);

        glass_shader.use();
        glass_shader.setVec3("lightColor", lightColor);
        glass_shader.setFloat("lightIntensity", lightIntensity);
        glass_shader.setVec3("lightPos", lightPos);
        glass_shader.setFloat("glassTransmittance", PointShadowMap::kGlassTransmittance);

        grasshopperDefault.use();
        shadowMap.applyUniforms(grasshopperDefault, lightPos);
        grasshopperDefault.setVec3("lightColor", lightColor);
        grasshopperDefault.setFloat("lightIntensity", lightIntensity);

        grasshopperMarvel.use();
        shadowMap.applyUniforms(grasshopperMarvel, lightPos);
        grasshopperMarvel.setVec3("lightColor", lightColor);
        grasshopperMarvel.setFloat("lightIntensity", lightIntensity);

        VolumetricLight volumetric(getPath("shaders/volumetric.vert"), getPath("shaders/volumetric.frag"));

        // 제단 행렬 및 상판 높이 계산
        glm::vec3 altarPos(-3.6f, 0.95f, -0.45f);
        glm::mat4 altarModel = glm::translate(glm::mat4(1.0f), altarPos);
        altarModel = glm::scale(altarModel, glm::vec3(0.5f));
        float altarTopY = altarPos.y + 0.44f;

        // 상호작용 및 불 붙이기 어트랙션 객체 생성
        CandleAttraction attraction(altarTopY);

        MeshCollider collider;
        collider.build(gothic, model);
        collider.addMesh(altarMesh, altarModel); // 제단 메시도 충돌 계산에 등록
        camera.setPosition(collider.resolveMovement(camera.getPosition(),
            camera.getPosition(), 0.0f));

        ScenePhase phase = ScenePhase::Normal;
        float transitionTimer = 0.0f;
        constexpr float fadeDuration = 0.8f;
        float screenBrightness = 1.0f;

        float doorShakeTimer = 0.0f;

        int doorAttemptCount = 0;
        bool cameraLocked = false;
        float jumpscareTimer = 0.0f;

        glm::vec3 jumpscareStartPos(0.0f);
        constexpr float doorShakeDuration = 0.4f;

        glm::vec3 awakenedHopperPos(0.0f);
        float awakenedHopperRotation = 0.0f;
        constexpr float awakenedHopperScale = 0.8f;
        constexpr float hopperMoveSpeed = 3.0f;
        constexpr float hopperStopDistance = 1.2;

        while (!glfwWindowShouldClose(window)) {
            constexpr float volumetricStrength = 3.0f;
            const auto currentFrame = static_cast<float>(glfwGetTime());
            deltaTime = currentFrame - lastFrame;
            lastFrame = currentFrame;

            processInput(window, camera, collider, deltaTime);

            if (!cameraLocked) processInput(window, camera, collider, deltaTime);
            else if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
                glfwSetWindowShouldClose(window, GLFW_TRUE);

            int width, height;
            glfwGetFramebufferSize(window, &width, &height);
            if (width == 0 || height == 0) {
                glfwPollEvents();
                continue;
            }

            const float aspectRatio = static_cast<float>(width) / static_cast<float>(height);
            const glm::mat4 projection = camera.getProjectionMatrix(aspectRatio);
            glm::mat4 view = camera.getViewMatrix();

            if (doorShakeTimer > 0.0f) {
                doorShakeTimer = std::max(0.0f, doorShakeTimer - deltaTime);
                const float strength = doorShakeTimer / doorShakeDuration;
                const float shake = std::sin(currentFrame * 65.0f) * strength * 0.025f;

                view = glm::translate(glm::mat4(1.0f), glm::vec3(shake, 0.0f, 0.0f)) * view;
            }

            // 상호작용·애니메이션·조명 상태 한 줄로 업데이트
            attraction.update(window, camera, projection, view, deltaTime, currentFrame);
            if (phase == ScenePhase::Normal && attraction.isCandlePlacedOnAltar()) phase = ScenePhase::Darkness;
            if (attraction.consumeGrasshopperInteraction() && phase == ScenePhase::Darkness) {
                phase = ScenePhase::Transition;
                transitionTimer = 0.0f;
                glm::vec3 forward = camera.getFront();
                forward.y = 0.0f;
                forward = glm::normalize(forward);
                awakenedHopperPos = camera.getPosition() - forward * 2.0f;
                awakenedHopperPos.y = camera.getPosition().y;
                awakenedHopperRotation = std::atan2(forward.x, forward.z) + glm::radians(90.0f);
            }
            // 킹뚜기 점프스케어 조건
            if (attraction.consumeDoorInteraction()) {
                doorShakeTimer = doorShakeDuration;

                if (phase == ScenePhase::Awakened && !cameraLocked) {
                    doorAttemptCount++;

                    if (doorAttemptCount >= 5) {
                        cameraLocked = true;
                        camera.setLocked(true);
                        jumpscareTimer = 0.0f;

                        glm::vec3 direction = awakenedHopperPos - camera.getPosition();
                        direction.y = 0.0f;
                        direction = glm::normalize(direction);

                        awakenedHopperPos = camera.getPosition() + direction * 2.8f;
                        jumpscareStartPos = awakenedHopperPos;
                    }
                }
            }

            if (phase == ScenePhase::Transition) {
                transitionTimer += deltaTime;
                screenBrightness = 1.0f - glm::smoothstep(0.0f, fadeDuration, transitionTimer);

                if (transitionTimer >= fadeDuration) {
                    phase = ScenePhase::Awakened;
                    transitionTimer = 0.0f;
                }
            }
            else if (phase == ScenePhase::Awakened) {
                transitionTimer += deltaTime;
                screenBrightness = glm::smoothstep(0.0f, fadeDuration, transitionTimer);
            }

            const bool darkness = phase == ScenePhase::Darkness || phase == ScenePhase::Transition;
            const bool awakened = phase == ScenePhase::Awakened;

            if (awakened && !cameraLocked) {
                const Frustum frustum(projection * view);

                if (!frustum.containsPoint(awakenedHopperPos)) {
                    glm::vec3 toPlayer = camera.getPosition() - awakenedHopperPos;
                    toPlayer.y = 0.0f;

                    const float distance = glm::length(toPlayer);
                    if (distance > hopperStopDistance) {
                        const glm::vec3 direction = toPlayer / distance;
                        const float step = std::min(hopperMoveSpeed * deltaTime, distance - hopperStopDistance);

                        awakenedHopperPos += direction * step;
                        awakenedHopperPos.y = glm::mix(awakenedHopperPos.y, camera.getPosition().y,
                            glm::clamp(deltaTime * 3.0f, 0.0f, 1.0f));
                        awakenedHopperRotation = std::atan2(direction.x, direction.z) + glm::radians(90.0f);
                    }
                }
            }
            // 킹뚜기 점프스케어
            if (cameraLocked) {
                jumpscareTimer += deltaTime;
                camera.lookAt(jumpscareStartPos);

                const glm::vec3 direction = camera.getFront();
                const glm::vec3 targetPos = camera.getPosition() + direction * 1.5f;

                view = camera.getViewMatrix();
                screenBrightness = 1.0f;

                // 눈 깜빡임
                const auto blink = [&](float start, float duration) {
                    const float t = (jumpscareTimer - start) / duration;
                    if (t >= 0.0f && t <= 1.0f)
                        screenBrightness = 1.0f - std::sin(glm::radians(180.0f) * t);
                };

                blink(0.4f, 0.4f);
                blink(1.1f, 0.35f);
                blink(1.6f, 0.3f);
                blink(3.35f, 0.3f);

                // 점프스케어
                if (jumpscareTimer >= 3.5f) {
                    const float t = glm::clamp((jumpscareTimer - 3.5f) / 0.2f, 0.0f, 1.0f);

                    awakenedHopperPos = glm::mix(jumpscareStartPos, targetPos, t);

                    const float shake = std::sin(currentFrame * 100.0f) * 0.04f;
                    view = glm::translate(glm::mat4(1.0f), glm::vec3(shake, 0.0f, 0.0f)) * view;

                    screenBrightness *= 1.0f - glm::smoothstep(0.7f, 1.0f, t);
                }

                if (jumpscareTimer >= 5.0f) glfwSetWindowShouldClose(window, GLFW_TRUE);
            }

            const float sceneAmbient = darkness ? 0.0f : awakened ? 0.3f : 1.0f;
            const glm::vec3 sceneAmbientColor = awakened ? glm::vec3(1.0f, 0.1f, 0.1f) : glm::vec3(1.0f);
            const float sceneIntensity = darkness ? 0.0f : lightIntensity;
            const float sceneVolumetric = darkness ? 0.0f : volumetricStrength;
            const glm::vec3 sceneLightColor = awakened ? glm::vec3(1.0f, 0.02f, 0.02f) : lightColor;

            constexpr glm::vec3 torchColor(1.0f, 0.62f, 0.22f);

            if (darkness) glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
            else glClearColor(0.1f, 0.1f, 0.12f, 1.0f);
            renderer.beginScene();
            glDisable(GL_BLEND);

            shader.use();
            shader.setMat4("projection", projection);
            shader.setMat4("view", view);
            shader.setMat4("model", model);
            shader.setVec3("viewPos", camera.getPosition());
            shader.setBool("torchLit", attraction.isAnyFlameLit());
            shader.setVec3("torchPos", attraction.getActiveTorchPos());
            shader.setVec3("torchColor", torchColor);
            shader.setFloat("torchIntensity", attraction.getTorchIntensity());
            shader.setFloat("ambientIntensity", sceneAmbient);
            shader.setVec3("ambientColor", sceneAmbientColor);
            shader.setFloat("emissionIntensity", sceneAmbient);
            shader.setFloat("lightIntensity", sceneIntensity);
            shader.setVec3("lightColor", sceneLightColor);
            renderer.draw(gothic, gothic_materials, shader);

            glass_shader.use();
            glass_shader.setVec3("viewPos", camera.getPosition());
            glass_shader.setFloat("ambientIntensity", sceneAmbient);
            glass_shader.setFloat("lightIntensity", sceneIntensity);
            glass_shader.setVec3("lightColor", sceneLightColor);

            const bool hopperHidden = cameraLocked && jumpscareTimer >= 1.75f && jumpscareTimer < 3.5f;
            if (!hopperHidden && (attraction.isGrasshopperVisible() || phase == ScenePhase::Transition || awakened)) {
                Shader& grasshopperShader = awakened ? grasshopperDefault : grasshopperMarvel;

                const glm::vec3 hopperPos = awakened ? awakenedHopperPos : attraction.getGrasshopperPos();
                const float hopperRotation = awakened ? awakenedHopperRotation : glm::radians(-180.0f);
                const float hopperScale = awakened ? awakenedHopperScale : 0.1f;

                glm::mat4 grasshopperModel = glm::translate(glm::mat4(1.0f), hopperPos);
                grasshopperModel = glm::rotate(grasshopperModel, hopperRotation, glm::vec3(0.0f, 1.0f, 0.0f));
                grasshopperModel = glm::scale(grasshopperModel, glm::vec3(hopperScale));

                grasshopperShader.use();
                grasshopperShader.setMat4("projection", projection);
                grasshopperShader.setMat4("view", view);
                grasshopperShader.setMat4("model", grasshopperModel);
                grasshopperShader.setVec3("viewPos", camera.getPosition());
                grasshopperShader.setFloat("ambientIntensity", sceneAmbient);
                grasshopperShader.setFloat("lightIntensity", sceneIntensity);
                grasshopperShader.setVec3("lightColor", sceneLightColor);
                grasshopperShader.setBool("torchLit", attraction.isAnyFlameLit());
                grasshopperShader.setVec3("torchPos", attraction.getActiveTorchPos());
                grasshopperShader.setVec3("torchColor", torchColor);
                grasshopperShader.setFloat("torchIntensity", attraction.getTorchIntensity());
                renderer.draw(grasshopper, grasshopper_material, grasshopperShader);
            }

            shader.use();
            shader.setMat4("model", altarModel);
            renderer.draw(altarMesh, propsLit, shader);

            shader.setFloat("emissionIntensity", attraction.isCandleLit() ? 1.0f : sceneAmbient);
            shader.setMat4("model", attraction.getCandleModel());
            renderer.draw(candleMesh, attraction.isCandleLit() ? propsLit : propsUnlit, shader);
            shader.setFloat("emissionIntensity", sceneAmbient);

            shader.setMat4("model", attraction.getLighterModel());
            renderer.draw(lighterMesh, propsLit, shader);

            attraction.drawFlame(projection, view, currentFrame);

            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            glass_shader.use();
            glass_shader.setMat4("projection", projection);
            glass_shader.setMat4("view", view);
            glass_shader.setMat4("model", glassModel);
            renderer.draw(stgl, stgl_material, glass_shader);

            renderer.endScene();

            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            glViewport(0, 0, width, height);

            const glm::mat4 inverseViewProjection = glm::inverse(projection * view);
            volumetric.render(renderer.getSceneColor(), renderer.getSceneDepth(), inverseViewProjection,
                camera.getPosition(), shadowMap, lightPos, sceneLightColor * sceneVolumetric, screenBrightness);

            attraction.drawHud(width, height);
            glfwSwapBuffers(window);
            glfwPollEvents();
        }

        glfwSetWindowUserPointer(window, nullptr);
    }

} // namespace

int main() {
    // glfw 초기화
    if (!glfwInit()) {
        std::cerr << "GLFW initialization failed\n";
        return -1;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 1);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
#ifdef __APPLE__
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#endif

    GLFWwindow* window = glfwCreateWindow(SCR_WIDTH, SCR_HEIGHT, "Church of Hopper", nullptr, nullptr);
    if (window == nullptr) {
        std::cout << "창 생성 실패" << std::endl;
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(window);
    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);
    glfwSetCursorPosCallback(window, mouse_callback);

    // 마우스 고정
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);

    // glad 초기화
    if (!gladLoadGLLoader(reinterpret_cast<GLADloadproc>(glfwGetProcAddress))) {
        std::cout << "GLAD 초기화 실패" << std::endl;
        glfwDestroyWindow(window);
        glfwTerminate();
        return -1;
    }

    int exitCode = 0;
    try {
        runScene(window);
    }
    catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        exitCode = 1;
    }
    glfwDestroyWindow(window);
    glfwTerminate();
    return exitCode;
}