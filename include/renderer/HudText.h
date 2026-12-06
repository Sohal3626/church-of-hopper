#pragma once

#include <glad/glad.h>
#include <glm/glm.hpp>
#include <string>

// 화면 중앙 하단에 흰색 2D 상호작용 안내 문구를 그리는 클래스
class HudText {
public:
    explicit HudText(const std::wstring& text = L"e:상호작용");
    ~HudText();

    HudText(const HudText&) = delete;
    HudText& operator=(const HudText&) = delete;

    // 현재 프레임버퍼(0) 위에 흰색 텍스트 출력
    void draw(int screenWidth, int screenHeight,
        const glm::vec3& color = glm::vec3(1.0f, 1.0f, 1.0f)) const;

private:
    GLuint programID = 0;
    GLuint vao = 0;
    GLuint vbo = 0;
    GLuint textureID = 0;
    int texWidth = 0;
    int texHeight = 0;

    void initQuadAndShader();
    void createTextTexture(const std::wstring& text);
};