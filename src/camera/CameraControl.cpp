//
// Created by Sohal03 on 26. 11. 5..
//

#include "camera/CameraControl.h"
#include <algorithm> // std::min용
#include <iostream>

using namespace std;

void processInput(GLFWwindow* window, Camera& camera, MeshCollider& collider, const float delta) {
    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
        glfwSetWindowShouldClose(window, true);

    const float clampedDelta = std::min(delta, 0.05f); // 프레임 드랍 시 벽 뚫림 방지
    const glm::vec3 prevPos = camera.getPosition();    // 이동 전 위치 저장

    if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS)
        camera.processKeyboard(CameraMovement::Forward, clampedDelta);

    if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS)
        camera.processKeyboard(CameraMovement::Backward, clampedDelta);

    if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS)
        camera.processKeyboard(CameraMovement::Left, clampedDelta);

    if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS)
        camera.processKeyboard(CameraMovement::Right, clampedDelta);

    if (glfwGetKey(window, GLFW_KEY_SPACE) == GLFW_PRESS)
        camera.processKeyboard(CameraMovement::up, clampedDelta);

    if (glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS)
        camera.processKeyboard(CameraMovement::down, clampedDelta);

    // 충돌 및 계단 높이 판정 후 최종 위치 적용
    const glm::vec3 resolvedPos = collider.resolveMovement(prevPos, camera.getPosition(), clampedDelta);
    camera.setPosition(resolvedPos);
}

void mouse_callback(GLFWwindow* window, const double xposIn, const double yposIn) {
    auto* camera = static_cast<Camera*>(glfwGetWindowUserPointer(window));

    if (!camera)
        return;

    static bool firstMouse = true;
    static float lastX = 0.0f;
    static float lastY = 0.0f;

    const auto xpos = static_cast<float>(xposIn);
    const auto ypos = static_cast<float>(yposIn);

    if (firstMouse) {
        lastX = xpos;
        lastY = ypos;
        firstMouse = false;
    }

    const float xoffset = xpos - lastX;
    const float yoffset = lastY - ypos;

    lastX = xpos;
    lastY = ypos;

    camera->processMouse(xoffset, yoffset);
}

void framebuffer_size_callback(GLFWwindow* window, const int width, const int height) {
    glViewport(0, 0, width, height);
}