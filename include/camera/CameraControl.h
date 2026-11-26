//
// Created by Sohal03 on 26. 11. 5..
//

#ifndef CHURCH_OF_HOPPER_CAMINPUT_H
#define CHURCH_OF_HOPPER_CAMINPUT_H

#include <GLFW/glfw3.h>

#include "camera/Camera.h"
#include "camera/Collision.h" // 충돌 감지 추가

void processInput(GLFWwindow* window, Camera& camera, MeshCollider& collider, float delta); // collider 인자 추가
void mouse_callback(GLFWwindow* window, double xposIn, double yposIn);
void framebuffer_size_callback(GLFWwindow* window, int width, int height);

#endif //CHURCH_OF_HOPPER_CAMINPUT_H