# Camera & Frustum (`docs/camera.md`)

1인칭 자유 탐색을 위한 카메라 이동·시점 회전 제어(`Camera`, `CameraControl`)와 시야 절두체 가시성 판정(`Frustum`) 모듈의 구조 및 공개 API 명세입니다.

## 1. 관련 파일

* `include/camera/Camera.h` / `src/camera/Camera.cpp`
* `include/camera/CameraControl.h` / `src/camera/CameraControl.cpp`
* `include/camera/Frustum.h` / `src/camera/Frustum.cpp`

## 2. 1인칭 카메라 이동 및 시점 회전 (`Camera`, `CameraControl`)

### 2.1 공개 API 계약

```cpp
enum class CameraMovement { Forward, Backward, Left, Right, up, down };

class Camera {
public:
    void processKeyboard(CameraMovement direction, float deltaTime);
    void processMouse(float xoffset, float yoffset);
    [[nodiscard]] glm::mat4 getViewMatrix() const;
    [[nodiscard]] glm::mat4 getProjectionMatrix(float aspectRatio) const;
    [[nodiscard]] glm::vec3 getPosition() const;
    void setPosition(const glm::vec3& newPos);
    [[nodiscard]] float getFov() const;
};

// GLFW 입력 및 콜백 함수 (CameraControl.h)
void processInput(GLFWwindow* window, Camera& camera, MeshCollider& collider, float delta);
void mouse_callback(GLFWwindow* window, double xposIn, double yposIn);
void framebuffer_size_callback(GLFWwindow* window, int width, int height);
```

* **초기 상태**: 위치 `(0.0f, 1.5f, -0.5f)`, `yaw = -90.0f`, `pitch = 0.0f`, `fov = 45.0f`, `moveSpeed = 5.0f`, `mouseSensitivity = 0.1f`, 투영 클리핑 구간 `[0.1f, 100.0f]`.
* **윈도우 바인딩 규약**: `glfwSetWindowUserPointer(window, &camera)`를 통해 `mouse_callback` 내부에서 `Camera*` 인스턴스를 역참조합니다.

### 2.2 마우스 시점 회전 (`mouse_callback` → `Camera::processMouse`)

* **커서 캡처**: 초기화 단계에서 `glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED)`를 호출해 커서를 화면 중앙에 고정하고 프레임 간 델타 오프셋(`xoffset`, `yoffset`)만 추출합니다.
* **초기 튀는 현상 방지**: `firstMouse` 플래그를 활용해 시작 직후 첫 이벤트에서 `lastX`, `lastY`를 현재 마우스 좌표로 보정합니다.
* **오일러 각 제어 및 짐벌 락 차단**: 회전 감도(`mouseSensitivity = 0.1f`)를 적용해 `yaw`와 `pitch`를 누적하며, 수직 회전각 `pitch`는 `[-89.0f, 89.0f]` 범위로 클램핑(`std::clamp`)하여 수직 극점에서의 축 반전을 방지합니다.

```cpp
glm::vec3 direction;
direction.x = cos(glm::radians(yaw)) * cos(glm::radians(pitch));
direction.y = sin(glm::radians(pitch));
direction.z = sin(glm::radians(yaw)) * cos(glm::radians(pitch));
front = glm::normalize(direction);
right = glm::normalize(glm::cross(front, worldUp));
up    = glm::normalize(glm::cross(right, front));
```

### 2.3 키보드 이동 및 행렬 생성 (`processInput` → `Camera::processKeyboard`)

* **수평 평면 투영 이동**: 시선 방향(`Look-at Vector`)과 보행 이동 방향(`Walk Direction`)을 분리했습니다. `W`, `S`, `A`, `D` 이동 시 `front`의 Y 성분을 배제한 `frontXZ = normalize(vec3(front.x, 0.0f, front.z))` 및 수평 측면 벡터(`cross(frontXZ, up)`)를 기준으로 이동합니다. `Space` 및 `Left Shift`는 월드 Y축 기준 수직 이동을 담당합니다.
* **프레임 저하 시 터널링 방지**: `processInput()` 내에서 `clampedDelta = std::min(delta, 0.05f)` 처리를 통해 급격한 프레임 지연 시 충돌체를 뚫고 지나가는 현상을 예방합니다.
* **변환 행렬**:
  * **View Matrix**: `glm::lookAt(position, position + front, up)`
  * **Projection Matrix**: `glm::perspective(glm::radians(45.0f), aspectRatio, 0.1f, 100.0f)`

## 3. 시야 절두체 판정 (`Frustum`)

카메라의 `projection * view` 행렬로부터 6개의 절두체 평면(Left, Right, Bottom, Top, Near, Far)을 추출해 오브젝트 가시성 및 상호작용 시야 판정에 사용합니다.

```cpp
class Frustum {
public:
    explicit Frustum(const glm::mat4& viewProjection);
    [[nodiscard]] bool containsPoint(const glm::vec3& point) const;
    [[nodiscard]] bool intersectsAABB(const AABB& box, const glm::mat4& model) const;
    [[nodiscard]] bool intersectsAABB(const AABB& box) const;
};
```

| 메서드 | 알고리즘 및 동작 방식 | 주요 활용처 |
|---|---|---|
| `extractPlanes(m)` | Gribb-Hartmann 기법으로 클립 공간 행렬의 행 벡터 합/차(`row3 ± row0/1/2`)를 계산하고 법선 길이로 정규화 | 생성자 내부 자동 호출 |
| `containsPoint(point)` | 6개 평면 모두에 대해 $\mathbf{n} \cdot \mathbf{p} + d \ge 0$ 만족 여부를 `std::ranges::all_of`로 검사 | 제단 위 메뚜기·라이터·양초 시야 내 포함 판정 |
| `intersectsAABB(box, model)` | 로컬 AABB의 중심(`center`)과 반경(`extent`)을 모델 행렬의 절대값 성분($\lvert M_{ji} \rvert$)으로 변환해 월드 AABB 산출 후 판정 | 회전·스케일이 적용된 3D 메시의 절두체 컬링 |
| `intersectsAABB(box)` | 각 평면 법선 부호에 따른 최원점(Positive Vertex)만 대입하여 평면 바깥 여부를 $O(1)$로 조기 탈출 판정 | 월드 좌표계 AABB 교차 검사 |