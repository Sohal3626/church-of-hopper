# Renderer — OpenGL Rendering & Shader Management

C++20 / OpenGL 4.1 기반 메시 렌더링 및 Scene Framebuffer 관리 모듈입니다. Resource 모듈에서 로드한 Mesh와 Material을 사용하며, 호출자는 메시의 VAO/VBO/EBO나 Draw Call을 직접 관리하지 않습니다.

## 1. 프로젝트 구성

| 파일 (`include/renderer/`, `src/renderer/`) | 역할 |
|---|---|
| `Renderer.h/.cpp` | 메시 GPU 버퍼 캐시, Draw Call, Scene 패스 관리 |
| `Shader.h/.cpp` | GLSL 프로그램 컴파일·링크 및 Uniform 설정 |
| `FrameBuffer.h/.cpp` | Color/Depth attachment 관리 (클래스명 `Framebuffer`) |
| `ShadowMap.h/.cpp` | 점광원 그림자 맵 (`shadow.md` 참조) |
| `VolumetricLight.h/.cpp` | Fullscreen 후처리 (`volumetric.md` 참조) |
| `Compositer.h/.cpp` | 현재 빈 구현; 공개 API 없음 |

의존성: GLAD, GLM, Resource 모듈(Mesh, Material, Texture). 구현 파일은 빌드 대상에 포함해야 합니다. GPU 객체 생성·사용·해제는 유효한 OpenGL Context에서 수행합니다.

## 2. Renderer 공개 API

```cpp
Renderer(int width, int height);
~Renderer();
void draw(const Mesh& mesh, Material& materials, const Shader& shader);
void drawDepth(const Mesh& mesh);
void beginScene() const;
void endScene() const;
GLuint getSceneColor() const;
GLuint getSceneDepth() const;
```

복사 및 이동은 금지됩니다. 기본 생성자는 없습니다. 생성 시 내부 `Framebuffer sceneFramebuffer`를 지정한 크기로 생성합니다.

| 함수 | 동작 |
|---|---|
| `draw()` | 재질별 SubMesh 렌더링, 필요한 GPU 리소스 자동 준비 |
| `drawDepth()` | 전체 인덱스를 한 번에 렌더링; Material 무시 |
| `beginScene()` | Scene FBO 바인딩, viewport 설정, depth test/write 활성화, Color/Depth clear |
| `endScene()` | 기본 FBO(0) 바인딩; viewport 복원 없음 |
| `getSceneColor()` | Scene Color texture ID 반환 |
| `getSceneDepth()` | Scene Depth texture ID 반환 |

`draw()`와 `drawDepth()`는 현재 바인딩된 FBO에 그립니다. `draw()` 자체는 Scene FBO를 바인딩하지 않습니다. `drawDepth()`는 Shader를 활성화하거나 Uniform을 설정하지 않으므로 호출자가 준비합니다.

## 3. 메시 GPU 버퍼 및 SubMesh

`upload()`는 private 함수입니다. Mesh 주소를 키로 `std::unordered_map<const Mesh*, MeshBuffer>`에 VAO/VBO/EBO를 저장합니다. 최초 사용 시 `GL_STATIC_DRAW`로 업로드하고 이후 재사용합니다. `drawDepth()`에서도 같은 캐시를 사용합니다.

| Attribute location | 멤버 | 구성 |
|---|---|---|
| 0 | `position` | float 4개 |
| 1 | `normal` | float 4개 |
| 2 | `texCoord` | float 2개 |

Stride는 `sizeof(Vertex)`, offset은 `offsetof(Vertex, ...)`입니다. EBO는 `uint32_t` 인덱스를 사용합니다.

`draw()`는 `materials.uploadTextures()`를 호출하며 실패 시 `std::runtime_error`를 던집니다. Shader를 활성화한 후 SubMesh별로 `materials.get(mtlName)`을 호출하고, 재질 및 텍스처 Uniform을 설정한 뒤 `glDrawElements(GL_TRIANGLES, ...)`를 실행합니다. `indexStart`는 인덱스 번호이므로 바이트 오프셋은 `indexStart * sizeof(uint32_t)`입니다.

## 4. Material Uniform 계약

| Uniform | 타입 | 값 |
|---|---|---|
| `texture_diffuse` | sampler2D | 유닛 0 |
| `useTexture` | bool | 텍스처 존재 여부 |
| `material.ambient` | vec3 | `mat.ambient` (Ka) |
| `material.diffuse` | vec3 | `mat.diffuse` (Kd) |
| `material.specular` | vec3 | `mat.specular` (Ks) |
| `material.emission` | vec3 | `mat.emission` (Ke) |
| `material.shininess` | float | `mat.shininess` |
| `material.dissolve` | float | `mat.dissolve` |
| `material.opticalDensity` | float | `mat.opticalDensity` |
| `material.illumination` | int | `mat.illumination` |

텍스처가 없으면 유닛 0의 2D 텍스처를 해제하고 `useTexture=false`로 설정합니다. Model/View/Projection, 카메라 위치, 조명 및 그림자 Uniform은 호출자 또는 별도 모듈의 책임입니다. 모든 Shader가 모든 Material Uniform을 사용해야 하는 것은 아닙니다.

## 5. Framebuffer

```cpp
Framebuffer(int width, int height);
~Framebuffer();
void bind() const;
void unbind() const;
GLuint getColorTexture() const;
GLuint getDepthTexture() const;
```

