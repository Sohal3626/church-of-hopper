#include "renderer/HudText.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

#include "renderer/HudText.h"

#include <ft2build.h>
#include FT_FREETYPE_H

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

    const char* kHudVertSrc = R"(
#version 410 core
layout (location = 0) in vec2 aPos;
layout (location = 1) in vec2 aTexCoord;

out vec2 TexCoord;

uniform vec4 uRect;       // x, y (좌측 하단 픽셀 좌표), width, height
uniform vec2 uScreenSize; // 화면 전체 width, height

void main() {
    vec2 pixelPos = uRect.xy + aPos * uRect.zw;
    vec2 ndc = (pixelPos / uScreenSize) * 2.0 - 1.0;
    gl_Position = vec4(ndc, 0.0, 1.0);
    TexCoord = aTexCoord;
}
)";

    const char* kHudFragSrc = R"(
#version 410 core
out vec4 FragColor;

in vec2 TexCoord;

uniform sampler2D uTextTex;
uniform vec3 uColor;

void main() {
    float alpha = texture(uTextTex, TexCoord).a;
    if (alpha <= 0.01) discard;
    FragColor = vec4(uColor, alpha);
}
)";

    GLuint compileHudShader(GLenum type, const char* src) {
        GLuint s = glCreateShader(type);
        glShaderSource(s, 1, &src, nullptr);
        glCompileShader(s);
        return s;
    }

} // namespace

HudText::HudText(const std::wstring& text) {
    initQuadAndShader();
    createTextTexture(text);
}

HudText::~HudText() {
    if (textureID != 0) glDeleteTextures(1, &textureID);
    if (vbo != 0) glDeleteBuffers(1, &vbo);
    if (vao != 0) glDeleteVertexArrays(1, &vao);
    if (programID != 0) glDeleteProgram(programID);
}

void HudText::initQuadAndShader() {
    GLuint vs = compileHudShader(GL_VERTEX_SHADER, kHudVertSrc);
    GLuint fs = compileHudShader(GL_FRAGMENT_SHADER, kHudFragSrc);

    programID = glCreateProgram();
    glAttachShader(programID, vs);
    glAttachShader(programID, fs);
    glLinkProgram(programID);
    glDeleteShader(vs);
    glDeleteShader(fs);

    // [0, 1] x [0, 1] 2D 사각형 (pos.xy, uv.xy)
    const float quadVertices[] = {
        0.0f, 0.0f,  0.0f, 0.0f,
        1.0f, 0.0f,  1.0f, 0.0f,
        1.0f, 1.0f,  1.0f, 1.0f,

        0.0f, 0.0f,  0.0f, 0.0f,
        1.0f, 1.0f,  1.0f, 1.0f,
        0.0f, 1.0f,  0.0f, 1.0f
    };

    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);

    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quadVertices), quadVertices, GL_STATIC_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), reinterpret_cast<void*>(0));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), reinterpret_cast<void*>(2 * sizeof(float)));

    glBindVertexArray(0);
}


