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

#include <cstring>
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
#ifdef _WIN32
    HDC hdc = CreateCompatibleDC(nullptr);
    HFONT hFont = CreateFontW(
        34, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
        HANGUL_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"맑은 고딕"
    );
    auto oldFont = static_cast<HFONT>(SelectObject(hdc, hFont));

    RECT calcRect{ 0, 0, 0, 0 };
    DrawTextW(hdc, text.c_str(), -1, &calcRect, DT_CALCRECT | DT_SINGLELINE | DT_NOPREFIX);

    texWidth = (calcRect.right - calcRect.left) + 24;
    texHeight = (calcRect.bottom - calcRect.top) + 16;

    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = texWidth;
    bmi.bmiHeader.biHeight = texHeight; // 양수 = Bottom-Up (OpenGL 텍스처 좌표계와 일치)
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    void* dibBits = nullptr;
    HBITMAP hBmp = CreateDIBSection(hdc, &bmi, DIB_RGB_COLORS, &dibBits, nullptr, 0);
    auto oldBmp = static_cast<HBITMAP>(SelectObject(hdc, hBmp));

    std::memset(dibBits, 0, static_cast<size_t>(texWidth) * texHeight * 4);
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, RGB(255, 255, 255));

    RECT drawRect{ 0, 0, texWidth, texHeight };
    DrawTextW(hdc, text.c_str(), -1, &drawRect, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    GdiFlush();

    std::vector<uint8_t> rgba(static_cast<size_t>(texWidth) * texHeight * 4, 255);
    const auto* src = static_cast<const uint8_t*>(dibBits);
    for (int i = 0; i < texWidth * texHeight; ++i) {
        rgba[i * 4 + 0] = 255;
        rgba[i * 4 + 1] = 255;
        rgba[i * 4 + 2] = 255;
        rgba[i * 4 + 3] = src[i * 4]; // 안티앨리어싱된 밝기 값을 알파 채널로 변환
    }

    SelectObject(hdc, oldBmp);
    SelectObject(hdc, oldFont);
    DeleteObject(hBmp);
    DeleteObject(hFont);
    DeleteDC(hdc);
#else
    // 비-Windows 환경용 16x16 비트맵 폴백 ('e:상호작용')
    static const uint16_t glyphs[6][16] = {
        { 0x0000,0x0000,0x0000,0x0000,0x07E0,0x1FF8,0x381C,0x300C,0x3FFC,0x3FFC,0x3000,0x381C,0x1FF8,0x07E0,0x0000,0x0000 }, // e
        { 0x0000,0x0000,0x0000,0x0180,0x0180,0x0180,0x0000,0x0000,0x0000,0x0000,0x0180,0x0180,0x0180,0x0000,0x0000,0x0000 }, // :
        { 0x0408,0x0408,0x0E08,0x0E0E,0x1B0E,0x1B08,0x3188,0x60C8,0x0008,0x07E0,0x1FF8,0x381C,0x300C,0x381C,0x1FF8,0x07E0 }, // 상
        { 0x0380,0x0380,0x3FFE,0x3FFE,0x07C0,0x1FF0,0x3838,0x3838,0x1FF0,0x07C0,0x0180,0x0180,0x7FFE,0x7FFE,0x0000,0x0000 }, // 호
        { 0x3FC8,0x3FC8,0x0308,0x0788,0x0CC8,0x186E,0x303E,0x6018,0x0008,0x0FFC,0x0FFC,0x001C,0x001C,0x001C,0x001C,0x001C }, // 작
        { 0x07E0,0x1FF8,0x381C,0x300C,0x381C,0x1FF8,0x07E0,0x0420,0x0420,0x7FFE,0x7FFE,0x0000,0x07E0,0x1FF8,0x1FF8,0x07E0 }  // 용
    };
    const int scale = 2;
    const int charStep = 18 * scale;
    texWidth = 6 * charStep + 16;
    texHeight = 16 * scale + 16;
    std::vector<uint8_t> rgba(static_cast<size_t>(texWidth) * texHeight * 4, 0);

    for (int c = 0; c < 6; ++c) {
        for (int row = 0; row < 16; ++row) {
            uint16_t bits = glyphs[c][row];
            for (int col = 0; col < 16; ++col) {
                if ((bits & (0x8000 >> col)) == 0) continue;
                for (int sy = 0; sy < scale; ++sy) {
                    for (int sx = 0; sx < scale; ++sx) {
                        int px = 8 + c * charStep + col * scale + sx;
                        int py = texHeight - 8 - (row * scale + sy) - 1;
                        size_t idx = (static_cast<size_t>(py) * texWidth + px) * 4;
                        rgba[idx + 0] = 255;
                        rgba[idx + 1] = 255;
                        rgba[idx + 2] = 255;
                        rgba[idx + 3] = 255;
                    }
                }
            }
        }
    }
#endif

    glGenTextures(1, &textureID);
    glBindTexture(GL_TEXTURE_2D, textureID);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, texWidth, texHeight, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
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