| Attachment | 내부 포맷 | Filter | Wrap |
|---|---|---|---|
| `GL_COLOR_ATTACHMENT0` | `GL_RGBA16F` | `GL_LINEAR` | `GL_CLAMP_TO_EDGE` |
| `GL_DEPTH_ATTACHMENT` | `GL_DEPTH_COMPONENT24` | `GL_NEAREST` | `GL_CLAMP_TO_EDGE` |

두 attachment 모두 `GL_TEXTURE_2D`이며 생성 시 데이터는 `nullptr`입니다. FBO 완전성을 검사하고 실패 시 `Framebuffer is incomplete` 예외를 던집니다. 정상 생성 완료 시 FBO 0으로 돌아갑니다. `bind()`는 저장된 width/height로 viewport를 설정하고 `unbind()`는 FBO 0을 바인딩합니다. 텍스처 ID 반환 함수는 소유권을 이전하지 않습니다.

현재 `beginScene()`은 `glClearColor(1, 0, 0, 1)`로 빨간색을 지정합니다. 따라서 main에서 그 전에 설정한 clear color는 덮어쓰입니다. 해상도 변경 API는 없으며 창 크기가 바뀌어도 attachment는 자동으로 재할당되지 않습니다. Retina/HiDPI 환경에서도 실제 framebuffer 크기를 고려해야 합니다.

## 6. Shader

```cpp
Shader(const std::string& vertexPath, const std::string& fragmentPath);
~Shader();
void use() const;
void setBool(const std::string& name, bool value) const;
void setInt(const std::string& name, int value) const;
void setFloat(const std::string& name, float value) const;
void setVec3(const std::string& name, const glm::vec3& value) const;
void setMat4(const std::string& name, const glm::mat4& value) const;
```

파일을 읽고 Vertex/Fragment Shader를 컴파일한 뒤 프로그램을 링크합니다. 컴파일 실패 로그는 stderr에 출력하며 생성자는 예외를 던집니다. 링크 실패 시 로그를 포함한 예외를 던집니다. 링크 이후 개별 Shader 객체를 삭제하고 소멸자에서 프로그램을 삭제합니다. 복사는 금지됩니다.

Uniform setter는 매번 `glGetUniformLocation()`을 호출하며 위치를 캐싱하지 않습니다. `use()`로 프로그램을 활성화한 후 호출해야 합니다. 존재하지 않거나 최적화된 Uniform의 location(-1)은 별도로 검사하지 않습니다. `setMat4()`는 `GL_FALSE`로 전달합니다.

## 7. 통합 렌더링 순서

아래는 공개 API 호출 예시입니다. GLFW/GLAD 초기화, 카메라 입력, 리소스 로딩과 창 최소화 처리는 생략합니다. `width`, `height`는 현재 출력 framebuffer 크기이며, Renderer 생성 크기와 별도로 관리합니다.

```cpp
Renderer renderer(width, height);
Shader shader(vertexPath, fragmentPath);
Shader depthShader(shadowVertPath, shadowFragPath);
PointShadowMap shadowMap;
VolumetricLight volumetric(volumetricVertPath, volumetricFragPath);

shadowMap.render(renderer, gothic, model, lightPos, depthShader);
shadowMap.bind();
shadowMap.applyUniforms(shader, lightPos);

// 매 프레임: projection, view, cameraPos 갱신 후
renderer.beginScene();
shader.use();
shader.setMat4("projection", projection);
shader.setMat4("view", view);
shader.setMat4("model", model);
shader.setVec3("viewPos", cameraPos);
renderer.draw(gothic, gothic_materials, shader);
// 다른 장면 메시 렌더링
renderer.endScene();

glViewport(0, 0, width, height);
const glm::mat4 inverseViewProjection = glm::inverse(projection * view);
volumetric.render(renderer.getSceneColor(), renderer.getSceneDepth(), inverseViewProjection, cameraPos, shadowMap, lightPos, lightColor);
glfwSwapBuffers(window);
```

Scene FBO에 그린 결과는 자동으로 화면에 복사되지 않습니다. 현재 제공된 구현에서는 VolumetricLight의 Fullscreen Quad가 출력 패스를 수행합니다. 별도의 효과 OFF/bypass API는 없습니다.

## 8. 수명 및 제약

- Renderer는 메시 GPU 버퍼 및 Scene Framebuffer를 소유합니다. 개별 메시 캐시 제거 또는 갱신 API는 없습니다. Mesh의 주소와 데이터는 캐시 사용 기간 동안 안정적으로 유지합니다.
- `draw()`는 SubMesh가 비어 있으면 그리지 않지만 `drawDepth()`는 전체 인덱스를 사용합니다.
- Framebuffer, Shader, Renderer, PointShadowMap, VolumetricLight는 Context 파괴 전에 소멸해야 합니다.
- 각 패스는 일부 OpenGL 상태를 변경하며 전체 상태를 저장·복구하지 않습니다. Shadow/Volumetric 문서의 상태 계약을 함께 확인합니다.
- Framebuffer 생성 실패 경로에는 생성한 GL 객체를 명시적으로 정리하는 코드가 없습니다.
- `Compositer`는 빈 헤더/소스만 존재하며 합성 전용 클래스는 구현되지 않았습니다.

## 9. 협업 지침

main에서는 공개 API와 패스 순서를 관리하고 VAO/FBO 생성 로직을 중복 구현하지 않습니다. Material Uniform 이름을 바꿀 때는 Renderer와 GLSL을 함께 변경합니다. 새 텍스처 유닛은 `shadow.md`의 공통 예약표를 확인합니다. 현재 구현과 향후 Transmission Map은 구분합니다.
