#pragma once

#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>

#include "camera/Camera.h"
#include "renderer/HudText.h"

class CandleAttraction {
public:
    explicit CandleAttraction(float altarTopY);
    ~CandleAttraction();

    CandleAttraction(const CandleAttraction&) = delete;
    CandleAttraction& operator=(const CandleAttraction&) = delete;

    // 매 프레임 시선/거리 판정, E키 입력, 양손 애니메이션, 조명 세기 갱신
    void update(GLFWwindow* window, const Camera& camera,
        const glm::mat4& projection, const glm::mat4& view,
        float deltaTime, float currentTime);

    // 라이터 불이 켜져 있을 때 3D 불꽃 렌더링 (씬 패스 내부에서 호출)
    void drawFlame(const glm::mat4& projection, const glm::mat4& view, float currentTime) const;

    // 화면 하단 흰색 상호작용 문구 렌더링 (후처리 끝난 뒤 기본 프레임버퍼에서 호출)
    void drawHud(int screenWidth, int screenHeight) const;

    // main.cpp 렌더링/조명 전달용 조회 함수
    [[nodiscard]] bool isGrasshopperVisible() const { return grasshopperVisible; }
    [[nodiscard]] bool isCandleLit() const { return candleLit; }
    [[nodiscard]] bool isAnyFlameLit() const { return candleLit || lighterLit; }

    [[nodiscard]] const glm::vec3& getGrasshopperPos() const { return grasshopperPos; }
    [[nodiscard]] const glm::mat4& getCandleModel() const { return currentCandleModel; }
    [[nodiscard]] const glm::mat4& getLighterModel() const { return currentLighterModel; }
    [[nodiscard]] const glm::vec3& getActiveTorchPos() const { return activeTorchPos; }
    [[nodiscard]] float getTorchIntensity() const { return torchIntensity; }

    // 재단 위에 양초가 있는지 확인
    [[nodiscard]] bool isCandlePlacedOnAltar() const {return !hasCandle && candleLit; }
    [[nodiscard]] bool consumeGrasshopperInteraction() {
        const bool triggered = grasshopperInteraction;
        grasshopperInteraction = false;
        return triggered;
    }

    [[nodiscard]] bool consumeDoorInteraction() {
        const bool result = doorInteraction;
        doorInteraction = false;
        return result;
    }

private:
    enum class IgnitePhase {
        Idle,
        IgnitingLighter,
        MovingToCandle,
        LightingCandle,
        Returning
    };

    // 안내 문구 HUD
    HudText textHopper{ L"E: 상호작용" };
    HudText textTakeLighter{ L"E: 라이터 들기" };
    HudText textTakeCandle{ L"E: 양초 들기" };
    HudText textIgnite{ L"E: 불 붙이기" };
    HudText textPlaceCandle{ L"E: 양초 내려놓기" };
    HudText textDoor{ L"E: 문 열기" };

    // 제단 위 초기 위치 및 행렬
    glm::vec3 grasshopperPos{ -3.55f, 1.5f, -0.5f };
    glm::vec3 doorPos{ 4.45f, 1.5f, -0.5f };
    glm::vec3 candleTablePos{};
    glm::vec3 lighterTablePos{};
    glm::mat4 candleTableModel{ 1.0f };
    glm::mat4 lighterTableModel{ 1.0f };

    // 상호작용 및 애니메이션 상태
    int activePrompt = 0;
    bool grasshopperVisible = true;
    bool hasLighter = false;
    bool hasCandle = false;
    bool lighterLit = false;
    bool candleLit = false;
    bool prevE = false;
    bool doorInteraction = false;
    bool grasshopperInteraction = false;

    IgnitePhase ignitePhase = IgnitePhase::Idle;
    float igniteTimer = 0.0f;

    // 프레임마다 갱신되는 행렬 및 광원 데이터
    glm::mat4 currentCandleModel{ 1.0f };
    glm::mat4 currentLighterModel{ 1.0f };
    glm::vec3 lighterFlameWorldPos{ 0.0f };
    glm::vec3 activeTorchPos{ 0.0f };
    float torchIntensity = 0.0f;

    // 라이터 3D 불꽃 렌더링용 OpenGL 리소스
    GLuint flameProgram = 0;
    GLuint flameVao = 0;
    GLuint flameVbo = 0;
    GLuint flameEbo = 0;
    GLsizei flameIndexCount = 0;

    void initFlameVisual();
};