void HudText::createTextTexture(const std::wstring& text) {
    FT_Library ft;
    if (FT_Init_FreeType(&ft)) throw std::runtime_error("FreeType init failed");

    // 한글 폰트 후보: 앞에서부터 시도해서 처음 열리는 폰트를 사용
    std::vector<std::string> fontCandidates = {
        "/System/Library/Fonts/AppleSDGothicNeo.ttc", // macOS
    };
    {
        // Windows 기본 한글 폰트(맑은 고딕)
        const char* winDir = std::getenv("WINDIR");
        const std::string windowsDir = winDir ? winDir : "C:/Windows";
        fontCandidates.push_back(windowsDir + "/Fonts/malgun.ttf");
    }

    FT_Face face = nullptr;
    std::string triedPaths;
    for (const auto& path : fontCandidates) {
        if (FT_New_Face(ft, path.c_str(), 0, &face) == 0) break;
        face = nullptr;
        triedPaths += "\n  " + path;
    }
    if (!face) {
        FT_Done_FreeType(ft);
        throw std::runtime_error("Font load failed. Tried:" + triedPaths);
    }

    if (FT_Set_Pixel_Sizes(face, 0, 34)) {
        FT_Done_Face(face);
        FT_Done_FreeType(ft);
        throw std::runtime_error("Font size setup failed");
    }

    // 문자열 크기 계산
    int penX = 0;
    int minX = 0;
    int maxX = 0;
    int ascent = 0;
    int descent = 0;

    for (const wchar_t ch : text) {
        if (FT_Load_Char(face, ch, FT_LOAD_RENDER)) continue;

        const auto g = face->glyph;
        minX = std::min(minX, penX + g->bitmap_left);
        maxX = std::max(maxX, penX + g->bitmap_left + static_cast<int>(g->bitmap.width));
        ascent = std::max(ascent, g->bitmap_top);
        descent = std::max(descent, static_cast<int>(g->bitmap.rows) - g->bitmap_top);

        penX += static_cast<int>(g->advance.x >> 6);
    }

    maxX = std::max(maxX, penX);

    texWidth = maxX - minX + 24;
    texHeight = ascent + descent + 16;

    std::vector<uint8_t> rgba(static_cast<size_t>(texWidth) * texHeight * 4, 0);

    // 글자 비트맵을 하나의 텍스처로 합성
    penX = 12 - minX;
    const int baseline = 8 + ascent;

    for (const wchar_t ch : text) {
        if (FT_Load_Char(face, ch, FT_LOAD_RENDER)) continue;

        const auto g = face->glyph;
        const auto& bitmap = g->bitmap;

        int offsetX = penX + g->bitmap_left;
        int offsetY = baseline - g->bitmap_top;

        for (int row = 0;
             row < static_cast<int>(bitmap.rows); ++row) {
            for (int col = 0; col < static_cast<int>(bitmap.width); ++col) {

                int px = offsetX + col;
                int py = texHeight - 1 - (offsetY + row);

                if (px < 0 || px >= texWidth || py < 0 || py >= texHeight) continue;

                uint8_t alpha = bitmap.buffer[row * bitmap.pitch + col];

                const size_t idx = (static_cast<size_t>(py) * texWidth + px) * 4;

                rgba[idx + 0] = 255;
                rgba[idx + 1] = 255;
                rgba[idx + 2] = 255;
                rgba[idx + 3] = std::max(rgba[idx + 3], alpha);
            }
        }

        penX += static_cast<int>(g->advance.x >> 6);
    }

    FT_Done_Face(face);
    FT_Done_FreeType(ft);

    // OpenGL 텍스처 생성
    glGenTextures(1, &textureID);
    glBindTexture(GL_TEXTURE_2D, textureID);

    glTexImage2D(
        GL_TEXTURE_2D, 0, GL_RGBA8,
        texWidth, texHeight, 0,
        GL_RGBA, GL_UNSIGNED_BYTE, rgba.data()
    );

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    glBindTexture(GL_TEXTURE_2D, 0);
}


void HudText::draw(int screenWidth, int screenHeight, const glm::vec3& color) const {
    if (textureID == 0 || screenWidth <= 0 || screenHeight <= 0) return;

    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    glUseProgram(programID);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, textureID);

    // 화면 가로 중앙, 세로 하단 22% 위치에 배치
    const float x = (static_cast<float>(screenWidth) - static_cast<float>(texWidth)) * 0.5f;
    const float y = static_cast<float>(screenHeight) * 0.22f;

    glUniform1i(glGetUniformLocation(programID, "uTextTex"), 0);
    glUniform4f(glGetUniformLocation(programID, "uRect"),
        x, y, static_cast<float>(texWidth), static_cast<float>(texHeight));
    glUniform2f(glGetUniformLocation(programID, "uScreenSize"),
        static_cast<float>(screenWidth), static_cast<float>(screenHeight));
    glUniform3f(glGetUniformLocation(programID, "uColor"), color.r, color.g, color.b);

    glBindVertexArray(vao);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glBindVertexArray(0);

    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
}