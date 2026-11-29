# VolumetricLight — Fullscreen Volumetric Post-processing

Scene Color/Depth 및 PointShadowMap을 이용하는 Fullscreen 후처리 모듈입니다. C++ 구현은 Quad와 Shader를 관리하고 입력 데이터를 전달합니다. 실제 Ray Marching, 그림자 비교, 산란 및 합성은 Fragment Shader의 책임입니다.

## 1. 구성 및 의존성

- `include/renderer/VolumetricLight.h`, `src/renderer/VolumetricLight.cpp`
- `shaders/volumetric.vert`, `shaders/volumetric.frag` (호출자가 경로 전달)
- GLAD, GLM, Shader, PointShadowMap, Renderer가 제공하는 Scene texture

이번 개정에 최신 GLSL 파일은 포함되지 않았으므로 아래 Shader 계약은 C++의 실제 Uniform 전달을 기준으로 작성합니다. Ray Marching 상수나 최종 출력식은 현재 GLSL 구현을 확인해야 합니다.

## 2. 공개 API

```cpp
VolumetricLight(const std::string& vertPath, const std::string& fragPath);
~VolumetricLight();
void render(GLuint sceneColorTexture, GLuint sceneDepthTexture, const glm::mat4& inverseViewProjection,
            const glm::vec3& cameraPos, const PointShadowMap& shadowMap, const glm::vec3& lightPos,
            const glm::vec3& lightColor) const;
```

**주의:** 현재 헤더의 생성자 인자 이름은 `(fragPath, vertPath)`이나 구현은 `(vertPath, fragPath)`이고 `shader(vertPath, fragPath)`로 초기화합니다. 두 인자의 타입이 같아 컴파일러가 순서 오류를 잡지 못합니다. 호출은 Vertex → Fragment 순서로 하며 헤더 인자 이름도 추후 수정하는 것이 좋습니다. 복사는 금지됩니다.

| render 인자 | 의미 |
|---|---|
| `sceneColorTexture` | Scene Color texture ID |
| `sceneDepthTexture` | Scene Depth texture ID |
| `inverseViewProjection` | `glm::inverse(projection * view)` |
| `cameraPos` | 월드 좌표 카메라 위치 |
| `shadowMap` | 생성 및 렌더링된 PointShadowMap |
| `lightPos` | Shadow Map 생성에 사용한 월드 좌표 광원 위치 |
| `lightColor` | 단일 RGB 광원 색상 |

## 3. 사용법

```cpp
VolumetricLight volumetric(getPath("shaders/volumetric.vert"), getPath("shaders/volumetric.frag"));

// 매 프레임, 장면을 렌더링한 후
renderer.endScene();
glViewport(0, 0, width, height);
const glm::mat4 inverseViewProjection = glm::inverse(projection * view);
volumetric.render(renderer.getSceneColor(), renderer.getSceneDepth(), inverseViewProjection, camera.getPosition(), shadowMap, lightPos, lightColor);
```

`render()`는 출력 FBO를 직접 바인딩하지 않고 viewport를 변경하지 않습니다. 기본 화면에 출력하려면 `endScene()` 후 현재 출력 크기로 viewport를 복구합니다. 입력 attachment와 출력 대상이 동일해지는 feedback loop를 피해야 합니다.

## 4. Fullscreen Quad

생성자는 Shader 프로그램과 VAO/VBO를 생성합니다. Quad는 NDC의 [-1, 1] 영역을 덮는 삼각형 두 개(정점 6개)로 구성되며 EBO는 없습니다.

| Attribute | 구성 | offset |
|---|---|---|
| location 0 | Position, float 2개 | 0 |
| location 1 | UV, float 2개 | `2 * sizeof(float)` |

Stride는 `4 * sizeof(float)`입니다. `glDrawArrays(GL_TRIANGLES, 0, 6)`으로 그립니다.

## 5. Uniform 계약

