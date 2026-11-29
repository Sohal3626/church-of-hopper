//
// Created by Sohal03 on 26. 11. 19..
//

#ifndef CHURCH_OF_HOPPER_SCENEFRAMEBUFFER_H
#define CHURCH_OF_HOPPER_SCENEFRAMEBUFFER_H
#include <glad/glad.h>

class Framebuffer {
public:
    Framebuffer(int width, int height);
    ~Framebuffer();

    Framebuffer(const Framebuffer&) = delete;
    Framebuffer& operator=(const Framebuffer&) = delete;

    void bind() const;
    void unbind() const;

    [[nodiscard]] GLuint getColorTexture() const;
    [[nodiscard]] GLuint getDepthTexture() const;

private:
    GLuint fbo = 0;
    GLuint colorTexture = 0;
    GLuint depthTexture = 0;

    int width;
    int height;
};

#endif //CHURCH_OF_HOPPER_SCENEFRAMEBUFFER_H