| Uniform | 타입 | 설정 주체 |
|---|---|---|
| `sceneColor` | sampler2D | render, 유닛 2 |
| `sceneDepth` | sampler2D | render, 유닛 3 |
| `inverseViewProjection` | mat4 | render |
| `cameraPos` | vec3 | render |
| `lightColor` | vec3 | render |
| `shadowMap` | samplerCubeShadow | `shadowMap.applyUniforms()`, 유닛 1 |
| `shadowFarPlane` | float | `shadowMap.applyUniforms()`, 30.0 |
| `lightPos` | vec3 | `shadowMap.applyUniforms()` |

GLSL에서 사용하는 Uniform 이름은 위 이름과 일치해야 합니다. `shadowMap.bind()` 및 `applyUniforms()`는 render 내부에서 호출됩니다. 기존 Shadow Map의 생성이나 갱신은 수행하지 않습니다.

## 6. render 내부 상태 변화

1. Depth test 비활성화, Shader 활성화.
2. Scene Color/Depth를 유닛 2/3에 바인딩하고 해당 sampler 및 카메라/광원 색상 Uniform 설정.
3. Shadow Map 바인딩 및 그림자 Uniform 설정.
4. Quad VAO 바인딩 및 Draw Call, VAO 0으로 복귀.
5. 유닛 2/3의 2D 텍스처 해제, 활성 유닛 0으로 복귀, depth test 활성화.

이전 depth test 상태를 저장하지 않고 항상 활성화 상태로 끝납니다. Shader 프로그램, 유닛 1의 Shadow Map 바인딩 등은 이전 상태로 복구하지 않습니다. 출력 FBO clear, blending 설정, tone mapping 등은 C++에서 별도로 하지 않습니다.

## 7. GLSL 연산과 확장

현재 설계의 입력 계약으로 가능한 연산은 다음과 같습니다. 이는 GLSL 구현 방향이며 이번에 받은 C++만으로 실행 결과를 검증한 것은 아닙니다.

- Scene Depth를 NDC 깊이로 변환하고 inverse ViewProjection으로 월드 좌표 복원.
- 카메라부터 표면까지 Ray Marching.
- `samplerCubeShadow`를 이용해 각 샘플의 가시성 판정.
- 단일 `lightColor`와 거리 감쇠, 매질 투과율을 이용해 산란광 누적 및 Scene Color 합성.

이전 대화의 셰이더에서는 `STEP_COUNT`, `SCATTERING`, `EXTINCTION`, `ATTENUATION`, `MAX_DISTANCE`가 조절 대상이었습니다. 현재 C++에서 이 값들은 Uniform으로 전달되지 않습니다. `MAX_DISTANCE`는 카메라 기준 탐색 거리이며 `shadowFarPlane`(광원 기준 그림자 거리)과 별개입니다.

`Material::get(name).emission`(MTL Ke)을 단일 `lightColor`로 전달할 수 있으나 모든 광선에 동일한 색이 적용됩니다. 위치별 유리 투과색이나 Colored Shadow는 아직 제공된 코드에 구현되어 있지 않습니다. 향후 Transmission Map을 추가할 경우 표면 셰이더와 볼류메트릭 셰이더가 색상 및 유리 깊이 정보를 공유하도록 설계할 수 있습니다. Ke는 발광색이며 물리적인 투과율과 동일하지 않습니다.

## 8. 수명 및 정리 항목

VolumetricLight는 Quad VAO/VBO와 Shader를 소유합니다. 입력 Scene texture와 Shadow Map은 빌려 쓰는 리소스이며 삭제하지 않습니다. Context 파괴 전에 소멸해야 합니다.

현재 `VolumetricLight.cpp`에 사용되지 않는 `camera/Camera.h`가 여섯 번 중복 include되어 있습니다. 생성자 인자 이름 불일치와 함께 코드 정리 대상이지만 이번 문서 개정에서는 C++ 파일을 변경하지 않았습니다.
